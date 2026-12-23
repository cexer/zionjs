ZUI.component("devdetails", {
    mount:function (dom) {
        function t(key) { return ZT(key); }
        function link(id, text, destination) {
            $(id).text(text).data("file",destination || "").toggleClass("missing",!destination)
                .attr("title",destination ? t("editor")+" · "+text : "");
        }
        return {
            source:function (row,file,xml) {
                link("#location",row ? file+":"+row[1] : t("source"),row ? "xml" : "");
                $("#xml").text(xml);
            },
            show:function (info,row) {
                $("#target").text(info ? info.target : row ? row[2] : t("empty"));
                $("#bounds").text(info ? "x "+info.rect[0]+"   y "+info.rect[1]+"   ·   "+info.rect[2]+" × "+info.rect[3]+" px" : "");
                $("#path").text(info ? info.path : "");
                $devmodel("#model").show(info && info.model,t);
                link("#template",info && info.template || t("html"),info && info.template);
                $("#html").text(info ? info.html : "");
            },
            reset:function () { $("#scroll").scrollTop(0); },
            removed:function () { $("#bounds").text(t("removed")); }
        };
    }
});
