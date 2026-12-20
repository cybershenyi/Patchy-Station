<!-- date: December 12, 2026 -->

# Patchy Station 1.51.84

> The first two version numbers follow the merged upstream 1.51; the last number 84 is this project's own revision.

A redesigned One-Click Channel Cutout, Duplicate Channel, selection-aware Small Bang, and a batch of UI and interaction fixes.

## One-Click Channel Cutout

- The new panel follows three steps: choose a channel, adjust levels, then cut out. Preview first, decide later.
- Linked original / transparent result / mask views; fixed gray / red / green / blue channel order with each channel named, plus an automatic contrast recommendation that never reorders the list.
- The preview fits completely on first open and supports mouse-wheel zoom.
- Plain-language "Deepen strokes" and "Remove paper background" sliders drive the levels curve. Advanced sliders stay desaturated until Advanced is checked, then return to normal.
- New color fill: the cut-out result can be filled with pure black, red, or a custom color; the custom color uses the app's own picker.
- Output to a new layer or a selection. Canceling or previewing never writes an undo step.
- Fixed a crash when clicking the cutout button again on a layer produced by an earlier cutout; the cutout button icon now follows the light/dark theme and aligns with its neighbors.
- The cutout button in the layer lock row now uses the same 16 px icon grid as the lock and visibility buttons: same row, same size, vertically centered, no longer larger or brighter than its neighbours.
- The same cutout button now also sits right of the watermark settings in the options bar, icon only, with the feature name on hover.

## Channels and text recognition

- Added Duplicate Channel to the channel panel context menu.
- Small Bang now respects the selection: with a selection it recognizes text inside that area, and without one it still scans the whole image.

## Interface and interaction

- Click the dealer's current-selection preview to enlarge it (this click did nothing in earlier builds; fixed here); press Space or Esc to close and return to the dealer. It opens the frame at full resolution, not the small preview scaled up.
- AI Studio has a new green icon, and the "Supplemental assets" button in the top-right corner is gone.
- The Move tool is no longer blocked while a single channel is shown.
- Welcome-page modules were rearranged. On Windows, language and theme shortcuts now sit left of the UI-scale control.

## Stability

- Fixed a crash when reopening a large recovered document: while the copy was being opened the canvas could be asked to repaint before the document's first frame had been composed, and the program died in that paint. The canvas now draws only the pasteboard until the session is fully installed.
- Fixed the loop that followed (crash, next launch reopens the same copy, crash again). A recovery copy now carries an "opening" note; if that note is still there at the next launch, the previous launch died on that copy. It is moved to a quarantine folder under the recovery root with its location reported in the status bar — moved, never deleted, so the file is still there and can be opened by hand. The note clears once the copy is adopted, written into a fresh snapshot, or the session is saved or closed.

## Upstream (Patchy 1.51)

This build includes the official Patchy 1.51 updates, mainly:

- New Find and Replace Text: search and replace across all text layers or only the selected ones, with match-case and whole-words options. Replace All is a single undo step and preserves text formatting.
- New Selection Brush in the lasso tool group: paint to build a selection, Alt to erase, with smoother selection commit and Quick Mask on large images.
- Place multiple files at once: pick several files in Place Embedded / Place Linked, each becomes its own layer, all undoable in one step.
- Text editing: stepwise undo/redo while editing, and dragging the scrollbar no longer ends text editing.
- Trackpad and wheel: Windows/Linux/Web now match macOS feel, mouse-wheel zoom is smooth, with a scrolling-device preference (macOS checked for no regression).
- Vibrance: temperature and tint sliders, PSD round-trip keeps settings, and Clarity/Dehaze/Grain are kept as named placeholder layers that retain their original settings.
- Polygons: all corners share one radius value, and Photoshop polygons open as live editable polygons.
- Menu icons: fill/adjustment and layer-style menus gained icons, and style effects show icons on the layer row and in the dialog.
- Streamlined path-tool context menu: inapplicable commands are hidden and shape commands move into submenus; the menu no longer overflows short screens.
- Fixes: text boxes no longer cover rulers/scrollbars; no leftover hover box after flyout menus; ending text editing no longer rebuilds the whole layers panel; PDF missing-font prompts now name the font; the Web version prompts before leaving with unsaved changes.
