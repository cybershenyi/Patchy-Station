<!-- date: December 13, 2026 -->

# Patchy Station 1.53.86

## Panel icon strip and welcome screen

- Collapse a column with the double arrow. Click an icon to edit in a pop-out panel. Click again, click outside or press Esc to dismiss it. Use the double arrow to restore the column.
- Layers opens first at startup. If you switch to Channels or Paths, that choice persists across documents in the session.
- The welcome screen centers New, Clipboard and Open. Recent files stay visible while pinned folders and release notes can be collapsed independently.
- Scratch disk, shortcuts, grouped zoom controls, language, theme and settings are at the top right. Telegram, GitHub and Xiaohongshu links sit below the feedback invitation.

## Action recording

- Select the last step of an existing action to resume recording and append steps.
- Record and replay Select All, rectangular selections by coordinates, horizontal and vertical alignment, and layer movement.
- Record expansion and collapse of layer styles and Smart Filters, along with visibility changes for individual effects and filters.

## Bitmaps, fonts and color overlays

- Enlarging a previously reduced bitmap after dropping or pasting it now shows a quality warning. When the original is cached, you can restore it and convert it to a Smart Object in one click.
- Fixed macOS font matching that could substitute a lighter weight for Regular in Microsoft YaHei, Microsoft YaHei UI and similar families.
- Fixed dark fringes along antialiased text edges under Normal color overlays on layer groups.

## Export

- Quick Export now works independently of Export settings. F12 keeps the source format for JPG and PNG at the current canvas dimensions, using 100% JPEG quality or lossless PNG with transparency.
- Quick Export omits personal metadata by default. Export results report color profiles more accurately. The Simplified Chinese F10 label is shorter.

## Upstream Patchy 1.53 changes by Seth A. Robinson

- Shape dimensions and positions update live with one undo per drag. The Line tool gains fill, stroke and alignment controls.
- The Selection Brush shows both tint and marching ants. Large soft brushes and moving large selections are more responsive.
- Improved clipping compatibility in Photoshop for PSD files saved from editable PDF and Illustrator imports.
- Review recent releases from Help and find rotation commands in one View submenu. Improved scrolling during text selection across panels, the Space hand cursor and tool flyouts.
