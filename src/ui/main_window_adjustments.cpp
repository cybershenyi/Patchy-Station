// MainWindow adjustment-layer implementation, split out of main_window.cpp
// (and later re-split; see main_window_filters.cpp and
// main_window_destructive_adjustments.cpp): the New Adjustment Layer menu and
// flows, adjustment-layer build/preview/create/edit plumbing, and the
// adjustment-layer appliers the destructive dialogs also call. Pure function
// moves; behavior must stay identical to the pre-split code.

#include "ui/curves_editor.hpp"
#include "core/layer.hpp"
#include "core/adjustment_layer.hpp"
#include "core/pixel_buffer.hpp"
#include "ui/main_window.hpp"
#include <QStatusBar>
#include <QPushButton>
#include "ui/canvas_widget.hpp"
#include "ui/main_window_shared.hpp"

#include "core/palette.hpp"
#include "ui/action_icons.hpp"
#include "render/compositor.hpp"
#include "ui/image_document_io.hpp"
#include "ui/filter_workflows.hpp"
#include "ui/dialog_utils.hpp"
#include "ui/layer_menu_icons.hpp"
#include "ui/qt_geometry.hpp"
#include "ui/theme_qss.hpp"

#include "ui/localization.hpp"
#include <QDockWidget>
#include <QGroupBox>
#include <QLabel>
#include <QSlider>
#include <QWheelEvent>
#include <QSpinBox>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QAction>
#include <QColor>
#include <QMenu>
#include <QPoint>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStringLiteral>
#include <QtGlobal>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <optional>
#include <utility>
#include <vector>


// Icon resources live in the static patchy_ui library; force registration before first use.
int qInitResources_icons();

namespace patchy::ui {

namespace {

CurvesHistograms curves_histograms_from_composite(const Document& document) {
  std::vector<std::uint8_t> merged_alpha;
  const auto rgb = Compositor{}.flatten_rgb8(document, &merged_alpha);
  return curves_histograms_from_pixels(&rgb, merged_alpha);
}

bool truncate_layer_tree_before(std::vector<Layer>& siblings, LayerId target_id) {
  for (std::size_t index = 0; index < siblings.size(); ++index) {
    if (siblings[index].id() == target_id) {
      siblings.erase(siblings.begin() + static_cast<std::ptrdiff_t>(index), siblings.end());
      return true;
    }
    if (!std::as_const(siblings[index]).children().empty()) {
      auto& children = siblings[index].children();
      if (truncate_layer_tree_before(children, target_id)) {
        siblings.erase(siblings.begin() + static_cast<std::ptrdiff_t>(index + 1U), siblings.end());
        return true;
      }
    }
  }
  return false;
}

// The composite under an adjustment layer, for dialogs that measure their input.
PixelBuffer composite_rgb8_before_adjustment(const Document& document, LayerId adjustment_id) {
  auto input_document = document;
  if (!truncate_layer_tree_before(input_document.layers(), adjustment_id)) {
    return Compositor{}.flatten_rgb8(document);
  }
  return Compositor{}.flatten_rgb8(input_document);
}

CurvesHistograms curves_histograms_before_adjustment(const Document& document, LayerId adjustment_id) {
  auto input_document = document;
  if (!truncate_layer_tree_before(input_document.layers(), adjustment_id)) {
    return curves_histograms_from_composite(document);
  }
  return curves_histograms_from_composite(input_document);
}

bool collect_layers_at_or_above(const std::vector<Layer>& siblings, LayerId target_id,
                                std::vector<LayerId>& hidden) {
  for (std::size_t index = 0; index < siblings.size(); ++index) {
    if (siblings[index].id() == target_id) {
      for (std::size_t hidden_index = index; hidden_index < siblings.size(); ++hidden_index) {
        hidden.push_back(siblings[hidden_index].id());
      }
      return true;
    }
    if (!siblings[index].children().empty() &&
        collect_layers_at_or_above(siblings[index].children(), target_id, hidden)) {
      for (std::size_t hidden_index = index + 1U; hidden_index < siblings.size(); ++hidden_index) {
        hidden.push_back(siblings[hidden_index].id());
      }
      return true;
    }
  }
  return false;
}

QColor curves_sample_before_layer(const Document& document, LayerId layer_id, QPoint point) {
  if (point.x() < 0 || point.y() < 0 || point.x() >= document.width() || point.y() >= document.height()) {
    return {};
  }
  std::vector<LayerId> hidden;
  collect_layers_at_or_above(document.layers(), layer_id, hidden);
  const auto image = qimage_from_document_rect_with_hidden_layers(
      document, QRect(point, QSize(1, 1)), true, hidden);
  return image.isNull() ? QColor{} : image.pixelColor(0, 0);
}

QString studio_color_label(const char* en, const char* zh) {
  return LocalizationManager::instance().current_language().startsWith("zh") ? QString::fromUtf8(zh)
                                                                             : QString::fromLatin1(en);
}

constexpr char color_group_key[] = "patchy.studio.colorGroup";

bool is_color_group(const Layer& layer) {
  if (layer.kind() != LayerKind::Group) return false;
  if (layer.metadata().count(color_group_key)) return true;
  // Other PSD editors may discard private metadata but retain the named native group.
  return layer.name() == "调色大师" || layer.name() == "Color Master" ||
         layer.name() == "颜色和自然饱和度" || layer.name() == "Color and Vibrance";
}

// Keep the controls with the native PSD lookup. The lookup itself remains usable
// in other editors, including when the layer is clipped to its neighbour.
constexpr std::string_view master_prefix = "Patchy.ColorMaster.v1:";
constexpr std::string_view vibrance_prefix = "Patchy.ColorVibrance.v1:";
bool studio_lookup(const AdjustmentSettings& s) {
  return s.kind == AdjustmentKind::ColorLookup &&
         (s.color_lookup.name.starts_with(master_prefix) || s.color_lookup.name.starts_with(vibrance_prefix));
}
AdjustmentSettings decode_master(AdjustmentSettings s) {
  if (!studio_lookup(s)) return s;
  const auto values =
      QString::fromStdString(s.color_lookup.name.substr(s.color_lookup.name.find(':') + 1)).split(',');
  if (values.size() != 9) return s;
  auto& b = s.color_balance;
  b.cyan_red = values[0].toInt();
  b.yellow_blue = -b.cyan_red;
  b.magenta_green = -values[1].toInt();
  s.vibrance.vibrance = values[2].toInt();
  s.vibrance.saturation = values[3].toInt();
  s.hue_saturation.hue_shift = values[4].toInt();
  s.hue_saturation.saturation_delta = values[5].toInt();
  s.hue_saturation.lightness_delta = values[6].toInt();
  s.brightness_contrast.brightness = values[7].toInt();
  s.brightness_contrast.contrast = values[8].toInt();
  return s;
}
AdjustmentSettings master_lookup(AdjustmentSettings s) {
  const auto prefix = s.color_lookup.name.starts_with(vibrance_prefix) ? vibrance_prefix : master_prefix;
  QStringList values;
  for (int v :
       {s.color_balance.cyan_red, -s.color_balance.magenta_green, s.vibrance.vibrance, s.vibrance.saturation,
        s.hue_saturation.hue_shift, s.hue_saturation.saturation_delta, s.hue_saturation.lightness_delta,
        s.brightness_contrast.brightness, s.brightness_contrast.contrast})
    values << QString::number(v);
  constexpr int size = 17;
  std::vector<std::uint16_t> grid;
  grid.reserve(size * size * size * 3);
  const auto byte = [](int n) { return static_cast<std::uint8_t>((n * 255 + 8) / 16); };
  for (int b = 0; b < size; ++b)
    for (int g = 0; g < size; ++g)
      for (int r = 0; r < size; ++r) {
        const RgbColor input{byte(r), byte(g), byte(b)};
        auto output = input;
        for (auto kind : {AdjustmentKind::ColorBalance, AdjustmentKind::Vibrance,
                          AdjustmentKind::HueSaturation, AdjustmentKind::BrightnessContrast}) {
          s.kind = kind;
          output = apply_adjustment_to_color(output, s);
        }
        const auto channel = [](int idx, int from, int to) {
          return std::clamp((idx * 65535 + 8) / 16 + (to - from) * 257, 0, 65535);
        };
        grid.push_back(channel(r, input.red, output.red));
        grid.push_back(channel(g, input.green, output.green));
        grid.push_back(channel(b, input.blue, output.blue));
      }
  s.kind = AdjustmentKind::ColorLookup;
  s.color_lookup.table = make_color_lookup_table(size, std::move(grid));
  s.color_lookup.name = std::string(prefix) + values.join(',').toStdString();
  return s;
}
template <class Control>
class DragOnlyControl final : public Control {
 public:
  using Control::Control;

