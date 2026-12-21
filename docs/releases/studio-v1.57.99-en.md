# Patchy Station 1.57.99 — A New Brush System, Metal GPU Acceleration, Photoshop Action Support, and Dozens of Everyday Workflow Improvements

This release focuses on the things you do over and over while editing. Soft brushes have a gentler falloff, and panning a large image takes fewer full-screen redraws. Open dozens of PDF pages and you can still shrink the window and read the page numbers under the thumbnails. When you’re ready to export, set the filename and folder right in the preview.

## A redesigned brush panel

- The new panel takes inspiration from PhotoCraft Station, Patchy Station’s sister project. Right-click to browse **38 presets** across four groups — General Brushes, Dry Media Brushes, Wet Media Brushes, and Special Effects Brushes. Search presets, preview strokes, or keep using your existing tips and imported ABR brushes.
- Drag the arrow on the dial to change the angle, or drag the dots to adjust roundness. You can also edit size, hardness, and spacing directly. Move the panel beside the area you’re working on and right-click again to close it.
- Try two new soft round brushes. At 0% hardness and 100% flow, **Extra Soft Round** keeps coverage even when you turn or double back within a stroke. Lift and paint again to build up color. **Soft Round (PCS)** lays down overlapping dabs at regular intervals. Switching between the two preserves your brush diameter.
- At 0% smoothing, strokes follow the latest pointer position. The brush cursor now follows the same sizing rules on layers and masks, fixing an oversized ring on masks. Masks also support sampled tips and dynamic brushes.

## Large images and high-resolution displays on macOS

- **Metal acceleration is on by default** on Macs with unified memory. Eligible large soft round strokes use the GPU on standard 8-bit RGB/RGBA layers and layer masks. Complex brushes and layer combinations still use the CPU as needed.
- When you pan a standard canvas with the middle mouse button or the Hand tool, Patchy Station reuses the rendered image to reduce full redraws on high-resolution displays. The view refreshes at full precision when you release the button.
- Local previews update more efficiently during continuous mask painting. OneStep thumbnails and the canvas AI assistant also recalculate the entire image less often.

## Bring your Photoshop actions and shortcuts with you

- **Drop an `.atn` file onto the Actions panel** to import it. Unsupported steps are flagged, and the full action is checked before playback so you can spot problems before any steps run.
- **Drop a `.kys` file anywhere in the main window** to apply matching shortcuts without a confirmation dialog. You can also import a shortcut set from the welcome screen’s shortcuts menu.
- Select nonadjacent actions across multiple sets. Use the trash button, context menu, or Delete key to remove them with a single confirmation. Other actions and sets stay in place.

> Some Photoshop-specific commands are still unsupported. Try imported actions on a copy of your document first.

## Multipage PDFs and OneStep

- Opening many PDF pages no longer forces the main window to grow wider or prevents you from making it narrower. Document tabs scroll horizontally when they run out of space.
- **Page numbers are now editable** in filenames when you rename a page, save a copy, or export. The original PDF stays untouched. On Mac, OCR filename suggestions run only when you click **Name from image**.
- **Dock OneStep on the right**, next to the Layers panel, for a shorter drag between documents. Long filenames now shorten in the middle so the beginning and the page or sequence number stay visible.
- The view button cycles through three layouts when docked on either side and two when docked at the bottom. Changing thumbnail size leaves the panel where you put it.
- **Select All** in **Copy to other documents** selects every document except the source. Uncheck any pages you want to skip, then copy the layers to the same position on all remaining pages.
- Fixed a Mac issue that turned some text into outlines during editable PDF export. You can now search and copy text from eligible text layers in the exported PDF.

## Fewer steps to export

- **Export Preview** opens in the center of the main window. The filename and destination stay visible below the settings. Patchy Station remembers the folder and starts each export with the current document’s name.
- Export directly to the selected folder. The extension follows the chosen format, and duplicate filenames get a number automatically. Manual exports and F12 Quick Export can use separate folders.
- Export notifications stay clear of document tabs. On Mac, the drag area on the exported image card now lines up at different interface scales. Updated focus handling helps keep the receiving app visible when you drag a file into it.

## One-click redaction and pinned references

- Make a selection and click the **purple ghost** in the toolbar to apply your last settings on a separate layer. Right-click to choose from **nine styles** — Gaussian blur, mosaic, frosted glass, scribbles, polka dots, solid color, and three stickers featuring a smile, sunglasses, or a cat.
- Adjust the blur radius, mosaic block size, grain, sticker size, and colors. For sensitive information, use an opaque solid fill and inspect the final exported image.
- The new button in the upper-left corner of a pinned reference rotates it **90° clockwise** with each click. Watermark controls now sit just to the left of F10.

## More editing improvements

- Color Lookup adds **18 built-in LUTs**, including warm, cool, black-and-white, faded, and day-for-night looks.
- Flip the view horizontally or vertically to check your composition without changing the image pixels.
- The font list now groups fonts by language. The Layers panel can filter for clipped layers.
- Snapping guides appear as you draw shapes or adjust line endpoints. After you Option-drag or Alt-drag to duplicate a layer, a single Undo reverses both the copy and the move.
- The welcome screen no longer reserves an empty OneStep column when no documents are open. The right scrollbar appears only when needed, and recent files and pinned folders still scroll independently. The Mac app icon has also been resized in the Dock.
- Open What’s New from the welcome screen and scroll through earlier releases. The Character panel now puts left, center and right alignment beside the three text sizing modes. Justification remains in Paragraph.

---

It just hit me as I was writing this. Patchy Station is already on its 99th release. The softness of a brush edge, whether a chat window stays visible when you drag a finished image into it… these are tiny moments in a day’s work, and I’ve gone back to them more times than I can count. I’ve poured so much of myself into this project. Getting here hasn’t been easy…
