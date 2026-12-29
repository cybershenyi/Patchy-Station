#include "ui/app_settings.hpp"
#include "ui/levels_input_control.hpp"
#include "ui/channel_panel.hpp"
#include "ui/brush_tip_library.hpp"
#include "ui/brush_tip_picker.hpp"
#include "core/brush_tip.hpp"
#include <QMouseEvent>
#include <QApplication>
#include <QKeyEvent>
#include <QCheckBox>
#include <QSpinBox>
#include <QPainter>
#include "ui/color_panel.hpp"
#include "core/pixel_buffer.hpp"
#include "core/document_channel.hpp"
#include "color/color_management.hpp"
#include "core/layer.hpp"
#include "ui/main_window.hpp"
#include "ui/quick_mask_trace.hpp"
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include "ui/canvas_widget.hpp"
#include "ui/main_window_shared.hpp"

#include "core/smart_object.hpp"
#include "ui/action_icons.hpp"
#include "ui/theme_palette.hpp"
#include "render/compositor.hpp"
#include "core/pixel_depth.hpp"
#include "ui/dialog_utils.hpp"
#include "ui/edit_conversions.hpp"
#include "ui/hotkey_editor.hpp"
#include "ui/layer_list_widget.hpp"
#include "ui/localization.hpp"
#include "ui/tile_preview_window.hpp"
#include "ui/transparency_checkerboard.hpp"
#include "ui/vector_operations.hpp"

#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QRect>
#include <QSignalBlocker>
#include <QSize>
#include <QSlider>
#include <QString>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <Qt>
#include <QtGlobal>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>


// Icon resources live in the static patchy_ui library; force registration before first use.
int qInitResources_icons();

