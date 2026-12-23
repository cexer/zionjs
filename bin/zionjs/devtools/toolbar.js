(function () {
    ZUI.on("devconfigure",function (options) {
        var settings=options.settings, lang=settings.os, send=options.send, t=options.text;
        if (settings.attached) {
            $("#open").hide();
            $("#watch-control").prop("hidden",true);
        }
        var languages=[{name:"zh_CN",displayName:"简体中文"},{name:"en_US",displayName:"English"}];
        var themes=settings.themes.map(function (key) {
            return {name:key,displayName:{win98:"Win98",winxp:"Windows XP",modern:t("themeModern")}[key] || key};
        });
        $("#toolLang").dropbox.options(languages,lang,function (value) { options.language(value); });
        $("#toolTheme").dropbox.options(themes,ZUI.theme(),function (value) { ZUI.theme(value); });
        $("#previewLang").dropbox.options(languages,lang,function (value) { send("language",value); });
        $("#previewTheme").dropbox.options(themes,"win98",function (value) { send("theme",value); });
    });
    ZUI.on("devlanguage",function () {
        $("#watch-control").checkbox.title(ZT("auto"));
        $("#toolTheme,#previewTheme").each(function () { $(this).dropbox.rename("modern",ZT("themeModern")); });
    });
})();
