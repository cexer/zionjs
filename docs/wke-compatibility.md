# WKE compatibility checks

Use these checks when changing the renderer, a component template or a theme. The examples target the x64 WKE shipped with ZionJS. Follow the [background testing rules](skills/zionjs-test/SKILL.md) before launching a host.

## Trace a layout problem

1. Open a trusted XML file in the test host. For live inspection, use ZDevTools or an application with DevTools enabled. Select the instance and compare its XML, rendered HTML, computed styles and box dimensions.
2. Check which container assigns the size. A panel contains content. An explicit layout arranges it. Omitted dimensions fill the available space, bare numbers are pixels and percentages require a percent sign. Use `auto` for the natural size. AutoLayout takes its spacing from VFL and reports invalid constraints.
3. Check the native meaning of any attribute borrowed for a framework value. WKE can interpret an attribute during initial measurement, even when its text survives unchanged. Compare the XML, `getAttribute`, the corresponding DOM property and the final rectangle. A native input's `size` can influence its intrinsic width before the layout assigns pixels.
4. Keep component geometry and theme rules in the owning component. Reproduce the issue with markup and data alone before adding a new parameter. Business screens should be maintainable without editing CSS or selecting internal elements.

## Choose the status bar placement

In a vertical layout, use `height="auto"` for a status bar that occupies its own row. To anchor a bar across the bottom of a positioned panel, use `fill="true"`. This overlays the panel's content, so reserve space for the bar when necessary.

```xml
<vlayout>
  <panel>
    <statusbar fill="true">Selection ready</statusbar>
  </panel>
  <statusbar height="auto">Connected</statusbar>
</vlayout>
```

The hidden-view test in [devtools.py](../tests/devtools.py) checks both bars against the same panel in Win98, XP and Modern.

## Diagnose painting defects

- **Partial redraws.** Move between several controls before capturing the next frame. Compare the area after the pointer leaves with the initial frame. A full repaint between moves can hide stale pixels. If a rounded group leaves white blocks behind labels, compare the groove border with a solid border and inset highlights.
- **Sliders and checkboxes.** Compare painted pixels as well as computed sizes. Check the track above the thumb during a drag and after release. For checkboxes, inspect the check mark and the text baseline, including wrapped labels and odd pixel heights.
- **Title bars and frames.** Capture idle, hover, pressed and pointer-leave states. Moving into a native drag region can stop client mouse moves. Verify leave handling and inspect the outer pixels against a contrasting background. A hidden view cannot establish native activation or desktop composition.
- **Lists and tabs.** Check hover, selection and inline editing separately. Test a double-click beside a read-only editor and confirm it does not select unrelated text. Switch pages, resize, then return and check that the instance and its state survive.

## Verify the change

Use [gallery_edit.py](../tests/gallery_edit.py) for hidden WKE interactions and [devtools.py](../tests/devtools.py) for layout, inspection and editing. Run [smoke.py](../tests/smoke.py) on an isolated desktop for cold and warm loads. Compare English and Chinese across the three built-in themes. Keep temporary captures and logs out of the repository.