namespace patchy::ui {

namespace {

// The last slider or button may still own focus when Space is pressed.
class CutoutInput final : public QObject {
 public:
  std::function<bool(QObject*, QEvent*)> handle;
  bool eventFilter(QObject* target, QEvent* event) override {
    return handle(target, event);
  }
};

std::uint8_t white_backed_component(std::uint8_t component, std::uint8_t alpha) {
  return static_cast<std::uint8_t>((static_cast<int>(component) * static_cast<int>(alpha) +
                                    255 * (255 - static_cast<int>(alpha))) /
                                   255);
}

// ---- One-click channel cutout helpers -------------------------------------------------------
struct CutoutLevels {
  int black{0};        // input black point, 0..254
  int white{255};      // input white point, black+1..255
  double gamma{1.0};   // midtone, > 0
  bool invert{false};  // swap black/white so dark strokes become selected coverage
};

// Photoshop-style Levels transfer: clamp into [black, white], normalize to 0..1,
// apply the gamma power curve, then optionally invert. Built as a 256-entry LUT so
// live preview and the final selection use byte-identical values.
[[nodiscard]] std::array<std::uint8_t, 256> cutout_levels_lut(const CutoutLevels& levels) {
  std::array<std::uint8_t, 256> lut{};
  const double span = static_cast<double>(levels.white - levels.black);
  for (int value = 0; value < 256; ++value) {
    const double normalized = std::clamp((static_cast<double>(value) - levels.black) / span, 0.0, 1.0);
    const double curved = std::pow(normalized, 1.0 / levels.gamma) * 255.0;
    int out = static_cast<int>(std::lround(curved));
    out = std::clamp(out, 0, 255);
    if (levels.invert) {
      out = 255 - out;
    }
    lut[static_cast<std::size_t>(value)] = static_cast<std::uint8_t>(out);
  }
  return lut;
}

// Contrast score for the "suggest the strongest channel" hint: how far the channel's
// histogram spreads between its 1st and 99th percentile. A handwritten black-on-white
// stroke has its widest spread in whichever component separates ink from paper best.
[[nodiscard]] int cutout_contrast_score(const PixelBuffer& gray) {
  if (gray.empty()) {
    return 0;
  }
  std::array<std::uint32_t, 256> histogram{};
  const auto* data = gray.data().data();
  const std::size_t count = gray.data().size();
  for (std::size_t i = 0; i < count; ++i) {
    ++histogram[data[i]];
  }
  const std::uint64_t total = count;
  const std::uint64_t low_target = total / 100;
  const std::uint64_t high_target = total - low_target;
  std::uint64_t running = 0;
  int low = 0;
  int high = 255;
  for (int level = 0; level < 256; ++level) {
    running += histogram[static_cast<std::size_t>(level)];
    if (running >= low_target) {
      low = level;
      break;
    }
  }
  running = 0;
  for (int level = 255; level >= 0; --level) {
    running += histogram[static_cast<std::size_t>(level)];
    if (running >= high_target) {
      high = level;
      break;
    }
  }
  return std::max(0, high - low);
}

// Which of the three synchronized preview panes is showing.
enum class CutoutView { Source, Transparent, Mask };

// Build the cutout alpha from a channel's grayscale, a Levels LUT, and the (possibly
// feathered) selection coverage. `invert` semantics live in the LUT already: white in the
// resulting alpha means "kept". Dark-stroke signing is inverted by the LUT so strokes end
// up white/kept; the result is then multiplied by the selection coverage so nothing leaks
// outside an existing selection and its feather is preserved.
[[nodiscard]] std::vector<std::uint8_t> cutout_alpha(const PixelBuffer& gray,
                                                      const std::array<std::uint8_t, 256>& lut,
                                                      const std::vector<std::uint8_t>& coverage) {
  const std::size_t count = static_cast<std::size_t>(gray.width()) * static_cast<std::size_t>(gray.height());
  std::vector<std::uint8_t> alpha(count);
  const auto* src = gray.data().data();
  for (std::size_t i = 0; i < count; ++i) {
    const int a = lut[src[i]];
    const int cov = coverage.empty() ? 255 : static_cast<int>(coverage[i]);
    alpha[i] = static_cast<std::uint8_t>(a * cov / 255);
  }
  return alpha;
}

// Render one preview pane at the requested size. The source pane shows the original layer
// pixels; the transparent pane shows those pixels over a checkerboard with the cutout alpha
// applied; the mask pane shows white=kept / black=removed.
[[nodiscard]] QImage cutout_render_view(const PixelBuffer& source_rgba, const std::vector<std::uint8_t>& alpha,
                                        CutoutView view, QSize viewport, double zoom, QPoint offset,
                                        const std::optional<QColor>& fill_color = std::nullopt) {
  if (source_rgba.empty() || viewport.isEmpty()) {
    return {};
  }
  QImage out(viewport, QImage::Format_ARGB32);
  out.fill(QColor(58, 58, 58));  // color-literal-ok: neutral matte and transparency grid in the cutout preview bitmap
  const int w = std::max(1, static_cast<int>(std::lround(source_rgba.width() * zoom)));
  const int h = std::max(1, static_cast<int>(std::lround(source_rgba.height() * zoom)));
  const int ox = (viewport.width() - w) / 2 + offset.x();
  const int oy = (viewport.height() - h) / 2 + offset.y();
  const auto checker = [](int x, int y) { return ((x / 8) + (y / 8)) % 2 == 0 ? QColor(220, 220, 220) : QColor(160, 160, 160); };  // color-literal-ok: neutral matte and transparency grid in the cutout preview bitmap
  const auto* src = source_rgba.data().data();
  for (int y = std::max(0,-oy); y < std::min(h,viewport.height()-oy); ++y) {
    const int dy = oy + y;
    const int sy = std::min(source_rgba.height() - 1, static_cast<int>(static_cast<std::int64_t>(y) * source_rgba.height() / h));
    const auto* row = src + static_cast<std::size_t>(sy) * static_cast<std::size_t>(source_rgba.width()) * 4U;
    for (int x = std::max(0,-ox); x < std::min(w,viewport.width()-ox); ++x) {
      const int dx = ox + x;
      const int sx = std::min(source_rgba.width() - 1, static_cast<int>(static_cast<std::int64_t>(x) * source_rgba.width() / w));
      const std::size_t si = static_cast<std::size_t>(sy) * static_cast<std::size_t>(source_rgba.width()) +
                             static_cast<std::size_t>(sx);
      const auto* px = row + static_cast<std::size_t>(sx) * 4U;
      const int a = alpha.empty() ? 255 : static_cast<int>(alpha[si]);
      QColor color;
      if (view == CutoutView::Mask) {
        color = QColor(a, a, a);
      } else if (view == CutoutView::Source) {
        color = QColor(px[0], px[1], px[2], 255);
      } else {
        const QColor bg = checker(dx, dy);
        const int r = fill_color.has_value() ? fill_color->red() : px[0];
        const int g = fill_color.has_value() ? fill_color->green() : px[1];
        const int b = fill_color.has_value() ? fill_color->blue() : px[2];
        color = QColor::fromRgbF((r * a + bg.red() * (255 - a)) / 255.0 / 255.0,
                                 (g * a + bg.green() * (255 - a)) / 255.0 / 255.0,
                                 (b * a + bg.blue() * (255 - a)) / 255.0 / 255.0, 1.0);
      }
      out.setPixelColor(dx, dy, color);
    }
  }
  return out;
}

// A small thumbnail of one channel, cropped from the same local region for every channel
// so the four can be compared like-for-like (Codex: "same local thumbnail").
[[nodiscard]] QPixmap cutout_channel_thumbnail(const PixelBuffer& gray, QRect local, QSize box) {
  if (gray.empty() || box.isEmpty()) {
    return {};
  }
  if (local.isEmpty()) {
    local = QRect(0, 0, gray.width(), gray.height());
  }
  QImage image(box, QImage::Format_Grayscale8);
  image.fill(128);
  const double scale = std::min(static_cast<double>(box.width()) / local.width(),
                                static_cast<double>(box.height()) / local.height());
  const int w = std::max(1, static_cast<int>(std::lround(local.width() * scale)));
  const int h = std::max(1, static_cast<int>(std::lround(local.height() * scale)));
  const int ox = (box.width() - w) / 2;
  const int oy = (box.height() - h) / 2;
  for (int y = 0; y < h; ++y) {
    const int sy = std::min(local.bottom(), local.y() + y * local.height() / h);
    const auto row = gray.row(sy);
    auto* dst = image.scanLine(oy + y);
    for (int x = 0; x < w; ++x) {
      const int sx = std::min(local.right(), local.x() + x * local.width() / w);
      dst[ox + x] = row[static_cast<std::size_t>(sx)];
    }
  }
  return QPixmap::fromImage(image);
}

[[nodiscard]] std::optional<std::pair<ChannelViewGroup, int>> channel_view_channel(ChannelPanel::RowKind kind) {
  switch (kind) {
    case ChannelPanel::RowKind::Red:
      return std::pair{ChannelViewGroup::Color, 0};
    case ChannelPanel::RowKind::Green:
      return std::pair{ChannelViewGroup::Color, 1};
    case ChannelPanel::RowKind::Blue:
      return std::pair{ChannelViewGroup::Color, 2};
    case ChannelPanel::RowKind::Cyan:
      return std::pair{ChannelViewGroup::Ink, 0};
    case ChannelPanel::RowKind::Magenta:
      return std::pair{ChannelViewGroup::Ink, 1};
    case ChannelPanel::RowKind::Yellow:
      return std::pair{ChannelViewGroup::Ink, 2};
    case ChannelPanel::RowKind::Black:
      return std::pair{ChannelViewGroup::Ink, 3};
    case ChannelPanel::RowKind::Composite:
    case ChannelPanel::RowKind::Alpha:
    case ChannelPanel::RowKind::Spot:
    case ChannelPanel::RowKind::QuickMask:
      break;
  }
  return std::nullopt;
}

[[nodiscard]] ChannelPanel::RowKind channel_view_row_kind(ChannelViewGroup group, int index) {
  if (group == ChannelViewGroup::Color) {
    return index == 0 ? ChannelPanel::RowKind::Red : index == 1 ? ChannelPanel::RowKind::Green
                                                                : ChannelPanel::RowKind::Blue;
  }
  return index == 0   ? ChannelPanel::RowKind::Cyan
         : index == 1 ? ChannelPanel::RowKind::Magenta
         : index == 2 ? ChannelPanel::RowKind::Yellow
                      : ChannelPanel::RowKind::Black;
}

[[nodiscard]] bool is_ink_plate_row(ChannelPanel::RowKind kind) {
  return kind == ChannelPanel::RowKind::Cyan || kind == ChannelPanel::RowKind::Magenta ||
         kind == ChannelPanel::RowKind::Yellow || kind == ChannelPanel::RowKind::Black;
}

// A row thumbnail: the scaled image centered in the 42x30 frame (an empty frame for a null
// image, while the composite is not ready).
QPixmap framed_channel_thumbnail(const QImage& scaled) {
  QPixmap result(42, 30);
  result.fill(theme().channel_thumbnail_bg);
  QPainter painter(&result);
  if (!scaled.isNull()) {
    const QRect image_rect(QPoint((result.width() - scaled.width()) / 2,
                                  (result.height() - scaled.height()) / 2), scaled.size());
    if (scaled.hasAlphaChannel()) {
      constexpr int square = 3;
      painter.save();
      painter.setClipRect(image_rect);
      painter.fillRect(image_rect, checkerboard_light_square());
      for (int y = 0; y < image_rect.height(); y += square) {
        for (int x = (y / square) % 2 * square; x < image_rect.width(); x += 2 * square) {
          painter.fillRect(QRect(image_rect.x() + x, image_rect.y() + y, square, square),
                           checkerboard_dark_square());
        }
      }
      painter.restore();
    }
    painter.drawImage(image_rect.topLeft(), scaled);
  }
  painter.setPen(theme().channel_thumbnail_border);
  painter.drawRect(result.rect().adjusted(0, 0, -1, -1));
  return result;
}

// Saved channels are gray at the document's depth; a 16 or 32-bit one narrows for the preview.
QPixmap grayscale_channel_thumbnail(const PixelBuffer& pixels) {
  if (!is_coverage_buffer(pixels)) {
    return {};
  }
  QImage image(pixels.width(), pixels.height(), QImage::Format_Grayscale8);
  const auto eight_bit = pixels.format().bit_depth == BitDepth::UInt8;
  for (int y = 0; y < pixels.height(); ++y) {
    auto* destination = image.scanLine(y);
    if (eight_bit) {
      const auto source = pixels.row(y);
      std::copy(source.begin(), source.end(), destination);
      continue;
    }
    for (int x = 0; x < pixels.width(); ++x) {
      destination[x] = coverage8_at(pixels, x, y);
    }
  }
  return framed_channel_thumbnail(image.scaled(QSize(42, 30), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

// The derived rows' thumbnails (Composite, Red, Green, Blue, then the four ink plates when
// `space` is set) from 3x3 grids on the display-encoded canvas composite. RGB rows
// average premultiplied samples over transparency. Proof plates separate on white paper.
std::array<QPixmap, 8> derived_channel_thumbnail_pixmaps(const QImage& composite, const CmykWorkingSpace* space) {
  std::array<QPixmap, 8> result;
  if (composite.isNull()) {
    return result;
  }
  const auto size = composite.size().scaled(QSize(42, 30), Qt::KeepAspectRatio).expandedTo(QSize(1, 1));
  const int width = size.width();
  const int height = size.height();
  constexpr int kSamples = 3;
  const auto sample_position = [](int cell, int sub, int cells, int extent) {
    const auto numerator = (static_cast<std::int64_t>(cell) * kSamples + sub) * 2 + 1;
    const auto denominator = static_cast<std::int64_t>(cells) * kSamples * 2;
    return std::clamp(static_cast<int>(numerator * extent / denominator), 0, extent - 1);
  };
  QImage color(width, height, QImage::Format_ARGB32_Premultiplied);
  auto components = std::array{QImage(width, height, color.format()), QImage(width, height, color.format()),
                               QImage(width, height, color.format())};
  std::vector<std::uint8_t> paper;
  if (space != nullptr) {
    paper.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U);
  }
  for (int y = 0; y < height; ++y) {
    auto* color_row = reinterpret_cast<QRgb*>(color.scanLine(y));
    const auto gray_rows = std::array{reinterpret_cast<QRgb*>(components[0].scanLine(y)),
                                      reinterpret_cast<QRgb*>(components[1].scanLine(y)),
                                      reinterpret_cast<QRgb*>(components[2].scanLine(y))};
    for (int x = 0; x < width; ++x) {
      std::array<int, 3> sum{};
      int sum_alpha = 0;
      for (int sub_y = 0; sub_y < kSamples; ++sub_y) {
        const auto source_y = sample_position(y, sub_y, height, composite.height());
        for (int sub_x = 0; sub_x < kSamples; ++sub_x) {
          const auto source_x = sample_position(x, sub_x, width, composite.width());
          const auto sample = qPremultiply(composite.pixelColor(source_x, source_y).rgba());
          sum[0] += qRed(sample);
          sum[1] += qGreen(sample);
          sum[2] += qBlue(sample);
          sum_alpha += qAlpha(sample);
        }
      }
      constexpr int kCount = kSamples * kSamples;
      const auto average = [](int value) { return (value + kCount / 2) / kCount; };
      const int alpha = average(sum_alpha);
      color_row[x] = qRgba(average(sum[0]), average(sum[1]), average(sum[2]), alpha);
      for (std::size_t channel = 0; channel < 3; ++channel) {
        const int value = average(sum[channel]);
        gray_rows[channel][x] = qRgba(value, value, value, alpha);
      }
      if (!paper.empty()) {
        auto* out = paper.data() + (static_cast<std::size_t>(y) * width + x) * 4U;
        for (std::size_t channel = 0; channel < 3; ++channel) {
          out[channel] = static_cast<std::uint8_t>(average(sum[channel] + kCount * 255 - sum_alpha));
        }
        out[3] = 255;
      }
    }
  }
  result[0] = framed_channel_thumbnail(color);
  for (std::size_t channel = 0; channel < 3; ++channel) {
    result[channel + 1U] = framed_channel_thumbnail(components[channel]);
  }
  if (space != nullptr) {
    // A plate is dark where it prints ink, like the plate view on the canvas.
    const auto inks = space->separate_rgba8(paper);
    for (std::size_t plate = 0; plate < 4; ++plate) {
      QImage gray(width, height, QImage::Format_Grayscale8);
      for (int y = 0; y < height; ++y) {
        auto* row = gray.scanLine(y);
        for (int x = 0; x < width; ++x) {
          const auto index = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                             static_cast<std::size_t>(x);
          row[x] = static_cast<std::uint8_t>(255 - inks[index * 4U + plate]);
        }
      }
      result[plate + 4U] = framed_channel_thumbnail(gray);
    }
  }
  return result;
}

QPixmap sampled_grayscale_channel_thumbnail(const PixelBuffer& pixels) {
  if (!is_coverage_buffer(pixels)) {
    return {};
  }
  const auto scaled_size =
      QSize(pixels.width(), pixels.height())
          .scaled(QSize(42, 30), Qt::KeepAspectRatio);
  QImage scaled(scaled_size, QImage::Format_Grayscale8);
  for (int y = 0; y < scaled.height(); ++y) {
    auto* destination = scaled.scanLine(y);
    const auto source_y = std::clamp(
        static_cast<int>((static_cast<std::int64_t>(y) * pixels.height()) /
                         std::max(1, scaled.height())),
        0, pixels.height() - 1);
    for (int x = 0; x < scaled.width(); ++x) {
      const auto source_x = std::clamp(
          static_cast<int>((static_cast<std::int64_t>(x) * pixels.width()) /
                           std::max(1, scaled.width())),
          0, pixels.width() - 1);
      destination[x] = coverage8_at(pixels, source_x, source_y);
    }
  }
  QPixmap result(42, 30);
  result.fill(theme().channel_thumbnail_bg);
  QPainter painter(&result);
  painter.drawImage(
      QPoint((result.width() - scaled.width()) / 2,
             (result.height() - scaled.height()) / 2),
      scaled);
  painter.setPen(theme().channel_thumbnail_border);
  painter.drawRect(result.rect().adjusted(0, 0, -1, -1));
  return result;
}

std::uint8_t channel_selection_luminance(std::uint8_t red, std::uint8_t green, std::uint8_t blue) {
  return static_cast<std::uint8_t>((static_cast<int>(red) * 30 + static_cast<int>(green) * 59 +
                                    static_cast<int>(blue) * 11) /
                                   100);
}

}  // namespace

QPixmap MainWindow::cached_channel_thumbnail(const DocumentChannel& channel) {
  auto& cached = channel_thumbnail_cache_[channel.id()];
  if (cached.content_revision != channel.content_revision() || cached.thumbnail.isNull()) {
    cached.content_revision = channel.content_revision();
    cached.thumbnail = grayscale_channel_thumbnail(channel.pixels());
  }
  return cached.thumbnail;
}

bool MainWindow::refresh_derived_channel_thumbnails() {
  if (canvas_ == nullptr || !has_active_document() || channel_panel_ == nullptr) {
    return true;
  }
  const auto composite = canvas_->current_composite();
  if (composite.isNull()) {
    return false;
  }
  const auto& proof = canvas_->proof_display_transform();
  const auto space = proof != nullptr && proof->simulates_colors() ? working_cmyk_space()
                                                                    : std::shared_ptr<const CmykWorkingSpace>();
  auto& cache = derived_channel_thumbnails_;
  if (cache.canvas == canvas_ && cache.source_key == composite.cacheKey() && cache.space == space) {
    return true;
  }
  cache.canvas = canvas_;
  cache.source_key = composite.cacheKey();
  cache.space = space;
  cache.thumbnails = derived_channel_thumbnail_pixmaps(composite, space.get());
  constexpr std::array<ChannelPanel::RowKind, 8> kinds{
      ChannelPanel::RowKind::Composite, ChannelPanel::RowKind::Red,     ChannelPanel::RowKind::Green,
      ChannelPanel::RowKind::Blue,      ChannelPanel::RowKind::Cyan,    ChannelPanel::RowKind::Magenta,
      ChannelPanel::RowKind::Yellow,    ChannelPanel::RowKind::Black};
  for (std::size_t index = 0; index < kinds.size(); ++index) {
    if (!cache.thumbnails[index].isNull()) {
      channel_panel_->set_row_thumbnail(kinds[index], cache.thumbnails[index]);
    }
  }
  return true;
}

void MainWindow::schedule_derived_channel_thumbnails() {
  if (derived_channel_thumbnail_timer_ == nullptr) {
    derived_channel_thumbnail_timer_ = new QTimer(this);
    derived_channel_thumbnail_timer_->setSingleShot(true);
    derived_channel_thumbnail_timer_->setInterval(120);
    connect(derived_channel_thumbnail_timer_, &QTimer::timeout, this, [this] {
      // The canvas recomposites lazily (on paint, or in the background): wait for it.
      if (!refresh_derived_channel_thumbnails() && ++derived_channel_thumbnail_attempts_ < 100) {
        derived_channel_thumbnail_timer_->start();
      }
    });
  }
  derived_channel_thumbnail_attempts_ = 0;
  derived_channel_thumbnail_timer_->start();
}

QString MainWindow::channel_view_names(ChannelView view) const {
  QStringList names;
  for (int index = 0; index < channel_view_group_size(view.group); ++index) {
    if (!channel_view_shows(view, view.group, index)) {
      continue;
    }
    switch (channel_view_row_kind(view.group, index)) {
      case ChannelPanel::RowKind::Red:
        names << tr("Red");
        break;
      case ChannelPanel::RowKind::Green:
        names << tr("Green");
        break;
      case ChannelPanel::RowKind::Blue:
        names << tr("Blue");
        break;
      case ChannelPanel::RowKind::Cyan:
        names << tr("Cyan");
        break;
      case ChannelPanel::RowKind::Magenta:
        names << tr("Magenta");
        break;
      case ChannelPanel::RowKind::Yellow:
        names << tr("Yellow");
        break;
      case ChannelPanel::RowKind::Black:
        names << tr("Black");
        break;
      case ChannelPanel::RowKind::Composite:
      case ChannelPanel::RowKind::Alpha:
      case ChannelPanel::RowKind::Spot:
      case ChannelPanel::RowKind::QuickMask:
        break;
    }
  }
  return names.join(tr(", "));
}

void MainWindow::toggle_channel_eye(ChannelPanel::RowKind kind) {
  if (canvas_ == nullptr || !has_active_document() || preview_dialog_edit_locked()) {
    return;
  }
  const auto target = canvas_->layer_edit_target();
  // A saved channel shown alone hides the color channels. An eye click changes what shows,
  // not what is targeted: the colors come back under the saved channel, which stays
  // selected as an overlay.
  if (!canvas_->quick_mask_active() && target == CanvasWidget::LayerEditTarget::DocumentChannel &&
      canvas_->mask_display_mode() != CanvasWidget::MaskDisplayMode::Overlay) {
    if (const auto id = canvas_->active_document_channel_id(); id.has_value()) {
      const auto* channel = std::as_const(document()).find_channel(*id);
      if (channel != nullptr) {
        set_channel_edit_target(channel->kind() == DocumentChannelKind::Spot ? ChannelPanel::RowKind::Spot
                                                                             : ChannelPanel::RowKind::Alpha,
                                *id, true, true);
        return;
      }
    }
  }
  if (kind == ChannelPanel::RowKind::Composite) {
    apply_channel_view_change(select_composite_channel());
    return;
  }
  const auto channel = channel_view_channel(kind);
  if (!channel.has_value()) {
    return;
  }
  apply_channel_view_change(patchy::toggle_channel_eye(canvas_->channel_view(),
                                                       CanvasWidget::channel_view_target_for(target),
                                                       channel->first, channel->second));
}

void MainWindow::show_channel_by_shortcut(int slot) {
  if (canvas_ == nullptr || !has_active_document() || preview_dialog_edit_locked()) {
    return;
  }
  if (slot == 0) {
    set_channel_edit_target(ChannelPanel::RowKind::Composite, 0, false, true);
    return;
  }
  const bool inks = channel_shortcuts_pick_inks();
  const auto index = slot - 1;
  if (index >= channel_view_group_size(inks ? ChannelViewGroup::Ink : ChannelViewGroup::Color)) {
    return;
  }
  set_channel_edit_target(channel_view_row_kind(inks ? ChannelViewGroup::Ink : ChannelViewGroup::Color, index), 0,
                          false, true);
}

bool MainWindow::channel_shortcuts_pick_inks() const {
  // Inks in a CMYK Proof document whose plates are listed (docs/cmyk.md); otherwise colors.
  if (canvas_ == nullptr) {
    return false;
  }
  const auto* session = active_session();
  const auto& proof = canvas_->proof_display_transform();
  return session != nullptr && session->cmyk_proof && proof != nullptr && proof->simulates_colors();
}

void MainWindow::refresh_channel_row_shortcuts() {
  if (channel_panel_ == nullptr) {
    return;
  }
  const auto key = [this](std::size_t slot) {
    const auto* action = channel_view_actions_[slot];
    return action != nullptr ? action->shortcut().toString(QKeySequence::NativeText) : QString();
  };
  std::map<ChannelPanel::RowKind, QString> shortcuts{{ChannelPanel::RowKind::Composite, key(0)}};
  const bool inks = channel_shortcuts_pick_inks();
  const auto group = inks ? ChannelViewGroup::Ink : ChannelViewGroup::Color;
  for (int index = 0; index < channel_view_group_size(group); ++index) {
    shortcuts[channel_view_row_kind(group, index)] = key(static_cast<std::size_t>(index) + 1U);
  }
  channel_panel_->set_row_shortcuts(std::move(shortcuts));
}

void MainWindow::apply_channel_view_change(ChannelViewChange change) {
  if (canvas_ == nullptr || !has_active_document()) {
    return;
  }
  const auto current = canvas_->layer_edit_target();
  // A composite target leaves a component or plate view; a layer, a mask or a saved
  // channel overlay stays targeted (painting goes on with a channel hidden).
  if (change.target.composite) {
    if (CanvasWidget::is_component_preview(current)) {
      set_channel_edit_target(ChannelPanel::RowKind::Composite, 0, false, false);
    }
  } else if (CanvasWidget::layer_edit_target_for(change.target) != current) {
    set_channel_edit_target(channel_view_row_kind(change.target.group, change.target.index), 0, false, false);
  }
  canvas_->set_channel_view(change.view);
  refresh_channel_panel();
  statusBar()->showMessage(channel_view_is_composite(change.view)
                               ? tr("Showing composite")
                               : tr("Showing channels: %1").arg(channel_view_names(change.view)));
}

void MainWindow::refresh_channel_panel() {
  refresh_saved_selection_actions();
  // The Paths dock rides the same refresh cadence (document switches, undo
  // restores, mutations) so its rows never go stale relative to Channels.
  refresh_paths_panel();
  if (channel_panel_ == nullptr) {
    return;
  }
  if (!has_active_document() || canvas_ == nullptr) {
    channel_thumbnail_cache_.clear();
    quick_mask_thumbnail_canvas_ = nullptr;
    quick_mask_thumbnail_revision_ = 0;
    quick_mask_thumbnail_ = QPixmap();
    channel_panel_->set_rows({});
    channel_panel_->set_document_available(false);
    refresh_edit_target_chip();
    return;
  }

  const auto& doc = std::as_const(document());
  if (!refresh_derived_channel_thumbnails()) {
    schedule_derived_channel_thumbnails();
  }
  const bool thumbnails_current = derived_channel_thumbnails_.canvas == canvas_;
  const auto derived_thumbnail = [this, thumbnails_current](std::size_t index) {
    const auto& cached = derived_channel_thumbnails_.thumbnails[index];
    return thumbnails_current && !cached.isNull() ? cached : framed_channel_thumbnail(QImage());
  };
  // Eyes (docs/channels.md, "Channel visibility"). A saved channel shown alone hides
  // every color channel.
  const auto view = canvas_->channel_view();
  const bool saved_channel_alone = !canvas_->quick_mask_active() &&
                                   canvas_->layer_edit_target() == CanvasWidget::LayerEditTarget::DocumentChannel &&
                                   canvas_->mask_display_mode() != CanvasWidget::MaskDisplayMode::Overlay;
  const auto eye = [&view, saved_channel_alone](ChannelViewGroup group, int index) {
    return !saved_channel_alone && channel_view_eye_on(view, group, index);
  };
  std::vector<ChannelPanel::Row> rows;
  rows.reserve(5U + doc.channels().size());
  rows.push_back({ChannelPanel::RowKind::Composite, 0, tr("Composite"), derived_thumbnail(0), false,
                  !saved_channel_alone && channel_view_is_composite(view)});
  rows.push_back({ChannelPanel::RowKind::Red, 0, tr("Red"), derived_thumbnail(1), false,
                  eye(ChannelViewGroup::Color, 0)});
  rows.push_back({ChannelPanel::RowKind::Green, 0, tr("Green"), derived_thumbnail(2), false,
                  eye(ChannelViewGroup::Color, 1)});
  rows.push_back({ChannelPanel::RowKind::Blue, 0, tr("Blue"), derived_thumbnail(3), false,
                  eye(ChannelViewGroup::Color, 2)});
  // The CMYK proof's ink plates (docs/cmyk.md), while the canvas simulates the print
  // (View > Proof > Proof Colors, or the document is in CMYK Proof mode).
  if (const auto& proof = canvas_->proof_display_transform(); proof != nullptr && proof->simulates_colors()) {
    rows.push_back({ChannelPanel::RowKind::Cyan, 0, tr("Cyan"), derived_thumbnail(4), false,
                    eye(ChannelViewGroup::Ink, 0)});
    rows.push_back({ChannelPanel::RowKind::Magenta, 0, tr("Magenta"), derived_thumbnail(5), false,
                    eye(ChannelViewGroup::Ink, 1)});
    rows.push_back({ChannelPanel::RowKind::Yellow, 0, tr("Yellow"), derived_thumbnail(6), false,
                    eye(ChannelViewGroup::Ink, 2)});
    rows.push_back({ChannelPanel::RowKind::Black, 0, tr("Black"), derived_thumbnail(7), false,
                    eye(ChannelViewGroup::Ink, 3)});
  }

  if (canvas_->quick_mask_active()) {
    if (quick_mask_thumbnail_canvas_ != canvas_ ||
        quick_mask_thumbnail_revision_ != canvas_->quick_mask_revision() ||
        quick_mask_thumbnail_.isNull()) {
      quick_mask_thumbnail_canvas_ = canvas_;
      quick_mask_thumbnail_revision_ = canvas_->quick_mask_revision();
      quick_mask_thumbnail_ =
          sampled_grayscale_channel_thumbnail(canvas_->quick_mask_pixels());
    }
    rows.push_back({ChannelPanel::RowKind::QuickMask, 0, tr("Quick Mask"),
                    quick_mask_thumbnail_, false, std::nullopt});
  }

  std::set<ChannelId> current_ids;
  const auto selected_channel_id = canvas_->active_document_channel_id();
  for (const auto& channel : doc.channels()) {
    current_ids.insert(channel.id());
    const auto kind = channel.kind() == DocumentChannelKind::Spot ? ChannelPanel::RowKind::Spot
                                                                  : ChannelPanel::RowKind::Alpha;
    const bool overlay = selected_channel_id == channel.id() &&
                         canvas_->mask_display_mode() == CanvasWidget::MaskDisplayMode::Overlay;
    rows.push_back({kind, channel.id(), QString::fromStdString(channel.name()), cached_channel_thumbnail(channel),
                    overlay, overlay || (saved_channel_alone && selected_channel_id == channel.id())});
  }
  for (auto it = channel_thumbnail_cache_.begin(); it != channel_thumbnail_cache_.end();) {
    if (!current_ids.contains(it->first)) {
      it = channel_thumbnail_cache_.erase(it);
    } else {
      ++it;
    }
  }

  ChannelPanel::Row selected = rows.front();
  const auto select_kind = [&rows, &selected](ChannelPanel::RowKind kind) {
    if (const auto found = std::find_if(rows.begin(), rows.end(),
                                        [kind](const ChannelPanel::Row& row) { return row.kind == kind; });
        found != rows.end()) {
      selected = *found;
    }
  };
  if (canvas_->quick_mask_active()) {
    select_kind(ChannelPanel::RowKind::QuickMask);
  } else {
    switch (canvas_->layer_edit_target()) {
      case CanvasWidget::LayerEditTarget::ComponentRed:
        select_kind(ChannelPanel::RowKind::Red);
        break;
      case CanvasWidget::LayerEditTarget::ComponentGreen:
        select_kind(ChannelPanel::RowKind::Green);
        break;
      case CanvasWidget::LayerEditTarget::ComponentBlue:
        select_kind(ChannelPanel::RowKind::Blue);
        break;
      case CanvasWidget::LayerEditTarget::ComponentCyan:
        select_kind(ChannelPanel::RowKind::Cyan);
        break;
      case CanvasWidget::LayerEditTarget::ComponentMagenta:
        select_kind(ChannelPanel::RowKind::Magenta);
        break;
      case CanvasWidget::LayerEditTarget::ComponentYellow:
        select_kind(ChannelPanel::RowKind::Yellow);
        break;
      case CanvasWidget::LayerEditTarget::ComponentBlack:
        select_kind(ChannelPanel::RowKind::Black);
        break;
      case CanvasWidget::LayerEditTarget::DocumentChannel:
        if (selected_channel_id.has_value()) {
          if (const auto found = std::find_if(
                  rows.begin(), rows.end(),
                  [&](const ChannelPanel::Row& row) {
                    return (row.kind == ChannelPanel::RowKind::Alpha || row.kind == ChannelPanel::RowKind::Spot) &&
                           row.id == *selected_channel_id;
                  });
              found != rows.end()) {
            selected = *found;
          }
        }
        break;
      case CanvasWidget::LayerEditTarget::Content:
      case CanvasWidget::LayerEditTarget::Mask:
      case CanvasWidget::LayerEditTarget::VectorMask:
      case CanvasWidget::LayerEditTarget::SmartFilterMask:
        break;
    }
  }
  refresh_channel_row_shortcuts();
  channel_panel_->set_rows(std::move(rows), selected);
  const bool editing_available = !preview_dialog_edit_locked();
  channel_panel_->set_document_available(editing_available);
  channel_panel_->set_channel_creation_available(
      editing_available && doc.channels().size() < doc.maximum_saved_channel_count());
  refresh_edit_target_chip();
}

void MainWindow::set_channel_edit_target(ChannelPanel::RowKind kind, ChannelId id, bool overlay, bool announce) {
  if (canvas_ == nullptr || !has_active_document()) {
    return;
  }
  finish_active_text_editor();
  canvas_->finish_free_transform();
  canvas_->finish_warp_transform();
  if (canvas_->quick_mask_active() && kind != ChannelPanel::RowKind::QuickMask) {
    quick_mask_trace(QStringLiteral("leaving Quick Mask for channel row %1").arg(static_cast<int>(kind)));
    canvas_->set_quick_mask_active(false);
  }
  QString message;
  switch (kind) {
    case ChannelPanel::RowKind::Composite:
      set_layer_edit_target_ui(CanvasWidget::LayerEditTarget::Content, false);
      canvas_->set_mask_display_mode(CanvasWidget::MaskDisplayMode::None);
      canvas_->set_channel_view(composite_channel_view());
      message = tr("Showing composite");
      break;
    case ChannelPanel::RowKind::Red:
      canvas_->set_component_channel_preview(CanvasWidget::LayerEditTarget::ComponentRed);
      canvas_->set_channel_view(single_channel_view(channel_view_channel(kind)->first, channel_view_channel(kind)->second));
      message = tr("Previewing Red channel (read-only)");
      break;
    case ChannelPanel::RowKind::Green:
      canvas_->set_component_channel_preview(CanvasWidget::LayerEditTarget::ComponentGreen);
      canvas_->set_channel_view(single_channel_view(channel_view_channel(kind)->first, channel_view_channel(kind)->second));
      message = tr("Previewing Green channel (read-only)");
      break;
    case ChannelPanel::RowKind::Blue:
      canvas_->set_component_channel_preview(CanvasWidget::LayerEditTarget::ComponentBlue);
      canvas_->set_channel_view(single_channel_view(channel_view_channel(kind)->first, channel_view_channel(kind)->second));
      message = tr("Previewing Blue channel (read-only)");
      break;
    case ChannelPanel::RowKind::Cyan:
      canvas_->set_component_channel_preview(CanvasWidget::LayerEditTarget::ComponentCyan);
      canvas_->set_channel_view(single_channel_view(channel_view_channel(kind)->first, channel_view_channel(kind)->second));
      message = tr("Previewing Cyan plate (read-only)");
      break;
    case ChannelPanel::RowKind::Magenta:
      canvas_->set_component_channel_preview(CanvasWidget::LayerEditTarget::ComponentMagenta);
      canvas_->set_channel_view(single_channel_view(channel_view_channel(kind)->first, channel_view_channel(kind)->second));
      message = tr("Previewing Magenta plate (read-only)");
      break;
    case ChannelPanel::RowKind::Yellow:
      canvas_->set_component_channel_preview(CanvasWidget::LayerEditTarget::ComponentYellow);
      canvas_->set_channel_view(single_channel_view(channel_view_channel(kind)->first, channel_view_channel(kind)->second));
      message = tr("Previewing Yellow plate (read-only)");
      break;
    case ChannelPanel::RowKind::Black:
      canvas_->set_component_channel_preview(CanvasWidget::LayerEditTarget::ComponentBlack);
      canvas_->set_channel_view(single_channel_view(channel_view_channel(kind)->first, channel_view_channel(kind)->second));
      message = tr("Previewing Black plate (read-only)");
      break;
    case ChannelPanel::RowKind::Alpha:
    case ChannelPanel::RowKind::Spot: {
      const auto* channel = static_cast<const Document&>(document()).find_channel(id);
      if (channel == nullptr) {
        set_layer_edit_target_ui(CanvasWidget::LayerEditTarget::Content, false);
        break;
      }
      canvas_->set_document_channel_edit_target(
          id, overlay ? CanvasWidget::MaskDisplayMode::Overlay : CanvasWidget::MaskDisplayMode::Grayscale);
      message = overlay ? tr("Showing channel overlay: %1").arg(QString::fromStdString(channel->name()))
                        : channel->kind() == DocumentChannelKind::Spot
                              ? tr("Previewing spot channel (read-only): %1").arg(QString::fromStdString(channel->name()))
                              : tr("Editing channel: %1").arg(QString::fromStdString(channel->name()));
      break;
    }
    case ChannelPanel::RowKind::QuickMask:
      if (!canvas_->quick_mask_active()) {
        canvas_->set_quick_mask_active(true);
      }
      message = tr("Editing Quick Mask");
      break;
  }
  refresh_layer_controls();
  refresh_options_bar();
  update_document_action_state();
  refresh_channel_panel();
  refresh_document_info();
  if (announce && !message.isEmpty()) {
    statusBar()->showMessage(message);
  }
}

DocumentChannel* MainWindow::selected_panel_channel() noexcept {
  if (!has_active_document() || channel_panel_ == nullptr) {
    return nullptr;
  }
  const auto selected = channel_panel_->selected_row();
  if (!selected.has_value() || (selected->kind != ChannelPanel::RowKind::Alpha &&
                                selected->kind != ChannelPanel::RowKind::Spot)) {
    return nullptr;
  }
  return document().find_channel(selected->id);
}

const DocumentChannel* MainWindow::selected_panel_channel() const noexcept {
  if (!has_active_document() || channel_panel_ == nullptr) {
    return nullptr;
  }
  const auto selected = channel_panel_->selected_row();
  if (!selected.has_value() || (selected->kind != ChannelPanel::RowKind::Alpha &&
                                selected->kind != ChannelPanel::RowKind::Spot)) {
    return nullptr;
  }
  return static_cast<const Document&>(document()).find_channel(selected->id);
}

void MainWindow::create_alpha_channel() {
  if (!has_active_document()) {
    return;
  }
  auto& doc = document();
  if (doc.channels().size() >= doc.maximum_saved_channel_count()) {
    show_status_error(tr("This document has reached the Photoshop channel limit"));
    return;
  }
  try {
    PixelBuffer pixels(doc.width(), doc.height(), PixelFormat::gray8());
    pixels.clear(0);
    const auto id = doc.allocate_channel_id();
    const auto name = doc.next_alpha_channel_name();
    push_undo_snapshot(tr("New channel"));
    doc.add_channel(DocumentChannel(id, name, DocumentChannelKind::Alpha,
                                    coverage_at_document_depth(doc, std::move(pixels))));
    set_channel_edit_target(ChannelPanel::RowKind::Alpha, id, false, false);
    statusBar()->showMessage(tr("Created channel %1").arg(QString::fromStdString(name)));
  } catch (const std::exception& error) {
    QMessageBox::warning(this, tr("New Channel"), translate_data_text(error.what()));
  }
}

void MainWindow::duplicate_active_channel() {
  if (!has_active_document() || channel_panel_ == nullptr || canvas_ == nullptr) {
    return;
  }
  const auto selected = channel_panel_->selected_row();
  if (!selected.has_value() || selected->kind == ChannelPanel::RowKind::QuickMask) {
    return;
  }
  auto& doc = document();
  if (doc.channels().size() >= doc.maximum_saved_channel_count()) {
    show_status_error(tr("This document has reached the Photoshop channel limit"));
    return;
  }
  try {
    auto pixels = channel_row_pixels(selected->kind, selected->id, false);
    if (!pixels.has_value() || pixels->gray.empty()) {
      return;
    }
    const auto id = doc.allocate_channel_id();
    const auto name = doc.next_alpha_channel_name();
    push_undo_snapshot(tr("Duplicate Channel"));
    doc.add_channel(DocumentChannel(id, name, DocumentChannelKind::Alpha,
                                    coverage_at_document_depth(doc, std::move(pixels->gray))));
    set_channel_edit_target(ChannelPanel::RowKind::Alpha, id, false, false);
    statusBar()->showMessage(tr("Duplicated channel as %1").arg(QString::fromStdString(name)));
  } catch (const std::exception& error) {
    QMessageBox::warning(this, tr("Duplicate Channel"), translate_data_text(error.what()));
  }
}

void MainWindow::refresh_saved_selection_actions() {
  if (!save_selection_action_ || !load_selection_action_) return;
  const bool available = canvas_ && has_active_document() && !preview_dialog_edit_locked() && !canvas_->quick_mask_active();
  save_selection_action_->setEnabled(available && canvas_->has_selection() &&
      std::as_const(document()).channels().size() < document().maximum_saved_channel_count());
  load_selection_action_->setEnabled(available && std::ranges::any_of(std::as_const(document()).channels(),
      [](const DocumentChannel& channel) { return channel.kind() == DocumentChannelKind::Alpha; }));
}

void MainWindow::load_saved_selection_dialog() {
  if (!canvas_ || !has_active_document()) return;
  QPointer<CanvasWidget> owner = canvas_;
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("loadSelectionDialog"));
  dialog.setWindowTitle(tr("Load Selection from Alpha Channel"));
  QFormLayout form(&dialog);
  QComboBox channels(&dialog);
  channels.setObjectName(QStringLiteral("savedSelectionChannel"));
  for (const auto& channel : std::as_const(document()).channels()) {
    if (channel.kind() == DocumentChannelKind::Alpha) {
      channels.addItem(QString::fromStdString(channel.name()), QVariant::fromValue<qulonglong>(channel.id()));
      if (canvas_->active_document_channel_id() == channel.id()) channels.setCurrentIndex(channels.count() - 1);
    }
  }
  if (channels.count() == 0) return;
  form.addRow(tr("Channel:"), &channels);
  QComboBox operations(&dialog);
  operations.setObjectName(QStringLiteral("savedSelectionOperation"));
  operations.addItems({tr("New selection"), tr("Add to selection"), tr("Subtract from selection"),
                       tr("Intersect with selection")});
  form.addRow(tr("Operation:"), &operations);
  QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  form.addRow(&buttons);
  if (exec_dialog(dialog) == QDialog::Accepted && owner && owner == canvas_ && has_active_document()) {
    load_channel_as_selection(ChannelPanel::RowKind::Alpha, channels.currentData().toULongLong(),
                              operations.currentIndex());
  }
}

void MainWindow::save_selection_as_channel() {
  if (!has_active_document() || canvas_ == nullptr) {
    return;
  }
  auto& doc = document();
  if (doc.channels().size() >= doc.maximum_saved_channel_count()) {
    show_status_error(tr("This document has reached the Photoshop channel limit"));
    return;
  }
  try {
    auto pixels = canvas_->selection_as_grayscale();
    const auto id = doc.allocate_channel_id();
    const auto name = doc.next_alpha_channel_name();
    push_undo_snapshot(tr("Save selection as channel"));
    doc.add_channel(DocumentChannel(id, name, DocumentChannelKind::Alpha,
                                    coverage_at_document_depth(doc, std::move(pixels))));
    set_channel_edit_target(ChannelPanel::RowKind::Alpha, id, false, false);
    statusBar()->showMessage(tr("Saved selection as %1").arg(QString::fromStdString(name)));
  } catch (const std::exception& error) {
    QMessageBox::warning(this, tr("Save Selection as Channel"), translate_data_text(error.what()));
  }
}

void MainWindow::load_channel_as_selection() {
  if (channel_panel_ == nullptr) {
    return;
  }
  const auto selected = channel_panel_->selected_row();
  if (!selected.has_value()) {
    return;
  }
  load_channel_as_selection(selected->kind, selected->id);
}

std::optional<MainWindow::ChannelRowPixels> MainWindow::channel_row_pixels(ChannelPanel::RowKind kind, ChannelId id,
                                                                         bool with_color) {
  if (canvas_ == nullptr || !has_active_document() || kind == ChannelPanel::RowKind::QuickMask) {
    return std::nullopt;
  }
  ChannelRowPixels result;
  if (kind == ChannelPanel::RowKind::Alpha || kind == ChannelPanel::RowKind::Spot) {
    const auto* channel = static_cast<const Document&>(document()).find_channel(id);
    if (channel == nullptr) {
      return std::nullopt;
    }
    // Selections and new layers take 8 bits: a 16/32-bit channel arrives narrowed.
    result.gray = channel->pixels().format().bit_depth != BitDepth::UInt8
                      ? convert_pixel_buffer_depth(channel->pixels(), BitDepth::UInt8, SampleKind::Coverage)
                      : channel->pixels();
    result.name = QString::fromStdString(channel->name());
    return result;
  }
  const auto& doc = static_cast<const Document&>(document());
  std::vector<std::uint8_t> merged_alpha;
  PixelBuffer flattened;
  if (doc.color_state().bit_depth == BitDepth::UInt8) {
    flattened = Compositor{}.flatten_rgb8(doc, &merged_alpha);
  } else {
    // 16/32-bit (docs/high-bit-depth.md): the deep composite at the selection's 8 bits.
    const auto rgba = convert_pixel_buffer_depth(Compositor{}.flatten_rgba_deep(doc), BitDepth::UInt8,
                                                 SampleKind::Color);
    flattened = PixelBuffer(doc.width(), doc.height(), PixelFormat::rgb8());
    merged_alpha.resize(static_cast<std::size_t>(doc.width()) * static_cast<std::size_t>(doc.height()));
    for (int y = 0; y < doc.height(); ++y) {
      for (int x = 0; x < doc.width(); ++x) {
        const auto* from = rgba.pixel(x, y);
        auto* to = flattened.pixel(x, y);
        to[0] = from[0];
        to[1] = from[1];
        to[2] = from[2];
        merged_alpha[static_cast<std::size_t>(y) * static_cast<std::size_t>(doc.width()) +
                     static_cast<std::size_t>(x)] = from[3];
      }
    }
  }
  result.gray = PixelBuffer(doc.width(), doc.height(), PixelFormat::gray8());
  // An ink plate's value is where it prints no ink (Photoshop's convention for a CMYK
  // channel), from the white-backed composite separated through the working space.
  std::vector<std::uint8_t> plate_inks;
  const auto space = working_cmyk_space();
  if (is_ink_plate_row(kind)) {
    std::vector<std::uint8_t> on_paper(static_cast<std::size_t>(doc.width()) * static_cast<std::size_t>(doc.height()) *
                                       4U);
    for (int y = 0; y < doc.height(); ++y) {
      const auto source = flattened.row(y);
      for (int x = 0; x < doc.width(); ++x) {
        const auto index = static_cast<std::size_t>(y) * static_cast<std::size_t>(doc.width()) +
                           static_cast<std::size_t>(x);
        const auto* pixel = source.data() + static_cast<std::size_t>(x) * 3U;
        for (std::size_t channel = 0; channel < 3; ++channel) {
          on_paper[index * 4U + channel] = white_backed_component(pixel[channel], merged_alpha[index]);
        }
        on_paper[index * 4U + 3U] = 255;
      }
    }
    plate_inks = space->separate_rgba8(on_paper);
  }
  const std::size_t plate = kind == ChannelPanel::RowKind::Cyan      ? 0
                            : kind == ChannelPanel::RowKind::Magenta ? 1
                            : kind == ChannelPanel::RowKind::Yellow  ? 2
                                                                     : 3;
  // The colored form: a component in its own color over the composite's alpha (stacked in
  // Screen the three rebuild the image), or an ink plate as that ink alone prints on paper
  // (stacked in Multiply the four approximate the print).
  std::array<RgbColor, 256> ink_colors{};
  if (with_color && kind != ChannelPanel::RowKind::Composite) {
    result.color = PixelBuffer(doc.width(), doc.height(), PixelFormat::rgba8());
    if (is_ink_plate_row(kind)) {
      for (std::size_t level = 0; level < ink_colors.size(); ++level) {
        const auto percent = static_cast<double>(level) * 100.0 / 255.0;
        CmykPercent ink;
        (plate == 0 ? ink.cyan : plate == 1 ? ink.magenta : plate == 2 ? ink.yellow : ink.black) = percent;
        ink_colors[level] = space->rgb_from_cmyk(ink);
      }
    }
  }
  const std::size_t component = kind == ChannelPanel::RowKind::Red ? 0 : kind == ChannelPanel::RowKind::Green ? 1 : 2;
  for (int y = 0; y < doc.height(); ++y) {
    const auto source = flattened.row(y);
    auto destination = result.gray.row(y);
    std::uint8_t* colored = result.color.empty() ? nullptr : result.color.row(y).data();
    for (int x = 0; x < doc.width(); ++x) {
      const auto index = static_cast<std::size_t>(y) * static_cast<std::size_t>(doc.width()) +
                         static_cast<std::size_t>(x);
      const auto* pixel = source.data() + static_cast<std::size_t>(x) * 3U;
      const auto red = white_backed_component(pixel[0], merged_alpha[index]);
      const auto green = white_backed_component(pixel[1], merged_alpha[index]);
      const auto blue = white_backed_component(pixel[2], merged_alpha[index]);
      auto& value = destination[static_cast<std::size_t>(x)];
      switch (kind) {
        case ChannelPanel::RowKind::Composite:
          value = channel_selection_luminance(red, green, blue);
          break;
        case ChannelPanel::RowKind::Red:
          value = red;
          break;
        case ChannelPanel::RowKind::Green:
          value = green;
          break;
        case ChannelPanel::RowKind::Blue:
          value = blue;
          break;
        case ChannelPanel::RowKind::Cyan:
        case ChannelPanel::RowKind::Magenta:
        case ChannelPanel::RowKind::Yellow:
        case ChannelPanel::RowKind::Black:
          value = static_cast<std::uint8_t>(255 - plate_inks[index * 4U + plate]);
          break;
        case ChannelPanel::RowKind::Alpha:
        case ChannelPanel::RowKind::Spot:
        case ChannelPanel::RowKind::QuickMask:
          break;
      }
      if (colored == nullptr) {
        continue;
      }
      auto* out = colored + static_cast<std::size_t>(x) * 4U;
      if (is_ink_plate_row(kind)) {
        const auto& ink = ink_colors[plate_inks[index * 4U + plate]];
        out[0] = ink.red;
        out[1] = ink.green;
        out[2] = ink.blue;
        out[3] = 255;
      } else {
        out[0] = 0;
        out[1] = 0;
        out[2] = 0;
        out[component] = pixel[component];
        out[3] = merged_alpha[index];
      }
    }
  }
  switch (kind) {
    case ChannelPanel::RowKind::Composite:
      result.name = tr("Composite");
      break;
    case ChannelPanel::RowKind::Red:
      result.name = tr("Red");
      break;
    case ChannelPanel::RowKind::Green:
      result.name = tr("Green");
      break;
    case ChannelPanel::RowKind::Blue:
      result.name = tr("Blue");
      break;
    case ChannelPanel::RowKind::Cyan:
      result.name = tr("Cyan");
      break;
    case ChannelPanel::RowKind::Magenta:
      result.name = tr("Magenta");
      break;
    case ChannelPanel::RowKind::Yellow:
      result.name = tr("Yellow");
      break;
    case ChannelPanel::RowKind::Black:
      result.name = tr("Black");
      break;
    case ChannelPanel::RowKind::Alpha:
    case ChannelPanel::RowKind::Spot:
    case ChannelPanel::RowKind::QuickMask:
      break;
  }
  return result;
}

void MainWindow::one_click_channel_cutout() {
  if (canvas_ == nullptr || !has_active_document()) {
    show_status_error(tr("Open an image first to run One-Click Channel Cutout"));
    return;
  }
  auto& doc = document();
  const auto active_id = doc.active_layer_id();
  if (!active_id.has_value()) {
    show_status_error(tr("Select a pixel layer to run One-Click Channel Cutout"));
    return;
  }
  const auto* active_layer = static_cast<const Document&>(doc).find_layer(*active_id);
  if (active_layer == nullptr || active_layer->pixels().empty() ||
      active_layer->kind() != LayerKind::Pixel) {
    show_status_error(tr("One-Click Channel Cutout needs an active pixel layer"));
    return;
  }

  // Source = the active pixel layer only (never other layers), at its own offset.
  const QRect layer_rect(active_layer->bounds().x, active_layer->bounds().y,
                         active_layer->bounds().width, active_layer->bounds().height);
  const QRect image_rect(0, 0, doc.width(), doc.height());
  const bool has_selection = canvas_->has_selection() && canvas_->selected_document_rect().has_value();
  const QRect range = has_selection ? canvas_->selected_document_rect().value().intersected(image_rect) : image_rect;
  if (range.isEmpty()) {
    show_status_error(tr("The selection is outside the image"));
    return;
  }
  const QRect sample_rect = range.intersected(layer_rect);
  if (sample_rect.isEmpty()) {
    show_status_error(tr("The selection does not overlap the active layer"));
    return;
  }

  // Normalize the active layer to 8-bit RGBA into the document-sized image for preview,
  // and crop the actual working region into `src`.
  PixelBuffer full_rgba(doc.width(), doc.height(), PixelFormat::rgba8());
  full_rgba.clear(0);
  const auto& layer_px = active_layer->pixels();
  const auto channels = layer_px.format().channels;
  // Clamp against BOTH the source layer's real pixel extent and the document-sized
  // destination. A cutout-produced layer can report bounds larger than its pixel buffer
  // (or extending outside the document after depth conversion); trusting layer_rect alone
  // used to call full_rgba.pixel() out of range, which throws and aborts the app.
  const int dst_x0 = std::max(0, layer_rect.left() - image_rect.left());
  const int dst_y0 = std::max(0, layer_rect.top() - image_rect.top());
  const int dst_x1 = std::min(doc.width() - 1, layer_rect.right() - image_rect.left());
  const int dst_y1 = std::min(doc.height() - 1, layer_rect.bottom() - image_rect.top());
  for (int dy = dst_y0; dy <= dst_y1; ++dy) {
    for (int dx = dst_x0; dx <= dst_x1; ++dx) {
      const int lx = dx + image_rect.left() - layer_rect.x();
      const int ly = dy + image_rect.top() - layer_rect.y();
      if (lx < 0 || ly < 0 || lx >= layer_px.width() || ly >= layer_px.height()) continue;
      const auto* p = layer_px.pixel(lx, ly);
      auto* d = full_rgba.pixel(dx, dy);
      d[0] = channels >= 3 ? p[0] : p[0];
      d[1] = channels >= 3 ? p[1] : p[0];
      d[2] = channels >= 3 ? p[2] : p[0];
      d[3] = channels == 4 ? p[3] : 255;
    }
  }
  PixelBuffer src(sample_rect.width(), sample_rect.height(), PixelFormat::rgba8());
  for (int y = 0; y < src.height(); ++y) {
    std::copy_n(full_rgba.pixel(sample_rect.x(), sample_rect.y() + y),
                static_cast<std::size_t>(src.width()) * 4U, src.row(y).data());
  }
  // Selection coverage inside the working region (feather preserved).
  std::vector<std::uint8_t> coverage(static_cast<std::size_t>(src.width()) * static_cast<std::size_t>(src.height()), 255);
  if (has_selection) {
    const auto cov_buffer = canvas_->selection_coverage_buffer(sample_rect);
    if (!cov_buffer.empty()) {
      for (int y = 0; y < cov_buffer.height(); ++y) {
        std::copy_n(cov_buffer.row(y).data(), static_cast<std::size_t>(cov_buffer.width()),
                    coverage.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(src.width()));
      }
    }
  }

  // Four fixed-order channels from the active layer's own pixels.
  struct ChannelChoice {
    QString name;
    PixelBuffer gray;
    QPixmap thumb;
    int contrast{0};
  };
  std::vector<ChannelChoice> choices;
  const std::array<QString, 4> names{{tr("Original gray"), tr("Red"), tr("Green"), tr("Blue")}};
  for (int c = 0; c < 4; ++c) {
    PixelBuffer gray(src.width(), src.height(), PixelFormat::gray8());
    for (int y = 0; y < src.height(); ++y) {
      const auto* row = src.row(y).data();
      auto* dst = gray.row(y).data();
      for (int x = 0; x < src.width(); ++x) {
        const auto* p = row + static_cast<std::size_t>(x) * 4U;
        dst[x] = c == 0 ? channel_selection_luminance(p[0], p[1], p[2]) : p[c - 1];
      }
    }
    choices.push_back(ChannelChoice{names[static_cast<std::size_t>(c)], gray, {}, cutout_contrast_score(gray)});
  }
  int recommended = 0;
  for (int c = 1; c < 4; ++c) {
    if (choices[static_cast<std::size_t>(c)].contrast > choices[static_cast<std::size_t>(recommended)].contrast) {
      recommended = c;
    }
  }
  // Same local crop for every channel thumbnail.
  const QRect local(0, 0, src.width(), src.height());
  for (auto& choice : choices) choice.thumb = cutout_channel_thumbnail(choice.gray, local, QSize(60, 42));

  // Levels defaults: estimate from the recommended channel's histogram (1st/99th pct),
  // biased to keep faint strokes. Dark-stroke = invert, light-stroke = no invert.
  std::array<int, 256> hist{};
  int histogramChannel = -1;
  const auto auto_levels = [&](int channel) {
    const auto& g = choices[static_cast<std::size_t>(channel)].gray;

    const auto* data = g.data().data();
    const std::size_t count = g.data().size();
    if (histogramChannel != channel) {
      histogramChannel = channel;
      hist.fill(0);
      for (std::size_t i = 0; i < count; ++i) ++hist[data[i]];
    }
    const std::uint64_t total = count;
    std::uint64_t run = 0;
    int lo = 0, hi = 255;
    for (int i = 0; i < 256; ++i) { run += hist[static_cast<std::size_t>(i)]; if (run >= total / 100) { lo = i; break; } }
    run = 0;
    for (int i = 255; i >= 0; --i) { run += hist[static_cast<std::size_t>(i)]; if (run >= total - total / 100) { hi = i; break; } }
    return std::pair{std::clamp(lo + 8, 0, 200), std::clamp(hi - 8, 55, 255)};
  };

  QPointer<CanvasWidget> owner = canvas_;
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("channelCutoutDialog"));
  dialog.setWindowTitle(tr("One-Click Channel Cutout"));
  auto* root = new QVBoxLayout(&dialog);

