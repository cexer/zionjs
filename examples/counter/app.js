ZionJS.ready(function () {
    $("#add").on("click", function () {
        if (!ZionJS.call("increment", {})) ZionJS.log("error", "Post failed");
    });
    ZionJS.on("count", function (value) {
        $("#total").text(value);
    });
});
