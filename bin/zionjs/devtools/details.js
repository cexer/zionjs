function detailsController() {
    function t(key) { return ZT(key); }
    $("#location,#template").on("click",function () { ZUI.emit("devsource",$(this).data("file")); });
    function model(data) {
        $("#model").prop("hidden",!data);
        if (!data) return;
        ["margin","border","padding"].forEach(function (key) {
            $("#"+key+"-legend").text(t(key));
            ["top","right","bottom","left"].forEach(function (side,i) {
                $("#"+key+"-"+side).text(data[key][i]);
            });
        });
        $("#dimensions").text(data.content.join(" × "));
    }
    function link(id, text, destination) {
        $(id).text(text).data("file",destination || "").prop("disabled",!destination)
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
            model(info && info.model);
            link("#template",info && info.template || t("html"),info && info.template);
            $("#html").text(info ? info.html : "");
            ZUI.layout();
        },
        reset:function () { $("#scroll").scrollTop(0); },
        removed:function () { $("#bounds").text(t("removed")); }
    };
}