  auto* scope = new QLabel(has_selection ? tr("Source: current layer · selection only")
                                         : tr("Source: current layer · whole image"), &dialog);
  scope->setStyleSheet(QStringLiteral("color:#888;"));
  root->addWidget(scope);

  auto* body = new QHBoxLayout();
  // ---- left: three-view preview ----
  auto* left = new QVBoxLayout();
  auto* views = new QButtonGroup(&dialog);
  views->setObjectName(QStringLiteral("channelCutoutView"));
  auto* viewRow = new QHBoxLayout();
  viewRow->setSpacing(4);
  for (int i = 0; i < 3; ++i) {
    auto* button = new QPushButton(&dialog);
    button->setCheckable(true);
    button->setAutoDefault(false);
    button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    views->addButton(button, i);
    viewRow->addWidget(button, 1);
  }
  const auto translateViews = [views] {
    views->button(0)->setText(tr("Original"));
    views->button(1)->setText(tr("Transparent result"));
    views->button(2)->setText(tr("Mask"));
  };
  translateViews();
  const int last_preview = app_settings().value("channelCutout/preview", 1).toInt();
  views->button(last_preview >= 0 && last_preview <= 2 ? last_preview : 1)->setChecked(true);
  connect(views, &QButtonGroup::idClicked, &dialog, [](int id) {
    app_settings().setValue("channelCutout/preview", id);
  });
  left->addLayout(viewRow);
  auto* preview = new QLabel(&dialog);
  preview->setObjectName(QStringLiteral("channelCutoutPreview"));
  preview->setAlignment(Qt::AlignCenter);
  preview->setMinimumSize(360, 260);
  preview->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
  preview->setStyleSheet(QStringLiteral("background:#3a3a3a; border:1px solid #555;"));
  left->addWidget(preview, 1);
  auto* zoom_row = new QHBoxLayout();
  auto* zoomTitle = new QLabel(tr("Zoom"), &dialog);
  zoom_row->addWidget(zoomTitle);
  auto* zoom_slider = new QSlider(Qt::Horizontal, &dialog);
  // Fine control up to 200%, then one octave per 100 slider steps, up to canvas zoom.
  zoom_slider->setObjectName("channelCutoutZoom");
  zoom_slider->setRange(1, 800);
  const auto percentAt = [](int step) {
    return step <= 200 ? step : qRound(200.0 * std::exp2((step - 200) / 100.0));
  };
  const auto zoomStep = [](int percent) {
    return percent <= 200 ? percent : 200 + qFloor(100.0 * std::log2(percent / 200.0));
  };
  const auto zoomPercent = [&] { return percentAt(zoom_slider->value()); };
  zoom_slider->setValue(100);
  auto* zoom_label = new QLabel(QStringLiteral("100%"), &dialog);
  zoom_row->addWidget(zoom_slider, 1);
  zoom_row->addWidget(zoom_label);
  left->addLayout(zoom_row);
  auto* fit_button = new QPushButton(tr("Fit window"), &dialog);
  zoom_row->addWidget(fit_button);
  body->addLayout(left, 3);

