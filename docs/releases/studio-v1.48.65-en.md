# Patchy Pro 1.48.65

<!-- date: 2026-12-08 -->

## Soft Round brush

Recalibrated single dabs against an 800 px Photoshop reference and reduced work during continuous painting. Hardness now runs from 0% (softest) to 100% (hard edge). Very large brushes can still stutter during long strokes. Closing the performance gap with Photoshop remains open.

![Soft Round · Single-dab comparison with Photoshop](images/studio65-soft-round.png "Soft Round · Single-dab comparison with Photoshop")

## Small SimSun text

Fixed broken strokes in small SimSun numerals at sizes around 16 px on macOS, in regular and faux bold. Windows-style No Anti-Alias also trims some single-pixel stroke tips in Chinese glyphs and can be saved with the PSD.

![SimSun 0–9 without anti-aliasing, before and after in regular and faux bold](images/studio65-simsun.png)

## Workspace

- Aligned point-text editing bounds and standardized selected control colors across the type and AI panels.
- Drag color pickers from their title or blank areas. Restore the original name from the rename field. Applying a layer style expands its effects. Pressing Escape keeps the active layer selected. Double-click text with Move to edit it. Clicking one selected island fills every disjoint selected region. Double-clicking inside a text transform or on its handle confirms it. Big Bang lets you edit copied text and avoids dock layout work while its window moves. Shift-click connects Selection Brush endpoints at any angle, and Delete removes the bitmap layer when no pixel selection is active.
- AI Assistant grows with the prompt. Floating type controls and the Assistant settings gear highlight on hover.
- OneStep displays its full title and restores the close button at the bottom. Refined floating-window dragging and Dealer borders.
- Stroke stays visible at 0 px. Boolean buttons are closer together, and selected icons use white on blue in the light theme.
- The save confirmation groups file actions above the three close choices.
- Moved Solid Color to the bottom of the Layers adjustment menu and MediaStorm ambience to Online Music.

![OneStep · Single-column thumbnails](images/studio65-onestep.png "OneStep · Single-column thumbnails")
