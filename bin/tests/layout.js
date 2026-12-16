ZionJS.ready(function () {
    function el(id) { return document.getElementById(id); }
    var input=el("message"), caps=el("caps"), slider=el("level"), preview=el("preview");
    function update() {
        var text=input.value || "Hello, ZionJS";
        preview.textContent=(caps.checked ? text.toUpperCase() : text) + "\n\n" +
            new Array(Math.round(slider.value/5)+1).join("■") + "\n" + slider.value + "%";
    }
    function measure() {
        var boxes=el("split").children, left=boxes[0].getBoundingClientRect(), right=boxes[1].getBoundingClientRect();
        el("geometry").textContent = left.width + " px   /   " + right.width + " px";
        return left.width>0 && Math.abs(left.width-right.width)<=1 && right.left-left.right===12;
    }
    input.oninput=update;
    caps.onchange=update;
    ZionJSTemplate.bindValue(slider,65,update);
    update();
    window.addEventListener("resize",measure,false);
    setTimeout(measure,0);
    window.verifyDemo = function () {
        input.value="demo";
        caps.click();
        slider.value=80;
        slider.oninput();
        return measure() && preview.textContent.indexOf("DEMO")===0 && el("level-output").textContent==="80";
    };
});
