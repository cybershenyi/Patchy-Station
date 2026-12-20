# Patchy Station 1.50.80

> Local trial build for Apple silicon Mac and 64-bit Windows. A maintenance release based on 1.49.79, carrying forward the 1.50 interface and feature improvements.

## What's new

- **Release notes in the update prompt.** When a new version is available, the update dialog now shows that version's release notes inline, with a link to the full release history.
- **Color picker and themes.** The color picker is easier to read in the dark theme, and switching themes updates the interface more completely.
- **Review watermark in more languages.** The watermark interface is translated into more languages, with a preview before you export.
- **One-step image adjustments.** Invert, Auto Tone, Auto Contrast, Auto Color and Auto All in Image > Adjustments apply immediately, without opening a dialog.

## Known issue

- **Text alignment can occasionally misbehave.** Re-editing a text layer imported from a PSD — especially centered or right-aligned long numbers or text — may shift the layer's position, and the alignment button may jump between center and right on its own. This is not fixed in this release and is under investigation. If you run into it, clicking the alignment button again is a temporary workaround.

Builds: `Patchy-Super-1.50.80-macOS-arm64.dmg` for Apple silicon Mac and `Patchy-Super-1.50.80-windows-x64-local-trial.zip` for 64-bit Windows. Checksums are in `SHA256SUMS-1.50.80.txt`.
