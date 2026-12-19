ZionJS.ready(function () {
    $("#add").on("click", function () {
        if (!ZionJS.call("js-add", {})) ZionJS.log("error", "Post failed");
    });
    ZionJS.on("native-count", function (value) {
        $("#total").text(value);
    });
});
