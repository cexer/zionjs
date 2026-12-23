ZUI.component("devoutline", {
    mount: function (dom) {
        function connect(options) {
            var t=options.text, api=ZionJS;
            var tree=$("#tree"), nodes=[], selected=0, rows=[];
            function draw() {
                var match=$("#find").val().toLowerCase();
                rows=[];
                nodes.forEach(function (row,i) {
                    if (row[2].toLowerCase().indexOf(match)<0) return;
                    rows.push({index:i+1,depth:match?0:row[0],text:row[1]+"  "+row[2]});
                });
                tree.listbox.rows(rows,{
                    indent:function (row) { return row.depth; },
                    selected:function (row) { return row.index===selected; },
                    onSelect:function (row) { options.inspect(row.index); },
                    onHover:function (row) { options.hover(row ? row.index : 0); }
                });
            }
            $("#find").on("input",function () { options.hover(0); draw(); });
            return {
                load:function (items) { nodes=items; selected=0; draw(); },
                select:function (index,scroll) {
                    selected=index;
                    var match=-1;
                    rows.some(function (row,i) {
                        if (row.index!==index) return false;
                        match=i;
                        return true;
                    });
                    tree.listbox.select(match,scroll);
                }
            };
        }
        return {connect:connect};
    }
});
