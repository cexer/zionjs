-- One invocation per document. Source is trusted local UI code, never application data.
assert(jit.status(), "LuaJIT engine unavailable")
local definitions, root = ...
local compiled, slots, seen, used = {}, {}, {}, {}
local entities = {["&"]="&amp;", ["<"]="&lt;", [">"]="&gt;", ['"']="&quot;", ["'"]="&#39;"}
local function escape(value)
    if value == nil then return "" end
    return (tostring(value):gsub("[&<>\"']", entities))
end

-- ZUT source is trusted. Never scan generated output or business XML as Lua.
local function words(list)
    local set = {}
    for word in list:gmatch("%S+") do set[word] = true end
    return set
end
local void = words("area base br col embed hr img input link meta param source track wbr")
local boolean = words([[allowfullscreen async autofocus autoplay checked controls default defer disabled
    formnovalidate hidden inert ismap itemscope loop multiple muted nomodule novalidate open
    playsinline readonly required reversed selected]])
local rawText = {script=true, style=true}

-- Both statement delimiters share the same scanner and code generation.
local endings = {["{{"]="}}", ["{%"]="%}", ["#{"]="}", ["@{"]="}"}
local function compile(name, s)
    local function tokenAt(i) return endings[s:sub(i,i+1)] end
    local lines = {"return function(emit, write, include, children, slot, place)"}
    local function add(line) lines[#lines+1] = line end
    local function check(ok, reason, at)
        if not ok then error(name..": "..reason.." at byte "..at) end
        return ok
    end
    local pos, start, stack, lower = 1, 1, {}, s:lower()
    local function flush(stop)
        if stop > start then add(("emit(%q)"):format(s:sub(start,stop-1))) end
        start = stop
    end
    -- Skip strings, comments and nested table constructors before recognizing
    -- a delimiter. Lua statements may open/close control flow across blocks.
    local function scan(i)
        local ending = tokenAt(i) or "}" -- ?{...} is parsed only in attributes
        local j, depth = i+2, 0
        while j<=#s do
            local c = s:sub(j,j)
            local comment = s:sub(j,j+1)=="--"
            local at = comment and j+2 or j
            local eq = s:match("^%[(=*)%[",at)
            if eq then
                local close="]"..eq.."]"
                j=check(s:find(close,at+#close,true),"unclosed long string or comment",at)+#close
            elseif comment then
                j=s:find("[\r\n]",j+2) or #s+1
            elseif c=="'" or c=='"' then
                j=j+1
                while j<=#s and s:sub(j,j)~=c do
                    j=j+(s:sub(j,j)=="\\" and 2 or 1)
                end
                check(j<=#s,"unclosed Lua string",i)
                j=j+1
            elseif depth==0 and s:sub(j,j+#ending-1)==ending then
                local code=s:sub(i+2,j-1)
                check(code:find("%S"),"empty expression",i)
                return code,j+#ending
            elseif c=="}" and depth==0 then
                error(name..": expected "..ending.." at byte "..j)
            else
                if c=="{" then depth=depth+1 elseif c=="}" then depth=depth-1 end
                j=j+1
            end
        end
        error(name..": unclosed template token at byte "..i)
    end
    local function token(i)
        local kind=s:sub(i,i)
        local code,stop=scan(i)
        if kind=="@" then
            code=check(code:match("^%s*([%w_.%-]+)%s*$"),"invalid include",i)
            return stop,("include(%q)"):format(code),code
        end
        return stop,kind=="#" and ("write(("..code.."))") or code
    end
    local function opening(i,tag,j)
        local edits, guard = {}
        local function splice(at,lead)
            local stop,line,part=token(at)
            -- The attributes fragment emits a separator for each present field.
            -- Consume its source padding only between attributes, never inside quotes.
            if lead and part=="attributes" then at=lead end
            edits[#edits+1]={at,stop,line}
            return stop
        end
        while j<=#s do
            local lead=j
            j=s:match("^%s*()",j)
            local single=s:sub(j,j+1)=="/>"
            if single or s:sub(j,j)==">" then
                local stop=j+(single and 2 or 1)
                if guard then flush(i); add("if ("..guard..") then") end
                for _,edit in ipairs(edits) do
                    flush(edit[1])
                    if edit[3] then add(edit[3]) end
                    start=edit[2]
                end
                if single or void[tag] then
                    if guard then flush(stop); add("end") end
                elseif guard or #stack>0 then
                    stack[#stack+1]={tag=tag,guard=guard}
                end
                if rawText[tag] and not single then
                    return check(lower:find("</"..tag.."[%s>]",stop),"unclosed "..tag,i)
                end
                return stop
            elseif tokenAt(j) then
                j=splice(j,lead)
            else
                local key,quote,value=s:match("^([%w_:.%-]+)%s*=%s*([\"'])()",j)
                if not key then
                    j=s:match("^[%w_:.%-]+()",j) or j+1
                elseif key:lower():match("^on") or key:lower()=="style" then
                    j=check(s:find(quote,value,true),"unclosed raw attribute",j)+1
                elseif s:sub(value,value+1)=="?{" then
                    local expr,stop=scan(value)
                    check(s:sub(stop,stop)==quote,"?{} must fill the attribute",value)
                    local line
                    if key=="if" then
                        check(not guard,"duplicate if",j)
                        guard=expr
                    elseif boolean[key:lower()] then
                        line=("if (%s) then emit(%q) end"):format(expr,s:sub(lead,j-1)..key)
                    else
                        line=("do local v=(%s); if v then emit(%q); write(v); emit(%q) end end")
                            :format(expr,s:sub(lead,value-1),quote)
                    end
                    edits[#edits+1]={lead,stop+1,line}
                    j=stop+1
                else
                    j=value
                    while j<=#s and s:sub(j,j)~=quote do
                        if tokenAt(j) then j=splice(j)
                        else
                            check(not s:find("^%?{",j),"?{} must fill the attribute",j)
                            j=j+1
                        end
                    end
                    check(j<=#s,"unclosed attribute",value)
                    j=j+1
                end
            end
        end
        error(name..": unclosed tag "..tag)
    end
    while pos<=#s do
        local i=s:find("[<#@{?]",pos)
        if not i then break end
        if tokenAt(i) then
            flush(i)
            local stop,line=token(i)
            add(line)
            start,pos=stop,stop
        elseif s:find("^%?{",i) then
            error(name..": ?{} is only valid as a whole attribute value")
        elseif s:sub(i,i+3)=="<!--" then
            pos=check(s:find("-->",i+4,true),"unclosed comment",i)+3
        else
            local ending,tag,j=lower:match("^<(/?)([a-z][%w:._%-]*)()",i)
            if not tag then pos=i+1
            elseif ending=="/" then
                pos=check(s:find(">",j,true),"unclosed end tag",i)+1
                local top=stack[#stack]
                if top then
                    check(top.tag==tag,"expected </"..top.tag..">",i)
                    stack[#stack]=nil
                    if top.guard then flush(pos); add("end") end
                end
            else pos=opening(i,tag,j) end
        end
    end
    if #stack>0 then error(name..": missing </"..stack[#stack].tag..">") end
    flush(#s+1)
    add("end")
    return assert(load(table.concat(lines,"\n"),"@component:"..name,"t",{}))
end

-- Public XML names and internal template identifiers are separate namespaces.
local public = {}
local function register(alias, target)
    assert(not public[alias],"duplicate component: "..alias)
    public[alias]=target
end
for tag in pairs(words([[window panel groupbox statusbar hlayout vlayout tilelayout autolayout
    splitter slider listbox tabstrip tablayout]])) do register(tag,"zui-"..tag) end
for alias,target in pairs({pushbutton="button",static="label",editbox="input",checkbox="check",
    dropbox="select",gridbox="grid",menubox="menu",messagebox="confirm",imagebox="image"}) do
    register(alias,"zui-"..target)
end
local scoped = {
    ["zui-grid"]={column="zui-column",row="zui-row",menubox="zui-menu"},
    ["zui-row"]={cell="zui-cell"},
    ["zui-menu"]={item="zui-menuitem",separator="zui-menusep"},
    ["zui-listbox"]={item="zui-listitem",menubox="zui-menu"},
    ["zui-select"]={item="zui-option",option="option",optgroup="optgroup"},
    ["zui-tabstrip"]={tab="zui-tab"}
}
local localOnly=words("item column row cell tab separator attributes titlebar tooltip")
-- Names reserved by WKE and common newer HTML elements.
local native=words([[
    a abbr acronym address applet area article aside audio b base basefont bdo bgsound big
    blockquote body br button canvas caption center cite code col colgroup command datalist dd
    del details dfn dir div dl dt em embed fieldset figcaption figure font footer form frame
    frameset h1 h2 h3 h4 h5 h6 head header hgroup hr html i iframe image img input ins isindex
    kbd keygen label layer legend li link listing map mark marquee menu meta meter nav nobr
    noembed noframes nolayer object ol optgroup option output p param plaintext pre progress q rp
    rt ruby s samp script section select small source span strike strong style sub summary sup
    table tbody td textarea tfoot th thead title tr track tt u ul var video wbr xmp noscript
    dialog picture slot template search data main time
]])
for tag,def in pairs(definitions) do
    assert(tag:match("^[a-z][a-z0-9%-]*$"),"invalid component: "..tag)
    if not tag:match("^zui%-") then
        assert(not localOnly[tag],"reserved local name: "..tag)
        assert(not native[tag] or def.override,"native tag requires override=true: "..tag)
        register(tag,tag)
    end
    compiled[tag]=compile(tag,def.source)
end

local function normalize(node,parent,foreign)
    local tag=node.tag
    local forced=tag:match("^html:(.+)$")
    -- Check XML spelling before resolving public names to private template IDs.
    assert(not (forced or tag):lower():match("^zui%-"),"reserved template name <"..tag..">")
    local rules=scoped[parent]
    if rules then
        tag=assert(rules[tag],parent.." cannot contain <"..tag..">")
    elseif not foreign and not forced then
        assert(not localOnly[tag],"misplaced <"..tag..">")
        tag=public[tag] or tag
    end
    node.tag=forced or tag
    node.native=foreign or forced~=nil or not compiled[node.tag]
    -- Preserve the selectable PRE renderer and its textContent API for read-only logs.
    if tag=="zui-input" and node.attrs.multiline=="true" and node.attrs.readonly=="true" then
        node.tag="zui-textbox"
    end
    local text={}
    for _,part in ipairs(node.content) do
        if type(part)=="string" then
            if scoped[node.tag] then assert(not part:match("%S"),"unexpected text in "..tag) end
            text[#text+1]=part
        else
            normalize(part,node.tag,foreign or node.tag=="svg" or node.tag=="math")
        end
    end
    if tag=="zui-listbox" or tag=="zui-grid" then
        local counts={}
        for _,child in ipairs(node.children) do
            local key=child.tag
            counts[key]=(counts[key] or 0)+1
            if key=="zui-menu" or key=="zui-listitem" then
                assert(counts[key]==1,"duplicate template "..key.." in "..tag)
            end
        end
    end
    node.text=table.concat(text)
end
normalize(root)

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
local function resource(child,inline)
    local tag, src = child.tag, child.attrs.src
    assert(#child.children == 0, tag..": use text or CDATA")
    for key in pairs(child.attrs) do assert(key=="src", tag..": unsupported "..key) end
    local function output()
        assert(child.text:match("^%s*$") and src:match("^[%w_./%-]+$") and
                not src:find("..",1,true) and not src:match("^/") and not src:match("^zionjs/") and
                src:match(tag=="style" and "%.css$" or "%.js$"), "invalid "..tag.." source")
        emit(tag=="style" and '<link rel="stylesheet" href="'..src..'">' or '<script src="'..src..'"></script>')
    end
    if inline then output() else place(tag=="style" and "styles" or "scripts", "",output) end
end
local render
local function children(node,filter,asTemplate)
    for _,part in ipairs(node.content) do
        if type(part)=="string" then
            -- Formatting whitespace around layout items must not add inline gaps.
            if not filter and node.tag~="zui-autolayout" and
                (node.native or not node.tag:match("^zui%-") or part:match("%S") or node.tag=="zui-label" or node.tag=="zui-button") then
                write(part)
            end
        elseif node.tag=="zui-window" and (part.tag=="style" or part.tag=="script") and part.attrs.src then
            resource(part)
        elseif (not filter or part.tag==filter) and not (node.tag=="zui-autolayout" and part.tag=="script" and part.attrs.language=="vfl") then
            render(part,asTemplate or part.tag)
        end
    end
end

local function htmlAttributes(attrs)
    local keys={}
    for k in pairs(attrs) do keys[#keys+1]=k end
    table.sort(keys)
    for _,k in ipairs(keys) do emit(" "..k..'="'..escape(attrs[k])..'"') end
end

local function html(node)
    local tag=node.tag
    assert(tag:match("^[%a_][%w:_.%-]*$"),"invalid element "..tag)
    if rawText[tag] and node.attrs.src then
        return resource(node,true)
    end
    if tag=="link" and node.attrs.rel=="stylesheet" then
        local href=node.attrs.href
        assert(href and href:match("^[%w_./%-]+%.css$") and not href:match("^/") and
            not href:find("..",1,true) and not href:match("^zionjs/"),"invalid stylesheet")
        emit('<link rel="stylesheet" href="'..href..'">')
        return
    end
    emit("<"..tag)
    htmlAttributes(node.attrs)
    emit(">")
    if void[tag] then
        assert(#node.content==0,"void element has children: "..tag)
        return
    end
    if rawText[tag] then
        assert(#node.children==0 and not node.text:lower():find("</"..tag,1,true),"invalid inline "..tag)
        emit(node.text)
    else children(node) end
    emit("</"..tag..">")
end

render=function(node, name)
    if node.native and name==node.tag then return html(node) end
    if name == node.tag and name:match("^zui%-") then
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
        assert(name~="zui-titlebar", "window already provides its title bar")
        if name=="zui-panel" then
            for _,key in ipairs({"axis","spacing","distribute","flow","justify","row-gap","column-gap","column-width","columns"}) do
                assert(not node.attrs[key], name..": "..key.." belongs on a layout component")
            end
        end
        assert(not node.attrs.layout or name=="zui-autolayout", name..": layout requires zui-autolayout")
    end
    if name=="zui-autolayout" then
        assert(not node.attrs.spacing, "autolayout: declare spacing in VFL")
        assert(not node.attrs.fallback, "autolayout: fallback is unsupported")
    end
    depth = depth+1
    assert(depth <= 64, "recursive include: "..name)
    local fn = assert(compiled[name], "unknown component: "..name)
    used[name] = true
    local env = setmetatable({
        this=node.attrs, items=node.children, used=used, text=function() return node.text end,
        ipairs=ipairs, tonumber=tonumber, tostring=tostring, string=string
    }, {__index=node.attrs})
    local function include(part)
        assert(not part:match("^zui%-"),"use an unprefixed template reference")
        if part=="attributes" and definitions[name].override then
            htmlAttributes(node.attrs)
            return
        end
        render(node,compiled["zui-"..part] and "zui-"..part or part)
    end
    setfenv(fn(), env)(emit, write, include, function(filter,asTemplate)
        children(node,filter,asTemplate)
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