  // ---- right: channel / levels / output ----
  auto* right = new QVBoxLayout();
  auto* channelsTitle = new QLabel(tr("01  Choose channel"), &dialog);
  right->addWidget(channelsTitle);
  auto* channel_group = new QButtonGroup(&dialog);
  channel_group->setExclusive(true);
  std::array<QLabel*,4> channelLabels{};
  auto* channel_row = new QHBoxLayout();
  for (int c = 0; c < 4; ++c) {
    auto* cell = new QVBoxLayout();
    cell->setSpacing(2);
    auto* button = new QToolButton(&dialog);
    button->setCheckable(true);
    button->setChecked(c == recommended);
    button->setToolButtonStyle(Qt::ToolButtonIconOnly);
    button->setIconSize(QSize(60, 42));
    button->setIcon(choices[static_cast<std::size_t>(c)].thumb);
    button->setObjectName(QStringLiteral("channelCutoutChannel%1").arg(c));
    channel_group->addButton(button, c);
    cell->addWidget(button, 0, Qt::AlignHCenter);
    auto* name_label = new QLabel(choices[static_cast<std::size_t>(c)].name, &dialog);
    name_label->setAlignment(Qt::AlignHCenter);
    name_label->setObjectName(c == recommended ? QStringLiteral("channelCutoutNameRecommended")
                                               : QStringLiteral("channelCutoutName"));
    channelLabels[c] = name_label;
    cell->addWidget(name_label);
    channel_row->addLayout(cell);
  }
  right->addLayout(channel_row);

