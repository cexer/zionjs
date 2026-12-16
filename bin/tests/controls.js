ZionJS.ready(function () {
    var grid = document.getElementById("tasks"), query = document.getElementById("query");
    var items = ["搭建原生窗口", "加载 XML 模板", "初始化表格", "绑定右键菜单", "调整列宽", "验证空列表"].map(function (title,i) {
        return {title:title,state:i < 3 ? "已完成" : "待处理"};
    });
    var widths = "";
    function choose(action, item) {
        if (action === "toggle") {
            item.state = item.state === "待处理" ? "已完成" : "待处理";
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
        var changed = items[0].state === "待处理";
        query.value = "不存在";
        render();
        var empty = grid.querySelector("tbody").textContent === "无匹配结果";
        document.getElementById("clear").click();
        return changed && empty && grid.querySelectorAll("tbody tr").length === items.length;
    };
});
