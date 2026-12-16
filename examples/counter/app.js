ZionJS.ready(function () {
    var add = document.getElementById("add");
    var total = document.getElementById("total");
    add.onclick = function () {
        if (!ZionJS.call("increment", {})) ZionJS.log("error", "Post failed");
    };
    ZionJS.on("count", function (value) {
        total.textContent = String(value);
    });
});
