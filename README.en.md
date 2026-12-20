# Patchy Station

Patchy Super is now Patchy Station, with a yellow glass P icon, draggable panel groups and direct tab docking.

<img src="packaging/branding/patchy-pro.png" alt="Patchy Station" width="112" align="right">

[中文](README.md) · [Downloads](https://github.com/cybershenyi/Patchy-Station/releases) · [1.57.98 release notes](docs/releases/studio-v1.57.98-en.md)

**Patchy Station is an open-source PSD editor for macOS and Windows. I maintain it independently as a fork of Seth A. Robinson’s Patchy.**

The Mac build requires Apple silicon and macOS 12 or later. Local AI segmentation requires macOS 14 or later.

**Smart Filters on groups** apply to the group as you edit its layers in an 8-bit RGB document. Hold Option or Alt and drag a filter or an entire stack to copy it to a group. Reopen the PSD in Patchy Station to keep editing the filters.

**Smart Filters on pixel layers** let you paint directly on an 8-bit RGB layer while the effects update. Toggle individual filters, edit their settings and reopen the PSD in Patchy Station to continue editing.

I've made **dozens of improvements** to the original. Some fix things that used to drive me up the wall. Others are there for the sheer pleasure of using them. Many changes are small details. OneStep, Big Bang, Poker Dealer, and Pin draw inspiration from Smartisan Technology’s SmartisanOS.

- 📐 **Auto layout** — Select layers, groups or smart objects and press **Shift+A** to create a row or column. Drag to reorder, use the arrow keys or change the layer order. For a responsive button, select a point text label and its rounded rectangle together. Change “Save” to “Save to device” and watch the button grow as you type, keeping its padding.
- 🃏 **Poker Dealer** — Bring your own API keys, make one selection, and write one prompt. Deal it to several AI models at once and compare their images side by side. Zoom in on a favorite, then use Deep Blend to work it back into the original, or open it as a new document.
- 💥 **Big Bang** — Pick text right off the canvas. Click a word to copy it, turn it into an editable text layer, or save a phrase you know you'll need again.
- 👣 **OneStep**: Open several PSDs, then drag a layer onto the target document’s thumbnail in the sidebar. Right-click a thumbnail to switch to a single row along the bottom.
- 🎨 **Color, type, and properties** — I borrowed a few interactions I love from Figma. Sample several colors in a row, hover over a font to see it on the canvas, or stack fills and strokes on a single shape.
- ⚡ **Quick Export** — Hit F10 to file the layered PSD under today's date, then F12 to export. A thumbnail pops up in the corner. Click it for a closer look or drag it straight into a chat.

That's just a handful of them. After working on tens of thousands of PSDs, I remember every button I had to click again, every window I had to switch back to, and every time I thought, “Why am I still doing this part by hand?” 😭 I hope a few of these changes fix something that's been bugging you too, and a few more make you go, “Damn, that felt good.” 😁

Thanks to the open-source community. And to Luo Yonghao's underpants.

## StationBench · PSD timings on macOS

Apple M1 Pro · 16 GB · macOS 15.8.1 · Dolomiti 1.0 (4000 × 3000). Median milliseconds over five rounds with rotating application order. Lower is faster.

| Operation | Patchy Station 1.57.98 | PhotoCraft Station 0.3.0 | Patchy 1.57 | PhotoCraft 0.24.6 | Adobe Photoshop 27.5.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Open PSD | 846.0 | 470.7 | 2028.0 | 637.0 | 295.0 |
| Resize to 75% | 1603.0 | 907.7 | 1228.0 | 455.9 | 351.0 |
| Save layered PSD | 518.0 | 733.8 | 492.0 | 1385.1 | 1074.0 |
| Flatten | 264.0 | 141.6 | 261.0 | 144.2 | 9.0 |
| Gaussian blur (8 px) | 290.0 | 150.5 | 276.0 | 120.2 | 30.0 |
| Export PNG | 1529.0 | 234.3 | 1494.0 | 227.7 | 605.0 |

Measured on 2026-12-21 with the five-app development build of StationBench. Photoshop 27.5.0 was the installed version. Launch and validation are excluded. Each step uses the preceding output. Automation overhead, caches, layer handling and encoding vary. Output checks do not establish pixel equivalence. [Five rounds of raw timings](https://github.com/cybershenyi/StationBench/blob/main/results/dolomiti-m1-pro-20261221.json)

## Editable perspective type

Fit a title to a tilted sign. Select a single type layer, press `⌘T`, hold `⌘` and drag the corners. Press Return. The layer keeps its **T** icon, so you can rewrite the title or press `⌘T` again to refine the same corners.

In 8-bit RGB documents, stack Ripple and Gaussian Blur directly on the text. Change the wording and the effects follow. Save the PSD and reopen it in Patchy Station to edit the text, perspective and filter settings again.

Right-click a type layer and choose Edit Type Transform Frame to position the orange frame without moving the text. Press Enter to use it for perspective edits. Select type layers with matching corners to adjust their perspective together. Choose Strong Plus for heavier type edges. Convert a single-type Smart Object back to layers to keep supported filters editable. You can also resize the image or extend the canvas while keeping supported Smart Filters and masks editable.

## 🏠 Welcome screen

- **🗂️ Find projects and templates.** Pin folders you use often, browse their subfolders by thumbnail, or open a PSD or PSB from today's archive. Each section remembers where you were and how large you like your thumbnails.
- **⚙️ Set up your workspace.** The optional first-run guide helps you choose where to archive PSDs and export finished images, adjust the UI scale, and find your keyboard shortcuts. You can skip it and start editing right away.
- **🔎 Explore features up close.** Browse update screenshots by feature, open one, then scroll to zoom and drag to pan.

You can also check how much space the scratch disk is using and how much is free.

## Since 1.48.70

The cumulative update adds effect and Smart Filter reordering and actions, OneStep pane assignment, shared typography spacing controls, and local editing history. See the release notes above for details.

The Properties panel brings together fills, strokes, corner radii and typography, drawing on Figma’s Inspect and Properties panels.

## Quick export

![Quick export animation showing the image moving from the canvas into a floating preview](docs/images/studio-overview/quick-export.gif)

## AI image tools and Poker Dealer

![Patchy Station 1.49.72: Image Studio’s blank preview and the new Poker Dealer cards side by side](docs/images/studio-overview/image-studio-and-dealer-14972.webp)

Make a canvas selection, open Poker Dealer and configure your image accounts. Add references and a prompt, flip the cards you want to use, then deal. Each selected model returns its results to separate layers. API charges are handled by your chosen provider.

Choose one to eight seats at the top of Poker Dealer. Hold and drag a card to move its seat. Its context menu lets you switch artwork or use a different model. The model name opens the available versions for the current account.

Poker Dealer uses the same default cards in every theme. You can customize or reset each card independently.


## 💥 Big Bang and Ultimate Big Bang (Beta)

Open the purple icon in the top toolbar. Select just the region you want to edit, or leave the canvas unselected to scan the entire image. Check the suggestions and create editable layers together. A group color overlay makes alignment easier to judge. Review mixed Chinese and Latin text before saving a calibration sample locally.

### Editing in 1.53.88

- Open Poker Dealer from the playing-card icon in the top toolbar.
- Restore missing details with the channel cutout brush. Pan with the middle mouse button or Space and left drag.
- Layer masks use black and white. Press X to swap them. Return to layer pixels to restore both colors.
- F12 favors PNG for PNGs, PSBs and embedded documents. A checkerboard in the floating preview indicates transparency.

- **Big Bang** recognizes text in the selection or, if none is active, across the canvas. Click a word to copy it, drag across several words, or split a word into individual characters.
- **Ultimate Big Bang (Beta)** inspects editable text layers. Compare them with the original, adjust spacing and baseline shifts by run, and save checked samples locally. Preview linked replacements and undo them together. For screenshots, choose **Analysis → Recognize text on canvas** and double-click an underlined passage to edit it in place.

## Other editor features

**Small SimSun numerals** retain their strokes at sizes around 16 px on macOS in regular and faux bold. Windows-style No Anti-Alias also trims some single-pixel stroke tips in Chinese glyphs.

![SimSun 0–9 without anti-aliasing, before and after in regular and faux bold](docs/releases/images/studio65-simsun.png)

**Soft Round brush** dabs are calibrated against an 800 px Photoshop reference, with less work per continuous stroke. Hardness is 0–100%. Very large brushes can still stutter during long strokes. This release does not close the remaining performance gap with Photoshop.

- **🏷️ Automatic file naming (macOS).** Drag an image with a random-looking filename into the editor as a new document. Patchy Station reads the title and keywords on your Mac and suggests a name beside the document tab. Choose **Rename** to update both the tab and the file on disk, keeping its folder and extension. Choose **Ignore** or let the suggestion fade to keep the original name.

- **Batch document naming (macOS).** With several images open, right-click a document tab to generate names from the contents of each canvas. Edit the suggestions row by row and apply just the ones you select.
- **🗂️ Organize layers with AI.** Open the tool beside the layer locks to preview suggested names and groups of adjacent layers. Apply the changes together, or undo the whole operation in one step.
- 🔎 **Find fonts by association.** Search installed fonts by brand, app name, or nickname. Type “米” to find MiSans or “华为” to find HarmonyOS Sans. Add your own keywords in Font preferences alongside the built-in associations. You can also pick a font again from the recent fonts list. I’ll leave the other keywords for you to discover 😁
- **🖋️ One-click channel cutout.** A photographed signature or handwritten note usually arrives with the paper's grain and shadows attached. Click the cutout button in the layer lock row (the same button, icon only, also sits right of the watermark settings in the options bar): pick the channel where the ink reads clearest, press the paper down and lift the ink with two sliders, fill the result with red or pure black if you like, then output it as a new layer or a selection. The whole job stays in one panel, with no trips back to the Channels dock.
- **Keep AI alternatives in one layer.** Switch between generated images in place. Save the project and you can keep comparing those versions the next time you open it.
- **Track PSD editing time across sessions.** Reopen a PSD to pick up its timer. Check your current session, the previous session, or the total time spent editing.
- **Canvas AI Assistant.** Open the assistant in the upper-right corner of the canvas and choose Photo Critique. With an image-capable model and your own API key, you can get a score from 1 to 10 and shooting suggestions for the whole photo or a selection.

- **Selection toolbar.** Make a selection to access AI fill, AI removal, and content-aware fill. Drag the toolbar where you need it or pin it in place.
- **Text toolbar.** Select a text layer with the Type tool to adjust its font, size, color, and alignment on the canvas. You can drag or pin this toolbar too.
- **Ambient sound and online music.** Open either from the bottom bar. Mix up to three ambient sounds and adjust each volume independently.

See the [source license](LICENSE) and [third-party notices](NOTICE-THIRD-PARTY.md).

## All 100 improvements (Counted by AI)

<details>
<summary><strong>Workspace and files</strong> · 1–15</summary>

1. Record and replay editing actions and assign keyboard shortcuts.
2. Back up and restore workspaces, shortcuts, actions and tool settings by category.
3. Save separate workspace layouts for photography, painting and other tasks.
4. Populate export metadata from a camera model.
5. Choose the output color space and embed its ICC profile.
6. Switch between Photoshop-style and Figma-style property inspectors.
7. Resize and collapse the two right-hand dock columns independently.
8. Visit the welcome screen and return to the active editing session.
9. Pin folders, filter cards, switch views and browse subfolders on the welcome screen.
10. See today’s archived PSD and PSB files on the welcome screen.
11. Set thumbnail size and panel height independently for each browser.
12. Monitor process CPU and memory usage in the status bar.
13. Switch macOS appearance from the title bar.
14. Name Mac documents from titles and keywords found in an image.
15. Choose a disk for scratch files and recovery copies.

</details>

<details>
<summary><strong>Type, selections and layers</strong> · 16–30</summary>

16. Synchronize automatic width, automatic height and fixed text dimensions across panels.
17. Search fonts from the Character panel and pick from recent families.
18. Update duplicated text-layer names when their contents change.
19. Sample canvas color directly into selected text.
20. Copy a text color’s hex value from Properties.
21. Adjust paragraph alignment, indents and spacing in the inspector.
22. Control Chinese line-breaking rules, punctuation compression and hanging punctuation.
23. Adjust spacing between Chinese text and Latin characters or digits relative to type size.
24. Paint directly to add to or subtract from a selection.
25. Copy a layer as SVG for use in another design tool.
26. Create a JPEG-compressed copy inside a selection with an editable mask.
27. Manage stacked shape fills, stroke styles and individual corner radii in Properties.
28. Sample a shape’s fill or stroke color from the canvas.
29. Combine four groups of grading controls in one clippable Color Master adjustment layer.
30. Click the layout button at the top right of OneStep to cycle through large and small single-column thumbnails and a two-column grid. OneStep remembers your choice.

</details>

<details>
<summary><strong>AI image tools</strong> · 31–43</summary>

31. Use a local illustration for any Dealer seat or switch a relay card to another character.
32. Queue batches across image models, preview with Space and name PNGs using the model and prompt.
33. Open official provider resources, including Grok and MiniMax, from the API console.
34. Dock AI image tools in the editor sidebar.
35. Move or pin the AI shortcut bar beside a canvas selection.
36. Preview the bitmap selection included in an AI request.
37. Send the selection alone or include surrounding pixels as reference.
38. Register a local edit against shared image details to correct its scale and position.
39. Keep alternative results in one layer and switch between them after saving.
40. Generate images with Volcengine Ark Seedream.
41. Connect a custom OpenAI Images-compatible service.
42. Inspect the last job’s status, duration, model and image dimensions.
43. View provider rates and estimated charges based on request usage.

</details>

<details>
<summary><strong>Export</strong> · 44–47</summary>

44. Quick-export in the source image format with F12 and number colliding filenames.
45. Use F10 to archive the PSD by date, export the image and close the document.
46. Share a default export metadata policy between Preview and Quick Export.
47. Open the destination folder from the export receipt and hear completion feedback.

</details>

<details>
<summary><strong>Prepress, proofing and sampling</strong> · 48–62</summary>

48. Set print resolution to 300 ppi while preserving pixel dimensions.
49. Toggle between source and output in the single-image export preview.
50. Preview a review watermark on the canvas and apply it to exported images.
51. Import or save reusable watermark templates.
52. Recognize, split and copy text in a movable OCR window.
53. Deal one input to multiple models, set counts per seat, inspect results and resubmit a seat independently.
54. Paint the sampling area for content-aware fill and preview before applying.
55. Inspect file size, scratch usage and available storage in the status bar.
56. Choose separate directories for dated PSD archives and image exports.
57. Adjust macOS interface scaling from Home, the title bar or a custom shortcut.
58. Drag across multiple OCR word blocks and copy them together.
59. Place a two-line teaching annotation in a chosen photo corner.
60. Select or layer ink colors for a review watermark.
61. Use the visible composite as temporary fill input for a selection on a non-bitmap layer.
62. Fine-tune focused numeric fields with the wheel and hold Shift for larger steps.

</details>

<details>
<summary><strong>Models, layers and shapes</strong> · 63–78</summary>

63. Compare model results side by side and enlarge individual thumbnails.
64. Drag the actual exported file from its F12 receipt.
65. Copy layers in place to several open projects in one operation.
66. Choose among three surrounding-context ranges for AI removal.
67. Change font, size, color and alignment in the floating canvas text panel.
68. Open the written image from its export receipt and zoom in to inspect it.
69. Run selection tasks concurrently and retain each selection, prompt and result history for resubmission.
70. Restore a task’s selection from its thumbnail or remove the task and its generated layers together.
71. Store the Doubao service key separately in macOS Keychain.
72. Apply four Boolean operations from Tool Options or Shape Properties.
73. Cancel a single Dealer job or cancel all jobs.
74. Configure the countdown before sending AI requests.
75. Stack stroke colors on a shape and independently toggle, remove or adjust their opacity.
76. Sample a canvas color while the HSB picker for a shape fill or stroke remains open.
77. Choose a warp preset and move mesh intersections on a grid of specified dimensions.
78. Expand AI edit selections, compare each model’s context and insert multiple results together.

</details>

<details>
<summary><strong>AI-assisted editing and typography</strong> · 79–90</summary>

79. Paste the same text into multiple text layers while preserving manually assigned names.
80. Restrict path picking to the current layer or select paths across layers.
81. Set a shared delivery folder in Export Preview and drag the finished file after F10 closes the document.
82. Mix solid, gradient and image fills or strokes, with six editable metallic gradients and adjustable image framing and tone.
83. Use Ultimate Big Bang to detect editable text and recreate it as a positioned text layer.
84. Configure independently named accounts for one image service and deal to each account.
85. Generate from prompts and references in AI Studio, then export or insert into a document.
86. Describe a canvas edit with text, voice or a screenshot and review the proposed changes.
87. Ask the canvas assistant to analyze fonts and text areas.
88. Get a photographic critique with a score, strengths and shooting suggestions.
89. Adjust the baseline of selected characters.
90. Find installed fonts using built-in or custom keyword associations.

</details>

<details>
<summary><strong>Editing and media</strong> · 91–100</summary>

91. Reopen a rotated layer with its transform handles aligned to the layer’s angle.
92. Track editing time for a PSD across current and previous sessions.
93. Mix three ambient sounds and play online audio from the status bar.
94. Apply Ripple or Directional Jitter to a Smart Object and double-click to adjust its settings later.
95. Assign reusable custom colors to layers.
96. Inspect duration and seek within the Mac online music player.
97. Set and remember an independent online music volume on Mac.
98. Generate names for open Mac documents from their contents, edit the proposals and apply them together.
99. Preview content-based layer naming and grouping and undo the change in one step.
100. Resume the last online radio station, track and position on Mac.

</details>
