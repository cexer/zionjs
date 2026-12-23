ZUI.install(function () {
    "use strict";
    function setOptions(list, items, value, change) {
        $(list).empty();
        items.forEach(function (item) {
            var option = ZUI.clone(list,"option");
            option.textContent = item.displayName || item.name || item;
            option.value = item.name || item;
            list.appendChild(option);
        });
        list.value = value;
        list.onchange = change ? function () { change(list.value); } : null;
    }
    ZUI.component("dropbox", {
        mount: function (dom) {
            return {
                options:function (items,value,change) { setOptions(dom,items,value,change); },
                rename:function (value,text) {
                    $(dom.options).each(function () { if (this.value===value) this.text=text; });
                }
            };
        }
    });
});