 protected:
  void wheelEvent(QWheelEvent* event) override { event->ignore(); }
};
}  // namespace

void MainWindow::populate_new_adjustment_layer_menu(QMenu* menu, const QString& object_name_prefix) {
  if (menu == nullptr) {
    return;
  }

  // The icon is the kind's thumbnail symbol, the one its layer shows in the Layers panel, and it
  // stays visible in the menu bar and the row menu (GitHub issue 803).
  center_menu_icons(menu);
  const auto add_adjustment = [this, menu, &object_name_prefix](const char* source, const QString& object_key,
                                                               AdjustmentKind kind, auto callback) {
    auto* action = menu->addAction(adjustment_kind_menu_icon(kind), tr(source));
    keep_menu_action_icon(action);
    bind_action_text(action, source);
    if (!object_name_prefix.isEmpty()) {
      action->setObjectName(object_name_prefix + object_key + QStringLiteral("Action"));
      register_document_action(action);
    }
    connect(action, &QAction::triggered, this, callback);
    return action;
  };
  // Photoshop's New Adjustment Layer ordering puts Brightness/Contrast first.
  // No mnemonic: B and C are taken by Color Balance and Curves.
  add_adjustment(QT_TR_NOOP("Brightness/Contrast..."), QStringLiteral("BrightnessContrastAdjustment"),
                 AdjustmentKind::BrightnessContrast, [this] { new_brightness_contrast_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("&Levels..."), QStringLiteral("LevelsAdjustment"), AdjustmentKind::Levels,
                 [this] { new_levels_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("&Curves..."), QStringLiteral("CurvesAdjustment"), AdjustmentKind::Curves,
                 [this] { new_curves_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("&Hue/Saturation..."), QStringLiteral("HueSaturationAdjustment"),
                 AdjustmentKind::HueSaturation, [this] { new_hue_saturation_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("Color &Balance..."), QStringLiteral("ColorBalanceAdjustment"),
                 AdjustmentKind::ColorBalance, [this] { new_color_balance_adjustment_layer(); });
  // No ellipsis: Invert has no settings, so no dialog opens.
  add_adjustment(QT_TR_NOOP("&Invert"), QStringLiteral("InvertAdjustment"), AdjustmentKind::Invert,
                 [this] { new_invert_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("&Posterize..."), QStringLiteral("PosterizeAdjustment"), AdjustmentKind::Posterize,
                 [this] { new_posterize_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("&Threshold..."), QStringLiteral("ThresholdAdjustment"), AdjustmentKind::Threshold,
                 [this] { new_threshold_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("&Exposure..."), QStringLiteral("ExposureAdjustment"), AdjustmentKind::Exposure,
                 [this] { new_exposure_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("&Vibrance..."), QStringLiteral("VibranceAdjustment"), AdjustmentKind::Vibrance,
                 [this] { new_vibrance_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("Channel &Mixer..."), QStringLiteral("ChannelMixerAdjustment"),
                 AdjustmentKind::ChannelMixer, [this] { new_channel_mixer_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("Photo &Filter..."), QStringLiteral("PhotoFilterAdjustment"), AdjustmentKind::PhotoFilter,
                 [this] { new_photo_filter_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("&Gradient Map..."), QStringLiteral("GradientMapAdjustment"), AdjustmentKind::GradientMap,
                 [this] { new_gradient_map_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("Blac&k && White..."), QStringLiteral("BlackWhiteAdjustment"), AdjustmentKind::BlackWhite,
                 [this] { new_black_white_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("Color L&ookup..."), QStringLiteral("ColorLookupAdjustment"), AdjustmentKind::ColorLookup,
                 [this] { new_color_lookup_adjustment_layer(); });
  add_adjustment(QT_TR_NOOP("&Selective Color..."), QStringLiteral("SelectiveColorAdjustment"),
                 AdjustmentKind::SelectiveColor, [this] { new_selective_color_adjustment_layer(); });
  const auto add_group = [&](bool master) {
    auto* action = menu->addAction(QString());
    const auto key = master ? "ColorMasterAction" : "ColorAndVibranceAction";
    action->setObjectName(object_name_prefix + key);
    register_retranslation([action = QPointer<QAction>(action), master] {
      if (action) action->setText(master ? studio_color_label("Color Master", "调色大师")
                                        : studio_color_label("Color and Vibrance", "颜色和自然饱和度"));
    });
    connect(action, &QAction::triggered, this, [this, master] { new_color_adjustment_group(master); });
    action->setText(master ? studio_color_label("Color Master", "调色大师")
                           : studio_color_label("Color and Vibrance", "颜色和自然饱和度"));
  };
  add_group(false);
  menu->addSeparator();
  add_group(true);
}

void MainWindow::new_color_adjustment_group(bool master) {
  if (!has_active_document() || !canvas_) return;
  const QString name = master ? studio_color_label("Color Master", "调色大师")
                              : studio_color_label("Color and Vibrance", "颜色和自然饱和度");
  AdjustmentSettings initial;
  if (!master) initial.color_lookup.name = vibrance_prefix;
  create_adjustment_layer(name, master_lookup(initial), master);
  reveal_color_properties();
}

void MainWindow::reveal_color_properties() {
  auto* dock = findChild<QDockWidget*>("studio.figmaPropertiesDock");
  if (!dock || !dock->isVisible()) dock = findChild<QDockWidget*>("studio.propertiesDock");
  if (dock) { dock->show(); dock->raise(); }
}

QWidget* MainWindow::build_color_properties() {
  auto* panel = new QWidget;
  panel->setObjectName(QStringLiteral("studioAdjustmentProperties"));
  auto* layout = new QVBoxLayout(panel);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(3);
  auto* title = new QLabel;
  layout->addWidget(title);
  const auto selected = [this]() -> Layer* {
    if (!has_active_document()) return nullptr;
    auto& doc = document();
    auto id = doc.active_layer_id();
    return id ? doc.find_layer(*id) : nullptr;
  };
  color_properties_sync_.push_back([panel, title, selected] {
    auto* layer = selected();
    auto settings = layer && layer->kind() == LayerKind::Adjustment ? adjustment_settings_from_layer(*layer) : std::nullopt;
    bool visible = layer && (is_color_group(*layer) || (settings && (studio_lookup(*settings) || settings->kind == AdjustmentKind::Vibrance ||
      settings->kind == AdjustmentKind::BrightnessContrast || settings->kind == AdjustmentKind::HueSaturation)));
    panel->setVisible(visible);
    if (visible) title->setText(QString::fromStdString(layer->name()));
  });
  const auto section = [&](AdjustmentKind kind, auto label) {
    auto* box = new QGroupBox;
    register_retranslation([box, label] { box->setTitle(label()); });
    layout->addWidget(box);
    auto* rows = new QVBoxLayout(box);
    rows->setContentsMargins(5, 3, 5, 5);
    rows->setSpacing(2);
    const auto target = [this, selected, kind]() -> Layer* {
      auto* root = selected();
      if (!root) return nullptr;
      const auto matches = [kind](const Layer& layer) {
        if (layer.kind() != LayerKind::Adjustment) return false;
        const auto settings = adjustment_settings_from_layer(layer);
        return settings && settings->kind == kind;
      };
      if (auto s = adjustment_settings_from_layer(*root); s && studio_lookup(*s)) {
        if (s->color_lookup.name.starts_with(master_prefix) || kind == AdjustmentKind::ColorBalance || kind == AdjustmentKind::Vibrance) return root;
        return nullptr;
      }
      if (is_color_group(*root)) {
        for (const auto& child : std::as_const(*root).children())
          if (matches(child)) return document().find_layer(child.id());
      } else if (kind != AdjustmentKind::ColorBalance && matches(*root)) return root;
      return nullptr;
    };
    color_properties_sync_.push_back([this, target, box] {
      auto* layer = target();
      box->setVisible(layer != nullptr);
      box->setEnabled(layer && !layer_id_locks_image_pixels(layer->id()));
    });
    return [this, rows, target](const QString& stops, auto name, int lo, int hi, auto read, auto write) {
      auto* line = new QHBoxLayout;
      auto* slider = new DragOnlyControl<QSlider>(Qt::Horizontal);
      slider->setTracking(true);
      set_themed_style(*slider, QStringLiteral(R"(
        QSlider { background: transparent; border: none; padding: 0; min-height: 16px; }
        QSlider::groove:horizontal { height: 6px; border-radius: 3px;
          background: qlineargradient(x1:0,y1:0,x2:1,y2:0,%1); }
        QSlider::sub-page:horizontal, QSlider::add-page:horizontal { background: transparent; }
        QSlider::handle:horizontal { width: 10px; margin: -3px 0; border-radius: 6px;
          background: @slider_handle_bg; border: 1px solid @slider_handle_border; }
        QSlider::handle:horizontal:hover, QSlider::handle:horizontal:focus { border-color: @accent; }
        QSlider::handle:horizontal:disabled { background: @field_bg_disabled; border-color: @field_border_disabled; }
      )").arg(stops));
      auto* field = new DragOnlyControl<QSpinBox>;
      field->setFixedWidth(field->fontMetrics().horizontalAdvance("−180") + 28);
      slider->setRange(lo, hi);
      field->setRange(lo, hi);
      field->setKeyboardTracking(false);
      auto* caption = new QLabel;
      register_retranslation([caption, field, slider, name] {
        caption->setText(name());
        field->setAccessibleName(name());
        slider->setAccessibleName(name());
      });
      caption->setFixedWidth(caption->fontMetrics().horizontalAdvance(QStringLiteral("自然饱和度")) + 8);
      line->addWidget(caption);
      line->addWidget(slider, 1);
      line->addWidget(field);
      rows->addLayout(line);
      color_properties_sync_.push_back([target, slider, field, read] {
        if (auto* layer = target()) {
          const auto settings = adjustment_settings_from_layer(*layer);
          const QSignalBlocker blockSlider(slider), blockField(field);
          auto controls = decode_master(*settings);
          slider->setValue(read(controls));
          field->setValue(read(controls));
        }
      });
      connect(slider, &QSlider::valueChanged, field, &QSpinBox::setValue);
      connect(field, &QSpinBox::valueChanged, this, [this, target, slider, name, read, write](int value) {
        auto* layer = target();
        if (!layer || layer_id_locks_image_pixels(layer->id())) return;
        auto settings = adjustment_settings_from_layer(*layer);
        if (!settings) return;
        *settings = decode_master(*settings);
        if (read(*settings) == value) return;
        if (!slider->isSliderDown() || !slider->property("colorDragUndo").toBool()) {
          push_undo_snapshot(name());
          slider->setProperty("colorDragUndo", slider->isSliderDown());
        }
        write(*settings, value);
        if (studio_lookup(*settings)) *settings = master_lookup(*settings);
        configure_adjustment_layer(*layer, *settings);
        canvas_->document_changed();
        for (const auto& sync : color_properties_sync_) sync();
        if (!slider->isSliderDown()) refresh_layer_thumbnails();
      });
      connect(slider, &QSlider::sliderReleased, this, [this, slider] {
        slider->setProperty("colorDragUndo", false);
        refresh_layer_thumbnails();
      });
    };
  };
  // These gradients represent image colors, independent of the UI theme.
  const QString temperature = "stop:0 #398aff, stop:0.5 #eeeeee, stop:1 #ffbb26"; // color-literal-ok: white balance
  const QString tint = "stop:0 #36cf67, stop:0.5 #eeeeee, stop:1 #e04cc8"; // color-literal-ok: tint
  const QString saturation = "stop:0 #999999, stop:1 #ff483c"; // color-literal-ok: saturation
  const QString spectrum = "stop:0 cyan, stop:0.167 blue, stop:0.333 magenta, stop:0.5 red, stop:0.667 yellow, stop:0.833 lime, stop:1 cyan";
  const QString luma = "stop:0 black, stop:1 white";
  const QString contrast = "stop:0 gray, stop:0.49 black, stop:0.51 white, stop:1 white";
  auto balance = section(AdjustmentKind::ColorBalance, [] { return studio_color_label("White balance", "白平衡"); });
  balance(temperature, [] { return studio_color_label("Temperature","色温"); }, -100, 100,
    [](const auto& s){return s.color_balance.cyan_red;},
    [](auto& s,int v){s.color_balance.cyan_red=v; s.color_balance.yellow_blue=-v;});
  balance(tint, [] { return studio_color_label("Tint","色调"); }, -100, 100, [](const auto& s){return -s.color_balance.magenta_green;},
    [](auto& s,int v){s.color_balance.magenta_green=-v;});
  auto vibrance = section(AdjustmentKind::Vibrance, [] { return tr("Vibrance"); });
  auto hue = section(AdjustmentKind::HueSaturation, [] { return tr("Hue/Saturation"); });
  auto brightness = section(AdjustmentKind::BrightnessContrast, [] { return tr("Brightness/Contrast"); });
  vibrance(saturation, [] { return studio_color_label("Vibrance","自然饱和度"); }, -100, 100, [](const auto& s){return s.vibrance.vibrance;},
      [](auto& s,int v){s.vibrance.vibrance=v;});
  vibrance(saturation, [] { return studio_color_label("Saturation","饱和度"); }, -100, 100, [](const auto& s){return s.vibrance.saturation;},
      [](auto& s,int v){s.vibrance.saturation=v;});
  hue(spectrum, [] { return studio_color_label("Hue","色相"); }, -180, 180, [](const auto& s){return s.hue_saturation.hue_shift;},
      [](auto& s,int v){s.hue_saturation.hue_shift=v;});
  hue(saturation, [] { return studio_color_label("Saturation","饱和度"); }, -100, 100, [](const auto& s){return s.hue_saturation.saturation_delta;},
      [](auto& s,int v){s.hue_saturation.saturation_delta=v;});
  hue(luma, [] { return studio_color_label("Lightness","明度"); }, -100, 100, [](const auto& s){return s.hue_saturation.lightness_delta;},
      [](auto& s,int v){s.hue_saturation.lightness_delta=v;});
  brightness(luma, [] { return studio_color_label("Brightness","亮度"); }, -150, 150, [](const auto& s){return s.brightness_contrast.brightness;},
      [](auto& s,int v){s.brightness_contrast.brightness=v;});
  brightness(contrast, [] { return studio_color_label("Contrast","对比度"); }, -100, 100, [](const auto& s){return s.brightness_contrast.contrast;},
      [](auto& s,int v){s.brightness_contrast.contrast=v;});
  auto* detail = new QPushButton;
  layout->addWidget(detail);
  register_retranslation([detail] { detail->setText(studio_color_label("Advanced settings…", "高级参数…")); });
  color_properties_sync_.push_back([detail, selected] {
    const auto* layer = selected();
    const auto s = layer ? adjustment_settings_from_layer(*layer) : std::nullopt;
    detail->setVisible(s && !studio_lookup(*s));
  });
  connect(detail, &QPushButton::clicked, this, [this] {
    setProperty("studioDetailedColorEdit", true);
    edit_active_adjustment_layer();
    setProperty("studioDetailedColorEdit", false);
  });
  auto* reset = new QPushButton;
  layout->addWidget(reset);
  register_retranslation(
      [reset] { reset->setText(QCoreApplication::translate("PatchyStudio", "Reset adjustments")); });
  connect(reset, &QPushButton::clicked, this, [this, selected, reset] {
    auto* layer = selected();
    if (!layer || layer_id_locks_image_pixels(layer->id())) return;
    push_undo_snapshot(reset->text());
    const auto clear = [](Layer& part) {
      if (auto old = adjustment_settings_from_layer(part)) {
        AdjustmentSettings neutral;
        neutral.kind = old->kind;
        neutral.color_lookup.name = old->color_lookup.name;
        configure_adjustment_layer(part, studio_lookup(*old) ? master_lookup(neutral) : neutral);
      }
    };
    if (is_color_group(*layer)) {
      for (auto& child : layer->children())
        if (!layer_id_locks_image_pixels(child.id())) clear(child);
    } else
      clear(*layer);
    canvas_->document_changed();
    for (const auto& sync : color_properties_sync_) sync();
    refresh_layer_thumbnails();
  });
  panel->hide();
  return panel;
}


void MainWindow::new_levels_adjustment_layer() {
  std::optional<LayerId> preview_id;
  const auto restore_active_layer = document().active_layer_id();
  const auto preview_changed = [this, &preview_id, restore_active_layer](bool enabled,
                                                                         const LevelsSettings& levels) {
    AdjustmentSettings settings;
    settings.kind = AdjustmentKind::Levels;
    settings.levels = sanitized_levels_adjustment(levels);
    update_adjustment_layer_preview(tr("Levels"), settings, enabled, preview_id, restore_active_layer);
  };

  const PixelBuffer* histogram_source = nullptr;
  if (restore_active_layer.has_value()) {
    const auto& read_only_document = std::as_const(document());
    if (const auto* layer = read_only_document.find_layer(*restore_active_layer);
        editable_rgb_layer_any_depth(layer)) {
      histogram_source = &layer->pixels();
    }
  }
  // The eyedroppers read what lies under the new layer (#589).
  const auto hooks = curves_canvas_hooks(canvas_, [this, &preview_id](QPoint point) {
    if (preview_id.has_value() && document().find_layer(*preview_id) != nullptr) {
      return curves_sample_before_layer(std::as_const(document()), *preview_id, point);
    }
    const auto image = qimage_from_document_rect(std::as_const(document()), QRect(point, QSize(1, 1)), true);
    return image.isNull() ? QColor{} : image.pixelColor(0, 0);
  });
  auto preview_edit_lock = lock_preview_dialog_edits();
  const auto settings = request_levels_settings(this, preview_changed, {}, histogram_source, hooks);
  remove_adjustment_layer_preview(preview_id, restore_active_layer);
  preview_edit_lock.release();
  if (!settings.has_value()) {
    statusBar()->showMessage(tr("Cancelled Levels"));
    return;
  }
  apply_levels_adjustment(*settings, true);
}

void MainWindow::apply_levels_adjustment(const LevelsSettings& levels, bool allow_identity) {
  AdjustmentSettings settings;
  settings.kind = AdjustmentKind::Levels;
  settings.levels = sanitized_levels_adjustment(levels);
  if (!allow_identity && !adjustment_has_effect(settings)) {
    return;
  }
  create_adjustment_layer(tr("Levels"), settings);
}

void MainWindow::new_curves_adjustment_layer() {
  std::optional<LayerId> preview_id;
  const auto restore_active_layer = document().active_layer_id();
  const auto preview_changed = [this, &preview_id, restore_active_layer](bool enabled,
                                                                         const CurvesSettings& curves) {
    AdjustmentSettings settings;
    settings.kind = AdjustmentKind::Curves;
    settings.curves = curves;
    update_adjustment_layer_preview(tr("Curves"), settings, enabled, preview_id, restore_active_layer);
  };

  const auto histograms = curves_histograms_from_composite(std::as_const(document()));
  const auto hooks = curves_canvas_hooks(canvas_, [this, &preview_id](QPoint point) {
    if (preview_id.has_value() && document().find_layer(*preview_id) != nullptr) {
      return curves_sample_before_layer(std::as_const(document()), *preview_id, point);
    }
    const auto image = qimage_from_document_rect(
        std::as_const(document()), QRect(point, QSize(1, 1)), true);
    return image.isNull() ? QColor{} : image.pixelColor(0, 0);
  });
  auto preview_edit_lock = lock_preview_dialog_edits();
  const auto settings = request_curves_settings(this, preview_changed, {}, histograms, hooks);
  remove_adjustment_layer_preview(preview_id, restore_active_layer);
  preview_edit_lock.release();
  if (!settings.has_value()) {
    statusBar()->showMessage(tr("Cancelled Curves"));
    return;
  }
  apply_curves_adjustment(*settings, true);
}

void MainWindow::apply_curves_adjustment(const CurvesAdjustment& curves, bool allow_identity) {
  AdjustmentSettings settings;
  settings.kind = AdjustmentKind::Curves;
  settings.curves = curves;
  if (!allow_identity && !adjustment_has_effect(settings)) {
    return;
  }
  create_adjustment_layer(tr("Curves"), settings);
}

void MainWindow::new_hue_saturation_adjustment_layer() {
  AdjustmentSettings settings;
  settings.kind = AdjustmentKind::HueSaturation;
  create_adjustment_layer(tr("Hue/Saturation"), settings);
  reveal_color_properties();
}

void MainWindow::apply_hue_saturation_adjustment(const HueSaturationSettings& hue_saturation, bool allow_identity) {
  AdjustmentSettings settings;
  settings.kind = AdjustmentKind::HueSaturation;
  settings.hue_saturation = to_hue_saturation_adjustment(hue_saturation);
  if (!allow_identity && !adjustment_has_effect(settings)) {
    return;
  }
  create_adjustment_layer(tr("Hue/Saturation"), settings);
}

void MainWindow::new_color_balance_adjustment_layer() {
  std::optional<LayerId> preview_id;
  const auto restore_active_layer = document().active_layer_id();
  const auto preview_changed = [this, &preview_id, restore_active_layer](bool enabled,
                                                                         const ColorBalanceSettings& color_balance) {
    AdjustmentSettings settings;
    settings.kind = AdjustmentKind::ColorBalance;
    settings.color_balance = color_balance;
    update_adjustment_layer_preview(tr("Color Balance"), settings, enabled, preview_id, restore_active_layer);
  };

  auto preview_edit_lock = lock_preview_dialog_edits();
  const auto settings = request_color_balance_settings(this, preview_changed, new_color_balance_settings());
  remove_adjustment_layer_preview(preview_id, restore_active_layer);
  preview_edit_lock.release();
  if (!settings.has_value()) {
    statusBar()->showMessage(tr("Cancelled Color Balance"));
    return;
  }
  apply_color_balance_adjustment(*settings, true);
}

void MainWindow::apply_color_balance_adjustment(const ColorBalanceSettings& color_balance, bool allow_identity) {
  AdjustmentSettings settings;
  settings.kind = AdjustmentKind::ColorBalance;
  settings.color_balance = color_balance;
  if (!allow_identity && !adjustment_has_effect(settings)) {
    return;
  }
  create_adjustment_layer(tr("Color Balance"), settings);
}

void MainWindow::new_invert_adjustment_layer() {
  AdjustmentSettings settings;
  settings.kind = AdjustmentKind::Invert;
  create_adjustment_layer(tr("Invert"), settings);
}

void MainWindow::new_posterize_adjustment_layer() {
  std::optional<LayerId> preview_id;
  const auto restore_active_layer = document().active_layer_id();
  const auto preview_changed = [this, &preview_id, restore_active_layer](bool enabled,
                                                                         const PosterizeSettings& posterize) {
    AdjustmentSettings settings;
    settings.kind = AdjustmentKind::Posterize;
    settings.posterize.levels = std::clamp(posterize.levels, 2, 255);
    update_adjustment_layer_preview(tr("Posterize"), settings, enabled, preview_id, restore_active_layer);
  };

  auto preview_edit_lock = lock_preview_dialog_edits();
  const auto settings = request_posterize_settings(this, preview_changed);
  remove_adjustment_layer_preview(preview_id, restore_active_layer);
  preview_edit_lock.release();
  if (!settings.has_value()) {
    statusBar()->showMessage(tr("Cancelled Posterize"));
    return;
  }
  apply_posterize_adjustment(*settings, true);
}

void MainWindow::apply_posterize_adjustment(const PosterizeSettings& posterize, bool allow_identity) {
  AdjustmentSettings settings;
  settings.kind = AdjustmentKind::Posterize;
  settings.posterize.levels = std::clamp(posterize.levels, 2, 255);
  if (!allow_identity && !adjustment_has_effect(settings)) {
    return;
  }
  create_adjustment_layer(tr("Posterize"), settings);
}

void MainWindow::new_threshold_adjustment_layer() {
  std::optional<LayerId> preview_id;
  const auto restore_active_layer = document().active_layer_id();
  const auto preview_changed = [this, &preview_id, restore_active_layer](bool enabled,
                                                                         const ThresholdSettings& threshold) {
    AdjustmentSettings settings;
    settings.kind = AdjustmentKind::Threshold;
    settings.threshold.level = std::clamp(threshold.level, 1, 255);
    update_adjustment_layer_preview(tr("Threshold"), settings, enabled, preview_id, restore_active_layer);
  };

  auto preview_edit_lock = lock_preview_dialog_edits();
  const auto settings = request_threshold_settings(this, preview_changed);
  remove_adjustment_layer_preview(preview_id, restore_active_layer);
  preview_edit_lock.release();
  if (!settings.has_value()) {
    statusBar()->showMessage(tr("Cancelled Threshold"));
    return;
  }
  apply_threshold_adjustment(*settings, true);
}

void MainWindow::apply_threshold_adjustment(const ThresholdSettings& threshold, bool allow_identity) {
  AdjustmentSettings settings;
  settings.kind = AdjustmentKind::Threshold;
  settings.threshold.level = std::clamp(threshold.level, 1, 255);
  if (!allow_identity && !adjustment_has_effect(settings)) {
    return;
  }
  create_adjustment_layer(tr("Threshold"), settings);
}

void MainWindow::new_exposure_adjustment_layer() {
  std::optional<LayerId> preview_id;
  const auto restore_active_layer = document().active_layer_id();
  const auto preview_changed = [this, &preview_id, restore_active_layer](bool enabled,
                                                                         const ExposureSettings& exposure) {
    AdjustmentSettings settings;
    settings.kind = AdjustmentKind::Exposure;
    settings.exposure = clamp_exposure(exposure);
    update_adjustment_layer_preview(tr("Exposure"), settings, enabled, preview_id, restore_active_layer);
  };

  auto preview_edit_lock = lock_preview_dialog_edits();
  const auto settings = request_exposure_settings(this, preview_changed);
  remove_adjustment_layer_preview(preview_id, restore_active_layer);
  preview_edit_lock.release();
  if (!settings.has_value()) {
    statusBar()->showMessage(tr("Cancelled Exposure"));
    return;
  }
  apply_exposure_adjustment(*settings, true);
}

void MainWindow::apply_exposure_adjustment(const ExposureSettings& exposure, bool allow_identity) {
  AdjustmentSettings settings;
  settings.kind = AdjustmentKind::Exposure;
  settings.exposure = clamp_exposure(exposure);
  if (!allow_identity && !adjustment_has_effect(settings)) {
    return;
  }
  create_adjustment_layer(tr("Exposure"), settings);
}

void MainWindow::new_channel_mixer_adjustment_layer() {
  std::optional<LayerId> preview_id;
  const auto restore_active_layer = document().active_layer_id();
  const auto preview_changed = [this, &preview_id, restore_active_layer](bool enabled,
                                                                         const ChannelMixerSettings& mixer) {
    AdjustmentSettings settings;
    settings.kind = AdjustmentKind::ChannelMixer;
    settings.channel_mixer = mixer;
    update_adjustment_layer_preview(tr("Channel Mixer"), settings, enabled, preview_id, restore_active_layer);
  };

  auto preview_edit_lock = lock_preview_dialog_edits();
  const auto settings = request_channel_mixer_settings(this, preview_changed);
  remove_adjustment_layer_preview(preview_id, restore_active_layer);
  preview_edit_lock.release();
  if (!settings.has_value()) {
    statusBar()->showMessage(tr("Cancelled Channel Mixer"));
    return;
  }
  AdjustmentSettings adjustment;
  adjustment.kind = AdjustmentKind::ChannelMixer;
  adjustment.channel_mixer = *settings;
  create_adjustment_layer(tr("Channel Mixer"), adjustment);
}

void MainWindow::new_photo_filter_adjustment_layer() {
  std::optional<LayerId> preview_id;
  const auto restore_active_layer = document().active_layer_id();
  const auto preview_changed = [this, &preview_id, restore_active_layer](bool enabled,
                                                                         const PhotoFilterSettings& filter) {
    AdjustmentSettings settings;
    settings.kind = AdjustmentKind::PhotoFilter;
    settings.photo_filter = filter;
    update_adjustment_layer_preview(tr("Photo Filter"), settings, enabled, preview_id, restore_active_layer);
  };

  auto preview_edit_lock = lock_preview_dialog_edits();
  const auto settings = request_photo_filter_settings(this, preview_changed);
  remove_adjustment_layer_preview(preview_id, restore_active_layer);
  preview_edit_lock.release();
  if (!settings.has_value()) {
    statusBar()->showMessage(tr("Cancelled Photo Filter"));
    return;
  }
  AdjustmentSettings adjustment;
  adjustment.kind = AdjustmentKind::PhotoFilter;
  adjustment.photo_filter = *settings;
  create_adjustment_layer(tr("Photo Filter"), adjustment);
}

namespace {

RgbColor rgb_of(const QColor& color) {
  return RgbColor{static_cast<std::uint8_t>(color.red()), static_cast<std::uint8_t>(color.green()),
                  static_cast<std::uint8_t>(color.blue())};
}

}  // namespace

void MainWindow::new_gradient_map_adjustment_layer() {
  std::optional<LayerId> preview_id;
  const auto restore_active_layer = document().active_layer_id();
  const auto preview_changed = [this, &preview_id, restore_active_layer](bool enabled,
                                                                         const GradientMapSettings& map) {
    AdjustmentSettings settings;
    settings.kind = AdjustmentKind::GradientMap;
    settings.gradient_map = map;
    update_adjustment_layer_preview(tr("Gradient Map"), settings, enabled, preview_id, restore_active_layer);
  };

  auto preview_edit_lock = lock_preview_dialog_edits();
  const auto settings =
      request_gradient_map_settings(this, preview_changed, {}, &gradient_library(), rgb_of(canvas_->primary_color()),
                                    rgb_of(canvas_->secondary_color()));
  remove_adjustment_layer_preview(preview_id, restore_active_layer);
  preview_edit_lock.release();
  if (!settings.has_value()) {
    statusBar()->showMessage(tr("Cancelled Gradient Map"));
    return;
  }
  AdjustmentSettings adjustment;
  adjustment.kind = AdjustmentKind::GradientMap;
  adjustment.gradient_map = *settings;
  create_adjustment_layer(tr("Gradient Map"), adjustment);
}

void MainWindow::new_selective_color_adjustment_layer() {
  std::optional<LayerId> preview_id;
  const auto restore_active_layer = document().active_layer_id();
  const auto preview_changed = [this, &preview_id, restore_active_layer](bool enabled,
                                                                         const SelectiveColorSettings& selective) {
    AdjustmentSettings settings;
    settings.kind = AdjustmentKind::SelectiveColor;
    settings.selective_color = selective;
    update_adjustment_layer_preview(tr("Selective Color"), settings, enabled, preview_id, restore_active_layer);
  };

  auto preview_edit_lock = lock_preview_dialog_edits();
  const auto settings = request_selective_color_settings(this, preview_changed);
  remove_adjustment_layer_preview(preview_id, restore_active_layer);
  preview_edit_lock.release();
  if (!settings.has_value()) {
    statusBar()->showMessage(tr("Cancelled Selective Color"));
    return;
  }
  AdjustmentSettings adjustment;
  adjustment.kind = AdjustmentKind::SelectiveColor;
  adjustment.selective_color = *settings;
  create_adjustment_layer(tr("Selective Color"), adjustment);
}

void MainWindow::new_vibrance_adjustment_layer() {
  AdjustmentSettings settings;
  settings.kind = AdjustmentKind::Vibrance;
  create_adjustment_layer(tr("Vibrance"), settings);
  reveal_color_properties();
}

void MainWindow::new_color_lookup_adjustment_layer() {
  std::optional<LayerId> preview_id;
  const auto restore_active_layer = document().active_layer_id();
  const auto preview_changed = [this, &preview_id, restore_active_layer](bool enabled,
                                                                         const ColorLookupSettings& look) {
    AdjustmentSettings settings;
    settings.kind = AdjustmentKind::ColorLookup;
    settings.color_lookup = look;
    update_adjustment_layer_preview(tr("Color Lookup"), settings, enabled, preview_id, restore_active_layer);
  };

  auto preview_edit_lock = lock_preview_dialog_edits();
  const auto settings = request_color_lookup_settings(this, preview_changed);
  remove_adjustment_layer_preview(preview_id, restore_active_layer);
  preview_edit_lock.release();
  if (!settings.has_value()) {
    statusBar()->showMessage(tr("Cancelled Color Lookup"));
    return;
  }
  AdjustmentSettings adjustment;
  adjustment.kind = AdjustmentKind::ColorLookup;
  adjustment.color_lookup = *settings;
  create_adjustment_layer(tr("Color Lookup"), adjustment);
}

void MainWindow::new_black_white_adjustment_layer() {
  std::optional<LayerId> preview_id;
  const auto restore_active_layer = document().active_layer_id();
  const auto preview_changed = [this, &preview_id, restore_active_layer](bool enabled,
                                                                         const BlackWhiteSettings& bw) {
    AdjustmentSettings settings;
    settings.kind = AdjustmentKind::BlackWhite;
    settings.black_white = bw;
    update_adjustment_layer_preview(tr("Black & White"), settings, enabled, preview_id, restore_active_layer);
  };

  // The image the new layer will sit on: the presets' thumbnails and the measurement.
  const auto source = Compositor{}.flatten_rgb8(std::as_const(document()));
  auto preview_edit_lock = lock_preview_dialog_edits();
  const auto settings = request_black_white_settings(this, preview_changed, {}, &source);
  remove_adjustment_layer_preview(preview_id, restore_active_layer);
  preview_edit_lock.release();
  if (!settings.has_value()) {
    statusBar()->showMessage(tr("Cancelled Black & White"));
    return;
  }
  AdjustmentSettings adjustment;
  adjustment.kind = AdjustmentKind::BlackWhite;
  adjustment.black_white = *settings;
  create_adjustment_layer(tr("Black & White"), adjustment);
}

void MainWindow::new_brightness_contrast_adjustment_layer() {
  AdjustmentSettings settings;
  settings.kind = AdjustmentKind::BrightnessContrast;
  create_adjustment_layer(tr("Brightness/Contrast"), settings);
  reveal_color_properties();
}

void MainWindow::apply_brightness_contrast_adjustment(const BrightnessContrastSettings& brightness_contrast,
                                                      bool allow_identity) {
  AdjustmentSettings settings;
  settings.kind = AdjustmentKind::BrightnessContrast;
  settings.brightness_contrast = clamp_brightness_contrast(brightness_contrast);
  if (!allow_identity && !adjustment_has_effect(settings)) {
    return;
  }
  create_adjustment_layer(tr("Brightness/Contrast"), settings);
}

Layer MainWindow::build_adjustment_layer(QString label, const AdjustmentSettings& settings) {
  auto& doc = document();
  Layer layer(doc.allocate_layer_id(), label.toStdString(), LayerKind::Adjustment);
  layer.set_bounds(Rect::from_size(doc.width(), doc.height()));
  configure_adjustment_layer(layer, settings);

  const auto selection = canvas_->selected_document_region();
  const auto selection_rect = selection.boundingRect().intersected(QRect(0, 0, doc.width(), doc.height()));
  if (!selection.isEmpty() && !selection_rect.isEmpty()) {
    layer.set_mask(LayerMask{to_core_rect(selection_rect),
                             coverage_at_document_depth(doc, selection_mask_pixels(*canvas_, selection_rect)), 0,
                             false});
  } else {
    PixelBuffer mask_pixels(doc.width(), doc.height(), PixelFormat::gray8());
    mask_pixels.clear(255);
    layer.set_mask(LayerMask{Rect::from_size(doc.width(), doc.height()),
                             coverage_at_document_depth(doc, std::move(mask_pixels)), 255, false});
  }
  return layer;
}

void MainWindow::update_adjustment_layer_preview(QString label, const AdjustmentSettings& settings, bool enabled,
                                                 std::optional<LayerId>& preview_id,
                                                 std::optional<LayerId> restore_active_layer) {
  if (canvas_ == nullptr || !enabled || !adjustment_has_effect(settings)) {
    remove_adjustment_layer_preview(preview_id, restore_active_layer);
    return;
  }

  auto& doc = document();
  if (preview_id.has_value()) {
    if (auto* layer = doc.find_layer(*preview_id); layer != nullptr) {
      layer->set_name(label.toStdString());
      layer->set_bounds(Rect::from_size(doc.width(), doc.height()));
      configure_adjustment_layer(*layer, settings);
      canvas_->document_changed();
      return;
    }
    preview_id.reset();
  }

  auto preview = build_adjustment_layer(label, settings);
  preview_id = preview.id();
  const auto selected_ids = selected_or_active_layer_ids();
  const auto anchor_id = selected_ids.empty() ? std::nullopt : std::optional<LayerId>{selected_ids.front()};
  insert_layer_after_anchor(doc, std::move(preview), anchor_id);
  if (restore_active_layer.has_value() && doc.find_layer(*restore_active_layer) != nullptr) {
    doc.set_active_layer(*restore_active_layer);
  }
  canvas_->document_changed();
}

void MainWindow::remove_adjustment_layer_preview(std::optional<LayerId>& preview_id,
                                                 std::optional<LayerId> restore_active_layer) {
  if (!preview_id.has_value()) {
    return;
  }

  auto& doc = document();
  const auto removed = doc.remove_layer(*preview_id);
  preview_id.reset();
  if (restore_active_layer.has_value() && doc.find_layer(*restore_active_layer) != nullptr) {
    doc.set_active_layer(*restore_active_layer);
  }
  if (removed && canvas_ != nullptr) {
    canvas_->document_changed();
  }
}

void MainWindow::create_adjustment_layer(QString label, const AdjustmentSettings& settings, bool clip_to_active) {
  if (canvas_ == nullptr) {
    return;
  }

  auto& doc = document();
  push_undo_snapshot(tr("%1 adjustment layer").arg(label));
  auto layer = build_adjustment_layer(label, settings);

  const auto layer_id = layer.id();
  const auto selected_ids = selected_or_active_layer_ids();
  const auto anchor_id = clip_to_active ? doc.active_layer_id() :
      (selected_ids.empty() ? std::nullopt : std::optional<LayerId>{selected_ids.front()});
  layer.set_clipped(clip_to_active && anchor_id.has_value());
  insert_layer_after_anchor(doc, std::move(layer), anchor_id);
  doc.set_active_layer(layer_id);
  refresh_layer_list();
  refresh_layer_controls();
  refresh_document_info();
  canvas_->document_changed();
  statusBar()->showMessage(tr("Added %1 adjustment layer").arg(label));
}

void MainWindow::edit_active_adjustment_layer() {
  if (canvas_ == nullptr || !has_active_document()) {
    return;  // the menu item is disabled then; scripts and stale shortcuts land here (issue 162)
  }
  // Adjustment dialogs are preview dialogs; opening one on top of another
  // preview dialog (e.g. by double-clicking a layer row while one is open)
  // stacks nested event loops and crashes.
  if (preview_dialog_edit_locked()) {
    show_preview_dialog_edit_lock_message();
    return;
  }
  if (refuse_layer_dialog_during_transform()) {
    return;
  }
  auto& doc = document();
  select_only_layer_if_none_active();
  const auto active = doc.active_layer_id();
  auto* layer = active.has_value() ? doc.find_layer(*active) : nullptr;
  if (layer == nullptr || layer->kind() != LayerKind::Adjustment) {
    show_status_error(tr("Select an adjustment layer to edit its settings"));
    return;
  }
  if (layer_id_locks_image_pixels(*active)) {
    show_status_error(tr("Layer pixels are locked."));
    return;
  }

  const auto original_settings = adjustment_settings_from_layer(*layer);
  if (!original_settings.has_value()) {
    show_status_error(tr("This adjustment layer has no editable settings"));
    return;
  }
  if ((studio_lookup(*original_settings) || original_settings->kind == AdjustmentKind::Vibrance ||
       original_settings->kind == AdjustmentKind::BrightnessContrast ||
       original_settings->kind == AdjustmentKind::HueSaturation) && !property("studioDetailedColorEdit").toBool()) {
    reveal_color_properties();
    return;
  }
  if (original_settings->kind == AdjustmentKind::Invert) {
    statusBar()->showMessage(tr("Invert has no settings to edit"));
    return;
  }

  const auto layer_id = layer->id();
  const auto original_layer = *layer;
  auto apply_settings = [this, &doc, layer_id](const AdjustmentSettings& settings) {
    auto* target = doc.find_layer(layer_id);
    if (target == nullptr) {
      return;
    }
    configure_adjustment_layer(*target, settings);
    if (canvas_ != nullptr) {
      canvas_->document_changed();
      refresh_layer_thumbnails();
    }
  };
  auto restore_original_layer = [this, &doc, layer_id, &original_layer] {
    auto* target = doc.find_layer(layer_id);
    if (target == nullptr) {
      return;
    }
    *target = original_layer;
    if (canvas_ != nullptr) {
      canvas_->document_changed();
      refresh_layer_thumbnails();
    }
  };

  auto preview_edit_lock = lock_preview_dialog_edits();
  const std::function<void(const std::optional<AdjustmentSettings>&)> preview =
      [apply_settings, restore_original_layer](const std::optional<AdjustmentSettings>& settings) {
        if (settings.has_value()) {
          apply_settings(*settings);
        } else {
          restore_original_layer();
        }
      };
  const auto accepted_settings = request_adjustment_settings(*original_settings, preview, layer_id);

  restore_original_layer();
  preview_edit_lock.release();
  if (!accepted_settings.has_value()) {
    refresh_layer_list();
    refresh_layer_controls();
    statusBar()->showMessage(tr("Cancelled adjustment edit"));
    return;
  }

  if (original_settings->kind == AdjustmentKind::Curves &&
      accepted_settings->curves == original_settings->curves) {
    refresh_layer_list();
    refresh_layer_controls();
    statusBar()->showMessage(tr("Updated adjustment layer"));
    return;
  }

  push_undo_snapshot(tr("Edit %1 adjustment").arg(localized_adjustment_display_name(original_settings->kind)));
  apply_settings(*accepted_settings);
  refresh_layer_list();
  refresh_layer_controls();
  refresh_document_info();
  statusBar()->showMessage(tr("Updated adjustment layer"));
}

std::optional<AdjustmentSettings> MainWindow::request_adjustment_settings(
    const AdjustmentSettings& original,
    const std::function<void(const std::optional<AdjustmentSettings>&)>& preview,
    std::optional<LayerId> adjustment_layer_id) {
  std::optional<AdjustmentSettings> accepted_settings;
  switch (original.kind) {
    case AdjustmentKind::Levels: {
      const auto preview_changed = [&preview, &original](bool enabled, const LevelsSettings& levels) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.levels = sanitized_levels_adjustment(levels);
        preview(settings);
      };
      // The eyedroppers read the layers below an adjustment layer, as Curves does; a
      // clipped layer or an adjustment Smart Filter gets none. The Alt+drag clipping view
      // (#687) reads the canvas itself, so every Levels dialog has it.
      CurvesDialogHooks hooks;
      if (const auto* context = adjustment_layer_id.has_value()
                                    ? std::as_const(document()).find_layer(*adjustment_layer_id)
                                    : nullptr;
          context != nullptr && !context->clipped()) {
        const auto layer_id = *adjustment_layer_id;
        hooks = curves_canvas_hooks(canvas_, [this, layer_id](QPoint point) {
          return curves_sample_before_layer(std::as_const(document()), layer_id, point);
        });
      } else if (canvas_ != nullptr) {
        hooks.clipping_changed = [canvas = canvas_](std::optional<CurvesClippingMode> mode, CurvesChannel channel) {
          canvas->set_curves_clipping_preview(mode, channel);
        };
      }
      const auto result = request_levels_settings(this, preview_changed,
                                                  LevelsSettings{original.levels.black_input,
                                                                 original.levels.white_input,
                                                                 original.levels.gamma_percent,
                                                                 original.levels.black_output,
                                                                 original.levels.white_output,
                                                                 original.levels.channel,
                                                                 original.levels.red,
                                                                 original.levels.green,
                                                                 original.levels.blue},
                                                  nullptr, hooks);
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->levels = sanitized_levels_adjustment(*result);
      }
      break;
    }
    case AdjustmentKind::Curves: {
      const auto preview_changed = [&preview, &original](bool enabled, const CurvesSettings& curves) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.curves = curves;
        preview(settings);
      };
      // An adjustment layer's Auto and canvas sampling read the layers below it; an
      // adjustment Smart Filter has no such input, so its dialog offers neither.
      // A clipped adjustment runs inside an isolated clipping buffer. Until the
      // histogram renderer can expose that buffer directly, leave Auto disabled
      // instead of presenting a backdrop-mixed histogram as the adjustment input.
      CurvesHistograms histograms;
      CurvesDialogHooks hooks;
      if (const auto* context = adjustment_layer_id.has_value()
                                    ? std::as_const(document()).find_layer(*adjustment_layer_id)
                                    : nullptr;
          context != nullptr) {
        const auto layer_id = *adjustment_layer_id;
        if (!context->clipped()) {
          histograms = curves_histograms_before_adjustment(std::as_const(document()), layer_id);
        }
        hooks = curves_canvas_hooks(canvas_, [this, layer_id](QPoint point) {
          return curves_sample_before_layer(std::as_const(document()), layer_id, point);
        });
        if (context->clipped()) {
          hooks.set_canvas_mode = {};
        }
      }
      const auto result =
          request_curves_settings(this, preview_changed, original.curves, histograms, hooks);
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->curves = *result;
      }
      break;
    }
    case AdjustmentKind::HueSaturation: {
      const auto preview_changed = [&preview, &original](
                                       bool enabled, const HueSaturationSettings& hue_saturation) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.hue_saturation = to_hue_saturation_adjustment(hue_saturation);
        preview(settings);
      };
      const auto result = request_hue_saturation_settings(
          this, preview_changed, to_hue_saturation_settings(original.hue_saturation));
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->hue_saturation = to_hue_saturation_adjustment(*result);
      }
      break;
    }
    case AdjustmentKind::ColorBalance: {
      const auto preview_changed = [&preview, &original](
                                       bool enabled, const ColorBalanceSettings& color_balance) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.color_balance = color_balance;
        preview(settings);
      };
      const auto result =
          request_color_balance_settings(this, preview_changed, original.color_balance);
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->color_balance = *result;
      }
      break;
    }
    case AdjustmentKind::Invert:
      break;  // handled by the early return above; nothing to edit
    case AdjustmentKind::Posterize: {
      const auto preview_changed = [&preview, &original](
                                       bool enabled, const PosterizeSettings& posterize) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.posterize.levels = std::clamp(posterize.levels, 2, 255);
        preview(settings);
      };
      const auto result = request_posterize_settings(
          this, preview_changed, PosterizeSettings{original.posterize.levels});
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->posterize.levels = std::clamp(result->levels, 2, 255);
      }
      break;
    }
    case AdjustmentKind::Threshold: {
      const auto preview_changed = [&preview, &original](
                                       bool enabled, const ThresholdSettings& threshold) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.threshold.level = std::clamp(threshold.level, 1, 255);
        preview(settings);
      };
      const auto result = request_threshold_settings(
          this, preview_changed, ThresholdSettings{original.threshold.level});
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->threshold.level = std::clamp(result->level, 1, 255);
      }
      break;
    }
    case AdjustmentKind::ChannelMixer: {
      const auto preview_changed = [&preview, &original](
                                       bool enabled, const ChannelMixerSettings& mixer) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.channel_mixer = mixer;
        preview(settings);
      };
      const auto result =
          request_channel_mixer_settings(this, preview_changed, original.channel_mixer);
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->channel_mixer = *result;
      }
      break;
    }
    case AdjustmentKind::PhotoFilter: {
      const auto preview_changed = [&preview, &original](
                                       bool enabled, const PhotoFilterSettings& filter) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.photo_filter = filter;
        preview(settings);
      };
      const auto result = request_photo_filter_settings(this, preview_changed, original.photo_filter);
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->photo_filter = *result;
      }
      break;
    }
    case AdjustmentKind::SelectiveColor: {
      const auto preview_changed = [&preview, &original](bool enabled, const SelectiveColorSettings& selective) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.selective_color = selective;
        preview(settings);
      };
      const auto result = request_selective_color_settings(this, preview_changed, original.selective_color);
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->selective_color = *result;
      }
      break;
    }
    case AdjustmentKind::Vibrance: {
      const auto preview_changed = [&preview, &original](bool enabled, const VibranceSettings& vibrance) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.vibrance = vibrance;
        preview(settings);
      };
      // The White Balance eyedropper reads the layers below, as Levels' pickers do; a clipped
      // layer or an adjustment Smart Filter gets none.
      CurvesDialogHooks hooks;
      if (const auto* context = adjustment_layer_id.has_value()
                                    ? std::as_const(document()).find_layer(*adjustment_layer_id)
                                    : nullptr;
          context != nullptr && !context->clipped()) {
        const auto layer_id = *adjustment_layer_id;
        hooks = curves_canvas_hooks(canvas_, [this, layer_id](QPoint point) {
          return curves_sample_before_layer(std::as_const(document()), layer_id, point);
        });
      }
      const auto result = request_vibrance_settings(this, preview_changed, original.vibrance, hooks);
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->vibrance = *result;
      }
      break;
    }
    case AdjustmentKind::ColorLookup: {
      const auto preview_changed = [&preview, &original](bool enabled, const ColorLookupSettings& look) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.color_lookup = look;
        preview(settings);
      };
      const auto result = request_color_lookup_settings(this, preview_changed, original.color_lookup);
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->color_lookup = *result;
      }
      break;
    }
    case AdjustmentKind::BlackWhite: {
      const auto preview_changed = [&preview, &original](
                                       bool enabled, const BlackWhiteSettings& bw) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.black_white = bw;
        preview(settings);
      };
      std::optional<PixelBuffer> source;
      if (adjustment_layer_id.has_value()) {
        source = composite_rgb8_before_adjustment(std::as_const(document()), *adjustment_layer_id);
      }
      const auto result = request_black_white_settings(this, preview_changed, original.black_white,
                                                       source.has_value() ? &*source : nullptr);
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->black_white = *result;
      }
      break;
    }
    case AdjustmentKind::GradientMap: {
      const auto preview_changed = [&preview, &original](
                                       bool enabled, const GradientMapSettings& map) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.gradient_map = map;
        preview(settings);
      };
      const auto result =
          request_gradient_map_settings(this, preview_changed, original.gradient_map, &gradient_library(),
                                        rgb_of(canvas_->primary_color()),
                                        rgb_of(canvas_->secondary_color()));
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->gradient_map = *result;
      }
      break;
    }
    case AdjustmentKind::Exposure: {
      const auto preview_changed = [&preview, &original](
                                       bool enabled, const ExposureSettings& exposure) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.exposure = clamp_exposure(exposure);
        preview(settings);
      };
      const auto result = request_exposure_settings(this, preview_changed, original.exposure);
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->exposure = clamp_exposure(*result);
      }
      break;
    }
    case AdjustmentKind::BrightnessContrast: {
      const auto preview_changed = [&preview, &original](
                                       bool enabled, const BrightnessContrastSettings& brightness_contrast) {
        if (!enabled) {
          preview(std::nullopt);
          return;
        }
        auto settings = original;
        settings.brightness_contrast = clamp_brightness_contrast(brightness_contrast);
        preview(settings);
      };
      const auto result = request_brightness_contrast_settings(
          this, preview_changed, original.brightness_contrast);
      if (result.has_value()) {
        accepted_settings = original;
        accepted_settings->brightness_contrast = clamp_brightness_contrast(*result);
      }
      break;
    }
  }

  return accepted_settings;
}

}  // namespace patchy::ui
