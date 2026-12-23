ZUI.component("devmodel", {
    mount: function (dom) {
        function model(data,t) {
            var host=$(dom).prop("hidden",!data);
            if (!data) return;
            ["margin","border","padding"].forEach(function (key) {
                var layer=host.find("."+key);
                layer.children(".legend").text(t(key));
                ["top","right","bottom","left"].forEach(function (side,i) {
                    layer.children("."+side).text(data[key][i]);
                });
            });
            host.find(".content").text(t("content")+" "+data.content.join(" × "));
        }
        return {show:model};
    }
});