  auto* levelsTitle = new QLabel(tr("02  Adjust levels"), &dialog);
  right->addWidget(levelsTitle);
  auto* polarity_combo = new QComboBox(&dialog);
  polarity_combo->addItems({tr("Dark strokes"), tr("Light strokes")});
  right->addWidget(polarity_combo);

  const auto make_slider = [&dialog, right](QLabel* title, int value) {
    auto* row = new QHBoxLayout();
    row->addWidget(title);
    auto* slider = new QSlider(Qt::Horizontal, &dialog);
    slider->setRange(0, 120);
    slider->setValue(value);
    row->addWidget(slider, 1);
    right->addLayout(row);
    return slider;
  };
  auto* inkTitle = new QLabel(tr("Deepen strokes"), &dialog);
  auto* ink_slider = make_slider(inkTitle, 20);
  auto* bgTitle = new QLabel(tr("Remove paper background"), &dialog);
  auto* bg_slider = make_slider(bgTitle, 30);
  auto* boldTitle = new QLabel(&dialog);
  auto* bold = make_slider(boldTitle, 0);
  bold->setRange(0, 20);
  bold->setPageStep(1);
  bold->setObjectName("channelCutoutBold");
  const auto updateBold = [&] {
    const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
    boldTitle->setText((zh ? QStringLiteral("加粗  %1 px") : QStringLiteral("Thicken  %1 px")).arg(bold->value()/10.,0,'f',1));
  };
  updateBold();

  auto* advanced = new QGroupBox(tr("Advanced"), &dialog);
  advanced->setObjectName("channelCutoutAdvanced");
  auto* advanced_layout = new QVBoxLayout(advanced);
  auto* blackPoint = new QSpinBox(advanced);
  auto* whitePoint = new QSpinBox(advanced);
  const auto levelsControl = make_levels_input_control(advanced, blackPoint, whitePoint);
  auto* gammaPoint = levelsControl.gamma;
  blackPoint->setObjectName("cutoutBlack");
  whitePoint->setObjectName("cutoutWhite");
  gammaPoint->setObjectName("cutoutGamma");
  blackPoint->setRange(0, 254);
  whitePoint->setRange(1, 255);
  gammaPoint->setRange(10, 999);
  gammaPoint->setValue(100);
  advanced_layout->addWidget(levelsControl.graph);
  auto* points = new QHBoxLayout;
  advanced_layout->addLayout(points);
  auto addPoint = [&](QSpinBox* field, const QString& text) {
    auto* column = new QVBoxLayout;
    auto* label = new QLabel(text, advanced);
    label->setBuddy(field);
    label->setAlignment(Qt::AlignCenter);
    field->setAlignment(Qt::AlignCenter);
    field->setKeyboardTracking(false);
    column->addWidget(label);
    column->addWidget(field);
    points->addLayout(column, 1);
    return label;
  };
  auto* blackTitle = addPoint(blackPoint, tr("Black point"));
  auto* gammaTitle = addPoint(gammaPoint, tr("Gamma"));
  auto* whiteTitle = addPoint(whitePoint, tr("White point"));
  auto* auto_button = new QPushButton(tr("Restore automatic"), &dialog);
  advanced_layout->addWidget(auto_button);
  right->addWidget(advanced);

