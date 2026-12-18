ZionJS.ready(function () {
    var grid = document.getElementById("tasks"), query = document.getElementById("query");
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
        document.getElementById("detail").textContent = item.title + "    /    " + item.state;
    }
    function render() {
        var rows = items.filter(function (item) { return item.title.indexOf(query.value) !== -1; });
        $(grid).rows(rows, {selectable:true, command:choose, choose:choose, widths:widths,
            onColumnResize:function (id,next) { widths=next; }});
        ZUI.layout();
    }
    document.getElementById("clear").onclick = function () { query.value=""; render(); };
    query.oninput = render;
    render();
    window.verifyDemo = function () {
        grid.querySelector("tbody button").click();
        var changed = items[0].state === ZT("demo.pending");
        query.value = "__no_match__";
        render();
        var empty = grid.querySelector("tbody td").textContent === ZT("demo.empty");
        document.getElementById("clear").click();
        return changed && empty && grid.querySelectorAll("tbody tr").length === items.length;
    };
});
