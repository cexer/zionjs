ZionJS.ready(function () {
    $("#outside").on("click", function outside() {
        var value = 40, item = makeItem();
        value += 2;
        $("#result").text(item.add(value));
    });

    function makeItem() {
        return {
            extra: 0,
            details: {title: "demo"},
            add: function (n) { return n + this.extra; }
        };
    }
});