  right->addStretch();
  auto* outputTitle = new QLabel(tr("03  Output"), &dialog);
  right->addWidget(outputTitle);
  auto* output_combo = new QComboBox(&dialog);
  output_combo->setObjectName(QStringLiteral("channelCutoutOutput"));
  output_combo->addItem(tr("New layer (keep original)"), 0);
  output_combo->addItem(tr("Generate selection"), 1);
  output_combo->addItem(tr("Add layer mask (coming soon)"), 2);
  output_combo->setItemData(2, false, Qt::ItemIsEnabled);
  right->addWidget(output_combo);

  // Color fill: recolor the cut-out pixels to pure black, red, or a custom color.
  auto* fill_check = new QCheckBox(tr("Fill color"), &dialog);
  fill_check->setObjectName(QStringLiteral("channelCutoutFillCheck"));
  fill_check->setChecked(false);
  right->addWidget(fill_check);
  QColor fill_color(0, 0, 0);  // default: pure black  // color-literal-ok: ink written to the extracted image
  auto* fill_swatch = new QLabel(&dialog);
  fill_swatch->setObjectName(QStringLiteral("channelCutoutFillSwatch"));
  fill_swatch->setFixedSize(22, 22);
  fill_swatch->setFrameShape(QFrame::Box);
  auto* fill_pure_black = new QPushButton(tr("Pure black"), &dialog);
  auto* fill_red = new QPushButton(tr("Red"), &dialog);
  auto* fill_custom = new QPushButton(tr("Custom..."), &dialog);
  auto* fill_row = new QHBoxLayout();
  fill_row->setContentsMargins(0, 0, 0, 0);
  fill_row->addWidget(fill_swatch);
  fill_row->addWidget(fill_pure_black);
  fill_row->addWidget(fill_red);
  fill_row->addWidget(fill_custom, 1);
  right->addLayout(fill_row);
  body->addLayout(right, 2);
  root->addLayout(body, 1);

  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
  auto* apply_button = buttons->addButton(tr("Cut out new layer"), QDialogButtonBox::AcceptRole);
  root->addWidget(buttons);

  // The visible black and white points are the values used by both preview and output.
  const auto compute_levels = [&] {
    return CutoutLevels{blackPoint->value(), whitePoint->value(),
                        gammaPoint->value() / 100.0, polarity_combo->currentIndex() == 0};
  };
  const auto sync_advanced = [&](bool black = true, bool white = true) {
    QSignalBlocker b1(blackPoint), b2(whitePoint);
    const auto bw = auto_levels(channel_group->checkedId());
    levelsControl.set_histogram(hist);
    if (black) blackPoint->setValue(std::min(bw.first - ink_slider->value()/2,
                                             white ? 254 : whitePoint->value()-1));
    if (white) whitePoint->setValue(std::max(blackPoint->value()+1, bw.second + bg_slider->value()));
  };
  // Store local repairs independently of the levels so changing channels never loses a stroke.
  auto* tools = new QHBoxLayout;
  auto* repair = new QCheckBox(tr("Repair"), &dialog);
  repair->setObjectName("cutoutRepair");
  auto* picker = new BrushTipPicker(brush_tip_library(), &dialog);
  picker->set_current_tip_id(builtin_round_brush_tip_id());
  auto* diameter = new QSpinBox(&dialog);
  diameter->setRange(1,512); diameter->setValue(24); diameter->setSuffix(" px");
  auto* hardness = new QSpinBox(&dialog);
  hardness->setRange(0,100); hardness->setValue(85); hardness->setSuffix("%");
  tools->addWidget(repair);tools->addWidget(picker);
  auto* sizeTitle = new QLabel(tr("Size"), &dialog);
  tools->addWidget(sizeTitle);tools->addWidget(diameter);
  auto* hardnessTitle = new QLabel(tr("Hardness"), &dialog);
  tools->addWidget(hardnessTitle);tools->addWidget(hardness);
  left->addLayout(tools);
  auto* bottom = new QHBoxLayout;
  auto* mode = new QComboBox(&dialog);
  mode->addItems({tr("Restore original"),tr("Paint color"),tr("Erase repair")});
  auto* paintColor = new QPushButton("#ffffff",&dialog);
  auto* back = new QPushButton(tr("Undo stroke"),&dialog);
  back->setEnabled(false);
  bottom->addWidget(mode);bottom->addWidget(paintColor);bottom->addStretch();bottom->addWidget(back);
  left->addLayout(bottom);
  QImage strokes;
  QList<QImage> history;
  QColor chosenInk(Qt::white);  // color-literal-ok: ink written to the extracted image
  connect(paintColor,&QPushButton::clicked,&dialog,[&]{
    if(auto c=request_patchy_color(&dialog,chosenInk,tr("Paint color"),[](QColor){})){
      chosenInk=*c;paintColor->setText(c->name());mode->setCurrentIndex(1);
    }
  });
  connect(repair,&QCheckBox::toggled,&dialog,[&](bool on){
    preview->setCursor(on?Qt::CrossCursor:Qt::ArrowCursor);
    if(on && views->checkedId()==0)views->button(1)->setChecked(true);
  });
  connect(mode,&QComboBox::currentIndexChanged,&dialog,[&]{repair->setChecked(true);});
  connect(picker,&BrushTipPicker::tip_selected,&dialog,[&](const QString& tip){
    picker->set_current_tip_id(tip);repair->setChecked(true);
  });
  const auto compose=[&](std::vector<std::uint8_t>& alpha) {
    PixelBuffer painted=src;
    if(strokes.isNull())return painted;
    for(int y=0;y<src.height();++y){
      auto* out=painted.row(y).data();
      const auto* ink=reinterpret_cast<const QRgb*>(strokes.constScanLine(y));
      for(int x=0;x<src.width();++x,out+=4){
        const auto index=std::size_t(y)*src.width()+x;
        const int a=qAlpha(ink[x]);
        if(!a || !coverage[index])continue;
        const int base=alpha[index]*(255-a);
        const int top=coverage[index]*a;
        const int sum=base+top;
        const int rgb[]={qRed(ink[x]),qGreen(ink[x]),qBlue(ink[x])};
        const int flat[]={fill_color.red(),fill_color.green(),fill_color.blue()};
        for(int c=0;c<3;++c)out[c]=(rgb[c]*top+(fill_check->isChecked()?flat[c]:out[c])*base+sum/2)/sum;
        alpha[index]=(sum+127)/255;
      }
    }
    return painted;
  };
  // Spread the strongest neighbouring ink, never the white paper underneath it.
  const auto spread = [&](PixelBuffer& painted, std::vector<std::uint8_t>& alpha) {
    const int w = painted.width(), h = painted.height();
    for (int pass = 0; pass < bold->value(); pass+=10) {
      const auto before = alpha;
      const PixelBuffer ink = painted;
      for (int y = 0; y < h; ++y) {
        auto* out = painted.row(y).data();
        for (int x = 0; x < w; ++x, out += 4) {
          const auto i = std::size_t(y) * w + x;
          if (before[i] >= coverage[i]) continue;
          auto best = i;
          for (auto j : {x ? i-1 : i, x+1<w ? i+1 : i, y ? i-w : i, y+1<h ? i+w : i}) {
            if (before[j] > before[best]) best = j;
          }
          if (best == i) continue;
          const int amount = std::min(10, bold->value()-pass);
          alpha[i] = before[i]+((std::min(coverage[i], before[best])-before[i])*amount+5)/10;
          std::copy_n(ink.row(static_cast<int>(best / w)).data() + 4 * (best % w), 3, out);
        }
      }
    }
  };
  // Panning only resamples the visible region. Cache the mask and the
  // composited repair pixels until a level, channel or stroke changes.
  QPoint offset;
  std::vector<std::uint8_t> previewAlpha;
  std::optional<PixelBuffer> repaired;
  const auto renderPreview = [&] {
    if (previewAlpha.empty()) return;
    const double zoom = zoomPercent() / 100.0;
    const auto view = static_cast<CutoutView>(views->checkedId());
    const QSize vp = preview->size() - QSize(4, 4);
    const std::optional<QColor> fill = fill_check->isChecked() ? std::optional<QColor>(fill_color) : std::nullopt;
    const int limitX=std::max(0,(vp.width()+qRound(src.width()*zoom))/2-32);
    const int limitY=std::max(0,(vp.height()+qRound(src.height()*zoom))/2-32);
    offset.setX(std::clamp(offset.x(),-limitX,limitX));
    offset.setY(std::clamp(offset.y(),-limitY,limitY));
    preview->setPixmap(QPixmap::fromImage(cutout_render_view(repaired ? *repaired : src,
        previewAlpha,view,vp,zoom,offset,repaired ? std::nullopt : fill)));
  };
  const auto refresh = [&] {
    levelsControl.set_levels(blackPoint->value(), whitePoint->value(), gammaPoint->value());
    const int channel = channel_group->checkedId() < 0 ? recommended : channel_group->checkedId();
    const auto levels = compute_levels();
    const auto lut = cutout_levels_lut(levels);
    previewAlpha = cutout_alpha(choices[static_cast<std::size_t>(channel)].gray, lut, coverage);
    repaired.reset();
    if((!strokes.isNull() || bold->value()) && static_cast<CutoutView>(views->checkedId())!=CutoutView::Source){
      repaired.emplace(compose(previewAlpha));
      auto& painted=*repaired;
      const std::optional<QColor> fill = fill_check->isChecked() ? std::optional<QColor>(fill_color) : std::nullopt;
      if(fill)for(int y=0;y<src.height();++y){
        auto* row=painted.row(y).data();
        for(int x=0;x<src.width();++x,row+=4)if(strokes.isNull() || !qAlpha(strokes.pixel(x,y))){
          row[0]=fill->red();row[1]=fill->green();row[2]=fill->blue();
        }
      }
      spread(painted, previewAlpha);
    }
    renderPreview();
    zoom_label->setText(QStringLiteral("%1%").arg(zoomPercent()));
    apply_button->setText(output_combo->currentData().toInt() == 1 ? tr("Generate selection")
                                                                    : tr("Cut out new layer"));
  };
  const auto update_fill_swatch = [&] {
    fill_swatch->setStyleSheet(QStringLiteral("background:%1;").arg(fill_color.name(QColor::HexRgb)));
    fill_swatch->setToolTip(fill_color.name(QColor::HexRgb));
  };
  const auto on_channel = [&](int id) { Q_UNUSED(id); sync_advanced(); refresh(); };
  connect(channel_group, &QButtonGroup::idClicked, &dialog, on_channel);
  connect(polarity_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dialog, [&] { refresh(); });
  connect(bold, &QSlider::valueChanged, &dialog, [&] { updateBold(); refresh(); });
  connect(ink_slider, &QSlider::valueChanged, &dialog, [&] { sync_advanced(true,false); refresh(); });
  connect(bg_slider, &QSlider::valueChanged, &dialog, [&] { sync_advanced(false,true); refresh(); });
  connect(blackPoint, &QSpinBox::valueChanged, &dialog, [&](int value) {
    QSignalBlocker guard(whitePoint);
    if (whitePoint->value() <= value) whitePoint->setValue(value+1);
    refresh();
  });
  connect(whitePoint, &QSpinBox::valueChanged, &dialog, [&](int value) {
    QSignalBlocker guard(blackPoint);
    if (blackPoint->value() >= value) blackPoint->setValue(value-1);
    refresh();
  });
  connect(gammaPoint, &QSpinBox::valueChanged, &dialog, [&] { refresh(); });
  connect(auto_button, &QPushButton::clicked, &dialog, [&] {
    QSignalBlocker b1(gammaPoint), b2(ink_slider), b3(bg_slider), b4(bold);
    bold->setValue(0);
    updateBold();
    gammaPoint->setValue(100);
    ink_slider->setValue(20);
    bg_slider->setValue(30);
    sync_advanced();
    refresh();
  });
  connect(views, &QButtonGroup::idToggled, &dialog, [&](int, bool checked) { if (checked) refresh(); });
  int previousZoom=zoomPercent();
  connect(zoom_slider, &QSlider::valueChanged, &dialog, [&](int step) {
    const int value=percentAt(step);
    offset=offset*(double(value)/previousZoom);
    previousZoom=value;
    renderPreview();
    zoom_label->setText(QStringLiteral("%1%").arg(value));
  });
  const auto fitPreview=[&] {
    offset={};
    const auto vp=preview->size()-QSize(4,4);
    int percent=qFloor(100.*std::min(double(vp.width())/src.width(),double(vp.height())/src.height()));
    const int value=std::clamp(zoomStep(percent),zoom_slider->minimum(),zoom_slider->maximum());
    if(value==zoom_slider->value())renderPreview();
    else zoom_slider->setValue(value);
  };
  connect(fit_button, &QPushButton::clicked, &dialog, fitPreview);
  connect(output_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dialog, [&] { refresh(); });
  connect(fill_check, &QCheckBox::toggled, &dialog, [&] { refresh(); });
  connect(fill_pure_black, &QPushButton::clicked, &dialog, [&] {
    fill_color = QColor(0, 0, 0);  // color-literal-ok: ink written to the extracted image
    fill_check->setChecked(true);
    update_fill_swatch();
    refresh();
  });
  connect(fill_red, &QPushButton::clicked, &dialog, [&] {
    fill_color = QColor(220, 38, 38);  // color-literal-ok: ink written to the extracted image
    fill_check->setChecked(true);
    update_fill_swatch();
    refresh();
  });
  connect(fill_custom, &QPushButton::clicked, &dialog, [&] {
    // Use the app's own Figma-style picker instead of the platform-native color wheel.
    // Live preview while dragging inside the picker; commit on OK, revert on Cancel.
    const QColor before = fill_color;
    const auto chosen = request_patchy_color(&dialog, before, tr("Choose fill color"),
                                             [&](QColor live) {
                                               fill_color = live;
                                               fill_check->setChecked(true);
                                               update_fill_swatch();
                                               refresh();
                                             });
    if (chosen.has_value()) {
      fill_color = *chosen;
      fill_check->setChecked(true);
    } else {
      fill_color = before;  // Cancel restores the color that was shown on entry.
    }
    update_fill_swatch();
    refresh();
  });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);

