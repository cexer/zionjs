-- One invocation per document. Source is trusted local UI code, never application data.
assert(jit.status(), "LuaJIT engine unavailable")
local definitions, root = ...
local compiled, slots, seen, used = {}, {}, {}, {}
local entities = {["&"]="&amp;", ["<"]="&lt;", [">"]="&gt;", ['"']="&quot;", ["'"]="&#39;"}
local function escape(value)
    if value == nil then return "" end
    return (tostring(value):gsub("[&<>\"']", entities))
end

-- New directives belong to complete quoted attributes only. Scan the source
-- before executing any Lua; strings emitted by a template are never reparsed.
local void = {}
for tag in ("area base br col embed hr img input link meta param source track wbr"):gmatch("%w+") do
    void[tag] = true
end
local rawText = {script=true, style=true, textarea=true, title=true}

local function markup(name, s, literal, add)
    if not s:find("[$#]{") then return literal(s) end
    local cursor, plain, stack = 1, 1, {}
    local function check(ok, reason, at)
        if not ok then error(name..": "..reason.." at byte "..at) end
        return ok
    end
    local function afterToken(i)
        local close = s:sub(i+1,i+1) == "%" and "%}" or "}}"
        return check(s:find(close,i+2,true),"unclosed token",i)+2
    end
    -- Lua strings and table constructors may themselves contain '}' or quotes.
    local function expression(i)
        local j, depth = i+2, 1
        while j <= #s do
            local c = s:sub(j,j)
            local long = c=="[" and s:match("^%[(=*)%[",j)
            if long then
                local stop = "]"..long.."]"
                j = check(s:find(stop,j+#stop,true),"unclosed Lua string",j)+#stop-1
            elseif c=="'" or c=='"' then
                local quote = c
                repeat
                    j = j+1
                    if s:sub(j,j)=="\\" then j=j+1
                    elseif s:sub(j,j)==quote then break end
                until j>#s
            elseif c=="{" then depth=depth+1
            elseif c=="}" then
                depth=depth-1
                if depth==0 then
                    local code = s:sub(i+2,j-1)
                    check(code:find("%S"),"empty expression",i)
                    return code, j+1
                end
            end
            j=j+1
        end
        error(name..": unclosed expression at byte "..i)
    end
    local function openTag(start, index, tag)
        local edits, guard, j = {}, nil, index
        while j<=#s do
            local lead = j
            j = s:match("^%s*()",j)
            if s:sub(j,j)==">" or s:sub(j,j+1)=="/>" then
                local single = s:sub(j,j)=="/" or void[tag]
                local finish = j + (s:sub(j,j)=="/" and 2 or 1)
                if guard then
                    literal(s:sub(plain,start-1))
                    add("if ("..guard..") then")
                    plain=start
                end
                for _,edit in ipairs(edits) do
                    literal(s:sub(plain,edit.from-1))
                    if edit.code then
                        add(("do local v = (%s); if v then emit(%q); write(v); emit(%q) end end")
                            :format(edit.code,edit.prefix,edit.quote))
                    end
                    plain=edit.next
                end
                if single and guard then
                    literal(s:sub(plain,finish-1))
                    add("end")
                    plain=finish
                elseif not single and (guard or #stack>0) then
                    stack[#stack+1]={tag=tag,guard=guard}
                end
                return finish,not single and rawText[tag]
            end
            if s:find("^{[{%%]",j) then
                j=afterToken(j)
            else
                local key, quote, value = s:match("^([%w_:.%-]+)%s*=%s*([\"'])()",j)
                if key then
                    local marker=s:sub(value,value+1)
                    local conditional=key=="if" and marker=="#{"
                    if conditional or marker=="${" then
                        local code, stop=expression(value)
                        if s:sub(stop,stop)==quote then
                            local edit={from=lead,next=stop+1}
                            if conditional then
                                check(not guard,"duplicate if",j)
                                guard=code
                            else
                                edit.code,edit.prefix,edit.quote=code,s:sub(lead,value-1),quote
                            end
                            edits[#edits+1]=edit
                            j=stop+1
                        else
                            check(not conditional,"if must be a whole expression",value)
                            j=check(s:find(quote,stop,true),"unclosed attribute",j)+1
                        end
                    else
                        j=value
                        while j<=#s and s:sub(j,j)~=quote do
                            j=s:find("^{[{%%]",j) and afterToken(j) or j+1
                        end
                        j=j+1
                    end
                else
                    j=s:match("^[^%s>{/]+()",j) or j+1
                end
            end
        end
        error(name..": unclosed <"..tag.."> at byte "..start)
    end
    local lower=s:lower()
    while cursor<=#s do
        local i=s:find("[<{]",cursor)
        if not i then break end
        if s:find("^{[{%%]",i) then cursor=afterToken(i)
        elseif s:sub(i,i+3)=="<!--" then
            cursor=check(s:find("-->",i+4,true),"unclosed comment",i)+3
        else
            local ending,tag,j=lower:match("^<(/?)([a-z][%w:._%-]*)()",i)
            if not tag then cursor=i+1
            elseif ending=="/" then
                cursor=check(s:find(">",j,true),"unclosed end tag",i)+1
                local top=stack[#stack]
                if top then
                    check(top.tag==tag,"expected </"..top.tag..">",i)
                    stack[#stack]=nil
                    if top.guard then
                        literal(s:sub(plain,cursor-1))
                        add("end")
                        plain=cursor
                    end
                end
            else
                local raw
                cursor,raw=openTag(i,j,tag)
                if raw then cursor=check(lower:find("</"..tag.."[%s>]",cursor),"unclosed "..tag,i) end
            end
        end
    end
    if #stack>0 then error(name..": missing </"..stack[#stack].tag..">") end
    literal(s:sub(plain))
end

-- Compile each component once. Literals become quoted constants, not Lua source.
local function compile(name, source)
    assert(name:match("^zui%-[a-z][a-z0-9]*$"), "invalid component: "..name)
    local lines = {"return function(emit, write, include, children, slot, place)"}
    local function add(line) lines[#lines+1] = line end
    local placing = false
    local function fragment(source)
        local cursor = 1
        while cursor <= #source do
            local first, last, kind = source:find("{([{%%])", cursor)
            local literal = source:sub(cursor, first and first-1 or -1)
            if literal ~= "" then add(("emit(%q)"):format(literal)) end
            if not first then break end
            local stop, finish = source:find(kind == "%" and "%}" or "}}", last+1, true)
            assert(stop, name..": unclosed token at byte "..first)
            local token = source:sub(last+1, stop-1):match("^%s*(.-)%s*$")
            cursor = finish+1
            local command, arg = token:match("^(%a+)%s+(.+)$")
            if kind == "%" then
                add(token)
            elseif token:match("^children%(.*%)$") then
                add(token)
            elseif command == "include" or command == "placeholder" then
                assert(arg:match("^[%w_.-]+$"), name..": invalid "..command)
                add(("%s(%q)"):format(command=="include" and "include" or "slot", arg))
            elseif command == "placeto" then
                local key, id = arg:match("^([%w_.-]+)%s+#([%w_.-]+)$")
                key = key or arg:match("^[%w_.-]+$")
                assert(key and not placing, name..": invalid placeto")
                placing = true
                add(("place(%q,%q,function()"):format(key,id or ""))
            elseif token == "/placeto" then
                assert(placing, name..": unmatched /placeto")
                placing = false
                add("end)")
            else
                add("write(("..token.."))")
            end
        end
    end
    markup(name, source, fragment, add)
    assert(not placing, name..": unclosed placeto")
    add("end")
    return assert(load(table.concat(lines,"\n"), "@component:"..name, "t", {}))
end
for name, source in pairs(definitions) do compiled[name] = compile(name,source) end

local out, depth, bytes = {}, 0, 0
local function emit(s)
    bytes = bytes + #s
    assert(bytes <= 4194304, "template output limit")
    out[#out+1] = s
end
local function write(v) emit(escape(v)) end
local function slot(key)
    assert(not slots[key] or not slots[key].bound, "duplicate placeholder: "..key)
    local target = slots[key] or {}
    target.bound = true
    slots[key] = target
    out[#out+1] = target
end
local function place(key, id, fn)
    if id ~= "" then
        seen[key] = seen[key] or {}
        if seen[key][id] then return end
        seen[key][id] = true
    end
    local parent = out
    slots[key] = slots[key] or {}
    out = slots[key]
    fn()
    out = parent
end
-- Window resources are emitted once, in declaration order within each slot.
local function resource(child)
    local tag, src = child.tag, child.attrs.src
    assert(#child.children == 0, tag..": use text or CDATA")
    for key in pairs(child.attrs) do assert(key=="src", tag..": unsupported "..key) end
    place(tag=="style" and "styles" or "scripts", "", function()
        if src then
            assert(child.text:match("^%s*$") and src:match("^[%w_./%-]+$") and
                not src:find("..",1,true) and not src:match("^/") and not src:match("^zionjs/") and
                src:match(tag=="style" and "%.css$" or "%.js$"), "invalid "..tag.." source")
            emit(tag=="style" and '<link rel="stylesheet" href="'..src..'">' or '<script src="'..src..'"></script>')
        else
            assert(not child.text:lower():find("</"..tag,1,true), "unsafe closing "..tag)
            emit("<"..tag..">"..child.text.."</"..tag..">")
        end
    end)
end
local function render(node, name)
    if name == node.tag then
        for attr in pairs(node.attrs) do
            assert(attr:match("^[a-z][a-z0-9%-]*$") and not attr:find("%-%-") and not attr:match("%-$"),
                   name..": invalid attribute "..attr)
            assert(attr~="win98" and not attr:match("^win98%-"), name..": theme-specific attribute "..attr)
        end
        assert(name~="zui-window" or not (node.attrs.stylesheet or node.attrs.scripts), "use style/script children")
        if name=="zui-window" and node.attrs.theme then
            local theme = node.attrs.theme:gsub("%.css$", "")
            assert(theme:match("^[%w_-]+$"), "invalid window theme")
            node.attrs.theme = theme
        end
        assert(name~="zui-titlebar", "zui-window already provides its title bar")
        if name=="zui-panel" then
            for _,key in ipairs({"axis","spacing","distribute","flow","justify","row-gap","column-gap","column-width","columns"}) do
                assert(not node.attrs[key], name..": "..key.." belongs on a layout component")
            end
        end
        assert(not node.attrs.layout or name=="zui-autolayout", name..": layout requires zui-autolayout")
    end
    assert(name~="zui-autolayout" or not node.attrs.spacing, "zui-autolayout: declare spacing in VFL")
    assert(not node.attrs.fallback, name..": fallback is unsupported; declare the layout directly")
    depth = depth+1
    assert(depth <= 64, "recursive include: "..name)
    local fn = assert(compiled[name], "unknown component: "..name)
    used[name] = true
    local env = setmetatable({
        this=node.attrs, items=node.children, used=used, text=function() return node.text end,
        ipairs=ipairs, tonumber=tonumber, tostring=tostring, string=string
    }, {__index=node.attrs})
    setfenv(fn(), env)(emit, write, function(part) render(node,part) end,
        function(filter, asTemplate)
            for _,child in ipairs(node.children) do
                if node.tag=="zui-window" and (child.tag=="style" or child.tag=="script") then
                    resource(child)
                elseif (not filter or child.tag==filter) and not (node.tag=="zui-autolayout" and child.tag=="script" and child.attrs.language=="vfl") then
                    render(child,asTemplate or child.tag)
                end
            end
        end, slot, place)
    depth = depth-1
end
render(root, root.tag)
for key, values in pairs(slots) do
    assert(values.bound, "missing placeholder: "..key)
    for _,value in ipairs(values) do assert(type(value)=="string", "nested placeholder: "..key) end
end
for i, value in ipairs(out) do
    if type(value)=="table" then out[i] = table.concat(value) end
end
return table.concat(out)
