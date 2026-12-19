# Platforms, privacy, and interface

Super supports rotated layer frames, Reset Bounding Box and wrapping AI errors.
Desktop Home centers the icon beside the introduction. Toggle pinned folders separately from recent files. The version button opens release notes. The top row groups scratch space, shortcut profiles, scale, language, theme and preferences. Panel groups restore the last tab or show the first by default. Enlarging a reduced bitmap offers Smart Object recovery when the original is cached.

Character and both Properties inspectors offer Auto width, Auto height and Fixed size for horizontal text. Auto height keeps the line width and fits the frame to the wrapped text.

In Character, Paragraph, Properties and Figma Properties, click a right-aligned Line height or Tracking field to adjust it with the wheel in pixels or percentage points. Otherwise the wheel scrolls the panel.


On the desktop welcome screen, release highlights include offline illustrated examples. Release details and the five previous versions can be expanded in place.

The Home button at the left of Tool Options opens the welcome screen. Return to editor resumes the current document with its unsaved edits and open tabs.

Preferences > Fonts groups search associations by app and vendor, and opens a searchable font picker when adding a custom association.

A bitmap selection offers AI fill, AI removal and local Content-Aware Fill on the canvas. The local action places the filled area on a new layer and supports Undo.

For editing tools, files and formats, see the [full feature list](features.md).

The floating AI Assistant grows with the prompt. OneStep opens by default and remembers when closed. Right-click a thumbnail to choose a left column, grid or bottom filmstrip. Right-click the feature toolbar to toggle labels. Online Music includes MediaStorm ambience.

In Window > Arrange, drag a OneStep thumbnail to a highlighted pane to swap or replace the visible document. Both stay open. Middle-click a thumbnail or choose Close Document from its menu for the tab's save prompts. The footer only hides OneStep.

## Platforms, privacy and updates

