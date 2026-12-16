ZionJS.ready(function () {
    var grid = document.getElementById("tasks"), query = document.getElementById("query");
    var items = [0,1,2,3,4,5].map(function (i) {
        var title=ZI18N.t("demo.task"+i);
        return {title:title,state:i < 3 ? ZI18N.t("demo.done") : ZI18N.t("demo.pending")};
    });
    var widths = "";
    function choose(action, item) {
        if (action === "toggle") {
            item.state = item.state === ZI18N.t("demo.pending") ? ZI18N.t("demo.done") : ZI18N.t("demo.pending");
            render();
        }
        document.getElementById("detail").textContent = item.title + "    /    " + item.state;
    }
    function render() {
        var rows = items.filter(function (item) { return item.title.indexOf(query.value) !== -1; });
        ZionJSTemplate.rows(grid, rows, {selectable:true, command:choose, choose:choose, widths:widths,
            onColumnResize:function (id,next) { widths=next; }});
        ZuiLayout.refresh();
    }
    document.getElementById("clear").onclick = function () { query.value=""; render(); };
    query.oninput = render;
    render();
    window.verifyDemo = function () {
        grid.querySelector("tbody button").click();
        var changed = items[0].state === ZI18N.t("demo.pending");
        query.value = "__no_match__";
        render();
        var empty = grid.querySelector("tbody").textContent === ZI18N.t("demo.empty");
        document.getElementById("clear").click();
        return changed && empty && grid.querySelectorAll("tbody tr").length === items.length;
    };
});
