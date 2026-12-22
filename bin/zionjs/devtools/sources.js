// A source location is a file and a one-based line. WKE locations are zero-based.
(function ($, api) {
    "use strict";
    var preload=[], resolved={}, retired=0;
    var files=[], xml, selected, frames=[], active, language="", next=1, replies={}, scripts={}, stops=[];
    var luaLines={}, jsLines={}, lines=[], returning=null, cursor=0, restore=[];
    var shortcuts={debugPause:"Ctrl+Alt+Break",debugRun:"F5",debugStop:"Shift+F5",
        stepOver:"F10",stepInto:"F11",stepOut:"Shift+F11",debugClear:"Ctrl+Shift+F9"};
    var ready=false, running=false, chinese=false, entry="";
    var labels={
        sources:["Sources","源码"], debugPause:["Pause JS","暂停 JS"], debugReplay:["Replay Lua","重放 Lua"],
        debugStop:["Stop","停止"], debugRun:["Resume","继续"], stepOver:["Over","单步跳过"], stepInto:["Into","单步进入"],
        stepOut:["Out","跳出"], debugClear:["Clear","清空断点"],
        stackTitle:["Call stack","调用栈"], localTitle:["Locals","局部变量"], stopTitle:["Breakpoints","断点"],
        invalid:["No mapped script on this line","此行没有可调试的脚本"],
        hint:["Click a line number to break","点击深色行号切换断点"], waiting:["Open XML first","请先打开 XML"],
        find:["Filter files","筛选文件"], expression:["JS expression in frame + Enter","当前栈帧 JS 表达式，回车求值"],
        replay:["Replaying Lua","正在重放 Lua"], done:["Lua replay complete","Lua 重放完成"],
        paused:[" paused"," 已暂停"], back:["Elements","元素"], pending:["Pause at next statement","等待下一条语句"]
    };
    function t(key) { return labels[key][chinese?1:0]; }
    function state(text) {
        $("#debugState").text(text).attr("title",text).toggleClass("halted",!!language);
    }
    function controls() {
        $("#elements").prop("disabled",!!language);
        $("#debugRun,#stepOver,#stepInto,#stepOut").prop("disabled",!language);
        $("#debugPause,#debugReplay").prop("disabled",!!language || !ready || running);
        $("#debugExpression").prop("disabled",language!=="JS");
        $("#open,#pick,#reload,#previewLang,#previewTheme").prop("disabled",!!language || running);
    }
    function translate() {
        chinese=$("#toolLang").val()==="zh_CN";
        $("#debugActions button,#stackTitle,#localTitle,#stopTitle").each(function () {
            var key=shortcuts[this.id];
            $(this).text(t(this.id));
            if (key) $(this).attr("title",t(this.id)+" ("+key+")");
        });
        var sourceView=!$("#debugger").is("[hidden]");
        $("#elements").text(t("back")).attr("aria-pressed",String(!sourceView));
        $("#sources").text(t("sources")).attr("aria-pressed",String(sourceView));
        $("#elements,#sources").attr("title","F12");
        $("#workspace").css("visibility",sourceView?"hidden":"visible");
        if (sourceView) ZUI.layout();
        $("#debugFind").attr("placeholder",t("find"));
        $("#debugExpression").attr("placeholder",t("expression"));
    }
    function protocol(method,params,callback,onError) {
        var id=++next;
        if (callback) {callback.onError=onError;replies[id]=callback;}
        if (!api.call("debug.send",{value:JSON.stringify({id:id,method:method,params:params || {}})})) {
            delete replies[id];
            if (onError) onError();
            state(t("waiting"));
        }
    }
    function name(file) { return file==="$xml"?xml:file; }
    function fileList() {
        var q=$("#debugFind").val().toLowerCase();
        $("#fileList").listbox.rows(files.filter(function (f) {
            return name(f).toLowerCase().indexOf(q)>=0;
        }).map(function (f) { return {file:f,name:name(f).split("/").pop()}; }),{
            decorate:function (node,row) {
                $(node).toggleClass("selected",row.file===selected).attr("title",name(row.file))
                    .addClass("file-"+row.name.split(".").pop().toLowerCase())
                    .on("click",function () { show(row.file); });
            }
        });
    }
    function breakpoint(file,line) {
        for (var i=0;i<stops.length;i++) if (stops[i].file===file && stops[i].line===line) return stops[i];
    }
    function canStop(file,n) {
        if (jsLines[file] && jsLines[file][n]) return true;
        if (!luaLines[file] || !luaLines[file][n]) return false;
        var code=lines[n-1] && lines[n-1].code.trim();
        return !!code && !/^(?:--|\{\{\s*(?:--.*)?$|\{%\s*(?:--.*)?$|\}\}$|%\}$)/.test(code);
    }
    function markLines() {
        $("#sourceLines").children().each(function (i) {
            var ok=canStop(selected,i+1);
            $(this).toggleClass("breakable",ok).find("[field=number]").attr("title",ok?"F9":"");
        });
    }
    function highlight(line) {
        var list=$("#sourceLines"), rows=list.children();
        rows.removeClass("current stop cursor");
        if (line) cursor=line;
        if (cursor) rows.eq(cursor-1).addClass("cursor");
        stops.forEach(function (b) { if (b.file===selected) rows.eq(b.line-1).addClass("stop"); });
        if (active && active.file===selected) rows.eq(active.line-1).addClass("current");
        if (line && rows[line-1]) list.scrollTop(Math.max(0,rows[line-1].offsetTop-list.height()/3));
    }
    function show(file,line) {
        if (!file) return;
        if (file!==selected) {
            var source=api.call("debug.file",{value:file});
            if (typeof source!=="string") return;
            dismiss();
            selected=file;
            cursor=0;
            $("#sourceName").text(name(file)).attr("title",name(file));
            fileList();
            var rows=source.replace(/\r\n?/g,"\n").split("\n").map(function (text,i) {
                return {number:i+1,code:text.replace(/\t/g,"    ")};
            });
            lines=rows;
            $("#sourceLines").listbox.rows(rows,{selectable:false,decorate:function (node,row) {
                var code=row.code.replace(/^\s+/,"");
                if (/^(\/\/|--|<!--)/.test(code)) $(node).addClass("comment");
                else if (/^(function |local |var |<)/.test(code)) $(node).addClass("declaration");
            }});
            markLines();
            $("#sourceLines").scrollTop(0);
        }
        highlight(line);
    }
    function stopList() {
        $("#debugStops").listbox.rows(stops.map(function (b) {
            var bound=Object.keys(b.ids).some(function (id) {return typeof b.ids[id]==="string";});
            return {name:(b.lua?"Lua ":bound?"JS ":"○ ")+name(b.file).split("/").pop()+":"+b.line,stop:b};
        }),{decorate:function (node,row) {
            $(node).attr("title",name(row.stop.file)+":"+row.stop.line).on("click",function () { show(row.stop.file,row.stop.line); });
        }});
        highlight();
    }
    function bind(b,id) {
        if (b.lua || !jsLines[b.file] || !jsLines[b.file][b.line]) return;
        var script=scripts[id];
        script.forEach(function (segment) {
            if (segment.file!==b.file || b.line<segment.line || b.line>=segment.line+segment.count) return;
            var pos=segment.start+b.line-segment.line, key=id+":"+pos;
            if (resolved[key]) {b.ids[key]=resolved[key];return;}
            if (b.ids[key]) return;
            b.ids[key]=true;
            protocol("Debugger.setBreakpoint",{location:{scriptId:id,lineNumber:pos}},function (r) {
                if (stops.indexOf(b)<0) protocol("Debugger.removeBreakpoint",{breakpointId:r.breakpointId});
                else { b.ids[key]=r.breakpointId; stopList(); }
            });
        });
    }
    function remove(b) {
        Object.keys(b.ids).forEach(function (k) {
            delete resolved[k];
            if (typeof b.ids[k]==="string") protocol("Debugger.removeBreakpoint",{breakpointId:b.ids[k]});
        });
        stops.splice(stops.indexOf(b),1);
    }
    function register(info,source) {
        var parts=[], id=info.scriptId, lines=source.split("\n");
        lines.forEach(function (text,i) {
            var match=/^\s*;?\s*\/\*@zion:(\d+):(.+?)\*\//.exec(text);
            if (match && files.indexOf(match[2])>=0) {
                if (parts.length) parts[parts.length-1].count=info.startLine+i-parts[parts.length-1].start;
                parts.push({file:match[2],line:Number(match[1]),start:info.startLine+i,count:lines.length-i});
            }
        });
        if (!parts.length) return;
        // Only map JS body lines. The compiler's marker, the closing XML tag
        // and the generated Function wrapper are not user statements.
        parts.forEach(function (part) {
            var mapped=jsLines[part.file] || (jsLines[part.file]={});
            var block=false;
            for (var j=0;j<part.count;j++) {
                var text=lines[part.start-info.startLine+j].replace(/^\s*;?\s*\/\*@zion:\d+:.+?\*\//,"").trim();
                if (!info.url && /^;return \[/.test(text)) break;
                while (block || text.indexOf("/*")===0) {
                    var end=text.indexOf("*/",block?0:2);
                    block=end<0;
                    if (block) break;
                    text=text.slice(end+2).trim();
                }
                if (!block && text && !/^(?:\/\/|[{};]+$)/.test(text)) mapped[part.line+j]=true;
            }
            if (part.file===selected) markLines();
        });
        scripts[id]=parts;
        restore=restore.filter(function (b) {
            if (!jsLines[b.file] || !jsLines[b.file][b.line]) return true;
            b.ids={};
            if (!breakpoint(b.file,b.line)) stops.push(b);
            return false;
        });
        var affected=false;
        stops.forEach(function (b) {
            if (parts.some(function (part) {return part.file===b.file;})) {
                bind(b,id);
                affected=true;
            }
        });
        if (affected) stopList();
    }
    function mapped(frame) {
        var loc=frame.location, parts=scripts[loc.scriptId] || [], result={frame:frame};
        if (!parts.length) preload.forEach(function (p) {
            if (loc.lineNumber>=p.start) {
                result.file=p.file;
                result.line=p.line+loc.lineNumber-p.start;
            }
        });
        parts.forEach(function (part) {
            if (loc.lineNumber>=part.start && loc.lineNumber<part.start+part.count) {
                result.file=part.file;
                result.line=part.line+loc.lineNumber-part.start;
            }
        });
        result.name=frame.functionName || "(script)";
        return result;
    }
    function display(value) {
        if (!value) return "";
        return value.value!==undefined ? String(value.value) : value.description || value.type;
    }
    // Data tips only read stack slots and own data properties. Never evaluate
    // source fragments on hover. Evaluation is reserved for explicit writes.
    var tip=$("#variableTip"), input=$("#variableValue"), apply=$("#variableApply");
    var hover=null, delay, leave;
    function dismiss() {
        if (!hover) return;
        clearTimeout(delay);
        clearTimeout(leave);
        hover=null;
        tip.attr("hidden","hidden");
        input.blur();
    }
    function away() {
        clearTimeout(leave);
        if (hover && !hover.editing) leave=setTimeout(dismiss,550);
    }
    function tokenAt(node,x,y) {
        var text=node.firstChild;
        if (!text || text.nodeType!==3) return;
        var value=text.nodeValue, range=document.createRange(), start=0, end=value.length;
        // Measure actual glyphs so tabs, wide characters and horizontal scrolling work.
        range.setStart(text,0);
        while (start<end) {
            var mid=(start+end)>>1;
            range.setEnd(text,mid+1);
            if (range.getBoundingClientRect().right<=x) start=mid+1;
            else end=mid;
        }
        if (start===value.length || !/[a-zA-Z0-9_$]/.test(value.charAt(start))) return;
        range.setStart(text,start);
        range.setEnd(text,start+1);
        var rect=range.getBoundingClientRect();
        if (x<rect.left || y<rect.top || y>rect.bottom) return;
        var word=value.slice(0,start+1).match(/[a-zA-Z0-9_$.]+$/)[0]+value.slice(start+1).match(/^[a-zA-Z0-9_$]*/)[0];
        if (/^[a-zA-Z_$][\w$]*(\.[a-zA-Z_$][\w$]*)*$/.test(word)) return word;
    }
    function jsValue(item,done) {
        var parts=item.name.split("."), scopes=item.frame.frame.scopeChain, i=0;
        function resolve(object,index) {
            if (!object || !object.objectId || hover!==item) return;
            protocol("Runtime.getProperties",{objectId:object.objectId,ownProperties:true},function (data) {
                if (hover!==item) return;
                var prop=data.result.filter(function (v) {return v.name===parts[index];})[0];
                if (!prop) { if (!index) nextScope(); return; }
                if (!prop.value || prop.get || prop.set) return;
                var v=prop.value;
                if (index+1<parts.length) {resolve(v,index+1);return;}
                var text=display(v);
                done({type:v.type,text:text,owner:index?object.objectId:null,key:prop.name,editable:/^(number|string|boolean)$/.test(v.type) &&
                    (!index || prop.writable!==false) && text.length<=4096 && !/[\r\n]/.test(text)});
            });
        }
        function nextScope() {
            if (i<scopes.length && scopes[i].type!=="global") resolve(scopes[i++].object,0);
        }
        if (parts[0]==="this" && parts.length>1) resolve(item.frame.frame.this,1);
        else nextScope();
    }
    function luaValue(item,value,children) {
        return api.call("debug.variable",{level:item.frame.level,name:item.root || item.name,
            keys:item.keys,value:value,children:!!children});
    }
    function positionTip(item) {
        var rect=$("#debugger")[0].getBoundingClientRect();
        tip.css({left:0,top:0});
        var left=Math.min(rect.width-tip.outerWidth()-5,item.x-rect.left-24);
        var top=item.y-rect.top+12;
        if (top+tip.outerHeight()>rect.height) top=item.y-rect.top-tip.outerHeight()-12;
        tip.css({left:Math.max(5,left),top:Math.max(5,top)});
    }
    function writable(info) {
        return info.editable && !/[\r\n]/.test(info.text);
    }
    function reveal(item,info,editing) {
        if (hover!==item || !info || active!==item.frame) return;
        ZUI.emit("hideTip");
        item.info=info;
        item.editing=!!editing;
        $("#variableName").text(item.name);
        $("#variableType").text(info.type);
        $("#variablePreview").text("= "+(info.type==="string"?JSON.stringify(info.text):info.text));
        $("#variableEdit").prop("hidden",!writable(info)).attr("aria-label",chinese?"修改变量":"Edit value");
        tip.removeClass("invalid").toggleClass("editing",!!editing).removeAttr("hidden");
        if (editing) {
            input.val(info.text);
            apply.text(chinese?"应用":"Apply").prop("disabled",false);
            $("#variableNote").text(chinese?"回车应用，Esc 取消":"Enter to apply, Esc to cancel");
        }
        positionTip(item);
        if (editing) input.focus().select();
    }
    $("#variableEdit").on("click",function () {
        if (hover && writable(hover.info)) reveal(hover,hover.info,true);
    });
    // Ordinary labels and row titles arm the shared tooltip on mousemove.
    // Cancel that pending timer before it can cover a data tip or its editor.
    $(document).on("mousemove",function (e) {
        if (hover && (hover.info || hover.node===e.target)) ZUI.emit("hideTip");
    });
    $("#sourceLines").on("mousemove","[field=code]",function (e) {
        if (!language || !active || (hover && hover.editing)) return;
        var name=tokenAt(this,e.clientX,e.clientY);
        if (!name) {away();return;}
        clearTimeout(leave);
        if (hover && hover.name===name && hover.node===this) return;
        dismiss();
        var item=hover={node:this,name:name,frame:active,x:e.clientX,y:e.clientY};
        delay=setTimeout(function () {
            if (hover!==item) return;
            if (language==="Lua") reveal(item,luaValue(item));
            else jsValue(item,function (info) {reveal(item,info);});
        },260);
    }).on("mouseleave","[field=code]",away).on("scroll",dismiss);
    tip.on("mouseenter",function () {clearTimeout(leave);}).on("mouseleave",away);
    $(document).on("mousedown",function (e) {
        if (!tip[0].contains(e.target)) dismiss();
    }).on("keydown",function (e) {if (e.which===27 && hover) dismiss();});
    input.on("focus",function () {
        if (hover) {clearTimeout(leave);hover.editing=true;this.select();}
    }).on("keydown",function (e) {
        if (e.which===13 || e.which===27) {
            e.preventDefault();e.stopPropagation();
            if (e.which===13) apply.trigger("click"); else dismiss();
        }
    });
    apply.on("click",function () {
        var item=hover;
        if (!item || !item.editing || !item.info || !item.info.editable || active!==item.frame || apply.prop("disabled")) return;
        var raw=input.val(), value=raw;
        function invalid() {
            if (hover!==item) return;
            tip.addClass("invalid");
            $("#variableNote").text(chinese?"无法修改，请检查类型和值":"Cannot apply. Check the value and type.");
            apply.prop("disabled",false);
        }
        if (item.info.type==="number") {
            if (!raw.trim() || !isFinite(Number(raw))) return invalid();
            value=Number(raw);
        } else if (item.info.type==="boolean") {
            if (!/^(true|false)$/.test(raw)) return invalid();
            value=raw==="true";
        }
        if (raw.length>4096 || raw.indexOf("\0")>=0) return invalid();
        apply.prop("disabled",true);
        if (language==="Lua") {
            var result=luaValue(item,value);
            if (!result) return invalid();
            changed(item,result);
        } else if (item.info.owner) {
            // Resolve the descriptor again on the actual paused object. Never invoke a setter.
            protocol("Runtime.callFunctionOn",{
                objectId:item.info.owner,
                functionDeclaration:"function(k,v){var d=Object.getOwnPropertyDescriptor(this,k);"+
                    "if(!d||!d.writable||typeof d.value!==typeof v)return false;"+
                    "this[k]=v;return this[k]===v;}",
                arguments:[{value:item.info.key},{value:value}],returnByValue:true
            },function (r) {
                if (item.frame!==active) return;
                if (r.wasThrown || !r.result.value) return invalid();
                changed(item,{text:String(value),type:item.info.type,editable:true});
            },invalid);
        } else {
            var literal=JSON.stringify(value).replace(/\u2028/g,"\\u2028").replace(/\u2029/g,"\\u2029");
            var expression="("+item.name+" = "+literal+", "+item.name+")";
            protocol("Debugger.evaluateOnCallFrame",{callFrameId:active.frame.callFrameId,expression:expression},function (r) {
                if (item.frame!==active) return;
                if (r.wasThrown || r.result.value!==value) return invalid();
                select(active);
            },invalid);
        }
    });
    var locals=$("#debugLocals"), roots=[];
    function changed(item,result) {
        if (item.row) {
            item.row.info.text=result.text;
            if (item.row.remote) item.row.remote.value=result.text;
            dismiss();
            drawLocals();
        } else {
            if (language==="Lua") active.locals.forEach(function (row) {
                row.info=luaValue({frame:active,name:row.key}) || row.info;
                row.children=null;
                row.open=false;
            });
            select(active);
        }
    }
    function jsRow(prop,owner) {
        var v=prop.value, accessor=prop.get || prop.set || prop.wasThrown || !v;
        var type=accessor?"accessor":v.type;
        var text=accessor?"[accessor]":type==="function"?"function":display(v);
        var editable=!accessor && /^(number|string|boolean)$/.test(type) &&
            (owner?prop.writable===true:/^[a-zA-Z_$][\w$]*$/.test(prop.name)) && text.length<=4096;
        return {key:prop.name,remote:v,expandable:!accessor && type==="object" && !!v.objectId,
            info:{type:type,text:text,editable:editable,owner:owner,key:prop.name}};
    }
    function children(row,done) {
        if (language==="Lua") {
            var fields=luaValue({frame:active,root:row.root,keys:row.keys},undefined,true);
            if (!fields) return done([]);
            fields.sort(function (a,b) {
                if (typeof a.key==="number" && typeof b.key==="number") return a.key-b.key;
                return String(a.key).localeCompare(String(b.key));
            });
            done(fields);
            return;
        }
        var frame=active;
        protocol("Runtime.getProperties",{objectId:row.remote.objectId,ownProperties:true},function (r) {
            if (frame!==active) return;
            done(r.result.map(function (p) {
                var child=jsRow(p,row.remote.objectId);
                if (p.name==="__proto__") child.info.editable=false;
                return child;
            }));
        });
    }
    function drawLocals() {
        var rows=[], offset=locals.scrollTop();
        function append(nodes,parent,depth) {
            nodes.forEach(function (row) {
                row.root=parent?parent.root:row.key;
                row.keys=parent?parent.keys.concat(row.key):[];
                row.path=parent?parent.path+(/^[a-zA-Z_$][\w$]*$/.test(row.key)?"."+row.key:"["+JSON.stringify(row.key)+"]"):row.key;
                row.expandable=depth<16 && (row.info.type==="table" || row.expandable);
                var prefix=row.info.type==="function"?"fn ":"";
                var value=row.info.type==="string"?JSON.stringify(row.info.text):row.info.text;
                rows.push({text:row.info.type==="function"?prefix+row.key+"()":row.key+" = "+value,depth:depth,row:row});
                if (row.open && row.children) append(row.children,row,depth+1);
            });
        }
        append(roots,null,0);
        locals.listbox.rows(rows,{selectable:false,decorate:function (node,record) {
            var row=record.row;
            $(node).css("padding-left",(19+record.depth*13)+"px").toggleClass("expanded",!!row.open)
                .toggleClass("expandable",!!row.expandable).toggleClass("editable",writable(row.info))
                .toggleClass("method",row.info.type==="function").toggleClass("accessor",row.info.type==="accessor");
            $(node).on("click",function (e) {
                if (row.expandable) {
                    row.open=!row.open;
                    if (!row.open || row.children) drawLocals();
                    else children(row,function (items) {row.children=items;drawLocals();});
                } else if (writable(row.info)) {
                    dismiss();
                    hover={frame:active,row:row,name:row.path,root:row.root,keys:row.keys,x:e.clientX,y:e.clientY};
                    reveal(hover,row.info,true);
                }
            });
        }});
        locals.scrollTop(offset);
    }
    function select(frame) {
        dismiss();
        active=frame;
        show(frame.file,frame.line);
        $("#debugResult").text("");
        roots=frame.locals || [];
        drawLocals();
        if (language!=="JS") return;
        var scope=frame.frame.scopeChain[0];
        if (!scope || scope.type==="global") return;
        protocol("Runtime.getProperties",{objectId:scope.object.objectId,ownProperties:true},function (data) {
            if (frame!==active) return;
            roots=data.result.filter(function (p) {return p.name!=="__proto__" && (!p.value || p.value.type!=="function");})
                .map(function (p) {return jsRow(p,null);});
            if (frame.frame.this && frame.frame.this.objectId)
                roots.push(jsRow({name:"this",value:frame.frame.this},null));
            drawLocals();
        });
    }
    function pause(kind,stack) {
        language=kind;
        frames=stack;
        controls();
        state(kind+t("paused"));
        $("#debugger").removeAttr("hidden");
        translate();
        $("#debugStack").listbox.rows(stack.map(function (f) {
            return {name:f.name+" · "+(f.file?name(f.file).split("/").pop()+":"+f.line:"?"),frame:f};
        }),{decorate:function (node,row) {
            $(node).attr("title",row.name).on("click",function () { select(row.frame); });
        }});
        if (stack.length) {
            $("#debugStack").children().first().addClass("selected");
            select(stack[0]);
        }
    }
    function clearFrame() {
        dismiss();
        language="";
        active=null;
        frames=[];
        $("#debugStack").listbox.rows([]);
        roots=[];
        locals.listbox.rows([]);
        $("#debugResult").text("");
        highlight();
        controls();
    }
    api.on("debug.files",function (data) {
        files=data.files.sort(function (a,b) {
            function rank(s) { return s==="$xml"?0:s.indexOf("zionjs/")===0?3:s.indexOf("components/")===0?2:1; }
            return rank(a)-rank(b) || a.localeCompare(b);
        });
        if (entry!==data.path) {stops=[];restore=[];entry=data.path;}
        preload=[];resolved={};
        xml=data.xml;
        luaLines=data.lua;
        var old=selected;
        selected=null;
        scripts={};
        jsLines={};
        replies={};
        // Rebind only after the replacement document maps the same line.
        restore=stops.filter(function (b) {return !b.lua && files.indexOf(b.file)>=0;});
        stops=stops.filter(function (b) {return b.lua && luaLines[b.file] && luaLines[b.file][b.line];});
        ready=true;
        clearFrame();
        show(files.indexOf(old)>=0?old:"$xml");
        stopList();
        state(t("hint"));
    });
    api.on("debug.segments",function (data) {preload=data;});
    api.on("debug.rendered",function () {
        if (language==="Lua") {clearFrame();state(t("hint"));}
    });
    api.on("debug.protocol",function (event) {
        // Reattaching to a live view may report scripts from the previous
        // global before the replacement page commits. Retire those requests.
        if (event.method==="Inspector.reset") {
            retired=next;
            replies={};
            scripts={};
            resolved={};
            jsLines={};
            return;
        }
        if (event.id && event.id<=retired) return;
        var p=event.params, fn=replies[event.id];
        delete replies[event.id];
        if (event.method==="Debugger.breakpointResolved") {
            resolved[p.location.scriptId+":"+p.location.lineNumber]=p.breakpointId;
            return;
        }
        if (event.error) { if (fn && fn.onError) fn.onError(); state(event.error.message); return; }
        if (fn) fn(event.result);
        if (event.method==="Debugger.scriptParsed" && (p.startLine>0 || !p.url)) {
            protocol("Debugger.getScriptSource",{scriptId:p.scriptId},function (r) { register(p,r.scriptSource); });
        } else if (event.method==="Debugger.paused") {
            // JSC in WebKit 98096 reports both atStatement and returnEvent
            // for the same return line. Consume only the immediate duplicate.
            var duplicate=returning && returning===JSON.stringify(p.callFrames.map(function (f) {return f.location;}));
            returning=null;
            if (duplicate) protocol("Debugger.resume");
            else pause("JS",p.callFrames.map(mapped));
        }
        else if (event.method==="Debugger.resumed") {clearFrame();state(t("hint"));}
    });
    api.on("debug.lua",function (stack) { pause("Lua",stack); });
    api.on("debug.closed",function () {
        running=ready=false;
        selected=null;
        cursor=0;
        files=[];
        replies={};
        scripts={};
        clearFrame();
        fileList();
        $("#sourceLines").listbox.rows([]);
        $("#sourceName").text("");
        state(t("waiting"));
    });
    api.on("debug.end",function (error) {running=false;clearFrame();state(error || t("done"));});
    $("#elements,#sources").on("click",function () {
        var hidden=$("#debugger").is("[hidden]");
        if (this.id==="sources" && hidden) {
            $("#debugger").removeAttr("hidden");
            if (!ready) {state(t("waiting"));api.call("debug.start");}
        } else if (this.id==="elements" && !language) $("#debugger").attr("hidden","hidden");
        translate();
        controls();
    });
    $("#debugFind").on("input",fileList);
    $("#sourceLines").on("click",".zui-listitem",function (e) {
        cursor=$(this).index()+1;
        if ($(e.target).is("[field=number]")) toggleBreakpoint();
        else highlight();
    });
    function syncStops(key) {
        return api.call(key,{stops:stops.map(function (b) {return {file:b.file,line:b.line,lua:b.lua};})});
    }
    function toggleBreakpoint() {
        if (!selected || !cursor) return;
        var n=cursor, b=breakpoint(selected,n);
        if (b) remove(b);
        else {
            if (!canStop(selected,n)) {state(t("invalid"));return;}
            state(t("hint"));
            b={file:selected,line:n,ids:{},lua:!!(luaLines[selected] && luaLines[selected][n])};
            stops.push(b);
            Object.keys(scripts).forEach(function (id) {bind(b,id);});
        }
        syncStops("debug.stops");
        stopList();
    }
    $("#debugStop").on("click",function () {
        api.call("debug.stop");
        ready=running=false;
        clearFrame();
        $("#debugger").attr("hidden","hidden");
        translate();
    });
    document.addEventListener("keydown",function (e) {
        var key=e.keyCode, button;
        if (key===123 && !e.altKey && !e.ctrlKey && !e.shiftKey) button=$("#debugger").is("[hidden]")?"sources":"elements";
        else if ($("#debugger").is("[hidden]")) return;
        else if ((key===3 || key===19) && e.ctrlKey && e.altKey) button="debugPause";
        else if (e.altKey) return;
        else if (key===120 && e.ctrlKey && e.shiftKey) button="debugClear";
        else if (e.ctrlKey) return;
        else if (key===116) button=e.shiftKey?"debugStop":"debugRun";
        else if (key===121 && !e.shiftKey) button="stepOver";
        else if (key===122) button=e.shiftKey?"stepOut":"stepInto";
        else if (key!==120 || e.shiftKey) return;
        e.preventDefault();
        e.stopImmediatePropagation();
        if (button) $("#"+button+":enabled").trigger("click");
        else toggleBreakpoint();
    },true);
    $("#debugClear").on("click",function () {restore=[];while (stops.length) remove(stops[0]);syncStops("debug.stops");stopList();});
    $("#debugPause").on("click",function () {state(t("pending"));protocol("Debugger.pause");});
    $("#debugReplay").on("click",function () {
        running=syncStops("debug.replay");
        controls();
        if (running) state(t("replay"));
    });
    $("#debugRun,#stepInto,#stepOver,#stepOut").on("click",function () {
        var method=this.id==="debugRun"?"resume":this.id;
        if (language==="JS") {
            var top=frames[0];
            if (method==="resume" && top.file===selected && lines[top.line-1] &&
                    /^\s*return\b/.test(lines[top.line-1].code)) {
                returning=JSON.stringify(frames.map(function (f) {return f.frame.location;}));
                setTimeout(function () {returning=null;},100);
            }
            protocol("Debugger."+method);
        }
        else if (language==="Lua") {
            api.call("debug.continue",{value:method});
            clearFrame();
        }
    });
    $("#debugExpression").on("keydown",function (event) {
        if (event.which!==13 || language!=="JS" || !active) return;
        event.preventDefault();
        protocol("Debugger.evaluateOnCallFrame",{callFrameId:active.frame.callFrameId,expression:this.value},function (r) {
            var text=display(r.result);
            $("#debugResult").text(text).attr("title",text);
        });
    });
    api.ready(function () {
        $("#toolLang").on("change",translate);
        translate();
        controls();
    });
})(jQuery,ZionJS);
