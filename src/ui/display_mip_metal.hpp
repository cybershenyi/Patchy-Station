#pragma once
#include <QImage>
#include <span>
#include <array>
#include "ui/stroke_pixel_map.hpp"
#include <optional>
#include <vector>
#include <memory>

namespace patchy { class Document; }

namespace patchy::ui {
void warm_metal_paint(int diameter);
void reset_metal_paint();
struct PaintTile {
  int x, y;
  StrokePixelMap<float>::TileEntries state;
};
// Pointers refer to the top-left pixel of box. Publish only completed commands.
bool metal_paint_segment(std::span<const PaintTile> tiles, uchar* pixels, size_t stride,
                         const uchar* original, size_t original_stride, int channels,
                         QRect box, QPointF from, QPointF to, int radius,
                         std::array<uchar,4> color, bool skip_back, QRect& dirty, const void* owner, bool spaced);
// Only publish completed dabs. A false return leaves the CPU path authoritative.
bool metal_soft_dab(StrokePixelMap<float>& caps, uchar* pixels, size_t stride,
                    QRect box, QPointF center, int radius, float opacity, float flow,
                    bool accumulate, uchar value, QRect& dirty,
                    std::optional<QPointF> end = std::nullopt);
struct PanUpload;
QImage metal_pan_region(std::shared_ptr<PanUpload>& upload, const QImage& source,
                        QSizeF extent, QRect region, bool smooth);
// Null means the regular compositor must handle this patch.
QImage metal_paint_preview(const Document& document, QRect rect);
QImage metal_mask_preview(const Document& document, QRect rect);
// False means recompute the entire requested region with the CPU reference.
bool try_metal_mip_chain(const QImage& source, std::vector<QImage>& levels, QRect region);
bool try_metal_display_mip(const QImage& source, QImage& target, QRect region);
}
