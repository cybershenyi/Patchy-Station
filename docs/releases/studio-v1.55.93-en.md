<!-- date: 2026-12-17 -->

# Patchy Station 1.55.93

## Smart Filters on ordinary pixel layers

- **Keep painting with filters on.** In 8-bit RGB documents, apply supported filters such as Gaussian Blur and Ripple directly to a pixel layer. Your brush edits the source and the effects update as you paint. No Smart Object conversion is needed.
- **Check the underlying pixels.** Click the eye beside a filter or the entire stack to hide its effects. Your latest strokes stay on the layer. Double-click a filter to adjust its settings.
- **Keep editing after a save.** Reopen the PSD in Patchy Station to edit the source and filters separately. Other editors may only read the source layer. Export a flattened image to share the finished result.

## Other improvements

- Right-click a playlist to remove it locally. You can restore built-in playlists. Tracks are numbered and the current track is highlighted. Volume changes apply immediately and persist across tracks.
- Improved canvas refresh on Mac to reduce transient dark seams when brushing a layer mask.
- Hold Space in Compare to see the original in the right pane. Release to return to the current edit at the same zoom and position.
- When converting a Smart Object back to layers, a simple group containing one text layer can inherit Smart Filters. If effects cannot transfer directly, the original Smart Object stays hidden inside the group.
- Narrow Layers panels now reserve space for FX and disclosure arrows.
- Creating or replacing a mask from a selection clears the selection. Undo restores it.
- Fixed a case where dragging again after releasing Option or Alt still duplicated the layer.
- Merged upstream Patchy 1.55, including a fix for horizontal scrolling in narrow PDF options windows.
