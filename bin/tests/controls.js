ZionJS.ready(function () {
    var grid = $("#tasks"), query = $("#query");
    var items = [0,1,2,3,4,5].map(function (i) {
        var title=ZT("demo.task"+i);
        return {title:title,state:i < 3 ? ZT("demo.done") : ZT("demo.pending")};
    });
    var widths = "";
    function choose(action, item) {
        if (action === "toggle") {
            item.state = item.state === ZT("demo.pending") ? ZT("demo.done") : ZT("demo.pending");
            render();
        }
        $("#detail").text(item.title + "    /    " + item.state);
    }
    function render() {
        var rows = items.filter(function (item) { return item.title.indexOf(query.val()) !== -1; });
        grid.gridbox.rows(rows, {selectable:true, command:choose, choose:choose, widths:widths,
            onColumnResize:function (id,next) { widths=next; }});
        ZUI.layout();
    }
    $("#clear").on("click",function () { query.val(""); render(); });
    query.on("input",render);
    render();
    window.verifyDemo = function () {
        grid.find("tbody button").first().trigger("click");
        var changed = items[0].state === ZT("demo.pending");
        query.val("__no_match__");
        render();
        var empty = grid.find("tbody td").first().text() === ZT("demo.empty");
        $("#clear").trigger("click");
        return changed && empty && grid.find("tbody tr").length === items.length;
    };
});
