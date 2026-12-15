<div align="center">

<img src="packaging/branding/patchy-pro.png" alt="Patchy Super" width="94">

# Patchy Super

</div>

**Patchy Super 是基于 Seth A. Robinson 的 Patchy 深度改进的开源 PSD 图像编辑器，由我独立维护，适用于 macOS 和 Windows。**

我在 Patchy 原版基础上做了 **数十项改进**，解决了不少修图时反复碰到的痛点，也加了不少我自己用着特别爽的功能。很多优化藏在操作细节里，有些功能则有了它的名字，比如「发牌手」「大爆炸」和 OneStep（没错，大量灵感来源于SmartisanOS）。

<div align="center">

[![正式版](https://img.shields.io/badge/release-v1.54.90-208442)](https://github.com/cybershenyi/Patchy-Super/releases/tag/studio-v1.54.90) [![平台](https://img.shields.io/badge/platform-macOS%20%C2%B7%20Windows-626d78)](#下载安装) [![许可证](https://img.shields.io/badge/license-MIT-1976b9)](LICENSE)

[亮点](#亮点) · [兼容性](#兼容性) · [下载安装](#下载安装) · [常见问题](#常见问题) · [项目来源](#项目来源) · [English](README.en.md)

</div>

## 文字贴合透视后，照样能改字

**1.54.91.002 Mac 测试版**

给斜拍的店招换个标题，四角刚对好，又要改文案？现在可以直接改，省去转智能对象、打开内嵌文档再保存的步骤。

- **拉好透视，保留文字层。** 选中一个文字图层，按 `⌘T`，按住 `⌘` 拖动角点，回车确认。图层还是 **T**，可以继续改字。想微调角度，再按 `⌘T`，从上次的四角接着调。
- **让滤镜跟着文字走。** 在 8 位 RGB 文档里，试着给标题叠加「波纹」和「高斯模糊」，再把标题换成另一句话。效果会套用到新文字上，双击滤镜还能改参数。透视和滤镜可以一起用，保存 PSD 后用 Patchy Super 重开，仍能继续编辑。
- **改尺寸也能留住智能滤镜。** 横版海报要改成竖版？扩展画布或调整图像大小时，支持的智能滤镜和蒙版会一起保留，之后还能回头调效果。

## 亮点

- **自动布局**　选中文字和圆角矩形，按 <kbd>Shift+A</kbd>。把「发送」改成「发送验证码」，按钮跟着变宽，两边留白不变。多选几个图层，还可以一键排成一行或一列。文字排版、形状属性、拾色器和组件也融入了许多 Figma 式的操作。
- **OneStep**　同时开着十几个 PSD，想借用另一张图里的图层？把它拖到侧栏的目标缩略图上就行。
- **发牌手**　圈一次选区，写一次提示词，让多个 AI 模型同时出图。把结果并排放大，选出满意的一张。配合图像融合，大多数返回的图片都能自然融入原图，省去手动擦蒙版的步骤。
- **大爆炸**　截图上的一串文字不用重新敲。识别后点选复制，常用短语还可以存起来。
- **归档与导出**　按 <kbd>F10</kbd>，按日期归档分层 PSD、导出成品并关闭文档。还要继续修改？按 <kbd>F12</kbd> 只导出成品，从右上角把文件拖进聊天窗口。

<details>
<summary>看看发牌手和 AI 创作台</summary>

![AI 创作台与发牌手](docs/images/studio-overview/image-studio-and-dealer-14972.webp)

早期版本界面示例，卡面和控件以当前版本为准。

</details>

[完整功能清单](docs/studio-feature-inventory.md) · [历次更新](https://github.com/cybershenyi/Patchy-Super/releases)

## 兼容性

✅ 支持　🟡 有限制

| 状态 | 项目 | 说明 |
| :--: | :-- | :-- |
| ✅ | macOS | 支持 Apple 芯片的 Mac，安装包已签名并通过 Apple 公证。 |
| ✅ | Windows | 支持 x64 架构，解压后即可运行。 |
| ✅ | PSD 互通 | 与 Photoshop 的常用 PSD 工作流程高度兼容，文字、图层蒙版和智能对象可保留在原有图层中继续编辑。 |
| 🟡 | 超大画笔 | 使用超大尺寸画笔时，笔触跟随速度仍不及 Photoshop。 |

## 下载安装

在 [1.54.90 正式版](https://github.com/cybershenyi/Patchy-Super/releases/tag/studio-v1.54.90) 页面展开 **Assets**，按电脑类型选择安装包。

- **Mac（Apple 芯片）**　下载 DMG，打开后将 Patchy Super 拖入「应用程序」。该正式版已签名并通过 Apple 公证。
- **Windows（x64）**　下载 ZIP，完整解压到本地文件夹，运行 <kbd>patchy.exe</kbd>。

首次启动时，建议把「每日 PSD 归档」和「成品导出」设成两个文件夹。以后找源文件按日期翻，交付时直接去成品目录。

## 常见问题

<details>
<summary>不用 AI，也能正常修图吗？</summary>

可以。打开 PSD、编辑图层、排版、使用本地滤镜和导出图片都不需要 API 密钥。

</details>

<details>
<summary>我只想导出某个图层，怎么做？</summary>

在图层面板右键点击目标图层，直接选「快速导出为 PNG」。整张图快速导出用 <kbd>F12</kbd>。

</details>

<details>
<summary>原图是 JPG，存成 PSD 后再打开，还能导出 JPG 吗？</summary>

可以。导入图片时，底层名称会保留原文件后缀。快速导出时会参考这个信息。旧 PSD 如果缺少来源信息，建议手动确认格式。

</details>

<details>
<summary>使用发牌手时，图片会发到哪里？</summary>

使用前需配置服务账号和 API 密钥。提交任务时，相关图像和提示词会发给你选中的服务商。多选模型前，先确认素材可以外发，并留意各家的计费方式。

</details>

## 项目来源

希望大家能看到我对 Patchy Super 的热爱。

这些痛点优化和爽点功能融入，都是我在接单 P 图几年来，接了无数单子，见过形形色色的需求，做了几万个 PSD 文件后总结出来的痛点中的痛点。不是这几天一拍脑袋想出来的。

我已经把 Patchy Super 当成主力工具来日常使用，接下来我会持续迭代更新，直到我退休～

这个分支由我独立维护，基于 Seth A. Robinson 的 [Patchy](https://github.com/SethRobinson/Patchy)。OneStep、大爆炸的灵感来自 SmartisanOS，自动布局参考了 Figma。感谢原作者和所有开源贡献者。

你修图时，哪一步最想省掉？欢迎从软件的欢迎页进入 Telegram 群留言，带上操作步骤和系统版本，方便我复现。

[MIT 许可证](LICENSE) · [第三方组件声明](NOTICE-THIRD-PARTY.md) · [回到顶部](#patchy-super)