  preview->setToolTip(tr("Pan with middle drag or Space + left drag. Scroll to zoom."));
  connect(back,&QPushButton::clicked,&dialog,[&]{
    if(!history.isEmpty())strokes=history.takeLast();
    back->setEnabled(!history.isEmpty());refresh();
  });
  QPointF last;
  ScaledBrushTip stamp;
  bool drawing=false;
  bool space=false;
  Qt::MouseButton panButton=Qt::NoButton;
  QPoint dragOrigin;
  const auto retranslate = [&] {
    const auto items = [](QComboBox* box, const QStringList& labels) {
      QSignalBlocker guard(box);
      for (int i=0; i<labels.size(); ++i) box->setItemText(i,labels[i]);
    };
    dialog.setWindowTitle(tr("One-Click Channel Cutout"));
    scope->setText(has_selection ? tr("Source: current layer · selection only") : tr("Source: current layer · whole image"));
    translateViews();
    zoomTitle->setText(tr("Zoom"));
    fit_button->setText(tr("Fit window"));
    channelsTitle->setText(tr("01  Choose channel"));
    const std::array<QString,4> labels{tr("Original gray"),tr("Red"),tr("Green"),tr("Blue")};
    for (int i=0;i<4;++i) channelLabels[i]->setText(labels[i]);
    levelsTitle->setText(tr("02  Adjust levels"));
    items(polarity_combo,{tr("Dark strokes"),tr("Light strokes")});
    updateBold();
    inkTitle->setText(tr("Deepen strokes"));
    bgTitle->setText(tr("Remove paper background"));
    advanced->setTitle(tr("Advanced"));
    blackTitle->setText(tr("Black point"));
    whiteTitle->setText(tr("White point"));
    gammaTitle->setText(tr("Gamma"));
    auto_button->setText(tr("Restore automatic"));
    outputTitle->setText(tr("03  Output"));
    items(output_combo,{tr("New layer (keep original)"),tr("Generate selection"),tr("Add layer mask (coming soon)")});
    fill_check->setText(tr("Fill color"));
    fill_pure_black->setText(tr("Pure black"));
    fill_red->setText(tr("Red"));
    fill_custom->setText(tr("Custom..."));
    repair->setText(tr("Repair"));
    sizeTitle->setText(tr("Size"));
    hardnessTitle->setText(tr("Hardness"));
    items(mode,{tr("Restore original"),tr("Paint color"),tr("Erase repair")});
    back->setText(tr("Undo stroke"));
    preview->setToolTip(tr("Pan with middle drag or Space + left drag. Scroll to zoom."));
    apply_button->setText(output_combo->currentData().toInt()==1 ? tr("Generate selection") : tr("Cut out new layer"));
  };
  CutoutInput input;
  input.handle=[&](QObject* target,QEvent* event){
    const auto type=event->type();
    if(target==&dialog && type==QEvent::LanguageChange) retranslate();
    if(target==&dialog && type==QEvent::WindowDeactivate){
      space=drawing=false;
      panButton=Qt::NoButton;
      preview->unsetCursor();
    }
    if(type==QEvent::KeyPress || type==QEvent::KeyRelease || type==QEvent::ShortcutOverride){
      auto* key=static_cast<QKeyEvent*>(event);
      auto* widget=qobject_cast<QWidget*>(target);
      if(key->key()!=Qt::Key_Space || !widget || widget->window()!=&dialog ||
         (!space && key->modifiers()!=Qt::NoModifier))return false;
      key->accept();
      if(type!=QEvent::ShortcutOverride && !key->isAutoRepeat()){
        space=type==QEvent::KeyPress;
        if(!panButton){
          if(space)preview->setCursor(Qt::OpenHandCursor);
          else preview->unsetCursor();
        }
      }
      return true;
    }
    if(target!=preview)return false;
    if(type==QEvent::Resize)renderPreview();
    if(type==QEvent::Wheel){
      const int delta=static_cast<QWheelEvent*>(event)->angleDelta().y();
      if(delta && !panButton) {
        const auto anchor=static_cast<QWheelEvent*>(event)->position()-QRectF(preview->rect()).center();
        const int step=std::clamp(zoom_slider->value()+(delta>0?10:-10),zoom_slider->minimum(),zoom_slider->maximum());
        const double ratio=double(percentAt(step))/zoomPercent();
        offset=(offset+anchor*(1.0/ratio-1.0)).toPoint();
        zoom_slider->setValue(step);
      }
      return true;
    }
    const bool begin=type==QEvent::MouseButtonPress || type==QEvent::MouseButtonDblClick;
    if(!begin && type!=QEvent::MouseMove && type!=QEvent::MouseButtonRelease)return false;
    auto* mouse=static_cast<QMouseEvent*>(event);
    if(panButton){
      if(type==QEvent::MouseMove){
        offset=mouse->position().toPoint()-dragOrigin;
        renderPreview();
      }else if(type==QEvent::MouseButtonRelease && mouse->button()==panButton){
        panButton=Qt::NoButton;
        if(space)preview->setCursor(Qt::OpenHandCursor);
        else preview->unsetCursor();
      }
      return true;
    }
    if(begin && (mouse->button()==Qt::MiddleButton || (space && mouse->button()==Qt::LeftButton))){
      drawing=false;
      panButton=mouse->button();
      dragOrigin=mouse->position().toPoint()-offset;
      preview->setCursor(Qt::ClosedHandCursor);
      return true;
    }
    if(type==QEvent::MouseButtonRelease){drawing=false;return false;}
    if(!repair->isChecked() || (!begin && event->type()!=QEvent::MouseMove))return false;
    if(!(mouse->buttons()&Qt::LeftButton)||(!begin&&!drawing))return false;
    const double zoom=zoomPercent()/100.;
    const int w=std::max(1,qRound(src.width()*zoom)),h=std::max(1,qRound(src.height()*zoom));
    const auto vp=preview->size()-QSize(4,4);
    const auto origin=QPoint(2+(vp.width()-w)/2,2+(vp.height()-h)/2)+offset;
    const auto local=mouse->position()-origin;
    const QPointF point(local.x()*src.width()/w,local.y()*src.height()/h);
    const int size=diameter->value();
    if(begin){
      if(!QRectF(0,0,src.width(),src.height()).contains(point))return false;
      if(views->checkedId()==0)views->button(1)->setChecked(true);
      history.push_back(strokes);
      if(strokes.isNull()){
        strokes=QImage(src.width(),src.height(),QImage::Format_ARGB32);
        if(strokes.isNull()){history.removeLast();return false;}
        strokes.fill(Qt::transparent);
      }
      while(history.size()>1 && (history.size()>12 || history.size()*strokes.sizeInBytes()>128*1024*1024))
        history.removeFirst();
      back->setEnabled(true);drawing=true;last=point;
      stamp={};
      if(auto tip=brush_tip_library().tip(picker->current_tip_id())){
        stamp=make_scaled_brush_tip(build_brush_tip_mips(*tip),size);
        if(hardness->value()<100)soften_scaled_brush_tip(stamp,qRound(size*(100-hardness->value())/300.));
      }
    }
    const bool square=picker->current_tip_id()==builtin_square_brush_tip_id();
    const int sw=stamp.empty()?size:stamp.width,sh=stamp.empty()?size:stamp.height;
    const int n=std::max(1,int(std::ceil(QLineF(last,point).length()/std::max(1.,size*.16))));
    for(int i=1;i<=n;++i){
      const auto at=last+(point-last)*(double(i)/n);
      const int x0=qFloor(at.x())-sw/2,y0=qFloor(at.y())-sh/2;
      for(int y=std::max(0,y0);y<std::min(src.height(),y0+sh);++y){
        auto* dst=reinterpret_cast<QRgb*>(strokes.scanLine(y));
        for(int x=std::max(0,x0);x<std::min(src.width(),x0+sw);++x){
          double dx=std::abs(x-x0+.5-sw*.5),dy=std::abs(y-y0+.5-sh*.5);
          const double d=(square?std::max(dx,dy):std::hypot(dx,dy))*2/size;
          const int a=stamp.empty()?qRound(255*std::clamp((1.-d)/std::max(.001,1.-hardness->value()/100.),0.,1.))
            :stamp.mask[(y-y0)*sw+x-x0];
          if(!a)continue;
          const auto prev=dst[x];
          const int old=qAlpha(prev)*(255-a)/255;
          if(mode->currentIndex()==2){dst[x]=qRgba(qRed(prev),qGreen(prev),qBlue(prev),old);continue;}
          auto px=src.pixel(x,y);
          const auto c=mode->currentIndex()==1?chosenInk:QColor(px[0],px[1],px[2]);
          const auto mix=[&](int v,int prior){return (v*a+prior*old)/(a+old);};
          dst[x]=qRgba(mix(c.red(),qRed(prev)),mix(c.green(),qGreen(prev)),mix(c.blue(),qBlue(prev)),a+old);
        }
      }
    }
    last=point;refresh();return true;
  };


  sync_advanced();
  update_fill_swatch();
  dialog.resize(900, 620);
  refresh();
  // Requirement: fit the whole preview on first open. The layout is not final until the
  // event loop starts, so defer the fit to the next event-loop turn.
  QTimer::singleShot(0, &dialog, fitPreview);
  qApp->installEventFilter(&input);
  const auto result=exec_dialog(dialog);
  qApp->removeEventFilter(&input);
  if (result != QDialog::Accepted || !owner || owner != canvas_ || !has_active_document()) {
    return;
  }
  const int channel = channel_group->checkedId() < 0 ? recommended : channel_group->checkedId();
  const auto levels = compute_levels();
  const auto lut = cutout_levels_lut(levels);
  auto alpha = cutout_alpha(choices[static_cast<std::size_t>(channel)].gray, lut, coverage);
  auto painted = compose(alpha);
  if (bold->value() && fill_check->isChecked()) {
    for (int y = 0; y < src.height(); ++y) {
      auto* row = painted.row(y).data();
      for (int x = 0; x < src.width(); ++x, row+=4) {
        if (!strokes.isNull() && qAlpha(strokes.pixel(x,y))) continue;
        row[0]=fill_color.red(); row[1]=fill_color.green(); row[2]=fill_color.blue();
      }
    }
  }
  spread(painted, alpha);
  const int output = output_combo->currentData().toInt();

  if (output == 2) {
    show_status_error(tr("Adding a layer mask is not supported in this beta yet"));
    return;
  }

  if (output == 1) {
    // Generate a selection: place the working-region alpha back at its document position.
    PixelBuffer full_gray(doc.width(), doc.height(), PixelFormat::gray8());
    full_gray.clear(0);
    for (int y = 0; y < src.height(); ++y) {
      std::copy_n(alpha.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(src.width()),
                  static_cast<std::size_t>(src.width()), full_gray.row(sample_rect.y() + y).begin() + sample_rect.x());
    }
    canvas_->replace_selection_from_grayscale(full_gray, tr("One-Click Channel Cutout"));
    statusBar()->showMessage(tr("Cutout created as a selection"));
  } else {
    // New layer at original coordinates, using source pixels and the cutout alpha.
    // With color fill enabled, the kept pixels are recolored to the chosen fill color.
    const bool use_fill = fill_check->isChecked();
    PixelBuffer layer_rgba(doc.width(), doc.height(), PixelFormat::rgba8());
    layer_rgba.clear(0);
    for (int y = 0; y < src.height(); ++y) {
      const auto* sp = painted.row(y).data();
      auto* dp = layer_rgba.pixel(sample_rect.x(), sample_rect.y() + y);
      for (int x = 0; x < src.width(); ++x) {
        if (use_fill && !bold->value() && (strokes.isNull() || !qAlpha(strokes.pixel(x,y)))) {
          dp[x * 4U] = static_cast<std::uint8_t>(fill_color.red());
          dp[x * 4U + 1U] = static_cast<std::uint8_t>(fill_color.green());
          dp[x * 4U + 2U] = static_cast<std::uint8_t>(fill_color.blue());
        } else {
          dp[x * 4U] = sp[x * 4U];
          dp[x * 4U + 1U] = sp[x * 4U + 1U];
          dp[x * 4U + 2U] = sp[x * 4U + 2U];
        }
        dp[x * 4U + 3U] = alpha[static_cast<std::size_t>(y) * static_cast<std::size_t>(src.width()) +
                               static_cast<std::size_t>(x)];
      }
    }
    if (const auto depth = std::as_const(doc).color_state().bit_depth; depth != BitDepth::UInt8) {
      layer_rgba = convert_pixel_buffer_depth(layer_rgba, depth, SampleKind::Color);
    }
    set_channel_edit_target(ChannelPanel::RowKind::Composite, 0, false, false);
    auto anchor = active_id;
    if (const auto selected_ids = selected_layer_ids(); !selected_ids.empty()) anchor = selected_ids.front();
    push_undo_snapshot(tr("One-Click Channel Cutout"));
    Layer layer(doc.allocate_layer_id(), tr("Channel Cutout").toStdString(), std::move(layer_rgba));
    const auto layer_id = layer.id();
    layer.set_bounds(Rect{0, 0, doc.width(), doc.height()});
    insert_layer_after_anchor(doc, std::move(layer), anchor);
    doc.set_active_layer(layer_id);
    refresh_layer_list();
    refresh_layer_controls();
    canvas_->document_changed();
    statusBar()->showMessage(tr("Cut out to a new layer"));
  }
}

