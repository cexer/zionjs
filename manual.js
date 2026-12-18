(function ($) {
    "use strict";

    $(".demo button").on("click", function () {
        var output = $(this).next("output");
        output.text(Number(output.text()) + 1);
    });

    function filter(groups, selector, query) {
        var matches = 0;
        groups.each(function () {
            var visible = 0;
            $(this).find(selector).each(function () {
                var text = ($(this).attr("data-key") || "") + " " + $(this).text();
                this.hidden = text.toLowerCase().indexOf(query) < 0;
                if (!this.hidden) ++visible;
            });
            this.hidden = !visible;
            matches += visible;
        });
        return matches;
    }

    $("#api-filter").on("input", function () {
        var count = filter($(".api-group"), "article", this.value.trim().toLowerCase());
        $("#api-empty").prop("hidden", count !== 0);
    });
    var other = $('header a[href$=".html"]');
    var target = other.attr("href");
    if ($("#api-filter").length && target) {
        function sync() { other.attr("href", target + location.hash); }
        $(window).on("hashchange", sync);
        sync();
    }
    $(".preview").each(function () {
        var buttons = $(this).find("button"), links = $(this).find("a");
        buttons.on("click", function () {
            buttons.attr("aria-pressed", "false");
            $(this).attr("aria-pressed", "true");
            links.prop("hidden", true).eq(buttons.index(this)).prop("hidden", false);
        });
    });
    var aside = $("aside");
    function reveal() {
        var active = $("[aria-current]")[0];
        if (active && active.offsetTop > aside.innerHeight() - 60)
            aside.scrollTop(active.offsetTop - 140);
    }
    reveal();
    $("#toggle").on("click", function () { aside.toggleClass("open"); reveal(); });
    $(document).on("keydown", function (e) {
        if (e.key === "Escape") aside.removeClass("open");
    });
    $("aside input").on("input", function () {
        filter($("nav section"), "a", this.value.toLowerCase().trim());
    });
    $("pre button").on("click", async function () {
        var button = $(this), old = button.text(), code = button.next();
        try {
            await navigator.clipboard.writeText(code.text());
            button.text("✓");
        } catch (error) {
            window.getSelection().selectAllChildren(code[0]);
        }
        setTimeout(function () { button.text(old); }, 1400);
    });
})(jQuery);
