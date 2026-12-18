ZionJS.ready(function () {
    $("#a, #b").on("counted.app", function (event) {
        $("#status").text(this.id + " = " + event.originalEvent.detail +
            " / " + ZUI.counter.clicks);
    });
    ZionJS.log("Counters ready");
});
