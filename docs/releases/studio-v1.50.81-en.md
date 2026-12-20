# Patchy Station 1.50.81

## Upstream Patchy 1.50

- The Home screen has a new Sort menu for recent files, by date, name, type or size, with an arrow to reverse the order. Thumbnails and list rows show the file's size or type when sorted that way. The recent list keeps the last 500 files.
- Lines, rectangles, ellipses, polygons and stars on GIMP vector layers open as editable shapes in Patchy. Dashed lines and lines with round or square caps stay stroked paths.
- Script windows can take the mouse wheel, resize with their drawing surface, open at a chosen screen position, and remember where they were left. The bundled Pong game uses all of them.
- Clicking anywhere in a layer row's eye column shows or hides the layer, not just the eye icon.
- The update prompt shows the release notes of every version since the one you run, newest first, with a link to all release notes.
- The Missing Fonts dialog keeps a fixed font picker width so long font names stay readable, with more room between columns. Selecting a layer while the Layers panel rebuilds its list no longer risks a crash.

[See the full Patchy 1.50 release notes](https://github.com/SethRobinson/Patchy/releases/tag/v1.50).

## Known issue

- Text alignment can occasionally misbehave. When re-editing a text layer imported from a PSD (especially centered or right-aligned long numbers or text), the layer may shift position and the alignment button may jump between center and right on its own. Not fixed in this release; still under investigation. As a workaround, click the alignment button again.
