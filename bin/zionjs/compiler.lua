-- One invocation per document. Source is trusted local UI code, never application data.
assert(jit.status(), "LuaJIT engine unavailable")
local definitions, instances, root, debugDocument = ...
-- Number the original XML elements before resources, slots and aliases move them.
if debugDocument then
    local sequence=0
    local function visit(node)
        sequence=sequence+1
        node.origin=sequence
        for _,child in ipairs(node.children) do visit(child) end
    end
    visit(root)
end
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
local function decode(s)
    return (s:gsub("&([%a]+);", {amp="&",lt="<",gt=">",quot='"',apos="'"}))
end

local nested = {}
local function mark(file,line)
    if not debugDocument or not line then return "" end
    return "/*@zion:"..line..":"..(file or "$xml").."*/"
end
local function compile(name, s, resolve)
    local function tokenAt(i) return endings[s:sub(i,i+1)] end
    local lines = {"return function(emit, write, include, children, slot, place, beginNode, endNode, valueOf, embed)"}
    local generated,base,map=2,0
    local def=definitions[name]
    if debugDocument then
        local prefix=def.source:match("^%s*\n%s*") or ""
        base=def.sourceLine+select(2,prefix:gsub("\n",""))
        map={file=def.sourceFile}
        debugDocument["@component:"..name]=map
    end
    local function sourceLine(at)
        return base+select(2,s:sub(1,at-1):gsub("\n",""))
    end
    local function add(line,at)
        if map then
            local n=select(2,line:gsub("\n",""))
            if at then
                local origin=sourceLine(at)
                for j=0,n do map[generated+j]=origin+j end
            end
            generated=generated+n+1
        end
        lines[#lines+1]=line
    end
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
    -- Component attributes become values, not HTML. Only the destination template
    -- escapes them. Expressions run in the caller's lexical scope (including loops).
    local function component(i,tag,j,target)
        nested[name]=true
        local attrs,keys,guard,guardAt,valueAt = {},{}
        while j<=#s do
            j=s:match("^%s*()",j)
            local single=s:sub(j,j+1)=="/>"
            if single or s:sub(j,j)==">" then
                flush(i)
                if guard then add("if ("..guard..") then",guardAt) end
                add(("beginNode(%q,{%s})"):format(target,table.concat(attrs,",")),valueAt)
                if single then
                    add("endNode()")
                    if guard then add("end") end
                else
                    stack[#stack+1]={tag=tag,component=target,guard=guard}
                end
                start=j+(single and 2 or 1)
                return start
            end
            local key,quote,at=s:match("^([%w_:.%-]+)%s*=%s*([\"'])()",j)
            check(key,"expected quoted attribute in "..tag,j)
            check(not keys[key],"duplicate attribute "..key,j)
            keys[key]=true
            local expr
            if s:sub(at,at+1)=="?{" then
                local code,stop=scan(at)
                check(s:sub(stop,stop)==quote,"?{} must fill the attribute",at)
                if key=="if" then guard,guardAt=code,at
                else valueAt=valueAt or at; expr="valueOf(("..code.."),true)" end
                j=stop+1
            else
                local terms,mark={},at
                local function literal(to)
                    if to>mark then terms[#terms+1]=("%q"):format(decode(s:sub(mark,to-1))) end
                end
                while at<=#s and s:sub(at,at)~=quote do
                    if s:sub(at,at+1)=="#{" then
                        literal(at)
                        valueAt=valueAt or at
                        local code,stop=scan(at)
                        terms[#terms+1]="valueOf(("..code.."))"
                        at,mark=stop,stop
                    else
                        check(s:sub(at,at+1)~="?{","?{} must fill the attribute",at)
                        at=at+1
                    end
                end
                check(at<=#s,"unclosed attribute",j)
                literal(at)
                expr=#terms==0 and '""' or table.concat(terms,"..")
                j=at+1
            end
            if expr then attrs[#attrs+1]=("[%q]=%s"):format(key,expr) end
        end
        error(name..": unclosed component "..tag)
    end
    local function opening(i,tag,j)
        local parent=stack[#stack]
        -- Embedded scripts in nested component declarations are inert source.
        if tag=="script" and s:find("^%s+embed%s*=",j) then
            local body=s:match([[^%s+embed%s*=%s*"true"%s*>()]],j)
                    or s:match([[^%s+embed%s*=%s*'true'%s*>()]],j)
            check(body and parent and parent.component,"embed needs a component parent and embed=true",i)
            local last,stop=lower:find("</script%s*>",body)
            check(last,"unclosed embedded script",i)
            flush(i)
            add(("embed(%q)"):format((map and mark(def.sourceFile,sourceLine(body)) or "")..s:sub(body,last-1)))
            start=stop+1
            return start
        end
        local target=resolve(tag,parent and parent.component)
        if target then return component(i,tag,j,target) end
        local edits, guard, guardAt = {}
        local function splice(at,lead)
            local stop,line,part=token(at)
            -- A fragment between attributes may produce zero or more attributes.
            if lead and part then
                at=lead
                line=("include(%q,true)"):format(part)
            end
            edits[#edits+1]={at,stop,line}
            return stop
        end
        while j<=#s do
            local lead=j
            j=s:match("^%s*()",j)
            local single=s:sub(j,j+1)=="/>"
            if single or s:sub(j,j)==">" then
                local stop=j+(single and 2 or 1)
                if guard then
                    -- Line indentation between alternative root elements is
                    -- not an inline space in the caller's layout.
                    if #stack==0 and s:sub(start,i-1):match("^%s*\n%s*$") then start=i end
                    flush(i)
                    add("if ("..guard..") then",guardAt)
                end
                for _,edit in ipairs(edits) do
                    flush(edit[1])
                    if edit[3] then add(edit[3],edit[4] or edit[1]) end
                    start=edit[2]
                end
                if single or void[tag] then
                    if guard then flush(stop); add("end") end
                elseif guard or #stack>0 then
                    stack[#stack+1]={tag=tag,guard=guard}
                end
                if map and tag=="script" and s:sub(i,stop-1)=="<script>" then
                    flush(stop)
                    add(("emit(%q)"):format(mark(def.sourceFile,sourceLine(stop))))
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
                        guard,guardAt=expr,value
                    elseif boolean[key:lower()] then
                        line=("if (%s) then emit(%q) end"):format(expr,s:sub(lead,j-1)..key)
                    else
                        line=("do local v=(%s); if v then emit(%q); write(v); emit(%q) end end")
                            :format(expr,s:sub(lead,value-1),quote)
                    end
                    edits[#edits+1]={lead,stop+1,line,value}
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
            local stop,line=token(i)
            local before=i
            -- A statement on its own line contributes no indentation between
            -- tags. Never trim inline text, escaped values, or script/style bodies.
            if s:sub(i,i)=="{" then
                local left=i
                while left>1 and s:sub(left-1,left-1):match("[ \t]") do left=left-1 end
                local right=s:match("^[ \t]*\n[ \t]*()",stop)
                if (left==1 or s:sub(left-1,left-1)=="\n") and (right or stop>#s) then
                    if left>start and s:sub(left-2,left-2)==">" then
                        before=left-1
                    end
                    if right and (i==1 or s:sub(right,right)=="<" or s:sub(right,right)=="{") then
                        stop=right
                    end
                end
            end
            flush(before)
            add(line,i)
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
                    if top.component then
                        flush(i)
                        start=pos
                        add("endNode()")
                    end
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

-- Register the public and local names from the complete ZUT catalogue.
local public, scoped, localOnly = {}, {}, {}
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
    assert(tag:match("^[a-z][a-z0-9%-]*$") and not tag:match("^zui%-") and tag~="template",
           "invalid component: "..tag)
    assert(not native[tag] or def.override,"native tag requires override=true: "..tag)
    if def.private then localOnly[tag]=true else public[tag]=tag end
end

-- "children" lists the allowed XML names, optionally mapped to templates.
-- An omitted attribute permits ordinary mixed content.
for name,def in pairs(definitions) do
    if def.children then
        local rules={}
        for spec in def.children:gmatch("%S+") do
            local alias,target=spec:match("^([a-z][a-z0-9%-]*):([a-z][a-z0-9%-]*)$")
            if not alias then alias,target=spec,spec end
            assert(not rules[alias],name..": duplicate child "..alias)
            assert(definitions[target] or native[target],name..": unknown child "..target)
            rules[alias]=target
            if not public[alias] and not native[alias] then localOnly[alias]=true end
        end
        scoped[name]=rules
    end
end

-- Register names first. Visit dependencies before their users, regardless of
-- the order in which .zut files were read. Raw HTML keeps its native meaning.
local visiting,path={},{}
local function build(name)
    if compiled[name] then return end
    assert(not visiting[name],"component dependency cycle: "..table.concat(path," -> ").." -> "..name)
    assert(#path<64,"component dependency depth exceeded: "..name)
    visiting[name]=true
    path[#path+1]=name
    local def=assert(definitions[name],"missing component: "..name)
    -- Exclude indentation around multiline template bodies, including attribute partials.
    -- Preserve text inside the template and any intentionally inline spaces.
    local source=def.source:gsub("^%s*\n%s*",""):gsub("%s*\n%s*$","")
    compiled[name]=compile(name,source,function(tag,parent)
        local rules=scoped[parent]
        local target=not native[tag] and public[tag]
        if rules then
            target=assert(rules[tag],parent.." cannot contain <"..tag..">")
            if not definitions[target] then return end
        end
        if target then build(target)
        elseif not native[tag] then assert(not localOnly[tag],"misplaced <"..tag..">") end
        return target
    end)
    path[#path]=nil
    visiting[name]=nil
end
for name in pairs(definitions) do build(name) end

-- Keep dynamic values out of native attributes, especially booleans.
local function bindings(node)
    for key,value in pairs(node.attrs) do
        local mode,body=value:match("^(%a+):(.*)$")
        if mode=="eval" or mode=="attr" or mode=="call" then
            assert(key:match("^[a-z][a-z0-9%-]*$") and not key:match("%-if$") and
                   not key:find("%-%-") and not key:match("%-$"),"invalid binding name: "..key)
            assert(body:match("%S"),node.tag..": empty "..key.." binding")
            node.bindings=node.bindings or {}
            node.bindings[key]=value
            node.attrs[key]=nil
        end
    end
end

local scopeId=0
local function embedScript(node,source)
    assert(source:match("%S"),node.tag..": empty embedded script")
    if not node.scope then
        scopeId=scopeId+1
        node.scope=tostring(scopeId)
    end
    node.script=node.script and (node.script.."\n;\n"..source) or source
end

local function extractScripts(node)
    local content,children={},{}
    for _,part in ipairs(node.content) do
        if type(part)=="table" and part.tag=="script" and part.attrs.embed~=nil then
            assert(part.attrs.embed=="true" and #part.children==0,
                   node.tag..": expected <script embed=\"true\"> with inline text or CDATA")
            for key in pairs(part.attrs) do
                assert(key=="embed",node.tag..": invalid embedded script attribute "..key)
            end
            local body={}
            for _,text in ipairs(part.content) do
                assert(type(text)=="string","embedded script must be text")
                body[#body+1]=text
            end
            embedScript(node,mark(nil,part.sourceLine)..table.concat(body))
        else
            content[#content+1]=part
            if type(part)=="table" then children[#children+1]=part end
        end
    end
    node.content,node.children=content,children
end

-- Resource declarations describe dependencies, not component instances.
local scripts,defaults,instanceIds,modules={},{},{},{}
for _,instance in ipairs(instances) do
    if instance.tag=="style" then
        local target,src,theme=instance.attrs["for"],instance.attrs.src,instance.attrs.theme
        assert(target and definitions[target],"style requires a declared template name")
        for key in pairs(instance.attrs) do
            assert(key=="for" or key=="src" or key=="theme","unexpected style attribute: "..key)
        end
        assert(#instance.children==0 and not table.concat(instance.content):find("%S"),
               "component style requires an external CSS file")
        assert(src and src:match("^[%w_./%-]+%.css$") and not src:find("..",1,true)
               and not src:match("^/"),
               "invalid component stylesheet: "..tostring(src))
        assert(not theme or theme:match("^[%w_%-]+$"),"invalid component theme")
        modules[#modules+1]={target=target,style=true,theme=theme,
            src=src}
    elseif instance.tag=="script" then
        local target=instance.attrs["for"]
        assert(target and definitions[target],"script requires a declared template name")
        for key in pairs(instance.attrs) do
            assert(key=="for" or key=="src","unexpected script attribute: "..key)
        end
        assert(#instance.children==0,"invalid component script body")
        local source=table.concat(instance.content)
        scripts[target]=true
        local src=instance.attrs.src
        if src then
            assert(not source:find("%S") and src:match("^[%w_./%-]+%.js$") and
                   not src:find("..",1,true) and not src:match("^/"),
                   "invalid component source: "..src)
            modules[#modules+1]={target=target,src=src}
        else
            assert(source:match("%S") and not source:lower():find("</script",1,true),"invalid component script: "..target)
            modules[#modules+1]={target=target,source=mark(instance.sourceFile,instance.sourceLine)..source}
        end
    else
        local id=instance.attrs.id
        assert(public[instance.tag] and not definitions[instance.tag].document,"unknown default component: "..instance.tag)
        assert(id and id:match("^%S+$"),"missing or invalid default id: "..instance.tag)
        assert(id~="zui-templates" and not instanceIds[id],"duplicate default id: "..id)
        instanceIds[id]=instance
        defaults[#defaults+1]=instance
    end
end
instances=defaults
local function normalize(node,parent,foreign)
    local id=node.attrs.id
    if id and instanceIds[id] then
        assert(instanceIds[id]==node,"duplicate default id: "..id)
    end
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
    if not node.native then
        bindings(node)
        if #node.children>0 then extractScripts(node) end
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
    node.text=table.concat(text)
end
normalize(root)
for _,instance in ipairs(instances) do normalize(instance) end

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
local function valueOf(v,optional)
    if optional and not v then return nil end
    return v == nil and "" or tostring(v)
end
local function children(node,filter,asTemplate)
    for _,part in ipairs(node.content) do
        if type(part)=="string" then
            -- Formatting whitespace around layout items must not add inline gaps.
            if not filter and not node.attrs.suppressText and
                (node.native or not definitions[node.tag].framework or part:match("%S") or node.attrs.preserveText) then
                write(part)
            end
        elseif part.markup then
            if not filter then emit(part.markup) end
        elseif (not filter or part.tag==filter) and not part.skip then
            render(part,asTemplate or part.tag)
        end
    end
end

local function sortedKeys(attrs)
    local keys={}
    for k in pairs(attrs) do keys[#keys+1]=k end
    table.sort(keys)
    return keys
end

-- Generic writer shared by native markup and attribute fragments.
local function attribute(key,value)
    if value==nil or value==false then return end
    assert(type(key)=="string" and not key:find("[%s\"'<>/=]") and #key>0,"invalid attribute name")
    emit(" "..key..'="'..escape(value)..'"')
end

local function htmlAttributes(attrs)
    for _,key in ipairs(sortedKeys(attrs)) do attribute(key,attrs[key]) end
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
        if tag=="script" then emit(mark(nil,node.sourceLine)) end
        emit(node.text)
    else children(node) end
    emit("</"..tag..">")
end

render=function(node, name, includedBy)
    if node.native and name==node.tag then return html(node) end
    if name == node.tag and definitions[name] and definitions[name].framework then
        for attr in pairs(node.attrs) do
            assert(attr:match("^[a-z][a-z0-9%-]*$") and not attr:find("%-%-") and not attr:match("%-$"),
                   name..": invalid attribute "..attr)
            assert(attr~="win98" and not attr:match("^win98%-"), name..": theme-specific attribute "..attr)
        end
    end
    depth = depth+1
    assert(depth <= 64, "recursive include: "..name)
    local fn = assert(compiled[name], "unknown component: "..name)
    used[name] = true
    local env = setmetatable({
        this=node.attrs, items=node.children, used=used, text=function() return node.text end,
        componentClass=definitions[node.tag].framework and "zui-"..node.tag or nil, includedBy=includedBy,
        context={bindings=node.bindings, scope=node.scope, script=node.script,
                 initializer=scripts[node.tag] and not definitions[node.tag].document and node.tag or nil,
                 override=definitions[node.tag].override},
        attribute=attribute, sortedKeys=sortedKeys,
        assert=assert, ipairs=ipairs, tonumber=tonumber, tostring=tostring, string=string
    }, {__index=function(_,key)
        -- A missing caller must remain nil even if the XML has a namesake attribute.
        if key ~= "includedBy" then return node.attrs[key] end
    end})
    local function include(part,betweenAttributes)
        assert(not part:match("^zui%-"),"use an unprefixed template reference")
        -- Only an explicit include shares the node and supplies the direct caller.
        local first=#out+1
        render(node,part,name)
        if betweenAttributes and out[first] and not out[first]:match("^%s") then
            out[first]=" "..out[first]
            bytes=bytes+1
            assert(bytes<=4194304,"template output limit")
        end
    end
    if not nested[name] then
        setfenv(fn(), env)(emit, write, include, function(filter,asTemplate)
            children(node,filter,asTemplate)
        end, slot, place)
        depth=depth-1
        return
    end
    -- Nested declarations have independent attributes and children. Capture
    -- literal HTML separately from values, never reparse rendered strings.
    local frames, current = {}, nil
    local function append(part)
        current.content[#current.content+1]=part
        if type(part)=="string" then
            current.textParts[#current.textParts+1]=part
        elseif part.markup then
            current.textParts[#current.textParts+1]=decode(part.markup)
        else
            current.children[#current.children+1]=part
        end
    end
    local function beginNode(tag,attrs)
        assert(depth+#frames<64,"nested component depth exceeded: "..tag)
        current={tag=tag, attrs=attrs, children={}, content={}, textParts={}}
        bindings(current)
        frames[#frames+1]=current
    end
    local function endNode()
        local child=current
        frames[#frames]=nil
        current=frames[#frames]
        child.text=table.concat(child.textParts)
        child.textParts=nil
        if current then append(child) else render(child,child.tag) end
    end
    local function output(markup)
        if current then append({markup=markup}) else emit(markup) end
    end
    local function fragment(part,betweenAttributes)
        if not current then return include(part,betweenAttributes) end
        -- Keep an included fragment between its surrounding siblings, even
        -- when its parent controls where children() is expanded.
        local parent = out
        out = {}
        include(part,betweenAttributes)
        local markup = table.concat(out)
        out = parent
        output(markup)
    end
    local function expression(value)
        if current then append(valueOf(value)) else write(value) end
    end
    local function content(filter,asTemplate)
        if not current then return children(node,filter,asTemplate) end
        for _,part in ipairs(node.content) do
            if not filter or (type(part)=="table" and part.tag==filter) then
                if asTemplate and type(part)=="table" and part.tag then
                    local copy={}
                    for k,v in pairs(part) do copy[k]=v end
                    copy.tag=asTemplate
                    append(copy)
                else append(part) end
            end
        end
    end
    setfenv(fn(), env)(output, expression, fragment, content, slot, place, beginNode, endNode, valueOf,
        function(script) embedScript(current,script) end)
    assert(not current,"unfinished component in "..name)
    depth = depth-1
end
-- Decorate emitted elements only in developer documents. An included attribute
-- fragment shares its caller. Clones retain the declaration, never the instance.
if debugDocument then
    local normalRender=render
    render=function(node,name,caller)
        if caller then return normalRender(node,name,caller) end
        local start=#out+1
        normalRender(node,name,caller)
        local def=definitions[name]
        if not node.origin or rawText[name] then return end
        for i=start,#out do
            local part=out[i]
            if type(part)=="string" then
                local tag=part:match("^%s*<([%a][%w:_.%-]*)")
                if def and def.document then
                    if part:find("<body",1,true) then
                        out[i]=part:gsub("<body",function() return '<body data-z-source="1" data-z-template="'..escape(def.sourceFile)..'"' end,1)
                        break
                    end
                elseif tag and tag~="script" and tag~="style" and tag~="link" then
                    local marker=' data-z-source="'..node.origin..'"'
                    if def then marker=marker..' data-z-template="'..escape(def.sourceFile)..'"' end
                    if not part:find(" data-z-source=",1,true) then
                        out[i]=part:gsub("^(%s*<[%a][%w:_.%-]*)",function(head) return head..marker end,1)
                    end
                    break
                end
            end
        end
    end
end

-- Default instances use the same normalized nodes as application XML.
local document=definitions[root.tag] and definitions[root.tag].document
if document then
    -- Collect document resources before projecting children into nested layouts.
    local content={}
    for _,part in ipairs(root.content) do
        if type(part)=="table" and (part.tag=="style" or part.tag=="script") and part.attrs.src then
            resource(part)
        else
            content[#content+1]=part
        end
    end
    root.content=content
    for _,instance in ipairs(instances) do
        place("templates", "", function() render(instance,instance.tag) end)
    end
end
render(root, root.tag)
if document then
    for _,module in ipairs(modules) do
        if used[module.target] then
            if module.style then
                local theme=module.theme
                place("componentStyles",(theme or "")..":"..module.src,function()
                    local condition=theme and (' theme="'..theme..'"') or ""
                    emit('<link rel="stylesheet" href="'..module.src..'"'..condition..'>')
                end)
            else
                place("components",module.src or "",function()
                    if module.src then
                        emit('<script src="'..module.src..'"></script>')
                    else
                        emit('<script> '..module.source..'\n</script>')
                    end
                end)
            end
        end
    end
end
for key, values in pairs(slots) do
    assert(values.bound, "missing placeholder: "..key)
    for _,value in ipairs(values) do assert(type(value)=="string", "nested placeholder: "..key) end
end
for i, value in ipairs(out) do
    if type(value)=="table" then out[i] = table.concat(value) end
end
return table.concat(out)
