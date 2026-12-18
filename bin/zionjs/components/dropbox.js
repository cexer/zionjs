ZUI.install(function (runtime) {
    "use strict";
    var clear=runtime.clear, part=runtime.part;
    function setOptions(list, items, value, change) {
        clear(list);
        items.forEach(function (item) {
            var option = part(list,"option");
            option.textContent = item.displayName || item.name || item;
            option.value = item.name || item;
            list.appendChild(option);
        });
        list.value = value;
        list.onchange = change ? function () { change(list.value); } : null;
    }
    ZUI.component("dropbox", {
        mount: function (dom) {
            return {options:function (items, value, change) { setOptions(dom,items,value,change); }};
        }
    });
});
