ZUI.component("devstream", {
    mount: function (dom) {
        function connect(options) {
            var t=options.text, api=ZionJS;
            var filter=$("#filter"), paused=false, current="events", send=options.send;
            var streams={events:[],console:[]}, commands=[], cursor=0;
            function color(group,name) {
                if (group==="DOM") {
                    if (/^(click|dblclick|contextmenu)$/.test(name)) return "click";
                    if (/^key/.test(name)) return "keyboard";
                    if (/^(focus|blur)$/.test(name)) return "focus";
                    if (/^(input|change|submit|select)$/.test(name)) return "control";
                    return "pointer";
                }
                return {ZUI:"framework",Component:"control",jQuery:"jquery",Native:"bridge",
                    "From host":"bridge",Inspect:"inspect",Host:"host"}[group] || "host";
            }
            function pad(n) { return n<10 ? "0"+n : n; }
            function logRow(record) {
                if (current==="console") return {
                    tone:record[1].replace("console.",""),
                    text:({input:"> ",result:"← "}[record[1]] || record[1]+"  ")+record[2]
                };
                var time=new Date(record[0]);
                return {
                    tone:color(record[1],record[2]),index:record[5],instance:record[6],category:record[1],
                    time:[time.getHours(),time.getMinutes(),time.getSeconds()].map(pad).join(":")+"."+
                        ("00"+time.getMilliseconds()).slice(-3),
                    text:record.slice(2,5).join("  ")
                };
            }
            function append(key,batch,reset) {
                if (!reset) {
                    if ((key==="events" && paused) || !batch.length) return;
                    streams[key]=streams[key].concat(batch).slice(-1000);
                }
                if (current!==key) return;
                var log=$("#"+key)[0], match=filter.val().toLowerCase();
                var follow=reset || log.scrollTop+log.clientHeight>=log.scrollHeight-6;
                var options={selectable:false,limit:1000,decorate:function (node,row) {
                    $(node).addClass(row.tone);
                    if (row.index) $(node).attr("data-index",row.index);
                    if (row.instance) $(node).attr("data-instance",row.instance);
                }};
                var rows=batch.filter(function (record) {
                    return record.join(" ").toLowerCase().indexOf(match)>=0;
                }).map(logRow);
                if (reset) $(log).listbox.rows(rows,options);
                else if (rows.length) $(log).listbox.append(rows,options);
                if (follow) log.scrollTop=log.scrollHeight;
                $("#count").text(streams[key].length+" / 1000");
            }
            function redraw() { append(current,streams[current],true); }
            function mode(key) {
                current=key;
                var consoleMode=key==="console";
                $("#pause").prop("hidden",consoleMode);
                filter.val("").attr("placeholder",t(consoleMode?"consoleFilter":"filter"));
                redraw();
                if (consoleMode) $("#command").focus();
            }
            function run() {
                var field=$("#command"), code=field.val();
                if (!/\S/.test(code)) return;
                send("execute",code);
                if (commands[commands.length-1]!==code) commands.push(code);
                if (commands.length>100) commands.shift();
                cursor=commands.length;
                field.val("").focus();
            }
            $("#pause").on("click",function () { paused=!paused; $(this).text(t(paused?"resume":"pause")); });
            $("#clear").on("click",function () { streams[current]=[]; redraw(); });
            $(dom).on("click","#run",run);
            $(dom).on("keydown","#command",function (e) {
                if (e.which===13 && !e.shiftKey) { e.preventDefault(); run(); }
                if ((e.which===38 || e.which===40) && this.value.indexOf("\n")<0) {
                    e.preventDefault();
                    cursor=Math.max(0,Math.min(commands.length,cursor+(e.which===38?-1:1)));
                    this.value=commands[cursor] || "";
                }
            });
            filter.on("input",redraw);
            $(dom).on("click","#events [data-index]",function () {
                options.inspect(Number($(this).attr("data-index")),Number($(this).attr("data-instance")));
            });
            return {
                append:append,
                mode:mode,
                translate:function () {
                    $("#pause").text(t(paused?"resume":"pause"));
                    filter.attr("placeholder",t(current==="console"?"consoleFilter":"filter"));
                },
                reset:function (changed) {
                    if (changed) {
                        streams.console=[];
                        commands=[];
                        cursor=0;
                        $("#command").val("");
                    }
                    streams.events.forEach(function (record) { record[5]=0; });
                    redraw();
                }
            };
        }
        return {connect:connect};
    }
});