- Cross-platform: Windows (x64, and native ARM64 without PDF import) leads, with native macOS (Apple Silicon), Linux (x86_64 Flatpak and AppImage; ARM64 Flatpak for the Raspberry Pi 5 and other ARM64 Linux) and a browser build; see the [platform support table](../README.md)
- The browser build keeps the commands it cannot run (printing, scanner import, Open Folder, Files as Layers, Place Linked, folder and image-sequence export, text recognition, G'MIC and GEGL filters, OpenAI Image Tools, float windows, AI control setup) in its menus: choosing one says it needs the desktop version and offers the download page
- The browser build asks before the page closes, reloads or goes Back while any open document has unsaved changes (the browser's own "Leave site?" question)
- Native C++ and Qt with CPU rendering. Large documents, high bit depths and Object Selection need more memory and time
- No telemetry or tracking, and no image uploads unless you use Plugins > Companions > OpenAI Image Tools via API Key, which sends your prompt and the images you choose (reference images, the area around your selection for Edit and Remove, the whole image for Expand, the starting image for Animate, or the image you describe) to OpenAI when you click Create, Edit, Remove, Expand, Animate or Describe Image. Optional update checks contact GitHub. Patchy downloads one-click updates on Windows and the Linux AppImage, and optional models for High Quality Object Selection, PP-OCR text recognition and TrustMark watermarks on request. Settings live in a plain local file; the installer leaves your file associations unchanged
- Help > About Patchy checks for a newer version; when it finds one, its Update button opens the update prompt (one-click update, the download, or the Flatpak update command)
- After an upgrade, What's New shows the bundled notes for every version you crossed, once; a copy that upgrades from a version too old to have recorded itself (1.51 or earlier) shows the notes of the version it runs. It works offline. Don't show What's New after future updates in that dialog (under a line saying the notes show once) and Preferences > Application > Show What's New after an update are the same switch, so it can be turned off and back on. The dialog opens centered on the Patchy window once the window is in place
- Help > What's New opens those notes at any time: the version you run and the nine before it, with a link to the full list. Opened this way the dialog has no opt-out box
- The update prompt shows the release notes of every version since the one you run, newest first under its version and release date (up to ten, then a pointer to the full list), with a link to all release notes on GitHub. The notes load after the prompt opens, and an offline prompt says they could not be loaded
- File > File Info shows and edits a document's metadata (EXIF, XMP, IPTC, thumbnails, AI generation data), sets the IPTC Data Mining value (for example "Prohibited for AI/ML training", also a Preferences default for new saves), flags information you may not want to share and strips it. PSD and JPEG saves record Patchy, the save dates, color mode and document IDs as Photoshop does, with a fresh thumbnail
- Invisible watermarks: Image > Add Invisible Watermark hides a short text or ID that anyone can read in the active layer's pixels as a TrustMark watermark, and Preferences > Metadata and Watermarks can add one to flat files as they are saved and check images as they open. File > Metadata > Scan for Watermarks (also on a document tab's right-click menu, and a button in File Info) checks the image for Stable Diffusion and TrustMark watermarks and for a watermark declared in the file's metadata. TrustMark needs the desktop app and its optional model download

## Home Screen and About

- On the web, a hint below New and Open explains that dropping images anywhere on the page opens them.
- The Home Screen and Help > About play a short logo intro. The P appears on the tile, the paper patch flips into place and a glint crosses the finished logo.
- Help > About Patchy shows the version and project link, creator and contributor credits, the RTsoft logo above a link to rtsoft.com, and paths to user files with buttons to open their folders. Contributors appear by GitHub handle and accepted pull request and issue count, most first.

## Panels and layers

- Drag a numeric field or its label to adjust the value. On platforms that support pointer wrapping, the drag can continue across screen edges until it reaches the field's limit.
- **Panels**: group panels into tabs (drag, reorder) and collapse them; Window > Show Panel Titles hides the title rows of open panels to give them more room (tab groups keep their tabs, collapsed panels keep their row)
- **Document arrangement**: tile documents side by side or stacked with the 2-up and 3-up presets. Each pane has a compact title row above its canvas.
- **Assets panel** (Window > Assets): keep layers for reuse in any document. Add the selected layers (pixel, text, shape, groups, Smart Objects, with their masks and styles) or drag them in from the Layers panel, sort them into categories and search by name; drag an asset onto a canvas or a document tab, or double-click it, to place an independent, still editable copy. Assets are stored on your computer only
- **Color panel**: hue cube with hex and RGB boxes (right-click sets background, also in the Foreground Color window) or RGB/HSB/CMYK sliders (gear)
- **Layers panel**
  - Previews blend modes while browsing (Shift+Plus/Minus steps them or a painting tool's Mode, Shift+Alt+letter sets one), with four thumbnail sizes aligned by nesting
  - Digits (00: 0%) set layer opacity off painting tools and "/" locks transparency; drag along eyes to toggle layers (or along a layer's effect eyes to hide or show several effects in one undo step), or right-click a layer eye for more. An eye inside a hidden folder is dimmed, and its tooltip and the status bar name the folder to show
  - Alt/Option-click New Layer for its dialog (fill the new layer with a color, Edit > Fill's list, or the mode's neutral color), Ctrl/Cmd-click to add below; Alt-click Add Layer Mask for a hiding mask, Ctrl/Cmd-click for a vector mask
  - Layer Via Copy (Ctrl+J) puts the selected area on a new layer named after its source ("Photo copy", then "Photo copy 2"), the names Duplicate Layer gives; with no selection it duplicates the layer
  - Layer > Color labels a layer with any of Photoshop's eleven colors (Seafoam, Indigo, Magenta and Fuchsia included), kept in PSDs
  - Layer > Arrange > Link Layers links the selected layers so the Move tool and Free Transform take them together (a link badge marks them; Select Linked Layers selects a group), kept in PSDs
  - Row, thumbnail and badge menus hold layer, mask, style, Smart Object and Combine Shapes commands; a badge flags custom blending
  - Raster mask thumbnails keep the mask selected on repeat clicks. Painting on a feathered layer mask refreshes the affected area. Its brush preview follows the point and footprint used for the mask.
  - A layer's right-click New menu has New Layer, New Folder, New Fill Layer and New Adjustment Layer, the same fill and adjustment entries as Layer > New Fill Layer and Layer > New Adjustment Layer
  - The New Fill or Adjustment Layer and Layer Styles buttons' menus show an icon beside every entry: each adjustment has the symbol its layer's thumbnail shows, also in Layer > New Fill Layer and Layer > New Adjustment Layer. Each layer style effect's icon also shows before its page's heading in the Layer Style dialog and in the effect rows under a layer
  - Ctrl/Cmd-click thumbnails or channels to select (Shift adds, Alt subtracts, both intersect); Delete removes a targeted mask (offering to apply it)
  - Layer and vector mask commands (add, delete, apply, disable, invert, link, rasterize) act on every selected layer at once, one undo step. Apply Layer Mask includes its density and feather at the layer's bit depth.
  - Choose Mask Properties... under Layer > Layer Mask or Layer > Vector Mask to adjust Density and Feather for that mask on the active layer. Double-clicking its thumbnail opens the same dialog.
  - Blend mode, Opacity and Fill stay on one line in a narrow panel: the blend mode box narrows first, and a shortened mode name reads whole in its tooltip and in the open list. When space runs out, Opacity and Fill drop their labels and get them back when the panel is wider; their tooltips name them, and dragging a field still scrubs its value
- Layers panel filter: beside the name field, a filter menu lists only the layers of chosen types (pixel, text, shape, fill or adjustment, smart object, folder), properties (mask, layer style, a blend mode other than Normal, hidden, locked, linked, Smart Filters), row colors or the selected layers; choices combine with each other and the name text, and one click clears them
- Layer menu: Bring to Front/Send to Back (Shift+Ctrl+]/[), Arrange > Reverse (reverse the selected layers, for backward or bounce animations), Hide & Lock > Lock Layers... (Ctrl+/), Hide/Show Layers (Ctrl+,) and Show All (Ctrl+Alt+,), Export > Quick Export as PNG (Ctrl+Shift+'), Export As (Ctrl+Shift+Alt+') and Duplicate Layer to Document..., Rasterize (the Layers panel menu's Rasterize entries), Layer Styles (Style Presets..., each effect page, copy, paste and delete, Show Layer Styles), Fill and Adjustment Layer settings; Preferences... (Ctrl+K) at the end of the Edit menu (the app menu on macOS)
- **Properties panel**: width, height and position of the selected layers (pixel, text, smart object, shape, folders) in the ruler unit; type a value with a unit ("5 cm", "2 in"), right-click a field to change the unit, and the link button keeps proportions. Text stays editable and smart objects stay smart

## Commands, shortcuts and appearance

- Alt on Windows or Option on macOS with Left or Right adjusts character spacing, and Up or Down adjusts line spacing.
- Help > Search Commands (Ctrl+F, or the magnifier after Help): find and run any command, tool or key by name, menu or description, switch to an open document or open a recent file or folder by its name; each result shows an icon for its kind. F1 opens the [feature list](features.md)
- Select > Save Selection to Alpha Channel... stores a soft selection in an alpha channel. Select > Load Selection from Alpha Channel... restores it or combines it with the current selection.
- Individual RGB channel previews retain transparency on the canvas and in the Channels panel thumbnails.
- View > Show > Content Outside Canvas previews layer content beyond the canvas, dimmed against the pasteboard.
- View > Show > Painted Pixel Outline outlines everything on the active layer that is not fully transparent, to find stray pixels. Even one almost transparent pixel stays marked when you zoom out. It stays on as you change layers and documents, is never part of the image, and Painted Pixel Outline Options sets its color and width.
- Screen modes (F, View menu, toolbox): full screen, with or without menus and panels; Tab hides the panels. F6, F7, F8 toggle Color, Layers, Info. Home, End, Page Up and Page Down scroll the view. Rotate View (R) turns the canvas on screen like a sheet of paper, to any angle (Shift snaps to 15 degrees, Esc turns it upright), and View > Rotate View turns it in 15 degree steps or resets it; painting, selections, transforms and text all work turned, and the image itself never changes
- Dragging a layer with the Move tool, moving a Free Transform, or dragging a text selection onto the rulers or scroll bars scrolls the canvas, so the drag can continue past the visible part of a zoomed image. Over the toolbox or a panel a Move or Free Transform drag pauses the scrolling and stays held. A text selection keeps scrolling toward the pointer wherever it is outside the view, also over a panel or outside the window.
- A trackpad's two-finger scroll pans the canvas in any direction and a pinch zooms at the pointer, on Windows, macOS, Linux and in the web version; the mouse wheel zooms or pans as Preferences > Tools sets it, and a wheel zoom step glides to its zoom. In the web version the Hand tool and Space-drag follow the browser’s frames, and a view that takes longer to paint zooms directly to each wheel step. Patchy tells the two devices apart by itself; if it gets yours wrong, Preferences > Tools > Scrolling device sets it by hand, and with Trackpad chosen a mouse wheel still works as a wheel
- **Customize Tool Palette**: hide tools, color, Quick Mask and screen mode buttons; two columns, wheel scroll (with or without its scroll arrows and > arrow), icon size, no tool groups, with or without the separators between tool groups; groups open on hold, click or hover. In hover mode, the button keeps its border until the pointer moves off it. A tool group's letter selects the tool the group last used and Shift+letter walks the group; with Preferences > Use Shift for tool switch off, the plain letter walks it too
- **Customize Layers Panel** (its gear menu): hide, reorder, presets, size, optional move, merge and a rasterize menu, plus compact rows without the blend mode and opacity line, row tooltips on or off, the Fill field shown or hidden (hidden, the blend mode and Opacity fit one line in the narrowest panel), color labels as a strip or a tint over the whole row, and the thumbnail size and display
- Preferences > Hotkeys: change any shortcut, search by name or key, show only menu commands, commands with shortcuts (the search then looks only at the keys, so "u" finds Ctrl+U and not Undo), tools or other commands, start from Patchy's keys or a built-in Photoshop-style, GIMP-style or Krita-style set (built-in sets never change: your edits go to a Custom set you can rename), keep named sets of your own, and export your shortcuts to a `.patchykeys` file to keep, share or import as a new set on another machine; Ctrl+Alt+Shift+K (Cmd+Option+Shift+K) opens this page
- GIMP-style and Krita-style shortcut sets also move the canvas tool modifiers those programs put on Ctrl: Ctrl zooms out with the Zoom tool, picks colors with the painting tools and sets the Clone and Healing source (GIMP-style also: Ctrl+wheel zooms, Ctrl swaps Dodge and Burn or Blur and Sharpen, Ctrl subtracts from a selection); Patchy default and Photoshop-style keep Alt for all of these
- Localized in fourteen languages: English, Arabic, German, Spanish, French, Hebrew, Italian, Brazilian Portuguese, Russian, Polish, Japanese, Korean, Chinese (Simplified and Traditional), following the system or Preferences; Arabic and Hebrew text reads right to left while the window keeps its left-to-right layout. Preferences also set the interface scale and a separate text size (80% to 125%); on Windows a Chinese, Japanese or Korean interface uses the font Windows itself uses for that language (Microsoft JhengHei UI for Traditional Chinese, Microsoft YaHei UI, Yu Gothic UI, Malgun Gothic)
- UI themes: Dark, Light, eight bundled themes (Darkest, Medium Gray, Solarized Dark, Nord, Dracula, Gruvbox Dark, High Contrast, Dink Smallwood), or your own: a `.patchytheme` color file or a theme package (folder or .zip) adding SVG, PNG, BMP icons (icon-set files that say `currentColor` take the theme's icon color), a tiled backdrop, event sounds and effects (fireworks, confetti, sprites), and sandboxed scripts for a theme menu, cursors and a splash. Preferences > Colors and Themes previews each theme, its startup sound, version, author and description, lists what a theme's files got wrong under Problems found, warns if it needs a newer Patchy, keeps script trust per theme, imports and exports, and its How to Make a Theme button opens the guide: [Making a Patchy theme](making-themes.md). Start from [themes/example-package](../themes/example-package/theme.json)


## Local Studio edition

The Actions dock records new pixel layers, text layers and their edits, grouping,
solid color fills, layer styles, stack moves, Convert to Smart Object, selected editing commands, saves and exports.
New layer style steps add or edit individual effects with their settings, show or hide the whole style
or one effect, and move repeated effects of the same kind. They leave other effects alone. Adding or
editing opens the effects list on playback. Convert to Smart Object wraps the layers or groups
selected at playback, not the layers from the recording document. Actions can also enter the selected
embedded Smart Object, crop or resize its canvas, and close it with or without saving. Nested contents
return to their own parent one level at a time.
Choose Record, name the action, work on a document, then choose Stop. Select it
and press Play on another document. Playback uses the active layer or selection.
Saved files use the current document name and a numbered suffix if needed.
On a layer with both sections, the Layers panel lists Layer Styles and its effects above Smart Filters and its filters.
Drag the Layer Styles heading or fx badge to transfer the effect stack to another layer. Hold Alt to copy it.
Recorded actions can receive shortcuts in Preferences. Actions live in the Studio
settings folder. Character controls font and size. On Mac the title bar switches languages. Tabs mark unsaved files with an asterisk.

After an interrupted layout restore, the next interactive launch backs up the affected layout beside Patchy.ini and restores defaults. Other workspaces and personal settings stay intact.

The right dock columns resize independently. Fold a column to keep its panel icons beside the canvas. Click an icon to edit in a temporary card. Click again, click outside or press Escape to close it. The double arrow restores the column. Layers opens first on launch. On startup a group of three visible tabs selects its first tab. AI Image Tools wraps prompts in a narrow dock and shows provider pricing under Config. On macOS the native title strip follows the tool options bar color above the welcome screen and document workspace.

Adjustment properties, including Color Master, and the AI Image Tools blend sliders use matching rails and handles that update when the theme changes.

The welcome screen shows the current day's archive first and supports pinned folder cards with thumbnails, filtering and separate list or grid choices. Recent files and each folder have separate thumbnail zoom and height settings. Drag the bottom grip to show more rows, or focus it and use the arrow keys. When Home is opened from a canvas, the back arrow occupies the Home button’s position and returns to that canvas. Double-click a document tab to rename it. The status bar reports saved file size, temporary and recovery file usage, CPU load and resident RAM. Hover for folder paths and available disk space.

Big Bang prepares OCR results after opening a document, shows the copied text, and keeps the floating panel size steady during a rescan. The split runs in the background, and the first open keeps the words hidden until the burst animation reveals them. Its opening trails can extend beyond the panel. The single-column tool palette opens the ledger fields beside it and can reopen the last F10 PSD or the most recent PSD. The PSD thumbnail keeps the document's aspect ratio in either toolbar layout.

The quick export card centers its actions on the thumbnail. The full-image preview opens close to the main window's height. The card can rename the exported image and its F10 PSD together or individually. Exporting the same document again replaces its card; cards from different documents stack at the top right, and dragging any of them carries every stacked file at once, so several PSDs can be dropped into a chat or a folder in one drag.

The welcome-page project ledger shows CNY orders, editing durations and an estimated hourly rate. Drag the edge of a table heading to resize its column. Column widths are remembered. The bottom bar shows this session's editing time and opens cumulative and per-session PSD/PSB history kept on this device. The ambient mixer plays up to three sounds at once, with individual volume controls. On macOS, the online music shortcut can play supported NetEase public embeds. Starting either online music or ambient sound pauses the other. The shortcut editor can switch and save named presets directly.

Color Master is one clip-able adjustment layer. Properties shows white balance, vibrance, hue/saturation and brightness/contrast controls and a reset button. Patchy saves the combined RGB transform in a PSD Color Lookup adjustment and restores its editable controls when reopened.

On a vector shape, Properties offers solid fill stacks, stroke opacity and alignment, dash and join settings, and separate live rectangle radii. Double-click its thumbnail to choose a fill color, or Shift-double-click for the stroke. I picks a fill from the canvas and Shift+I targets the stroke.

The Studio toolbar preview shows two JPEG compression icons side by side. Both open Create JPEG Compressed Copy.

F12 writes an image to the desktop’s PS导出 folder. F10 writes a dated PSD archive as well and closes the document after both files succeed. The export preview lifts 5% from the visible image before flying directly to its card at the top right of the application window, including at custom interface scales. F10 lifts two stacked copies and sends them together to the left PSD thumbnail and the right export receipt. On macOS both flights use native Core Animation. A brief burst at the center of the canvas plays after both copies land and the saved document then closes. The receipt names each file and links to its folder.

The Crop toolbar checkmark finishes the crop and returns to Move. Finishing the original frame leaves the image dimensions and undo history intact.

Filter > Percentage Quality Copy (Shift+F11) stamps the visible canvas into an aligned top layer at 60%, 40%, 30%, or 10% JPEG quality. Its editable mask comes from the current selection, including partial coverage. The dialog remembers the last successful quality.

The welcome screen links to the fork and shows the number of entries in the [Studio feature inventory](studio-feature-inventory.md). Preferences > Scratch disk selects storage for temporary encoding, scans, external smart-object editing and recovery copies. Undo history uses RAM.

On Mac, the pencil beside each document tab title starts Name from image for that tab. The suggestion appears in the rename dialog for review before the name changes.

The editor toolbar opens a floating OCR results window. Edit the copied text and leave the field or press Ctrl+Enter (Command+Return on Mac) to copy the revised text. Recognized words fade in at their final positions. Both phrase shelves confirm copies at the top of the OCR window. The contextual toolbar can be dragged by either end. OneStep restores its last open or closed state. In Actions, rename a row in place or right-click its swatch to change the label color. Action Options displays all label colors in one row. The status bar uses system fixed-width digits for timing and resource readings. Click a line to copy it or right-click to split it into selectable words. The two watermark controls show or hide a proof overlay and open its template settings. Export Preview can create a raster-only PDF copy without document metadata. Built-in proof templates can switch between Simplified Chinese and English. OneStep offers large and compact single-column previews and a large two-column layout. The two-column layout keeps the large card sizes and reads left to right. A PSD and its sole open Smart Object PSB child share a row, with the PSD on the left; families with multiple children keep the usual order. Filenames use one line, show the full name on hover, and open the rename editor on double-click. The large layouts give portrait documents more preview height. The Image Size dialog can set print resolution to 300 PPI in one click while keeping the original pixel dimensions. The theme switch has an adjacent shortcut to interface settings.

Desktop interface scale defaults to 100%. On Mac the Home scale control, title bar percentage and configurable increase/decrease shortcuts share the interface scale. Type a percentage on Home or use its minus and plus buttons. Scroll over a numeric field for fine adjustment. With Shift held, the first three wheel notches move five steps each, then ten steps per notch until the direction changes or scrolling pauses. Home folder settings select the archive root and the image export folder independently.

- **Patchy Pro 组件与 OneStep** — 多选图层后可在右键菜单创建组件。实例可推回修改、恢复母版、定位母版和解除关联。OneStep 在一个外框内展示源工程和它打开的全部智能对象。

The Character panel supports per-run baseline shift in points. The canvas AI assistant can send the current composite to the configured vision model for a photo critique and an animated ten-point score. The canvas prompt accepts pasted references and voice transcription before manual submission. The floating assistant opens below its canvas button and stays within the current screen. It follows the English or Chinese interface. The settings gear opens the selected chat account in the API accounts workbench, where chat and image models have separate tabs. Preferences and the assistant share model settings for analysis and image tools. Results show elapsed time, reported tokens and estimated CNY cost when rates are available.

OneStep reserves space beside the document ruler. The color picker supports repeated screen samples until dismissed. Floating pickers can be moved from their title or blank areas. File rename has a reset action, new layer styles expand their effect rows, and Escape keeps selected layers. Shift constrains Selection Brush strokes and the Paint Bucket can fill several separate selected areas in one click. Tool group menus align shortcuts and names in separate columns.

Studio offers six workspace presets in Preferences and the Window menu. Backup and Migration exports selected groups of settings to a portable backup and restores those groups at the next launch.

- The image studio's API accounts workbench places account selection, credential editing, and official provider resources in three columns, with shared entry points from AI Image Tools and Poker Dealer.
- Poker Dealer's Card themes menu previews local folders and ZIP packs or downloads a pack from an HTTPS link you supply. Replace card face lists only artwork for the selected model and applies it to that card after confirmation. Supplemental assets lists the official pack as a selectable link and keeps manual HTTPS entry; a download still asks for confirmation and validates the ZIP before importing.
- A single click on a reference thumbnail in AI Image Tools or Poker Dealer opens an enlarged preview at the image's own proportions with transparent areas kept. Space or Esc closes it, and the × on a thumbnail still only removes that reference.
- Model avatars show each product's own icon. The character portraits return once a supplemental artwork pack is imported.
- AI Studio can save a selected result as a new PNG alongside its local reference file. Its idle preview rotates two portraits, starts with either portrait at random, and fills the available area. The preview switches artwork once a minute. Prompt library entries open in a third menu and append the complete phrase when selected.

Pinned references reuse their display image while moving. Click the red pin or right-click the photo to lift the pin and send the sheet drifting away. Dragging the pin moves the reference.