void MainWindow::load_channel_as_selection(ChannelPanel::RowKind kind, ChannelId id, int operation) {
  const auto pixels = channel_row_pixels(kind, id, false);
  if (!pixels.has_value()) {
    return;
  }
  if (operation == 0) {
    canvas_->replace_selection_from_grayscale(pixels->gray, tr("Load channel as selection"));
    statusBar()->showMessage(tr("Loaded %1 as selection").arg(pixels->name));
    return;
  }
  // Add, subtract and intersect combine the channel with the selection, as a layer thumbnail's
  // Ctrl-click does (main_window_layer_thumbnails.cpp), in one selection history step.
  canvas_->run_selection_command(tr("Load channel as selection"), [this, operation, &pixels] {
    auto coverage = pixels->gray;
    combine_selection_coverage(coverage, operation, canvas_->selection_as_grayscale());
    canvas_->apply_grayscale_to_selection(coverage);
  });
  canvas_->refresh_info_display();
  canvas_->update();
  statusBar()->showMessage(operation == 1   ? tr("Added to the selection")
                           : operation == 2 ? tr("Subtracted from the selection")
                                            : tr("Intersected with the selection"));
}

void MainWindow::new_layer_from_channel(bool in_color) {
  if (channel_panel_ == nullptr || canvas_ == nullptr || !has_active_document()) {
    return;
  }
  const auto selected = channel_panel_->selected_row();
  if (!selected.has_value()) {
    return;
  }
  auto pixels = channel_row_pixels(selected->kind, selected->id, in_color);
  if (!pixels.has_value() || (in_color && pixels->color.empty())) {
    return;
  }
  auto& doc = document();
  PixelBuffer layer_pixels;
  if (in_color) {
    layer_pixels = std::move(pixels->color);
  } else {
    layer_pixels = PixelBuffer(doc.width(), doc.height(), PixelFormat::rgba8());
    for (int y = 0; y < doc.height(); ++y) {
      const auto source = std::as_const(pixels->gray).row(y);
      auto* out = layer_pixels.row(y).data();
      for (std::size_t x = 0; x < static_cast<std::size_t>(doc.width()); ++x) {
        out[x * 4U] = source[x];
        out[x * 4U + 1U] = source[x];
        out[x * 4U + 2U] = source[x];
        out[x * 4U + 3U] = 255;
      }
    }
  }
  if (const auto depth = std::as_const(doc).color_state().bit_depth; depth != BitDepth::UInt8) {
    layer_pixels = convert_pixel_buffer_depth(layer_pixels, depth, SampleKind::Color);
  }
  const auto layer_name = in_color ? pixels->name : tr("%1 channel").arg(pixels->name);
  const auto blend_mode = !in_color                           ? BlendMode::Normal
                          : is_ink_plate_row(selected->kind) ? BlendMode::Multiply
                                                              : BlendMode::Screen;
  // A new layer is layer content: leave the channel view first, so the canvas shows it.
  set_channel_edit_target(ChannelPanel::RowKind::Composite, 0, false, false);
  auto anchor_id = doc.active_layer_id();
  if (const auto selected_ids = selected_layer_ids(); !selected_ids.empty()) {
    anchor_id = selected_ids.front();
  }
  push_undo_snapshot(in_color ? tr("New layer from channel color") : tr("New layer from channel"));
  Layer layer(doc.allocate_layer_id(), layer_name.toStdString(), std::move(layer_pixels));
  const auto layer_id = layer.id();
  layer.set_blend_mode(blend_mode);
  insert_layer_after_anchor(doc, std::move(layer), anchor_id);
  doc.set_active_layer(layer_id);
  refresh_layer_list();
  refresh_layer_controls();
  canvas_->document_changed();
  statusBar()->showMessage(tr("Created layer %1").arg(layer_name));
}

void MainWindow::rename_active_channel() {
  auto* channel = selected_panel_channel();
  if (channel == nullptr || channel->kind() != DocumentChannelKind::Alpha) {
    return;
  }
  bool accepted = false;
  const auto old_name = QString::fromStdString(channel->name());
  const auto name = QInputDialog::getText(this, tr("Rename Channel"), tr("Name:"), QLineEdit::Normal,
                                          old_name, &accepted).trimmed();
  if (!accepted || name.isEmpty() || name == old_name) {
    return;
  }
  const auto id = channel->id();
  push_undo_snapshot(tr("Rename channel"));
  document().rename_channel(id, name.toStdString());
  refresh_channel_panel();
  statusBar()->showMessage(tr("Renamed channel to %1").arg(name));
}

void MainWindow::invert_active_channel() {
  auto* channel = selected_panel_channel();
  if (channel == nullptr || channel->kind() != DocumentChannelKind::Alpha || canvas_ == nullptr) {
    return;
  }
  push_undo_snapshot(tr("Invert channel"));
  invert_coverage(channel->pixels());
  canvas_->grayscale_target_changed(QRect(0, 0, document().width(), document().height()));
  refresh_channel_panel();
  statusBar()->showMessage(tr("Inverted channel"));
}

void MainWindow::delete_active_channel() {
  auto* channel = selected_panel_channel();
  if (channel == nullptr || channel->kind() != DocumentChannelKind::Alpha) {
    return;
  }
  const auto id = channel->id();
  const auto name = QString::fromStdString(channel->name());
  push_undo_snapshot(tr("Delete channel"));
  document().remove_channel(id);
  set_channel_edit_target(ChannelPanel::RowKind::Composite, 0, false, false);
  statusBar()->showMessage(tr("Deleted channel %1").arg(name));
}

void MainWindow::reorder_channels_from_panel(std::vector<ChannelId> order) {
  if (!has_active_document()) {
    return;
  }
  auto& doc = document();
  const auto& current = std::as_const(doc).channels();
  if (order.size() != current.size()) {
    refresh_channel_panel();
    return;
  }
  std::set<ChannelId> unique(order.begin(), order.end());
  if (unique.size() != order.size()) {
    refresh_channel_panel();
    return;
  }
  bool changed = false;
  for (std::size_t index = 0; index < current.size(); ++index) {
    const auto* desired = static_cast<const Document&>(doc).find_channel(order[index]);
    if (desired == nullptr || (current[index].kind() == DocumentChannelKind::Spot && current[index].id() != order[index]) ||
        (desired->kind() == DocumentChannelKind::Spot && desired->id() != current[index].id())) {
      refresh_channel_panel();
      return;
    }
    changed = changed || current[index].id() != order[index];
  }
  if (!changed) {
    return;
  }
  push_undo_snapshot(tr("Reorder channels"));
  for (std::size_t index = 0; index < order.size(); ++index) {
    const auto& channels = static_cast<const Document&>(doc).channels();
    if (channels[index].id() != order[index]) {
      doc.reorder_channel(order[index], index);
    }
  }
  refresh_channel_panel();
  statusBar()->showMessage(tr("Reordered channels"));
}

void MainWindow::refresh_edit_target_chip() {
  if (mask_edit_mode_chip_ == nullptr || canvas_ == nullptr || !has_active_document()) {
    if (mask_edit_mode_chip_ != nullptr) {
      mask_edit_mode_chip_->hide();
    }
    return;
  }
  if (canvas_->quick_mask_active()) {
    mask_edit_mode_chip_->setText(tr("Editing Quick Mask (click to exit)"));
    mask_edit_mode_chip_->setToolTip(quick_mask_options_.selected_areas
        ? tr("Paint black to select, white to mask, or gray for partial selection.")
        : tr("Paint white to select, black to mask, or gray for partial selection."));
    mask_edit_mode_chip_->show();
    return;
  }
  if (canvas_->layer_edit_target() == CanvasWidget::LayerEditTarget::Mask) {
    mask_edit_mode_chip_->setText(tr("Editing layer mask (click to exit)"));
    mask_edit_mode_chip_->setToolTip(
        tr("Paint tools are editing the layer mask. Click to edit the layer pixels again."));
    mask_edit_mode_chip_->show();
    return;
  }
  if (canvas_->editing_smart_filter_mask()) {
    mask_edit_mode_chip_->setText(
        tr("Editing Smart Filter mask (click to exit)"));
    mask_edit_mode_chip_->setToolTip(
        tr("Paint tools are editing the shared Smart Filter mask. Click to edit the layer pixels again."));
    mask_edit_mode_chip_->show();
    return;
  }
  QString component_name;
  switch (canvas_->layer_edit_target()) {
    case CanvasWidget::LayerEditTarget::ComponentRed:
      component_name = tr("Red");
      break;
    case CanvasWidget::LayerEditTarget::ComponentGreen:
      component_name = tr("Green");
      break;
    case CanvasWidget::LayerEditTarget::ComponentBlue:
      component_name = tr("Blue");
      break;
    case CanvasWidget::LayerEditTarget::ComponentCyan:
      component_name = tr("Cyan");
      break;
    case CanvasWidget::LayerEditTarget::ComponentMagenta:
      component_name = tr("Magenta");
      break;
    case CanvasWidget::LayerEditTarget::ComponentYellow:
      component_name = tr("Yellow");
      break;
    case CanvasWidget::LayerEditTarget::ComponentBlack:
      component_name = tr("Black");
      break;
    case CanvasWidget::LayerEditTarget::Content:
    case CanvasWidget::LayerEditTarget::Mask:
    case CanvasWidget::LayerEditTarget::VectorMask:
    case CanvasWidget::LayerEditTarget::DocumentChannel:
    case CanvasWidget::LayerEditTarget::SmartFilterMask:
      break;
  }
  const auto view = canvas_->channel_view();
  if (!component_name.isEmpty() && channel_view_visible_count(view) > 1) {
    component_name.clear();
  }
  if (!component_name.isEmpty()) {
    mask_edit_mode_chip_->setText(tr("Viewing channel: %1 (click to exit)").arg(component_name));
    mask_edit_mode_chip_->setToolTip(tr("Click to return to the composite image."));
    mask_edit_mode_chip_->show();
    return;
  }
  if (!channel_view_is_composite(view) &&
      (CanvasWidget::is_component_preview(canvas_->layer_edit_target()) ||
       canvas_->layer_edit_target() == CanvasWidget::LayerEditTarget::Content)) {
    mask_edit_mode_chip_->setText(tr("Viewing channels: %1 (click to exit)").arg(channel_view_names(view)));
    mask_edit_mode_chip_->setToolTip(tr("Click to show every color channel again."));
    mask_edit_mode_chip_->show();
    return;
  }
  if (canvas_->layer_edit_target() == CanvasWidget::LayerEditTarget::DocumentChannel) {
    const auto* channel = canvas_->active_document_channel_id().has_value()
                              ? static_cast<const Document&>(document()).find_channel(*canvas_->active_document_channel_id())
                              : nullptr;
    if (channel != nullptr) {
      mask_edit_mode_chip_->setText(
          channel->kind() == DocumentChannelKind::Spot
              ? tr("Viewing channel: %1 (click to exit)").arg(QString::fromStdString(channel->name()))
              : tr("Editing channel: %1 (click to exit)").arg(QString::fromStdString(channel->name())));
      mask_edit_mode_chip_->setToolTip(tr("Click to return to the composite image."));
      mask_edit_mode_chip_->show();
      return;
    }
  }
  mask_edit_mode_chip_->hide();
}

void MainWindow::restore_channel_target_after_document_reset(CanvasWidget::LayerEditTarget target,
                                                             std::optional<ChannelId> channel_id,
                                                             CanvasWidget::MaskDisplayMode display_mode) {
  if (canvas_ == nullptr || !has_active_document()) {
    return;
  }
  if (target == CanvasWidget::LayerEditTarget::DocumentChannel && channel_id.has_value() &&
      static_cast<const Document&>(document()).find_channel(*channel_id) != nullptr) {
    canvas_->set_document_channel_edit_target(*channel_id, display_mode);
  } else if (CanvasWidget::is_component_preview(target)) {
    canvas_->set_component_channel_preview(target);
  }
  refresh_channel_panel();
  update_document_action_state();
}

void MainWindow::toggle_quick_mask_mode() {
  if (canvas_ == nullptr || !has_active_document()) {
    return;
  }
  if (preview_dialog_edit_locked()) {
    show_preview_dialog_edit_lock_message();
    refresh_quick_mask_ui();
    return;
  }
  finish_active_text_editor();
  canvas_->finish_free_transform();
  canvas_->finish_warp_transform();
  const auto active = !canvas_->quick_mask_active();
  canvas_->set_quick_mask_active(active);
  refresh_quick_mask_ui();
  statusBar()->showMessage(active ? tr("Entered Quick Mask mode")
                                  : tr("Exited Quick Mask mode"));
}

void MainWindow::apply_quick_mask_options(const QuickMaskOptions& options) {
  quick_mask_options_ = options;
  for (const auto& session : sessions_) {
    if (session != nullptr && session->canvas != nullptr) {
      // A direction change while Quick Mask is on inverts the buffer, so soft coverage,
      // history and the mode itself stay as they are.
      session->canvas->set_quick_mask_selected_areas(options.selected_areas);
      session->canvas->set_quick_mask_overlay(options.color, options.opacity);
    }
  }
  refresh_edit_target_chip();
}

// Every choice shows on the canvases as it is made; Cancel puts the old options back.
void MainWindow::quick_mask_options_dialog(QWidget* parent) {
  const auto previous = quick_mask_options_;
  const auto chosen = request_quick_mask_options(
      parent != nullptr ? parent : this, previous,
      [this](const QuickMaskOptions& options) { apply_quick_mask_options(options); });
  apply_quick_mask_options(chosen.value_or(previous));
  if (!chosen.has_value()) {
    return;
  }
  save_quick_mask_options(*chosen);
  statusBar()->showMessage(chosen->selected_areas
                               ? tr("Paint black to select, white to mask, or gray for partial selection.")
                               : tr("Paint white to select, black to mask, or gray for partial selection."));
}

void MainWindow::refresh_quick_mask_ui() {
  const auto active = canvas_ != nullptr && has_active_document() &&
                      canvas_->quick_mask_active();
  if (quick_mask_action_ != nullptr) {
    const QSignalBlocker blocker(quick_mask_action_);
    quick_mask_action_->setChecked(active);
  }
  refresh_color_buttons();
  refresh_channel_panel();
  update_document_action_state();
  refresh_document_info();
}

}  // namespace patchy::ui
