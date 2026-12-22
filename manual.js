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
        var active = aside.find("[aria-current]")[0];
        if (active && active.offsetTop > aside.innerHeight() - 60)
            aside.scrollTop(active.offsetTop - 140);
    }
    reveal();
    $("#toggle").on("click", function () { aside.toggleClass("open"); reveal(); });
    $(document).on("keydown", function (e) {
        if (e.key === "Escape") aside.removeClass("open");
    });
    $("aside input").on("input", function () {
        filter(aside.find("nav section"), "a", this.value.toLowerCase().trim());
    });
    var chapters = $("#chapters"), toggle = $(".toc button");
    var headings = chapters.find("a").map(function () {
        return {link:this, target:document.getElementById(this.hash.slice(1))};
    }).get();
    var current, pending = false;
    function highlight() {
        pending = false;
        var next, bottom = window.scrollY > 0 &&
            window.scrollY + window.innerHeight >= document.documentElement.scrollHeight - 2;
        headings.forEach(function (entry) {
            if (entry.link.hidden) return;
            if (!next || bottom || entry.target.getBoundingClientRect().top <= 100) next = entry;
        });
        // Several short sections may share the same final scroll position.
        if (bottom && location.hash) {
            var linked = headings.find(function (entry) {
                return !entry.link.hidden && entry.link.hash === location.hash &&
                    entry.target.getBoundingClientRect().top >= 68;
            });
            if (linked) next = linked;
        }
        if (next === current) return;
        if (current) current.link.removeAttribute("aria-current");
        current = next;
        if (!next) return;
        next.link.setAttribute("aria-current", "location");
        var box = chapters[0].getBoundingClientRect(), active = next.link.getBoundingClientRect();
        if (active.top < box.top) chapters[0].scrollTop += active.top - box.top;
        if (active.bottom > box.bottom) chapters[0].scrollTop += active.bottom - box.bottom;
    }
    function schedule() {
        if (!pending) window.requestAnimationFrame(highlight);
        pending = true;
    }
    toggle.on("click", function () {
        toggle.attr("aria-expanded", toggle.attr("aria-expanded") !== "true" ? "true" : "false");
    });
    chapters.on("click", "a", function () { toggle.attr("aria-expanded", "false"); });
    $("#api-filter").on("input", function () {
        headings.forEach(function (entry) {
            entry.link.hidden = !!entry.target.closest("[hidden]");
        });
        schedule();
    });
    $(window).on("scroll resize load hashchange", schedule);
    highlight();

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
