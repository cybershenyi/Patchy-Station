#include "ui/studio_prompt_menu.hpp"
#include <QSplitter>
#include <QMessageBox>
#include <QShortcut>
#include <QMovie>
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>
#include <QDateTime>
#include <QBuffer>
#include <QDialogButtonBox>
#include <QKeyEvent>
#include <QStyledItemDelegate>
#include <QStandardItemModel>
#include <QButtonGroup>
#include <QStackedWidget>
#include "ui/studio_controls.hpp"
#include <QAbstractTextDocumentLayout>
#include <QPlainTextEdit>
#include <QListWidget>
#include <QLineEdit>
#include <QImageReader>
#include <QFileDialog>
#include <QComboBox>
#include <QCompleter>
#include "ui/canvas_assistant.hpp"
#include "ui/focus_tools.hpp"
#include "ui/project_ledger.hpp"
#include "ui/tool_palette_footer.hpp"
#include "ui/mist_surface.hpp"
#include "ui/theme_qss.hpp"
#include "ui/action_icons.hpp"
#include "ui/ocr_recognition.hpp"
#include "ui/script_engine.hpp"
#include "ui/studio_layout.hpp"
#include "core/layer_metadata.hpp"
#include <QJsonDocument>
#include <QPaintEvent>
#include <QMenu>
#include <QCheckBox>
#include "ui/studio_result_preview.hpp"
#include <QWindow>
#include "ui/localization.hpp"
#include <QScreen>
#include "ui/ultimate_big_bang.hpp"
#include "ui/ui_text_size.hpp"
#include "ui/image_reference_drop.hpp"
#include "ui/model_portraits.hpp"
#include "ui/font_picker.hpp"
#include "ui/font_family_filters.hpp"
#include <QApplication>
// Plugins > OpenAI Image Tools (docs/openai-images.md): the window side of the dialog. Results are
// plain pixel layers; nothing about the request is kept on them for regeneration
// (docs/legal-constraints.md, "Prompt-driven image generation").
#include "core/adjustment_layer.hpp"
#include "core/artboard.hpp"
#include "core/smart_object.hpp"
#include "core/vector_shape.hpp"
#include "psd/psd_document_io.hpp"
#include "psd/psd_smart_objects.hpp"
#include "core/layer.hpp"
#include "core/layer_metadata.hpp"
#include "core/layer_render_utils.hpp"
#include "core/pixel_buffer.hpp"
#include "core/pixel_depth.hpp"
#include "formats/document_flatten.hpp"
#include "ui/canvas_widget.hpp"
#include "ui/dialog_utils.hpp"
#include "ui/edit_conversions.hpp"
#include "formats/gif_document_io.hpp"
#include "ui/image_document_io.hpp"
#include "ui/image_sequence_dialog.hpp"
#include "ui/main_window.hpp"
#include "ui/dealer_supplemental_assets.hpp"
#include "ui/main_window_shared.hpp"
#include "ui/openai_images.hpp"
#include "ui/openai_images_dialog.hpp"

#include "ui/app_settings.hpp"
#include <QMouseEvent>
#include <QFontComboBox>
#include <QAbstractItemView>
#include <QSpinBox>
#include "ui/unit_spin_box.hpp"
#include <QBuffer>
#include <QDockWidget>
#include <QFrame>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QInputMethodEvent>
#include <QTimer>
#include <QToolButton>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QStatusBar>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <optional>
#include <utility>

namespace patchy::ui {
namespace {

class StudioAccountMenu final : public QMenu {
public:
  using QMenu::QMenu;
protected:
  void mouseReleaseEvent(QMouseEvent* event) override {
    if (event->button() == Qt::LeftButton && rect().contains(event->pos())) {
      if (auto* action = actionAt(event->pos()); action && action->isEnabled()) {
        action->trigger();
        setActiveAction(action);
      }
      event->accept();
      return;
    }
    QMenu::mouseReleaseEvent(event);
  }
  bool event(QEvent* event) override {
    if (event->type() == QEvent::ShortcutOverride) {
      const auto key = static_cast<QKeyEvent*>(event)->key();
      if (key == Qt::Key_Space || key == Qt::Key_Return || key == Qt::Key_Enter) {
        event->accept();
        return true;
      }
    }
    return QMenu::event(event);
  }
  void keyPressEvent(QKeyEvent* event) override {
    if (activeAction() && (event->key()==Qt::Key_Space || event->key()==Qt::Key_Return || event->key()==Qt::Key_Enter)) {
      if (!event->isAutoRepeat()) activeAction()->trigger();
      event->accept();
      return;
    }
    QMenu::keyPressEvent(event);
  }
};

class StudioAccountPicker final : public QComboBox {
public:
  using QComboBox::QComboBox;
protected:
  void showPopup() override {
    auto* menu = new StudioAccountMenu(this);
    menu->setObjectName("studioAccountMenu");
    set_themed_style(*menu, QStringLiteral(
        "QMenu::item {padding:8px 16px 8px 16px;}"
        "QMenu::indicator {width:16px;height:16px;left:7px;border:1px solid @text_secondary;border-radius:3px;background:@checkbox_indicator_bg;}"
        "QMenu::indicator:checked {background:@accent;border-color:@checkbox_accent_border;image:url(@icon(checkmark));}"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setMinimumWidth(width());
    for (int i = 0; i < count(); ++i) {
      auto* entry = menu->addAction(itemIcon(i),itemText(i));
      entry->setCheckable(true);
      entry->setChecked(itemData(i, Qt::CheckStateRole).toInt() == Qt::Checked);
      connect(entry, &QAction::triggered, this, [this, i](bool checked) {
        setItemData(i, checked ? Qt::Checked : Qt::Unchecked, Qt::CheckStateRole);
        if (checked) setCurrentIndex(i);
      });
    }
    menu->popup(mapToGlobal(QPoint(0, height())));
  }
};
QString layer_name_for_prompt(const QString& prompt, int index, int count, const QString& service) {
  const auto name = result_layer_name(service, prompt, QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Create"));
  return count > 1 ? name + QStringLiteral(" %1").arg(index + 1) : name;
}

QString studio_result_file_stem(const QString& model, const QString& prompt) {
  auto stem = sanitized_file_name(layer_name_for_prompt(prompt, 0, 1, model));
  // Reserve room for the extension, including on filesystems with a byte limit.
  stem.truncate(180);
  while (!stem.isEmpty() && (stem.back().isHighSurrogate() || stem.toUtf8().size() > 200)) stem.chop(1);
  return sanitized_file_name(stem);
}

void label_result_layer(Layer& layer) {
  const auto prefix = QString::fromStdString(layer.name()).section('-', 0, 0);
  // Preserve the account name on the layer while sharing Seedream's result label.
  const auto key = prefix.simplified().remove(QLatin1Char(' ')).toLower();
  const bool ark_plan = key == QStringLiteral("火山plan") || key == QStringLiteral("火山引擎agentplan") ||
                        key == QStringLiteral("volcengineagentplan");
  const auto brand = model_brand(ark_plan ? QStringLiteral("seed") : prefix);
  if (!brand.id) return;
  const QString id = QString::fromLatin1(brand.id);
  const QColor color = id == "openai" ? QColor("#10A37F") : id == "seed" ? QColor("#f44350") :  // color-literal-ok: stored layer label colors for model identity
                       id == "qwen" ? QColor("#218fe6") : QColor::fromRgb(brand.accent);      // color-literal-ok: stored Qwen layer label color
  layer.metadata()[kLayerMetadataCustomLabel] = color.name().toStdString();
}

PixelBuffer pixels_at_depth(const QImage& image, BitDepth depth) {
  auto pixels = pixels_from_image_rgba(image.convertToFormat(QImage::Format_RGBA8888));
  if (pixels.format().bit_depth != depth) {
    pixels = convert_pixel_buffer_depth(pixels, depth, SampleKind::Color);
  }
  return pixels;
}

// The image as the layer's pixels: scaled to fit `canvas` when asked, centered on it.
std::pair<PixelBuffer, QPoint> placed_pixels(const QImage& image, QSize canvas, bool fit_to_canvas, BitDepth depth) {
  QPoint origin;
  const auto placed = openai::placed_image(image, canvas, fit_to_canvas, &origin);
  return {pixels_at_depth(placed, depth), origin};
}

constexpr auto kAlternativesFile = "Patchy AI Results.psb";

class ResultsPanel final : public QWidget {
 public:
  explicit ResultsPanel(MainWindow* window) : QWidget(window) {
    setObjectName("embeddedAiResults");
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 2, 0, 2);
    caption = new QLabel(MainWindow::tr("Alternative results"), this);
    column->addWidget(caption);
    auto* row = new QGridLayout;
    column->addLayout(row);
    row->setContentsMargins(5, 6, 5, 6);
    for (int i = 0; i < openai::kMaxImagesPerRequest; ++i) {
      auto* button = new QToolButton(this);
      button->setObjectName(QStringLiteral("openAiResult%1").arg(i + 1));
      button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
      button->setText(MainWindow::tr("Result %1").arg(i + 1));
      button->setIconSize(QSize(52, 52));
      button->setCheckable(true);
      button->hide();
      row->addWidget(button, i / 2, i % 2);
      buttons.push_back(button);
      connect(button, &QToolButton::clicked, this, [window, i] { window->select_openai_variation(i); });
    }
    row->setColumnStretch(2, 1);
  }
  QLabel* caption{};
  std::vector<QToolButton*> buttons;
  std::shared_ptr<const std::vector<std::uint8_t>> bytes;
  LayerId selected_layer{};
  std::int64_t selected_session{-1};
  bool multiple{};
  std::optional<Document> child;
};

class AssistantRegionOverlay final : public QWidget {
public:
  explicit AssistantRegionOverlay(CanvasWidget* canvas) : QWidget(canvas), canvas_(canvas) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    canvas_->installEventFilter(this);
    hide();
  }
  void setRegions(QJsonArray regions, QSize size) {
    regions_ = std::move(regions);
    size_ = size;
    setGeometry(canvas_->rect());
    setVisible(!regions_.isEmpty());
    update();
  }
protected:
  bool eventFilter(QObject* source, QEvent* event) override {
    if (source == canvas_ && isVisible()) {
      if (event->type() == QEvent::Resize) setGeometry(canvas_->rect());
      if (event->type() == QEvent::Paint) {
        const QRectF view(canvas_->widget_position_f({0,0}),
                          canvas_->widget_position_f({double(size_.width()),double(size_.height())}));
        if (view != view_) { view_ = view; update(); }
      }
    }
    return false;
  }
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(palette().highlight().color(), 2));
    for (const auto& region : regions_) {
      const auto box = region.toObject()["box"].toArray();
      if (box.size()!=4) continue;
      auto point = [&](int i) { return canvas_->widget_position_f({
        box[i].toDouble()*size_.width()/1000., box[i+1].toDouble()*size_.height()/1000.}); };
      painter.drawRect(QRectF(point(0),point(2)).normalized());
    }
  }
private:
  CanvasWidget* canvas_;
  QJsonArray regions_;
  QSize size_;
  QRectF view_;
};

bool selection_action_tool(CanvasTool tool) {
  switch (tool) {
    case CanvasTool::Marquee:
    case CanvasTool::EllipticalMarquee:
    case CanvasTool::SelectionBrush:
    case CanvasTool::Lasso:
    case CanvasTool::PolygonLasso:
    case CanvasTool::MagneticLasso:
    case CanvasTool::MagicWand:
    case CanvasTool::QuickSelect:
    case CanvasTool::ObjectSelect:
      return true;
    default:
      return false;
  }
}

class SelectionBar final : public QFrame {
 public:
  std::function<std::optional<QRect>()> syncText;
  SelectionBar(CanvasWidget* canvas, MainWindow* window, std::function<bool()> eligible,
               std::function<void()> content_fill)
      : QFrame(canvas, Qt::Tool | Qt::FramelessWindowHint), canvas_(canvas), eligible_(std::move(eligible)) {
    setObjectName(QStringLiteral("openAiSelectionBar"));
    setAttribute(Qt::WA_NoMousePropagation);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TranslucentBackground);
    setAutoFillBackground(false);
    set_themed_style(*this, QStringLiteral(
      "QFrame#openAiSelectionBar{background:transparent;border:0;}"
      "QFrame#openAiSelectionBar QPushButton,QToolButton#selectionBarPin,QToolButton#selectionBarHandle{"
      "background:transparent;color:@text_primary;border:0;border-radius:12px;padding:3px 7px;min-height:18px;}"
      "QFrame#openAiSelectionBar QPushButton:hover,QToolButton#selectionBarPin:hover,QToolButton#selectionBarHandle:hover{background:@button_hover_bg;}"
      "QFrame#openAiSelectionBar QPushButton:disabled{color:@text_disabled;}"
      "QToolButton#selectionBarPin{border-radius:8px;padding:2px 5px;}"
      "QToolButton#selectionBarPin:checked,QToolButton#selectionBarPin:pressed,QToolButton#selectionBarHandle:pressed,QFrame#openAiSelectionBar QPushButton:pressed{background:transparent;color:@accent;}"));
    auto* body = new QHBoxLayout(this);
    body->setContentsMargins(4,0,4,0);
    body->setSpacing(6);
    auto* row = new QHBoxLayout;
    body->addLayout(row);
    row->setSpacing(2);
    row->setContentsMargins(0, 4, 0, 4);
    for (bool edit : {true, false}) {
      auto* button =
          new QPushButton(edit ? MainWindow::tr("Fill with AI") : MainWindow::tr("Remove selection with AI"), this);
      button->setObjectName(edit ? "openAiSelectionFill" : "openAiSelectionRemove");
      button->setFocusPolicy(Qt::NoFocus);
      button->setIcon(themed_glyph_icon(edit ? "selection-fill-stars" : "selection-eraser", 20, &ThemePalette::icon_ink,
          [edit](QPainter& p, const QColor& ink) {
            p.setPen(QPen(ink, 1.45, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (edit) {
              p.drawPolygon(QPolygonF{{8,3},{9.8,8},{14,10},{9.8,12},{8,17},{6.2,12},{2,10},{6.2,8}});
              p.drawLine(15,2,15,6);
              p.drawLine(13,4,17,4);
            } else {
              p.drawPolygon(QPolygonF{{3,12},{12,3},{17,8},{9,16},{7,16}});
              p.drawLine(7,8,12,13);
              p.drawLine(8,16,17,16);
            }
          }));
      actions_.append(button);
      row->addWidget(button);
      connect(button, &QPushButton::clicked, this, [this, window, edit] {
        if (eligible_() && canvas_->has_selection()) window->open_openai_images_dialog(edit);
      });
    }
    auto* local = new QPushButton(MainWindow::tr("Content-Aware Fill"), this);
    local->setObjectName("selectionContentAwareFill");
    local->setFocusPolicy(Qt::NoFocus);
    local->setIcon(themed_glyph_icon("selection-content-aware",20,&ThemePalette::icon_ink,
        [](QPainter& p,const QColor& ink) {
          p.setPen(QPen(ink,1.45,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
          p.drawRoundedRect(QRectF(2.5,3,15,14),3,3);
          p.drawPolyline(QPolygonF{{4,14},{8,10},{11,13},{14,10},{17,13}});
          p.drawEllipse(QPointF(12,7),1,1);
        }));
    actions_.append(local);
    row->addWidget(local);
    connect(local, &QPushButton::clicked, this, [this, fill = std::move(content_fill)] {
      if (eligible_() && canvas_->has_selection()) fill();
    });
    auto makeGrip = [this](const QString& name) {
      auto* grip = new QToolButton(this);
      grip->setObjectName(name);
      grip->setFocusPolicy(Qt::NoFocus);
      grip->setFixedSize(20,30);
      grip->setCursor(Qt::OpenHandCursor);
      grip->setToolTip(MainWindow::tr("Drag to move"));
      grip->setAccessibleName(grip->toolTip());
      grip->setIcon(themed_glyph_icon("context-bar-grip",16,&ThemePalette::icon_ink,
          [](QPainter& p,const QColor& ink) {
            p.setPen(QPen(ink,1.8,Qt::SolidLine,Qt::RoundCap));
            for(int y=2;y<=14;y+=4) p.drawLine(6,y,10,y);
          }));
      set_themed_style(*grip,"QToolButton{background:transparent;border:0;padding:0;border-radius:7px;} QToolButton:hover{background:@button_hover_bg;} QToolButton:pressed{background:transparent;color:@accent;}");
      grip->installEventFilter(this);
      return grip;
    };
    grip_ = makeGrip("selectionBarHandle");
    rightGrip_ = makeGrip("selectionBarRightHandle");
    body->insertWidget(0,grip_);
    body->addWidget(rightGrip_);
    pin_ = new QToolButton(this);
    pin_->setObjectName("selectionBarPin");
    pin_->setFixedSize(29, 25);
    pin_->setIconSize({16,16});
    pin_->setCheckable(true);
    pin_->setFocusPolicy(Qt::NoFocus);
    pin_->setCursor(Qt::PointingHandCursor);
    updatePin();
    row->addWidget(pin_);
    connect(pin_, &QToolButton::toggled, this, [this](bool pinned) {
      auto settings = app_settings();
      settings.setValue("studio/selectionBarPinned", pinned);
      if (pinned) {
        pinnedPosition_ = pos();
        pendingUnlockPosition_.reset();
        settings.setValue("studio/selectionBarScreenPosition", pinnedPosition_);
      } else {
        pendingUnlockPosition_ = pos();
      }
      updatePin();
      sync();
    });
    hide();
    timer_.setSingleShot(true);
    connect(&timer_, &QTimer::timeout, this, [this] { sync(); });
    canvas->installEventFilter(this);
  }

 protected:
  void paintEvent(QPaintEvent*) override {paint_mist_surface(*this,canvas_,canvas_->mapFromGlobal(mapToGlobal(QPoint())),true);}
  bool eventFilter(QObject* watched, QEvent* e) override {
    if (watched == grip_ || watched == rightGrip_) {
      auto* grip = static_cast<QToolButton*>(watched);
      if (e->type() == QEvent::MouseButtonPress) {
        auto* m = static_cast<QMouseEvent*>(e);
        if (m->button() != Qt::LeftButton) return false;
        dragOffset_ = m->globalPosition().toPoint() - mapToGlobal(QPoint());
        grip->setCursor(Qt::ClosedHandCursor);
        return true;
      }
      if (dragOffset_ && (e->type() == QEvent::MouseMove || e->type() == QEvent::MouseButtonRelease)) {
        const auto global = static_cast<QMouseEvent*>(e)->globalPosition().toPoint();
        move(clampPosition(global - *dragOffset_));
        if (e->type() == QEvent::MouseButtonRelease) {
          offset_ = pos() - anchor_;
          if (!pin_->isChecked() && pendingUnlockPosition_) pendingUnlockPosition_ = pos();
          if (pin_->isChecked()) {
            pinnedPosition_ = pos();
            app_settings().setValue("studio/selectionBarScreenPosition", pinnedPosition_);
          }
          grip->setCursor(Qt::OpenHandCursor);
          dragOffset_.reset();
        }
        return true;
      }
      return false;
    }
    if (e->type() == QEvent::Hide) {hide();return false;}
    if (e->type() == QEvent::Show) reloadPin_ = true;
    if ((e->type() == QEvent::Paint || e->type() == QEvent::Resize || e->type() == QEvent::Show ||
         e->type() == QEvent::MouseButtonRelease) &&
        !timer_.isActive())
      timer_.start(0);
    return false;
  }

 private:
  void updatePin() {
    const bool pinned = pin_->isChecked();
    const auto label = pinned ? (LocalizationManager::instance().current_language().startsWith("zh") ? QStringLiteral("解锁位置") : QStringLiteral("Unpin position")) : MainWindow::tr("Pin position");
    pin_->setToolTip(label);
    pin_->setAccessibleName(label);
    pin_->setIcon(themed_glyph_icon(pinned ? "context-pin-filled" : "context-pin-outline", 18,
        pinned ? &ThemePalette::icon_accent : &ThemePalette::icon_ink,
        [pinned](QPainter& p, const QColor& ink) {
          p.setPen(QPen(ink,1.35,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
          p.translate(9,9);
          p.rotate(pinned ? 0 : 32);
          QPainterPath path;
          path.moveTo(-3,-6);
          path.lineTo(3,-6);
          path.lineTo(2,-2);
          path.lineTo(4,1);
          path.lineTo(-4,1);
          path.lineTo(-2,-2);
          path.closeSubpath();
          if (pinned) p.fillPath(path, ink);
          p.drawPath(path);
          p.drawLine(0,1,0,7);
        }));
  }

  QPoint clampPosition(QPoint p) const {
    auto* target = QGuiApplication::screenAt(p + dragOffset_.value_or(rect().center()));
    if (!target) target = canvas_->screen();
    const QRect area = target->availableGeometry();
    return {std::clamp(p.x(),area.left(),std::max(area.left(),area.right()-width()+1)),
            std::clamp(p.y(),area.top(),std::max(area.top(),area.bottom()-height()+1))};
  }
  void sync() {
    if (dragOffset_) return;
    if (!canvas_->isVisible()) {hide();return;}
    const auto selection = canvas_->selected_document_rect();
    const auto textBounds = eligible_() && syncText ? syncText() : std::optional<QRect>{};
    const bool showActions = selection_action_tool(canvas_->tool()) && selection.has_value();
    for (auto* action : actions_) action->setVisible(showActions);
    auto bounds = showActions ? selection : textBounds;
    if (!eligible_() || !bounds) {
      selectionAnchor_.reset();
      hide();
      return;
    }
    if (canvas_->pointer_gesture_active() && isVisible()) return;
    QPolygon outline;
    for (auto corner : {bounds->topLeft(), bounds->topRight(), bounds->bottomRight(), bounds->bottomLeft()})
      outline << canvas_->widget_position_for_document_point(corner);
    const auto viewport = canvas_->view_content_rect().toAlignedRect();
    const auto visible = outline.boundingRect().intersected(viewport);
    // Consult shared preferences on re-entry so a pin follows the user between documents.
    if (isHidden() || reloadPin_ || (showActions && !selectionPinInitialized_)) {
      selectionPinInitialized_ |= showActions;
      reloadPin_ = false;
      QSignalBlocker block(pin_);
      auto settings = app_settings();
      const bool firstUse = showActions && !settings.contains("studio/selectionBarPinned");
      if (firstUse) {
        settings.setValue("studio/selectionBarPinned", true);
        settings.setValue("studio/selectionBarScreenPosition",
                          canvas_->mapToGlobal(viewport.topLeft() + QPoint(18, 16)));
      }
      pin_->setChecked(settings.value("studio/selectionBarPinned", false).toBool());
      updatePin();
      pinnedPosition_ = settings.value("studio/selectionBarScreenPosition", canvas_->mapToGlobal(settings.value("studio/selectionBarPosition").toPoint())).toPoint();
    }
    if (visible.isEmpty() && !pin_->isChecked()) {
      if (!pendingUnlockPosition_) hide();
      return;
    }
    adjustSize();
    const int gap = showActions ? 20 : 7;
    const int top = visible.top() - height() - gap;
    const int x = std::clamp(visible.center().x() - width() / 2, viewport.left(),
                             std::max(viewport.left(), viewport.right() - width() + 1));
    const int y = std::clamp(top >= viewport.top() ? top : visible.bottom() + gap, viewport.top(),
                             std::max(viewport.top(), viewport.bottom() - height() + 1));
    anchor_ = canvas_->mapToGlobal(QPoint(x,y));
    if (showActions && (selectionAnchor_ != selection || pendingUnlockPosition_)) {
      offset_ = {};
      pendingUnlockPosition_.reset();
    } else if (pendingUnlockPosition_) {
      offset_ = *pendingUnlockPosition_ - anchor_;
      pendingUnlockPosition_.reset();
    }
    selectionAnchor_ = showActions ? selection : std::nullopt;
    const QPoint target = clampPosition(pin_->isChecked()
        ? pinnedPosition_ : anchor_ + offset_);
    if (pos() != target) move(target);
    update();
    if (isHidden()) {
      show();
      raise();
    }
  }
  QList<QPushButton*> actions_;
  QToolButton* grip_;
  QToolButton* rightGrip_;
  QToolButton* pin_;
  std::optional<QPoint> dragOffset_, pendingUnlockPosition_;
  std::optional<QRect> selectionAnchor_;
  QPoint anchor_, offset_, pinnedPosition_;
  bool reloadPin_{true};
  bool selectionPinInitialized_{};
  CanvasWidget* canvas_;
  std::function<bool()> eligible_;
  QTimer timer_;
};

}  // namespace

void MainWindow::install_openai_selection_bar(CanvasWidget* canvas) {
  AssistantCanvas access;
  access.openAccounts = [this](QWidget* owner, int selected) {
    open_image_generation_accounts(owner);
    auto* workbench = findChild<QDialog*>("studioImageGenerationWindow", Qt::FindDirectChildrenOnly);
    if (!workbench) return;
    if (auto* chat = workbench->findChild<QToolButton*>("apiAccountsAssistantTab")) chat->click();
    if (auto* profile = workbench->findChild<QComboBox*>("assistantAccountProfile");
        profile && selected >= 0 && selected < profile->count() - 1) {
      profile->setCurrentIndex(selected);
    }
  };
  access.revision = [this,canvas]() -> qint64 {
    return canvas==canvas_ && active_session() && !preview_dialog_edit_locked() ? session().revision : -1;
  };
  access.image=[this,canvas] {
    if(canvas!=canvas_)return QImage{};
    auto src=ocr_source_image(document(),{},{},nullptr);
    return src ? src->image : QImage{};
  };
  access.photoRegion = [this,canvas] {
    return canvas == canvas_ ? canvas->capture_selection_snapshot().selection : QRegion{};
  };
  access.photoSelection = [this,canvas](const QRegion& selected) {
    if (canvas != canvas_ || selected.isEmpty()) return QImage{};
    const auto composite = canvas->current_composite();
    const auto bounds = selected.boundingRect().intersected(composite.rect());
    if (bounds.isEmpty()) return QImage{};
    auto preview = composite.copy(bounds).convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const auto outside = QRegion(bounds).subtracted(selected).translated(-bounds.topLeft());
    if (!outside.isEmpty()) {
      QPainter painter(&preview);
      painter.setClipRegion(outside);
      painter.setCompositionMode(QPainter::CompositionMode_Clear);
      painter.fillRect(preview.rect(),Qt::transparent);
    }
    return preview;
  };
  access.fields=[this,canvas] {
    QJsonArray fields;
    if(canvas!=canvas_)return fields;
    QSet<QString> used;
    auto walk=[&](auto&& self,const auto& layers)->void {
      for(const auto& layer:layers){
        const auto it=layer.metadata().find(kLayerMetadataText);
        if(it!=layer.metadata().end()){
          fields.append(QJsonObject{{"key",QString::number(layer.id())},{"role",QString::fromStdString(layer.name())},
            {"value",QString::fromStdString(it->second)}});
          used.insert(studio_layer_settings(layer,"paut")["sourceKey"].toString());
        }
        self(self,layer.children());
      }
    };
    walk(walk,std::as_const(document()).layers());
    if(!canvas->findChild<QWidget*>("ultimateBigBangGuides") && fields.isEmpty()) {
      if(auto* action=findChild<QAction*>("studioUltimateBigBang")) {action->setChecked(false);action->trigger();}
    }
    for(const auto& row:assistant_recognized_fields(canvas))
      if(!used.contains(row.toObject()["key"].toString())) fields.append(row);
    return fields;
  };
  access.apply=[this,canvas](const QJsonArray& edits) -> QString {
    if(canvas!=canvas_ || !active_session() || script_engine_host().run_active())return project_ledger::label("请回到原文档后重试", "Return to the original document and try again.");
    finish_active_text_editor();
    const Document before=document(); const auto history=session().history;
    const auto revision=session().revision;
    QJsonArray replacements;
    QString error;
    for(const auto& e:edits) {
      auto change=e.toObject(); const QString key=change["key"].toString();
      bool ok=false;auto id=key.toULongLong(&ok);
      if(!ok) {
        if(!pick_assistant_field(canvas,key)){error=project_ledger::label("文字区域已变化", "The text area changed.");break;}
        finish_active_text_editor();id=document().active_layer_id().value_or(0);
      }
      auto* layer=document().find_layer(id);
      if(!layer || !layer->metadata().contains(kLayerMetadataText)){error=project_ledger::label("文字图层已变化", "The text layer changed.");break;}
      change["key"]=QString::number(id);replacements.append(change);
    }
    if(error.isEmpty()){
      // Only JSON data reaches the fixed script. The model cannot supply executable code.
      const QString script=QStringLiteral("for(const e of %1) app.activeDocument.getLayer(e.key).text=e.value;")
          .arg(QString::fromUtf8(QJsonDocument(replacements).toJson(QJsonDocument::Compact)));
      auto& host=script_engine_host();
      if(!host.run_source(script,{project_ledger::label("AI 助手", "AI Assistant"),{},{},true}) || host.last_run_had_error())
        error=project_ledger::label("应用修改失败", "Could not apply the edits.");
    }
    Document result=document();document()=before;session().history=history;session().revision=revision;
    if(error.isEmpty()){push_undo_snapshot(project_ledger::label("AI 助手", "AI Assistant"));document()=std::move(result);}
    canvas->document_changed();refresh_layer_list();refresh_layer_controls();return error;
  };
  access.undo=[this,canvas]{if(canvas==canvas_)undo();};
  auto* overlay = new AssistantRegionOverlay(canvas);
  access.mark=[this,canvas,overlay](const QJsonArray& regions) {
    if (canvas==canvas_) overlay->setRegions(regions, {document().width(), document().height()});
  };
  access.layers = [this,canvas](bool selectionOnly) {
    QList<AssistantLayerPreview> snapshots;
    if (canvas != canvas_ || !active_session()) return snapshots;
    const auto selected = selectionOnly ? selected_layer_ids() : std::vector<LayerId>{};
    const auto& doc = std::as_const(*this).document();
    const auto visit = [&](auto&& self, const auto& layers) -> void {
      for (const auto& layer : layers) {
        if (!selectionOnly || std::ranges::find(selected,layer.id()) != selected.end()) {
          const auto box = layer.bounds();
          QJsonObject details{{"id",QString::number(layer.id())},{"name",QString::fromStdString(layer.name())},
                              {"kind",int(layer.kind())},{"bounds",QJsonArray{box.x,box.y,box.width,box.height}}};
          if (const auto text = layer.metadata().find(kLayerMetadataText); text != layer.metadata().end())
            details["text"] = QString::fromStdString(text->second).left(160);
          QImage preview;
          if (layer.kind() == LayerKind::Adjustment) {
            details["role"] = QStringLiteral("adjustment");
            if (const auto adjustment=adjustment_settings_from_layer(layer))
              details["adjustment"] = QString::fromStdString(adjustment_display_name(adjustment->kind));
          } else if (layer.kind() == LayerKind::Group) {
            details["role"] = QStringLiteral("group");
            QJsonArray children;
            for (const auto& child : layer.children()) children.append(QString::fromStdString(child.name()).left(80));
            details["children"] = children;
          } else if (!layer.pixels().empty() || details.contains("text") || layer.kind() == LayerKind::SmartObject ||
                     layer.kind() == LayerKind::Vector) {
            if (layer.visible()) {
              const auto rendered = ocr_source_image(doc,layer.id(),{},nullptr);
              if (rendered) preview=rendered->image.scaled(112,112,Qt::KeepAspectRatio,Qt::SmoothTransformation);
            }
            if (preview.isNull()) preview=cached_layer_content_thumbnail(layer,doc.width(),doc.height()).toImage();
          }
          if (!preview.isNull() || details.contains("role") || details.contains("text"))
            snapshots.append({details,preview});
        }
        self(self,layer.children());
      }
    };
    visit(visit,doc.layers());
    return snapshots;
  };
  access.rename = [this,canvas](const QJsonArray& changes) {
    if (canvas != canvas_ || !active_session() || script_engine_host().run_active()) return 0;
    QHash<LayerId,QString> plan,groups;
    for (const auto& change : changes) {
      const auto object=change.toObject();
      bool ok=false;
      const auto id=object["id"].toString().toULongLong(&ok);
      const auto name=object["name"].toString().simplified().left(100);
      if(ok && !object["group"].toString().trimmed().isEmpty()) {
        const auto* layer=std::as_const(document()).find_layer(id);
        if(layer && !layer->clipped() && !layer_is_artboard(*layer) && layer->kind()!=LayerKind::Group && !layer_is_document_background(id))
          groups.insert(id,object["group"].toString().simplified().left(80));
      }
      if (ok && !name.isEmpty()) {
        if (const auto* layer=std::as_const(document()).find_layer(id); layer && layer->name()!=name.toStdString())
          plan.insert(id,name);
      }
    }
    if (plan.isEmpty() && groups.isEmpty()) return 0;
    push_undo_snapshot(project_ledger::label("AI 重命名图层", "AI layer rename"));
    for (auto it=plan.cbegin(); it!=plan.cend(); ++it) {
      auto* layer=document().find_layer(it.key());
      layer->set_name(it.value().toStdString());
      if (layer_is_text(*layer)) layer->metadata()[kTextLayerCustomName] = "true";
    }
    int grouped=0;
    const auto groupAdjacent=[&](auto&& self,std::vector<Layer>& siblings)->void {
      for(auto& member:siblings) if(member.kind()==LayerKind::Group)self(self,member.children());
      for(size_t start=0;start<siblings.size();){
        const auto group=groups.value(siblings[start].id());
        size_t end=start+1;
        if(!group.isEmpty())while(end<siblings.size() && groups.value(siblings[end].id())==group)++end;
        if(end-start<2 || (end<siblings.size() && siblings[end].clipped())){start=end;continue;}
        Layer folder(document().allocate_layer_id(),group.toStdString(),LayerKind::Group);
        folder.set_blend_mode(BlendMode::PassThrough);
        for(size_t i=start;i<end;++i)folder.add_child(std::move(siblings[i]));
        siblings[start]=std::move(folder);
        siblings.erase(siblings.begin()+start+1,siblings.begin()+end);
        ++grouped;++start;
      }
    };
    if(!groups.isEmpty())groupAdjacent(groupAdjacent,document().layers());
    if(grouped)canvas->document_changed();
    refresh_layer_list();
    refresh_layer_controls();
    return int(plan.size())+grouped;
  };
  access.milestoneContext = [this,canvas] {
    QJsonObject context;
    if (canvas != canvas_ || !active_session()) return context;
    const auto& doc = std::as_const(*this).document();
    int count = 0;
    const auto countLayers = [&](auto&& self,const auto& list) -> void {
      for (const auto& layer : list) { ++count; self(self,layer.children()); }
    };
    countLayers(countLayers,doc.layers());
    context["layers"]=count;
    if (const auto id=doc.active_layer_id(); id) {
      if (const auto* layer=doc.find_layer(*id))
        context["activeLayer"]=QString::fromStdString(layer->name()).left(100);
    }
    if (const auto bounds=canvas->selected_document_rect())
      context["selection"]=QJsonArray{bounds->x(),bounds->y(),bounds->width(),bounds->height()};
    for (auto* sibling : statusBar()->findChildren<QWidget*>("studioFocusTools",Qt::FindDirectChildrenOnly))
      context["recentRest"]=static_cast<FocusTools*>(sibling)->recentRestReminder();
    return context;
  };
  access.milestoneImage = [this,canvas](bool baselineOnly) {
    if (canvas!=canvas_ || !active_session()) return QImage{};
    const auto& doc=std::as_const(*this).document();
    std::optional<QRect> crop;
    if (const auto active=doc.active_layer_id(); active) {
      if (const auto* layer=artboard_owning_layer(doc,*active)) {
        const auto bounds=layer->artboard()->rect;
        crop=QRect(bounds.x,bounds.y,bounds.width,bounds.height);
      }
    }
    // The local baseline is sampled at 40x40. Do not synchronously render
    // or smooth-scale a whole high-resolution document for this timer.
    if (baselineOnly && qint64(doc.width()) * doc.height() > 4000000) {
      const auto composite = canvas->current_composite();
      if (composite.isNull()) return QImage{};
      const auto area = crop.value_or(composite.rect());
      if (area.isEmpty() || !composite.rect().contains(area)) return QImage{};
      QImage sample(320, 320, QImage::Format_ARGB32_Premultiplied);
      sample.fill(Qt::transparent);
      QPainter painter(&sample);
      painter.drawImage(sample.rect(), composite, area);
      painter.end();
      return sample;
    }
    const auto image=ocr_source_image(doc,{},crop,nullptr);
    return image ? image->image : QImage{};
  };
  access.importOrder = [this,canvas](const QJsonObject& proposed) {
    if (canvas != canvas_ || !active_session()) return false;
    const auto id=session().session_id;
    const auto revision=session().revision;
    auto reviewed=project_ledger::edit(canvas->window(),project_ledger::forDocument(document().file_info()),proposed);
    if (!reviewed || canvas!=canvas_ || !active_session() || session().session_id!=id || session().revision!=revision)
      return false;
    if ((*reviewed)["project"].toString().isEmpty()) (*reviewed)["project"]=QFileInfo(session().title).completeBaseName();
    if ((*reviewed)["date"].toString().isEmpty()) (*reviewed)["date"]=QDate::currentDate().toString(Qt::ISODate);
    if (!project_ledger::store(document().file_info(),*reviewed)) return false;
    mark_session_modified(session());
    if (const auto* clock = EditSessionClock::forCanvas(canvas_))
      project_ledger::updateProjectTiming(std::as_const(*this).document().file_info(), session().path, *clock,
          project_ledger::countEditableTextLayers(std::as_const(*this).document().layers()));
    if (tool_palette_footer_) tool_palette_footer_->refresh_ledger(true,true);
    QStringList filled;
    if (!(*reviewed)["customer"].toString().isEmpty())
      filled << QStringLiteral("客户名 %1").arg((*reviewed)["customer"].toString());
    if ((*reviewed)["fee"].isDouble())
      filled << QStringLiteral("订单金额 %1").arg(project_ledger::money((*reviewed)["fee"].toInteger(),project_ledger::currency(*reviewed)));
    for (const auto payment : (*reviewed)["payments"].toArray()) {
      const auto row = payment.toObject();
      if (!row["minor"].isDouble()) continue;
      const auto kind = row["kind"].toString();
      filled << project_ledger::kindLabel(kind) + ' ' +
          project_ledger::money(row["minor"].toInteger(),row["currency"].toString());
    }
    statusBar()->showMessage(QStringLiteral("识别成功 · 已填入左下角记账")+
                             (filled.isEmpty()?QString{}:QStringLiteral(" · ")+filled.join(QStringLiteral("、"))),5000);
    return true;
  };
  access.stageImage = [this,canvas](const AssistantImagePlan& plan, const QList<QImage>& references, bool dealer) {
    if (canvas!=canvas_ || !openai_can_place_selection()) return false;
    const bool create=plan.operation==AssistantImagePlan::Operation::Create;
    const QRegion full(QRect(0,0,document().width(),document().height()));
    const auto region = QRegion(plan.outline, Qt::OddEvenFill).intersected(full);
    if (!create && region.isEmpty()) return false;
    if (const auto* tools=qobject_cast<OpenAiImagesDialog*>(openai_images_dialog_.data()); tools && tools->busy())
      return false;
    open_openai_images_dialog(!create);
    auto* tools=qobject_cast<OpenAiImagesDialog*>(openai_images_dialog_.data());
    if (!tools || canvas!=canvas_) return false;
    auto before=canvas->capture_selection_snapshot();
    if (!create) {
      CanvasWidget::SelectionSnapshot suggested;
      suggested.selection=region;
      suggested.display_region=region;
      canvas->apply_selection_snapshot(suggested);
    }
    const auto tab=create ? OpenAiImagesDialog::CreateTab : plan.operation==AssistantImagePlan::Operation::Remove
        ? OpenAiImagesDialog::RemoveTab : OpenAiImagesDialog::EditTab;
    if (!tools->stage_assistant_request(tab, plan.prompt, references, dealer)) {
      if (!create) canvas->apply_selection_snapshot(before);
      return false;
    }
    if (!create) push_selection_history(session(), LocalizationManager::instance().current_language().startsWith("zh")
                                                  ? QStringLiteral("AI 建议选区") : QStringLiteral("AI suggested selection"), std::move(before));
    return true;
  };
  install_canvas_assistant(canvas,std::move(access));
  auto* bar = new SelectionBar(canvas, this, [this, canvas] {
    if (browsing_home_ || canvas != canvas_ || !has_active_document() || preview_dialog_edit_locked() || canvas->quick_mask_active() ||
        canvas->free_transform_active() || canvas->layer_edit_target() != CanvasWidget::LayerEditTarget::Content)
      return false;
    return true;
  }, [this] { content_aware_fill_selection(true); });
  auto* tools = new QWidget(bar);
  tools->setObjectName("floatingTypography");
  set_themed_style(*tools, QStringLiteral(
      "QWidget#floatingTypography{background:transparent;}"
      "QWidget#floatingTypography QComboBox,QWidget#floatingTypography QSpinBox{"
      "background:transparent;color:@text_primary;border:0;border-radius:8px;padding:2px 4px;}"
      "QWidget#floatingTypography QComboBox:hover,QWidget#floatingTypography QSpinBox:hover{background:@button_hover_bg;}"
      "QWidget#floatingTypography QLineEdit{background:transparent;border:0;color:@text_primary;}"
      "QWidget#floatingTypography QComboBox::drop-down,QWidget#floatingTypography QSpinBox::up-button,"
      "QWidget#floatingTypography QSpinBox::down-button{background:transparent;border:0;}"
      "QWidget#floatingTypography QToolButton{background:transparent;border:1px solid transparent;border-radius:7px;padding:2px;}"
      "QWidget#floatingTypography QToolButton:hover{background:@button_hover_bg;}"));

  auto* row = new QHBoxLayout(tools);
  row->setContentsMargins(2,2,0,2);
  row->setSpacing(2);
  auto* family = make_character_font_combo(tools);
  bind_canvas_font_preview(family);
  family->setObjectName("floatingTextFamily");
  family->setFixedWidth(ui_text_length(185));
  row->addWidget(family);
  auto* face = make_text_face_picker(tools);
  face->setObjectName("floatingTextFace");
  if (text_style_combo_) face->setModel(text_style_combo_->model());
  face->setFixedWidth(ui_text_length(68));
  bind_translated_tooltip(face, QT_TR_NOOP("Font style"));
  row->addWidget(face);
  connect(face, &QComboBox::activated, this, [this, canvas](int index) {
    if (canvas_ == canvas && text_style_combo_) text_style_combo_->setCurrentIndex(index);
  });
  auto* size = new QSpinBox(tools);
  size->setRange(1,10000);
  size->setSuffix(" px");
  size->setKeyboardTracking(false);
  size->setButtonSymbols(QAbstractSpinBox::NoButtons);
  row->addWidget(size);
  auto* color = new QToolButton(tools);
  bind_translated_tooltip(color, QT_TR_NOOP("Text color"));
  set_themed_style(*color, QStringLiteral(
      "QToolButton {background:transparent;border:1px solid transparent;border-radius:7px;padding:2px;}"
      "QToolButton:hover:enabled {background:@button_hover_bg;}"));
  row->addWidget(color);
  connect(color,&QToolButton::clicked,this,&MainWindow::choose_text_color);
  row->addStretch();
  static_cast<QHBoxLayout*>(bar->layout())->insertWidget(1,tools);
  tools->hide();
  connect_character_font_choice(family, this, [this, canvas](const QString& name, const QString& style) {
    if (canvas_ != canvas || !text_font_combo_) return;
    record_recent_font_family(name);
    select_character_font_face(name, style);
    QTimer::singleShot(0, canvas, [this, canvas] {
      if (canvas_ == canvas) return_keyboard_to_text_editor();
    });
  });
  connect(size,&QSpinBox::valueChanged,this,[this,canvas](int px){
    if (canvas_==canvas && text_size_spin_) text_size_spin_->setValue(text_pixels_to_points(px,document()));
  });
  bar->syncText = [=,this]() -> std::optional<QRect> {
    const auto& doc=std::as_const(*this).document();
    const auto id=doc.active_layer_id();
    const auto* layer=id ? doc.find_layer(*id) : nullptr;
    const bool text=layer && layer_is_text(*layer) && (canvas->tool()==CanvasTool::Text || canvas->tool()==CanvasTool::TypeMask);
    tools->setVisible(text);
    if (!text) return {};
    const QSignalBlocker blockFamily(family), blockSize(size);
    if (text_style_combo_) {
      const QSignalBlocker blockFace(face);
      if (face->model() != text_style_combo_->model()) face->setModel(text_style_combo_->model());
      face->setCurrentIndex(text_style_combo_->currentIndex());
    }
    if (text_font_combo_) sync_character_font_combo(family, text_options_bar_family());
    if (text_size_spin_ && !size->hasFocus()) size->setValue(text_points_to_pixels(text_size_spin_->value(),doc));
    const auto ink=current_text_color();
    if (color->property("ink").value<QColor>()!=ink) {
      color->setProperty("ink",ink);
      QPixmap chip(16,16);chip.fill(ink);color->setIcon(QIcon(chip));
    }
    const auto b=layer->bounds();
    return QRect(b.x,b.y,b.width,b.height);
  };
}

namespace {

QImage selection_thumbnail(const CanvasWidget& canvas, const QImage& composite, QRect bounds, int expansion, int scope = -1) {
  const auto grow = openai::selection_expansion_pixels(bounds.size(), expansion);
  bounds = bounds.adjusted(-grow.width(), -grow.height(), grow.width(), grow.height()).intersected(composite.rect());
  const int padding = std::max(3, std::max(bounds.width(), bounds.height()) / 8);
  const auto reference = openai::surrounding_region(bounds, composite.size(), scope);
  const QRect crop = reference.adjusted(-padding, -padding, padding, padding).intersected(composite.rect());
  if (crop.isEmpty()) return {};
  auto size = crop.size().scaled(592, 312, Qt::KeepAspectRatio).expandedTo(QSize(1, 1));
  QImage preview(size, QImage::Format_RGB32);
  QPainter painter(&preview);
  for (int y = 0; y < size.height(); y += 8)
    for (int x = 0; x < size.width(); x += 8)
      painter.fillRect(x, y, 8, 8, (x / 8 + y / 8) % 2 ? QColor(189,189,189) : QColor(225,225,225));  // color-literal-ok: Neutral transparency checkerboard within the image preview.
  painter.setRenderHint(QPainter::SmoothPixmapTransform);
  painter.drawImage(preview.rect(), composite, crop);
  painter.end();
  QImage mask(size, QImage::Format_Grayscale8);
  for (int y = 0; y < size.height(); ++y) {
    auto* line = mask.scanLine(y);
    for (int x = 0; x < size.width(); ++x) {
      line[x] = canvas.selection_alpha_at({crop.x() + int((x + .5) * crop.width() / size.width()),
                                          crop.y() + int((y + .5) * crop.height() / size.height())});
    }
  }
  const QImage selected = mask;
  if (!grow.isNull()) mask = openai::dilate_coverage(mask, QSize(qRound(double(grow.width()) * size.width() / crop.width()), qRound(double(grow.height()) * size.height() / crop.height())));
  const auto edge = [](const QImage& plane,int x,int y) {
    const auto on = [&](int i,int j){return plane.rect().contains(i,j) && plane.constScanLine(j)[i] != 0;};
    return on(x,y) && (!on(x-1,y) || !on(x+1,y) || !on(x,y-1) || !on(x,y+1));
  };
  for (int y = 0; y < size.height(); ++y) {
    auto* row = reinterpret_cast<QRgb*>(preview.scanLine(y));
    for (int x = 0; x < size.width(); ++x) {
      const auto alpha = mask.constScanLine(y)[x];
      if (edge(selected,x,y)) {
        row[x] = qRgb(39, 164, 255);
      } else if (!grow.isNull() && edge(mask,x,y) && (x+y)%4 < 2) {
        row[x] = qRgb(255,255,255);
      } else {
        const int light = 128 + alpha / 2;
        const auto rgb = row[x];
        row[x] = qRgb(qRed(rgb)*light/255, qGreen(rgb)*light/255, qBlue(rgb)*light/255);
      }
    }
  }
  if (reference != bounds && size.width() > 2 && size.height() > 2) {
    const auto sx = double(size.width()) / crop.width();
    const auto sy = double(size.height()) / crop.height();
    const QRectF area((reference.x()-crop.x())*sx, (reference.y()-crop.y())*sy,
                      reference.width()*sx, reference.height()*sy);
    const auto outline = area.intersected(QRectF(preview.rect()).adjusted(1,1,-1,-1));
    QPainter overlay(&preview);
    overlay.setPen(QPen(Qt::black, 1, Qt::SolidLine));  // color-literal-ok: contrast under reference outline
    overlay.drawRect(outline);
    overlay.setPen(QPen(Qt::white, 1, Qt::DashLine));  // color-literal-ok: visible over dark artwork
    overlay.drawRect(outline);
  }
  return preview;
}

}  // namespace

namespace {
class ImageToolsDock final : public QDockWidget {
public:
  using QDockWidget::QDockWidget;
  std::function<void(bool)> enter_tools;
protected:
  void enterEvent(QEnterEvent* event) override {
    QDockWidget::enterEvent(event);
    if (enter_tools) enter_tools(false);
  }
};
}

void MainWindow::install_openai_docks() {
  auto* menu = menuBar()->findChild<QMenu*>("windowMenu");
  auto add = [this, menu](const char* id, const QString& title) {
    auto* dock = new ImageToolsDock(title, this);
    dock->setObjectName(id);
    addDockWidget(Qt::RightDockWidgetArea, dock);
    if (menu) menu->addAction(dock->toggleViewAction());
    dock->hide();
    return dock;
  };
  auto* tools = add("studio.openAiToolsDock", tr("AI Image Tools"));
  auto* panel = new ResultsPanel(this);
  panel->hide();
  register_retranslation([this, tools, panel] {
    tools->setWindowTitle(tr("AI Image Tools"));
    for (auto name : {"selectionBarHandle","selectionBarRightHandle"})
      for (auto* grip : findChildren<QToolButton*>(name)) {
        grip->setToolTip(tr("Drag to move"));
        grip->setAccessibleName(grip->toolTip());
      }
    for (auto* pin : findChildren<QToolButton*>("selectionBarPin")) pin->setToolTip(pin->isChecked() ? (LocalizationManager::instance().current_language().startsWith("zh") ? QStringLiteral("解锁位置") : QStringLiteral("Unpin position")) : tr("Pin position"));
    panel->caption->setText(tr("Alternative results"));
    for (size_t i = 0; i < panel->buttons.size(); ++i) panel->buttons[i]->setText(tr("Result %1").arg(i + 1));
    for (auto* button : findChildren<QPushButton*>("openAiSelectionFill")) button->setText(tr("Fill with AI"));
    for (auto* button : findChildren<QPushButton*>("openAiSelectionRemove"))
      button->setText(tr("Remove selection with AI"));
    for (auto* button : findChildren<QPushButton*>("selectionContentAwareFill"))
      button->setText(tr("Content-Aware Fill"));
  });
  auto* properties = findChild<QDockWidget*>("studio.propertiesDock");
  if (properties) tabifyDockWidget(properties, tools);
  const auto ensureTools=[this,tools,panel] {
    if (openai_images_dialog_) return;
    // Redraw the viewport after scrolling at fractional display scales. Moving
    // the backing-store pixels directly can leave a single stale device column.
    class ImageToolsScrollArea final : public QScrollArea {
    public:
      using QScrollArea::QScrollArea;
    protected:
      void scrollContentsBy(int dx, int dy) override {
        QScrollArea::scrollContentsBy(dx,dy);
        viewport()->update();
      }
    };
    auto* scroll = new ImageToolsScrollArea(tools);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* dialog = new OpenAiImagesDialog(this, scroll, true);
    openai_images_dialog_ = dialog;
    dialog->findChild<QVBoxLayout*>("embeddedAiResultsLayout")->addWidget(panel);
    panel->setVisible(panel->multiple);
    scroll->setWidget(dialog);
    auto* body=new QWidget(tools);
    auto* layout=new QVBoxLayout(body);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(0);
    layout->addWidget(scroll,1);
    if(auto* bar=dialog->findChild<QWidget*>("imageWaitBar")) layout->addWidget(bar);
    if(auto* footer=dialog->findChild<QWidget*>("imageSubmitBar")) layout->addWidget(footer);
    tools->setWidget(body);
    auto* timer = new QTimer(dialog);
    connect(timer, &QTimer::timeout, dialog, [this, dialog, lastSession = std::int64_t{-1},
            lastLayer = LayerId{}, lastRegion = QRegion{}, lastMask = qint64{}, lastFrame = qint64{},
            lastMaskBounds = QRect{}, lastExpansion = -1, lastScope = -1]() mutable {
      if (shutting_down_) return;
      const auto* doc = has_active_document() ? &std::as_const(*this).document() : nullptr;
      const auto layer = doc ? doc->active_layer_id() : std::nullopt;
      if (canvas_ && doc && dialog->wants_selection_preview() && canvas_->has_selection() &&
          !canvas_->quick_mask_active() && canvas_->layer_edit_target() == CanvasWidget::LayerEditTarget::Content) {
        if (canvas_->pointer_gesture_active()) return;
        const auto frame = canvas_->current_composite();
        const auto selection = canvas_->capture_selection_snapshot();
        if (!frame.isNull() && !selection.selection.isEmpty()) {
          if (lastSession != session().session_id || lastLayer != layer.value_or(0) || lastRegion != selection.selection ||
              lastMask != selection.mask_alpha.cacheKey() || lastFrame != frame.cacheKey() ||
              lastMaskBounds != selection.mask_bounds || lastExpansion != dialog->selection_expansion() ||
              lastScope != dialog->reference_scope()) {
            const auto bounds = selection.selection.boundingRect();
            lastExpansion = dialog->selection_expansion();
            lastScope = dialog->reference_scope();
            dialog->set_selection_preview(selection_thumbnail(*canvas_, frame, bounds, lastExpansion, lastScope), bounds.size());
            lastSession = session().session_id;
            lastLayer = layer.value_or(0);
            lastRegion = selection.selection;
            lastMask = selection.mask_alpha.cacheKey();
            lastMaskBounds = selection.mask_bounds;
            lastFrame = frame.cacheKey();
          }
          return;
        }
      }
      if (lastSession >= 0) {
        lastSession = -1;
        lastRegion = {};
        dialog->set_selection_preview({});
      }
    });
    timer->start(150);
  };
  auto* prepare=new QAction(tools);
  prepare->setObjectName("prepareRailContent");
  connect(prepare,&QAction::triggered,tools,ensureTools);
  tools->enter_tools = [this,ensureTools, last_session = std::int64_t{-1}, last_region = QRegion{},
                        last_mask = qint64{}, last_bounds = QRect{}](bool just_opened) mutable {
    ensureTools();
    auto* dialog = qobject_cast<OpenAiImagesDialog*>(openai_images_dialog_.data());
    if (!dialog || !has_active_document() || !canvas_ || !canvas_->has_selection()) {
      last_session = -1;
      return;
    }
    const auto selection = canvas_->capture_selection_snapshot();
    const bool changed = last_session != session().session_id || last_region != selection.selection ||
                         last_mask != selection.mask_alpha.cacheKey() || last_bounds != selection.mask_bounds;
    if (changed || just_opened) dialog->show_operation(OpenAiImagesDialog::EditTab, false);
    last_session = session().session_id;
    last_region = selection.selection;
    last_mask = selection.mask_alpha.cacheKey();
    last_bounds = selection.mask_bounds;
  };
  connect(tools,&QDockWidget::visibilityChanged,tools,[tools](bool visible) {
    // Restoring dock visibility in an unattended renderer must not open an API keychain prompt.
    if (visible && !qEnvironmentVariableIsSet("PATCHY_HEADLESS")) tools->enter_tools(true);
  });
}

void MainWindow::open_openai_images_dialog(bool edit_selection) {
  auto* dock = findChild<QDockWidget*>("studio.openAiToolsDock");
  if (!dock) return;
  show_panel(QStringLiteral("openAiToolsDock"));
  static_cast<ImageToolsDock*>(dock)->enter_tools(false);
  auto* dialog = qobject_cast<OpenAiImagesDialog*>(openai_images_dialog_.data());
  if (dialog) dialog->show_operation(edit_selection ? OpenAiImagesDialog::EditTab : OpenAiImagesDialog::RemoveTab);
}

namespace {

std::shared_ptr<const std::vector<std::uint8_t>> write_results_psb(const Document& child) {
  psd::WriteOptions options;
  options.large_document = true;
  return std::make_shared<const std::vector<std::uint8_t>>(psd::DocumentIo::write_layered_rgb8(child, options));
}

const SmartObjectSource* result_source(const Document& doc, const Layer* layer) {
  if (!layer || !layer_is_smart_object(*layer)) return nullptr;
  const auto* source = doc.metadata().smart_objects.find(smart_object_source_uuid(*layer));
  return source && source->kind == SmartObjectSourceKind::Embedded && source->filename == kAlternativesFile &&
                 source->file_bytes && !source->file_bytes->empty()
             ? source
             : nullptr;
}

}  // namespace

bool MainWindow::store_openai_variations(std::int64_t session_id, LayerId layer_id, const std::vector<QImage>& images,
                                         int shown) {
  auto* target = session_with_id(session_id);
  if (!target || images.empty() || images.size() > openai::kMaxImagesPerRequest || shown < 0 ||
      shown >= static_cast<int>(images.size()))
    return false;
  auto& doc = target->document;
  const auto* layer = std::as_const(doc).find_layer(layer_id);
  if (!layer || layer->kind() != LayerKind::Pixel) return false;
  const auto bounds = layer->bounds();
  Document child(images.front().width(), images.front().height(), PixelFormat::rgba8());
  child.print_settings() = std::as_const(doc).print_settings();
  for (int i = 0; i < static_cast<int>(images.size()); ++i) {
    if (images[i].isNull() || images[i].size() != images.front().size()) return false;
    auto& choice =
        child.add_pixel_layer(tr("Result %1").arg(i + 1).toStdString(), pixels_at_depth(images[i], BitDepth::UInt8));
    choice.set_visible(i == shown);
  }
  child.set_active_layer(std::as_const(child).layers()[shown].id());
  const auto* old = result_source(doc, layer);
  if (!old && (bounds.width != child.width() || bounds.height != child.height() || layer_is_smart_object(*layer)))
    return false;
  try {
    auto bytes = write_results_psb(child);
    if (old) {
      const auto uuid = old->uuid;
      auto updated = doc;
      auto* source = updated.metadata().smart_objects.find(uuid);
      source->file_bytes = std::move(bytes);
      source->dirty = true;
      if (!refresh_smart_object_layers_for_source(updated, uuid, images[shown], child.print_settings().horizontal_ppi,
                                                  false, false, {}, source))
        return false;
      doc = std::move(updated);
    } else {
      SmartObjectPlacement placement;
      placement.uuid = generate_smart_object_uuid();
      placement.width = bounds.width;
      placement.height = bounds.height;
      placement.resolution = child.print_settings().horizontal_ppi;
      const double l = bounds.x, t = bounds.y, r = l + bounds.width, b = t + bounds.height;
      placement.transform = {l, t, r, t, r, b, l, b};
      const auto instance = generate_smart_object_uuid();
      auto sold = psd::author_placed_layer_sold_payload(placement, instance);
      doc.metadata().smart_objects.add_embedded(placement.uuid, kAlternativesFile, "8BPB", std::move(bytes));
      auto* output = doc.find_layer(layer_id);
      set_layer_smart_object_metadata(*output, placement, instance, "SoLd", "", kSmartObjectRasterStatusPatchy);
      output->unknown_psd_blocks().push_back(UnknownPsdBlock{"SoLd", std::move(sold)});
    }
  } catch (const std::exception& e) {
    show_status_error(QString::fromUtf8(e.what()));
    return false;
  }
  mark_session_modified(*target);
  if (target == active_session()) {
    canvas_->document_changed();
    refresh_layer_list();
    refresh_layer_controls();
  }
  return true;
}

void MainWindow::refresh_openai_variations() {
  if (shutting_down_) return;
  auto* panel = static_cast<ResultsPanel*>(findChild<QWidget*>("embeddedAiResults"));
  auto* dock = findChild<QDockWidget*>("studio.openAiToolsDock");
  if (!panel || !dock) return;
  const auto* doc = has_active_document() ? &std::as_const(*this).document() : nullptr;
  const auto id = doc ? doc->active_layer_id() : std::nullopt;
  const auto* source = id ? result_source(*doc, doc->find_layer(*id)) : nullptr;
  const auto bytes = source ? source->file_bytes : nullptr;
  const auto session_id = openai_target_session_id();
  if (panel->bytes == bytes && panel->selected_layer == id.value_or(0) && panel->selected_session == session_id) return;
  panel->selected_layer = id.value_or(0);
  panel->selected_session = session_id;
  const bool reload = panel->bytes != bytes;
  panel->bytes = bytes;
  if (reload) {
    panel->multiple = false;
    panel->child.reset();
    for (auto* button : panel->buttons) button->hide();
    if (bytes) {
      try {
        panel->child = psd::DocumentIo::read(*bytes);
        const auto& layers = std::as_const(*panel->child).layers();
        if (layers.size() > 1 && layers.size() <= panel->buttons.size()) {
          panel->multiple = true;
          for (size_t i = 0; i < layers.size(); ++i) {
            auto* button = panel->buttons[i];
            const auto image = qimage_from_pixel_buffer(layers[i].pixels());
            button->setIcon(
                QIcon(QPixmap::fromImage(image.scaled(52, 52, Qt::KeepAspectRatio, Qt::SmoothTransformation))));
            button->setChecked(layers[i].visible());
            button->show();
          }
        }
      } catch (const std::exception& e) {
        show_status_error(QString::fromUtf8(e.what()));
      }
    }
  }
  if (panel->multiple) {
    show_panel(QStringLiteral("openAiToolsDock"));
  }
  panel->setVisible(panel->multiple && openai_images_dialog_);
}

QImage MainWindow::dealer_canvas_frame() const {
  return canvas_ ? canvas_->current_composite() : QImage();
}

LayerId MainWindow::selected_ai_layer() const {
  return has_active_document() ? document().active_layer_id().value_or(0) : 0;
}

void MainWindow::remember_ai_blend(std::int64_t owner, LayerId layer, AiResultBlend blend) {
  auto* target = session_with_id(owner);
  const auto* placed = target ? std::as_const(target->document).find_layer(layer) : nullptr;
  if (!placed) return;
  blend.layer_bounds = placed->bounds();
  blend.applied_mask = placed->mask();
  target->ai_result_blends.insert_or_assign(layer, std::move(blend));
}

std::optional<AiResultBlend> MainWindow::selected_ai_blend() const {
  if (!has_active_document()) return std::nullopt;
  const auto& masks = session().ai_result_blends;
  auto it = masks.find(selected_ai_layer());
  return it == masks.end() ? std::nullopt : std::optional(it->second);
}

bool MainWindow::display_dealer_result(std::int64_t owner, LayerId layer, int index, int count,
                                       const std::vector<LayerId>& peers, bool insert) {
  if (!has_active_document() || owner != openai_target_session_id() || preview_dialog_edit_locked() ||
      !std::as_const(document()).find_layer(layer) || index < 0 || index >= count) return false;
  select_layers_in_layer_list({layer}, layer);
  LayerId target = layer;
  if (insert) {
    if (layer_is_smart_object(*std::as_const(document()).find_layer(layer))) {
      new_smart_object_via_copy();
      target = document().active_layer_id().value_or(layer);
      if (target == layer) return false;
    } else {
      const auto copies = duplicate_layers({layer});
      if (copies.empty()) return false;
      target = copies.front();
    }
  }
  if (count > 1 && !select_openai_variation(index, target)) {
    if (insert) remove_openai_outputs(owner, {target});
    return false;
  }
  if (insert) {
    const auto name = QString::fromStdString(document().find_layer(layer)->name());
    apply_layer_rename(target, name + QStringLiteral(" · ") + tr("Result %1").arg(index + 1));
  } else {
    for (const auto id : peers) {
      const auto* peer = std::as_const(document()).find_layer(id);
      if (peer && peer->visible() != (id == target)) set_layer_visibility(id, id == target);
    }
  }
  if (!document().find_layer(target)->visible()) set_layer_visibility(target, true);
  if (insert) {
    auto& masks = session().ai_result_blends;
    if (const auto it = masks.find(layer); it != masks.end()) {
      auto copy = it->second;
      copy.revision = document().find_layer(target)->content_revision();
      masks.insert_or_assign(target, std::move(copy));
    }
  }
  return true;
}

bool MainWindow::select_openai_variation(int index, std::optional<LayerId> expected) {
  if (!has_active_document() || preview_dialog_edit_locked()) return false;
  const auto& doc = std::as_const(*this).document();
  const auto id = expected ? expected : doc.active_layer_id();
  const auto* source = id ? result_source(doc, doc.find_layer(*id)) : nullptr;
  if (!source) return false;
  try {
    auto* panel = static_cast<ResultsPanel*>(findChild<QWidget*>("embeddedAiResults"));
    auto child = panel && panel->bytes == source->file_bytes && panel->child
                     ? *panel->child
                     : psd::DocumentIo::read(*source->file_bytes);
    const auto& layers = std::as_const(child).layers();
    if (index < 0 || static_cast<size_t>(index) >= layers.size() || layers.size() > openai::kMaxImagesPerRequest)
      return false;
    if (layers[index].visible()) {
      if (panel && panel->selected_layer == *id) panel->buttons[index]->setChecked(true);
      return true;
    }
    for (size_t i = 0; i < layers.size(); ++i) child.layers()[i].set_visible(static_cast<int>(i) == index);
    child.set_active_layer(layers[index].id());
    const auto uuid = source->uuid;
    auto updated = doc;
    auto* changed = updated.metadata().smart_objects.find(uuid);
    auto new_bytes = write_results_psb(child);
    changed->file_bytes = new_bytes;
    changed->dirty = true;
    if (!refresh_smart_object_layers_for_source(updated, uuid, qimage_from_document(child, true),
                                                child.print_settings().horizontal_ppi, false, false, {}, changed))
      return false;
    if (panel && panel->bytes == source->file_bytes) {
      panel->bytes = std::move(new_bytes);
      panel->child = std::move(child);
      for (size_t i = 0; i < panel->buttons.size(); ++i) panel->buttons[i]->setChecked(static_cast<int>(i) == index);
    }
    push_undo_snapshot(tr("Result %1").arg(index + 1));
    document() = std::move(updated);
    if (auto* dialog = qobject_cast<OpenAiImagesDialog*>(openai_images_dialog_.data()))
      dialog->selected_result_changed(session().session_id, *id, index,
                                      openai_layer_revision(session().session_id, *id).value_or(0));
    mark_session_modified(session());
    canvas_->document_changed();
    refresh_layer_list();
    refresh_layer_controls();
    return true;
  } catch (const std::exception& error) {
    show_status_error(QString::fromUtf8(error.what()));
    return false;
  }
}

QSize MainWindow::openai_canvas_size() const {
  if (!has_active_document()) {
    return {};
  }
  const auto& doc = document();
  return {doc.width(), doc.height()};
}

bool MainWindow::openai_session_exists(std::int64_t id) {
  return !shutting_down_ && session_with_id(id) != nullptr;
}

bool MainWindow::openai_can_place_selection() const {
  return !shutting_down_ && canvas_ && !canvas_->pointer_gesture_active() && !preview_dialog_edit_locked()
      && !canvas_->free_transform_active() && !canvas_->findChild<QWidget*>(QStringLiteral("inlineTextEditor")) && !QApplication::activeModalWidget();
}

std::int64_t MainWindow::openai_target_session_id() const {
  return has_active_document() ? session().session_id : -1;
}

QList<QPair<QString, QImage>> MainWindow::choose_reference_layers(QWidget* parent, int limit) {
  if (!has_active_document() || limit < 1) return {};
  const auto sessionId = session().session_id;
  QDialog dialog(parent);
  dialog.setWindowTitle(LocalizationManager::instance().current_language().startsWith("zh")
      ? QStringLiteral("选择位图图层") : QStringLiteral("Choose pixel layers"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* rows = new QListWidget(&dialog);
  rows->setSelectionMode(QAbstractItemView::MultiSelection);
  layout->addWidget(rows);
  const auto append = [&](auto&& self, const auto& layers) -> void {
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
      const auto& layer = *it;
      if (layer.kind() == LayerKind::Group) self(self, layer.children());
      else if (layer.kind() == LayerKind::Pixel) {
        auto* row = new QListWidgetItem(QString::fromStdString(layer.name()), rows);
        row->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(layer.id()));
      }
    }
  };
  append(append, document().layers());
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  layout->addWidget(buttons);
  buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
  connect(rows, &QListWidget::itemSelectionChanged, &dialog, [=]{
    const auto count = rows->selectedItems().size();
    buttons->button(QDialogButtonBox::Ok)->setEnabled(count > 0 && count <= limit);
  });
  if (rows->count() == 1) rows->item(0)->setSelected(true);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  QList<QPair<QString, QImage>> result;
  if (dialog.exec() != QDialog::Accepted) return result;
  const auto* target = session_with_id(sessionId);
  if (!target) return result;
  for (int i = 0; i < rows->count(); ++i) {
    const auto* row = rows->item(i);
    if (!row->isSelected()) continue;
    const auto* layer = target->document.find_layer(row->data(Qt::UserRole).toULongLong());
    if (layer && layer->kind() == LayerKind::Pixel)
      result.append({row->text(), display_qimage_from_pixel_buffer(layer->pixels())});
  }
  return result;
}

QImage MainWindow::openai_reference_from_active_layer(QString* label, QString* error) const {
  const auto fail = [error](const QString& message) {
    if (error != nullptr) {
      *error = message;
    }
    return QImage();
  };
  if (!has_active_document()) {
    return fail(tr("Open a document first."));
  }
  const auto& doc = document();
  const auto active_id = doc.active_layer_id();
  const auto* layer = active_id.has_value() ? doc.find_layer(*active_id) : nullptr;
  if (layer == nullptr) {
    return fail(tr("Select a layer first."));
  }
  const auto full = render_layer_isolated(doc, *layer);
  // Crop to the pixels the layer actually draws, so a small layer is not sent as a
  // mostly transparent canvas.
  int left = full.width();
  int top = full.height();
  int right = -1;
  int bottom = -1;
  const auto rgba = full.convertToFormat(QImage::Format_RGBA8888);
  for (int y = 0; y < rgba.height(); ++y) {
    const auto* row = rgba.constScanLine(y);
    for (int x = 0; x < rgba.width(); ++x) {
      if (row[x * 4 + 3] != 0) {
        left = std::min(left, x);
        right = std::max(right, x);
        top = std::min(top, y);
        bottom = std::max(bottom, y);
      }
    }
  }
  if (right < left || bottom < top) {
    return fail(tr("The active layer has no visible pixels."));
  }
  if (label != nullptr) {
    *label = QString::fromStdString(layer->name());
  }
  return rgba.copy(QRect(QPoint(left, top), QPoint(right, bottom)));
}

QImage MainWindow::openai_reference_from_visible_image(QString* error) const {
  if (!has_active_document()) {
    if (error != nullptr) {
      *error = tr("Open a document first.");
    }
    return {};
  }
  const auto& doc = document();
  const auto pixels = flatten_document_rgba8_rect(doc, Rect{0, 0, doc.width(), doc.height()});
  return display_qimage_from_pixel_buffer(pixels);
}

int MainWindow::add_openai_generated_layers(std::int64_t session_id, const std::vector<QImage>& images,
                                            const QString& prompt, bool fit_to_canvas, LayerId* added_top, const QString& service) {
  std::vector<QImage> usable;
  for (const auto& image : images) {
    if (!image.isNull()) {
      usable.push_back(image);
    }
  }
  if (usable.empty() || shutting_down_) {
    return 0;
  }
  const int count = static_cast<int>(usable.size());
  auto* target = session_id >= 0 ? session_with_id(session_id) : nullptr;
  if (target == nullptr) {
    // The document closed while OpenAI worked, or there was none: a new document the size
    // of the first image.
    const auto first_size = usable.front().size();
    Document new_document(first_size.width(), first_size.height(), PixelFormat::rgba8());
    new_document.print_settings().horizontal_ppi = kUntaggedImportPpi;
    new_document.print_settings().vertical_ppi = kUntaggedImportPpi;
    for (int index = 0; index < count; ++index) {
      auto [pixels, origin] = placed_pixels(usable[static_cast<std::size_t>(index)], first_size, fit_to_canvas,
                                            BitDepth::UInt8);
      const auto width = pixels.width();
      const auto height = pixels.height();
      auto& layer = new_document.add_pixel_layer(layer_name_for_prompt(prompt, index, count, service).toStdString(),
                                                 std::move(pixels));
      label_result_layer(layer);
      layer.set_bounds(Rect{origin.x(), origin.y(), width, height});
    }
    if (added_top != nullptr && !new_document.layers().empty()) {
      *added_top = new_document.layers().back().id();
    }
    add_document_session(std::move(new_document), studio_result_file_stem(service, prompt), QString(),
                         tr("OpenAI Image Tools"));
    mark_session_modified(session());
    apply_opening_view(session());
    refresh_layer_list();
    refresh_layer_controls();
    update_undo_redo_actions();
    statusBar()->showMessage(tr("Added %n layer(s)", nullptr, count));
    return count;
  }
  if (preview_dialog_edit_locked()) {
    show_preview_dialog_edit_lock_message();
    return 0;
  }
  if (target != active_session()) {
    activate_document_session(*target);
  }
  if (openai_target_session_id() != session_id) return 0;
  canvas_->finish_free_transform();
  finish_active_text_editor();
  if (openai_target_session_id() != session_id) return 0;
  auto& doc = document();
  const QSize canvas(doc.width(), doc.height());
  const auto depth = std::as_const(doc).color_state().bit_depth;
  const auto selected = selected_layer_ids();
  std::optional<LayerId> anchor = selected.empty() ? std::nullopt : std::optional<LayerId>{selected.front()};
  push_undo_snapshot(tr("OpenAI Image Tools"));
  std::vector<LayerId> added_top_to_bottom;
  for (int index = 0; index < count; ++index) {
    auto [pixels, origin] = placed_pixels(usable[static_cast<std::size_t>(index)], canvas, fit_to_canvas, depth);
    const auto width = pixels.width();
    const auto height = pixels.height();
    Layer layer(doc.allocate_layer_id(), layer_name_for_prompt(prompt, index, count, service).toStdString(), std::move(pixels));
    label_result_layer(layer);
    layer.set_bounds(Rect{origin.x(), origin.y(), width, height});
    const auto id = layer.id();
    insert_layer_after_anchor(doc, std::move(layer), anchor);
    // The next image lands above this one, so they stack upward in order.
    anchor = id;
    added_top_to_bottom.insert(added_top_to_bottom.begin(), id);
  }
  doc.set_active_layer(added_top_to_bottom.front());
  if (added_top != nullptr) {
    *added_top = added_top_to_bottom.front();
  }
  refresh_layer_list();
  refresh_layer_controls();
  canvas_->document_changed();
  select_layers_in_layer_list(added_top_to_bottom, added_top_to_bottom.front());
  update_undo_redo_actions();
  statusBar()->showMessage(tr("Added %n layer(s)", nullptr, count));
  return count;
}

SelectionSnapshot MainWindow::openai_selection_snapshot(QImage* preview, int expansion) const {
  if (!canvas_) return {};
  const auto snapshot=canvas_->capture_selection_snapshot();
  if (preview) {
    const auto frame=canvas_->current_composite();
    *preview=snapshot.selection.isEmpty() ? frame.scaled(192,92,Qt::KeepAspectRatio,Qt::SmoothTransformation) :
        selection_thumbnail(*canvas_,frame,snapshot.selection.boundingRect(), expansion);
  }
  return snapshot;
}

void MainWindow::recall_openai_selection(std::int64_t owner, const SelectionSnapshot& snapshot) {
  if (openai_target_session_id()==owner && openai_can_place_selection()) canvas_->apply_selection_snapshot(snapshot);
}

void MainWindow::remove_openai_outputs(std::int64_t owner, const std::vector<LayerId>& outputs) {
  if (owner != openai_target_session_id() || !openai_can_place_selection()) return;
  std::vector<LayerId> ids;
  for (auto id : outputs) if (std::as_const(document()).find_layer(id)) ids.push_back(id);
  if (ids.empty()) return;
  push_undo_snapshot(tr("Delete layer"));
  remove_layers_in_open_undo_step(std::move(ids));
}

bool MainWindow::openai_masked_source(std::int64_t* session_id, QRect* region, QImage* context, QImage* coverage,
                                      QString* error, bool whole_when_none, bool include_surroundings, int scope_override, int expansion) const {
  const auto fail = [error](const QString& message) {
    if (error != nullptr) {
      *error = message;
    }
    return false;
  };
  if (!has_active_document() || canvas_ == nullptr) {
    return fail(tr("Open a document first."));
  }
  const auto& doc = document();
  const auto bounds = canvas_->selected_document_rect();
  const bool selected = canvas_->has_selection() && bounds.has_value() && !bounds->isEmpty();
  if (!selected && !whole_when_none) {
    return fail(tr("Select an area first, with a marquee, lasso or Object Selection."));
  }
  // No selection (Edit): the whole canvas, fully covered (Seth, 2026-11-06).
  const QRect canvas_rect(0, 0, doc.width(), doc.height());
  // Edit (whole_when_none) sends a crop around the selection, Remove the wider context.
  const auto grow = selected ? openai::selection_expansion_pixels(bounds->size(), expansion) : QSize(0,0);
  const QRect editable = selected ? bounds->adjusted(-grow.width(),-grow.height(),grow.width(),grow.height()).intersected(canvas_rect) : canvas_rect;
  QRect area = editable;
  if (selected && include_surroundings) {
    const int scope = scope_override >= 0 ? scope_override : std::clamp(app_settings().value("imageServices/removeScope",0).toInt(),0,2);
    area = openai::surrounding_region(editable,canvas_rect.size(),scope);
  }
  if (area.isEmpty()) {
    return fail(tr("The selection is outside the canvas."));
  }
  QImage cover_image(area.size(), QImage::Format_Grayscale8);
  if (selected) {
    const auto cover = canvas_->selection_coverage_buffer(area);
    for (int y = 0; y < area.height(); ++y) {
      std::memcpy(cover_image.scanLine(y), cover.row(y).data(), static_cast<std::size_t>(area.width()));
    }
  } else {
    cover_image.fill(255);
  }
  if (!grow.isNull()) cover_image = openai::dilate_coverage(cover_image, grow);
  *session_id = session().session_id;
  *region = area;
  *context = display_qimage_from_pixel_buffer(
      flatten_document_rgba8_rect(doc, Rect{area.x(), area.y(), area.width(), area.height()}));
  if (selected && !include_surroundings) {
    // Clear all channels, including hidden RGB, before PNG encoding or resampling.
    *context = context->convertToFormat(QImage::Format_RGBA8888);
    for (int y = 0; y < area.height(); ++y) {
      auto* pixels = context->scanLine(y);
      const auto* alpha = cover_image.constScanLine(y);
      for (int x = 0; x < area.width(); ++x) {
        if (alpha[x] == 0) std::memset(pixels + x * 4, 0, 4);
        else pixels[x * 4 + 3] = (pixels[x * 4 + 3] * alpha[x] + 127) / 255;
      }
    }
  }
  *coverage = cover_image;
  return true;
}

int MainWindow::add_openai_masked_layers(std::int64_t session_id, const std::vector<QImage>& images, QRect region,
                                         const QImage& coverage, const QString& name, double feather,
                                         LayerId* added_top, bool preserve_selection) {
  std::vector<QImage> usable;
  for (const auto& image : images) {
    if (!image.isNull() && image.size() == region.size()) {
      usable.push_back(image);
    }
  }
  auto* target = session_id >= 0 ? session_with_id(session_id) : nullptr;
  if (usable.empty() || shutting_down_ || target == nullptr || (!coverage.isNull() && coverage.size() != region.size())) {
    return 0;
  }
  if (preview_dialog_edit_locked()) {
    show_preview_dialog_edit_lock_message();
    return 0;
  }
  if (target != active_session()) {
    activate_document_session(*target);
  }
  if (openai_target_session_id() != session_id) return 0;
  canvas_->finish_free_transform();
  finish_active_text_editor();
  if (openai_target_session_id() != session_id) return 0;
  auto& doc = document();
  const auto depth = std::as_const(doc).color_state().bit_depth;
  const Rect canvas = Rect::from_size(doc.width(), doc.height());
  // A null coverage adds no mask: the image's own transparency is the shape.
  PixelBuffer mask_pixels;
  if (!coverage.isNull()) {
    mask_pixels = PixelBuffer(region.width(), region.height(), PixelFormat::gray8());
    const auto cover = coverage.convertToFormat(QImage::Format_Grayscale8);
    for (int y = 0; y < region.height(); ++y) {
      std::memcpy(mask_pixels.row(y).data(), cover.constScanLine(y), static_cast<std::size_t>(region.width()));
    }
    mask_pixels = coverage_at_document_depth(doc, std::move(mask_pixels));
  }
  const int count = static_cast<int>(usable.size());
  const auto selected = selected_layer_ids();
  std::optional<LayerId> anchor = selected.empty() ? std::nullopt : std::optional<LayerId>{selected.front()};
  push_undo_snapshot(tr("OpenAI Image Tools"));
  std::vector<LayerId> added_top_to_bottom;
  for (int index = 0; index < count; ++index) {
    auto pixels = pixels_from_image_rgba(usable[static_cast<std::size_t>(index)].convertToFormat(QImage::Format_RGBA8888));
    if (pixels.format().bit_depth != depth) {
      pixels = convert_pixel_buffer_depth(pixels, depth, SampleKind::Color);
    }
    const auto layer_name = count > 1 ? tr("%1 %2").arg(name).arg(index + 1) : name;
    Layer layer(doc.allocate_layer_id(), layer_name.toStdString(), std::move(pixels));
    label_result_layer(layer);
    layer.set_bounds(Rect{region.x(), region.y(), region.width(), region.height()});
    if (!coverage.isNull()) {
      // The selection saved when the request was sent as the layer's mask, feathered across the
      // seam band at render time (as Photoshop's mask Feather).
      LayerMask mask;
      mask.bounds = Rect{region.x(), region.y(), region.width(), region.height()};
      mask.pixels = mask_pixels;
      mask.default_color = 0;
      mask.feather = feather;
      layer.set_mask(std::move(mask));
      sync_layer_mask_feather_canvas(layer, canvas);
    }
    const auto id = layer.id();
    insert_layer_after_anchor(doc, std::move(layer), anchor);
    anchor = id;
    added_top_to_bottom.insert(added_top_to_bottom.begin(), id);
  }
  if (!preserve_selection) doc.set_active_layer(added_top_to_bottom.front());
  if (added_top != nullptr) {
    *added_top = added_top_to_bottom.front();
  }
  refresh_layer_list();
  refresh_layer_controls();
  canvas_->document_changed();
  if (!preserve_selection) select_layers_in_layer_list(added_top_to_bottom, added_top_to_bottom.front());
  update_undo_redo_actions();
  statusBar()->showMessage(tr("Added %n layer(s)", nullptr, count));
  return count;
}

bool MainWindow::openai_expand_source(std::int64_t* session_id, QSize* canvas, QImage* visible,
                                      QString* error) const {
  if (!has_active_document()) {
    if (error != nullptr) {
      *error = tr("Open a document first.");
    }
    return false;
  }
  const auto& doc = document();
  *session_id = session().session_id;
  *canvas = QSize(doc.width(), doc.height());
  *visible = display_qimage_from_pixel_buffer(flatten_document_rgba8_rect(doc, Rect{0, 0, doc.width(), doc.height()}));
  return true;
}

int MainWindow::add_openai_expanded_layers(std::int64_t session_id, const std::vector<QImage>& images,
                                           QSize canvas_before, QMargins margins, const QString& name,
                                           LayerId* added_top) {
  auto* target = session_id >= 0 ? session_with_id(session_id) : nullptr;
  if (target == nullptr || shutting_down_ ||
      QSize(std::as_const(target->document).width(), std::as_const(target->document).height()) != canvas_before) {
    return -1;
  }
  std::vector<QImage> usable;
  for (const auto& image : images) {
    if (!image.isNull()) {
      usable.push_back(image);
    }
  }
  if (usable.empty()) {
    return 0;
  }
  if (preview_dialog_edit_locked()) {
    show_preview_dialog_edit_lock_message();
    return 0;
  }
  if (target != active_session()) {
    activate_document_session(*target);
  }
  if (openai_target_session_id() != session_id) return 0;
  canvas_->finish_free_transform();
  finish_active_text_editor();
  if (openai_target_session_id() != session_id) return 0;
  if (refuse_document_geometry_change()) {
    return 0;
  }
  const QSize grown(canvas_before.width() + margins.left() + margins.right(),
                    canvas_before.height() + margins.top() + margins.bottom());
  push_undo_snapshot(tr("OpenAI Image Tools"));
  // Canvas Size's own work, the old origin at (left, top); then the new layers over it.
  (void)resize_canvas_without_history(Rect{-margins.left(), -margins.top(), grown.width(), grown.height()},
                                      QColor(Qt::white), false, false);  // color-literal-ok: hidden fill
  auto& doc = document();
  const auto depth = std::as_const(doc).color_state().bit_depth;
  const int count = static_cast<int>(usable.size());
  const auto selected = selected_layer_ids();
  std::optional<LayerId> anchor = selected.empty() ? std::nullopt : std::optional<LayerId>{selected.front()};
  std::vector<LayerId> added_top_to_bottom;
  for (int index = 0; index < count; ++index) {
    auto image = usable[static_cast<std::size_t>(index)].convertToFormat(QImage::Format_RGBA8888);
    if (image.size() != grown) {
      image = image.convertToFormat(QImage::Format_RGBA8888_Premultiplied)
                  .scaled(grown, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                  .convertToFormat(QImage::Format_RGBA8888);
    }
    auto pixels = pixels_from_image_rgba(image);
    if (pixels.format().bit_depth != depth) {
      pixels = convert_pixel_buffer_depth(pixels, depth, SampleKind::Color);
    }
    const auto layer_name = count > 1 ? tr("%1 %2").arg(name).arg(index + 1) : name;
    // The image arrives transparent over the original except a crossfade band at the seam
    // (openai::expand_layer_image), so the original pixels show through unchanged; no mask.
    Layer layer(doc.allocate_layer_id(), layer_name.toStdString(), std::move(pixels));
    label_result_layer(layer);
    layer.set_bounds(Rect{0, 0, grown.width(), grown.height()});
    const auto id = layer.id();
    insert_layer_after_anchor(doc, std::move(layer), anchor);
    anchor = id;
    added_top_to_bottom.insert(added_top_to_bottom.begin(), id);
  }
  doc.set_active_layer(added_top_to_bottom.front());
  if (added_top != nullptr) {
    *added_top = added_top_to_bottom.front();
  }
  refresh_layer_list();
  refresh_layer_controls();
  canvas_->document_changed();
  select_layers_in_layer_list(added_top_to_bottom, added_top_to_bottom.front());
  update_undo_redo_actions();
  statusBar()->showMessage(tr("Canvas %1 x %2").arg(grown.width()).arg(grown.height()));
  return count;
}

int MainWindow::add_openai_animation_documents(const std::vector<QByteArray>& gifs) {
  std::vector<std::vector<openai::GifFrame>> animations;
  for (const auto& gif : gifs) {
    QString error;
    auto frames = openai::gif_frames(gif, &error);
    if (!frames.empty()) {
      animations.push_back(std::move(frames));
    }
  }
  return add_openai_animation_frame_documents(std::move(animations));
}

int MainWindow::add_openai_animation_frame_documents(std::vector<std::vector<openai::GifFrame>> animations) {
  if (shutting_down_) {
    return 0;
  }
  int added = 0;
  for (auto& frames : animations) {
    if (frames.empty()) {
      continue;
    }
    std::vector<QImage> images;
    QStringList names;
    for (std::size_t index = 0; index < frames.size(); ++index) {
      const auto delay_cs = static_cast<std::uint16_t>(
          std::clamp<long long>(std::llround(frames[index].delay_ms / 10.0), 0, 0xffff));
      names.push_back(QObject::tr("Frame %1").arg(static_cast<int>(index) + 1) + QLatin1Char(' ') +
                      QString::fromStdString(gif::format_delay_seconds_token(delay_cs)));
      images.push_back(std::move(frames[index].image));
    }
    auto document = document_from_frames(std::move(images), names, {.first_frame_on_top = true, .all_layers_visible = true});
    if (!document.has_value()) {
      continue;
    }
    document->print_settings().horizontal_ppi = kUntaggedImportPpi;
    document->print_settings().vertical_ppi = kUntaggedImportPpi;
    add_document_session(std::move(*document), tr("OpenAI Animation"), QString(), tr("OpenAI Image Tools"));
    mark_session_modified(session());
    apply_opening_view(session());
    ++added;
  }
  if (added > 0) {
    refresh_layer_list();
    refresh_layer_controls();
    update_undo_redo_actions();
    statusBar()->showMessage(tr("Opened %n animation(s); export one with File > Export > Layers as Animated GIF.",
                                nullptr, added));
  }
  return added;
}

std::optional<std::uint64_t> MainWindow::openai_layer_revision(std::int64_t session_id, LayerId layer_id) const {
  auto* target = session_id >= 0 ? const_cast<MainWindow*>(this)->session_with_id(session_id) : nullptr;
  if (target == nullptr) {
    return std::nullopt;
  }
  const auto* layer = std::as_const(target->document).find_layer(layer_id);
  if (layer == nullptr) {
    return std::nullopt;
  }
  return layer->content_revision();
}

bool MainWindow::openai_replace_layer_pixels(std::int64_t session_id, LayerId layer_id, std::uint64_t expected_revision,
                                             const QImage& image, std::uint64_t* revision) {
  if (openai_layer_revision(session_id, layer_id) != expected_revision || shutting_down_ || preview_dialog_edit_locked()) {
    return false;
  }
  auto* target = session_with_id(session_id);
  if (target != active_session()) {
    activate_document_session(*target);
  }
  if (openai_target_session_id() != session_id) return false;
  auto& doc = document();
  auto* layer = doc.find_layer(layer_id);
  if (layer == nullptr || std::as_const(*layer).kind() != LayerKind::Pixel) {
    return false;
  }
  const auto bounds = std::as_const(*layer).bounds();
  if (image.width() != bounds.width || image.height() != bounds.height) {
    return false;
  }
  // A variation swap: the pixels of the layer this dialog made, same place, same mask. It adds
  // no history step of its own: Undo removes the layer the request added.
  // set_pixels puts the layer at (0, 0): put it back where it was.
  layer->set_pixels(pixels_at_depth(image, std::as_const(doc).color_state().bit_depth));
  layer->set_bounds(bounds);
  mark_session_modified(session());
  canvas_->document_changed();
  refresh_layer_controls();
  if (revision != nullptr) {
    *revision = std::as_const(*layer).content_revision();
  }
  return true;
}

bool MainWindow::openai_set_layer_mask(std::int64_t session_id, LayerId layer_id, std::uint64_t expected_revision,
                                       QRect region, const QImage& coverage, double feather, std::uint64_t* revision) {
  auto* target = session_with_id(session_id);
  if (!target || region.isEmpty() || shutting_down_ || preview_dialog_edit_locked() ||
      (!coverage.isNull() && coverage.size() != region.size())) {
    return false;
  }
  const auto* original = std::as_const(target->document).find_layer(layer_id);
  if (!original) return false;
  const auto entry = target->ai_result_blends.find(layer_id);
  auto* blend = entry == target->ai_result_blends.end() ? nullptr : &entry->second;
  if (blend) {
    if (blend->revision != expected_revision || blend->region != region ||
        blend->layer_bounds != original->bounds() || (blend->applied_mask && !original->mask())) {
      return false;
    }
  } else if (original->content_revision() != expected_revision) {
    return false;
  }
  if (target != active_session()) {
    activate_document_session(*target);
  }
  if (openai_target_session_id() != session_id) return false;
  auto& doc = document();
  auto* layer = doc.find_layer(layer_id);
  if (layer == nullptr) {
    return false;
  }
  const auto& current = std::as_const(*layer).mask();
  const auto raw_at = [](const std::optional<LayerMask>& mask, int x, int y) {
    if (!mask) return 1.0F;
    if (!mask->bounds.contains(x, y)) return mask->default_color / 255.0F;
    return coverage_at(mask->pixels, x - mask->bounds.x, y - mask->bounds.y);
  };
  auto painted = blend ? blend->painted_coverage : nullptr;
  if (blend && current) {
    const auto& old = blend->applied_mask;
    const bool shared = old && old->bounds == current->bounds && old->default_color == current->default_color &&
                        old->pixels.data().data() == current->pixels.data().data();
    if (!shared) {
      auto updated = painted ? std::make_shared<std::vector<float>>(*painted)
                             : std::make_shared<std::vector<float>>(static_cast<std::size_t>(region.width()) *
                                                                     region.height(), -1.0F);
      bool painted_now = false;
      for (int y = 0; y < region.height(); ++y) {
        for (int x = 0; x < region.width(); ++x) {
          const int px = region.x() + x, py = region.y() + y;
          const float value = raw_at(current, px, py);
          if (value != raw_at(old, px, py)) {
            (*updated)[static_cast<std::size_t>(y) * region.width() + x] = value;
            painted_now = true;
          }
        }
      }
      if (painted_now) painted = std::move(updated);
    }
  }
  const QRect current_bounds = current
      ? QRect(current->bounds.x, current->bounds.y, current->bounds.width, current->bounds.height)
      : QRect();
  const bool keep_outside = current && !region.contains(current_bounds);
  if (coverage.isNull() && !painted && !keep_outside) {
    if (!current) {
      if (blend) blend->revision = std::as_const(*layer).content_revision();
      if (revision) *revision = std::as_const(*layer).content_revision();
      return true;
    }
    layer->clear_mask();
  } else {
    const auto bounds = keep_outside ? region.united(current_bounds) : region;
    const auto cover = coverage.convertToFormat(QImage::Format_Grayscale8);
    LayerMask mask;
    mask.bounds = Rect{bounds.x(), bounds.y(), bounds.width(), bounds.height()};
    mask.pixels = PixelBuffer(bounds.width(), bounds.height(),
                              with_bit_depth(PixelFormat::gray8(), doc.color_state().bit_depth));
    mask.default_color = current ? current->default_color : 0;
    mask.disabled = current && current->disabled;
    mask.density = current ? current->density : 255;
    mask.feather = feather;
    std::vector<float> row(bounds.width());
    for (int y = bounds.top(); y <= bounds.bottom(); ++y) {
      const auto* automatic = cover.isNull() || y < region.top() || y > region.bottom()
          ? nullptr : cover.constScanLine(y - region.top());
      for (int x = bounds.left(); x <= bounds.right(); ++x) {
        auto& value = row[x - bounds.left()];
        if (!region.contains(x, y)) {
          value = 255.0F * raw_at(current, x, y);
          continue;
        }
        const auto column = x - region.left();
        const auto index = static_cast<std::size_t>(y - region.top()) * region.width() + column;
        const auto hand = painted ? (*painted)[index] : -1.0F;
        value = hand >= 0.0F ? 255.0F * hand : automatic ? automatic[column] : 255.0F;
      }
      store_coverage_row(mask.pixels, y - bounds.top(), 0, bounds.width(), row);
    }
    layer->set_mask(std::move(mask));
    sync_layer_mask_feather_canvas(*layer, Rect::from_size(doc.width(), doc.height()));
  }
  if (blend) {
    blend->revision = std::as_const(*layer).content_revision();
    blend->applied_mask = std::as_const(*layer).mask();
    blend->painted_coverage = std::move(painted);
  }
  mark_session_modified(session());
  canvas_->document_changed();
  refresh_layer_controls();
  if (revision != nullptr) {
    *revision = std::as_const(*layer).content_revision();
  }
  return true;
}

bool MainWindow::openai_active_layer_region(QRect region, std::int64_t* session_id, LayerId* layer_id,
                                            std::uint64_t* revision, QImage* pixels, QString* error, bool* composite_target) const {
  if (composite_target) *composite_target = false;
  const auto fail = [error](const QString& message) {
    if (error != nullptr) {
      *error = message;
    }
    return false;
  };
  if (!has_active_document()) {
    return fail(tr("Open a document first."));
  }
  const auto& doc = document();
  const auto active = doc.active_layer_id();
  const auto* layer = active.has_value() ? doc.find_layer(*active) : nullptr;
  if (layer && (layer->kind() != LayerKind::Pixel || layer_is_text(*layer) || layer_is_smart_object(*layer) ||
                layer_is_vector_shape(*layer) || layer_is_fill_layer(*layer) || layer_is_adjustment(*layer))) {
    if (composite_target) *composite_target = true;
    return fail(tr("The active layer is not a pixel layer; choose New layer as the target."));
  }
  if (!layer) {
    if (composite_target) *composite_target=true;
    return fail(tr("The active layer is not a pixel layer; choose New layer as the target."));
  }
  if (doc.color_state().bit_depth != BitDepth::UInt8) {
    return fail(tr("Writing into the active layer works in 8-bit documents; choose New layer as the target."));
  }
  if (layer_effectively_locks_image_pixels(doc.layers(), layer->id())) {
    return fail(tr("The active layer's pixels are locked; choose New layer as the target."));
  }
  // The layer's pixels over the region, transparent where the layer has none.
  QImage over(region.size(), QImage::Format_RGBA8888);
  over.fill(Qt::transparent);
  const auto bounds = layer->bounds();
  const auto layer_image = display_qimage_from_pixel_buffer(layer->pixels());
  {
    QPainter painter(&over);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.drawImage(QPoint(bounds.x - region.x(), bounds.y - region.y()), layer_image);
  }
  *session_id = session().session_id;
  *layer_id = layer->id();
  *revision = layer->content_revision();
  *pixels = over;
  return true;
}

bool MainWindow::openai_write_into_layer(std::int64_t session_id, LayerId layer_id, std::uint64_t expected_revision,
                                         QRect region, const QImage& composed, bool push_undo, std::uint64_t* revision,
                                         QImage* layer_image, QPoint* patch_offset) {
  if (openai_layer_revision(session_id, layer_id) != expected_revision || shutting_down_ || preview_dialog_edit_locked() ||
      composed.size() != region.size()) {
    return false;
  }
  auto* target = session_with_id(session_id);
  if (target != active_session()) {
    activate_document_session(*target);
  }
  if (openai_target_session_id() != session_id) return false;
  canvas_->finish_free_transform();
  finish_active_text_editor();
  if (openai_target_session_id() != session_id) return false;
  auto& doc = document();
  auto* layer = doc.find_layer(layer_id);
  if (layer == nullptr || std::as_const(*layer).kind() != LayerKind::Pixel ||
      std::as_const(doc).color_state().bit_depth != BitDepth::UInt8) {
    return false;
  }
  const auto bounds = std::as_const(*layer).bounds();
  const auto old_format = std::as_const(*layer).pixels().format();
  const QRect old_rect(bounds.x, bounds.y, bounds.width, bounds.height);
  const auto united = old_rect.united(region);
  // An opaque layer (a Background) stays opaque and keeps its size: the region lies on the
  // canvas it covers. Anything else grows to cover the region.
  const bool opaque = old_format.channels == 3;
  if (opaque && united != old_rect) {
    return false;
  }
  QImage whole(united.size(), QImage::Format_RGBA8888);
  whole.fill(Qt::transparent);
  {
    QPainter painter(&whole);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.drawImage(old_rect.topLeft() - united.topLeft(),
                      display_qimage_from_pixel_buffer(std::as_const(*layer).pixels()));
    painter.drawImage(region.topLeft() - united.topLeft(), composed.convertToFormat(QImage::Format_RGBA8888));
  }
  if (push_undo) {
    push_undo_snapshot(tr("OpenAI Image Tools"));
    layer = doc.find_layer(layer_id);
  }
  if (layer_image && patch_offset) {
    *layer_image = whole;
    *patch_offset = region.topLeft() - united.topLeft();
  }
  if (opaque) {
    PixelBuffer rgb(united.width(), united.height(), PixelFormat::rgb8());
    for (int y = 0; y < united.height(); ++y) {
      const auto* source = whole.constScanLine(y);
      auto row = rgb.row(y);
      for (int x = 0; x < united.width(); ++x) {
        row[static_cast<std::size_t>(x) * 3 + 0] = source[x * 4 + 0];
        row[static_cast<std::size_t>(x) * 3 + 1] = source[x * 4 + 1];
        row[static_cast<std::size_t>(x) * 3 + 2] = source[x * 4 + 2];
      }
    }
    layer->set_pixels(std::move(rgb));
    layer->set_bounds(bounds);
  } else {
    layer->set_pixels(pixels_from_image_rgba(whole));
    layer->set_bounds(Rect{united.x(), united.y(), united.width(), united.height()});
  }
  mark_session_modified(session());
  refresh_layer_list();
  refresh_layer_controls();
  canvas_->document_changed();
  update_undo_redo_actions();
  if (revision != nullptr) {
    *revision = std::as_const(*layer).content_revision();
  }
  return true;
}

namespace {

class StudioBatchGallery final : public QListWidget {
 public:
  explicit StudioBatchGallery(QWidget* parent) : QListWidget(parent) {
    setViewMode(QListView::IconMode);
    setMovement(QListView::Static);
    setWrapping(false);
    setFixedHeight(95);
    setResizeMode(QListView::Adjust);
    setWordWrap(false);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
  }
  void syncMovies() {
    QSet<QString> pending;
    if (isVisible()) {
      for (int i = 0; i < count(); ++i) {
        const auto brand = item(i)->data(Qt::UserRole + 3).toString();
        if (brand.isEmpty()) continue;
        pending.insert(brand);
        if (movies.contains(brand)) continue;
        auto* movie = new QMovie(":/studio/loading/" + brand + ".gif", {}, this);
        movies.insert(brand, movie);
        connect(movie, &QMovie::frameChanged, this, [this, movie, brand] {
          const QIcon icon(movie->currentPixmap());
          for (int row = 0; row < count(); ++row)
            if (item(row)->data(Qt::UserRole + 3).toString() == brand) item(row)->setIcon(icon);
        });
      }
    }
    for (auto it = movies.begin(); it != movies.end(); ++it) {
      if (pending.contains(it.key()) && it.value()->isValid()) it.value()->start();
      else it.value()->stop();
    }
  }
 private:
  QHash<QString,QMovie*> movies;
 protected:
  void showEvent(QShowEvent* e) override { QListWidget::showEvent(e); syncMovies(); }
  void hideEvent(QHideEvent* e) override {
    for (auto* movie : movies) movie->stop();
    QListWidget::hideEvent(e);
  }

  void resizeEvent(QResizeEvent* event) override {
    QListWidget::resizeEvent(event);
    const int width = std::max(1, viewport()->width() - 6);
    if (isWrapping()) {
      const int cell = width / std::max(1,width/158);
      setIconSize({cell-12,120});
      setGridSize({cell,164});
      return;
    }
    const int cell = std::clamp(width / 4, 96, 200);
    setIconSize(QSize(cell-10, 50));
    setGridSize(QSize(cell, 76));
  }
};

class ImageStudioPreview final : public QWidget {
public:
  QIcon portrait;
  explicit ImageStudioPreview(QWidget* parent) : QWidget(parent) {
    setFocusPolicy(Qt::StrongFocus);
    connect(&movie, &QMovie::frameChanged, this, [this]{ update(); });
  }

  void setIdle(bool idle) {
    if (idle_ == idle) return;
    idle_ = idle;
    update();
  }
  void setPending(const QString& model) {
    const auto brand = model_brand(model);
    const QString path = brand.id ? QString(":/studio/loading/%1.gif").arg(brand.id) : QString{};
    if (movie.fileName() != path) {
      movie.stop();
      movie.setFileName(path);
    }
    if (!path.isEmpty() && isVisible() && movie.isValid()) movie.start();
  }
  QMovie movie;
  QImage image;
  std::function<void()> openResult;
protected:
  void mouseReleaseEvent(QMouseEvent* e) override {
    if (e->button() == Qt::LeftButton) { if (openResult) openResult(); }
  }
  void mouseDoubleClickEvent(QMouseEvent* e) override {
    if (idle_ && image.isNull() && e->button() == Qt::LeftButton) {
      if (!welcome_visible_ && welcome_.isNull()) {
        welcome_ = load_model_artwork(QStringLiteral("studio-welcome-share-rice.webp"));
      }
      welcome_visible_ = !welcome_visible_ && !welcome_.isNull();
      update();
      e->accept();
      return;
    }
    QWidget::mouseDoubleClickEvent(e);
  }
  void keyPressEvent(QKeyEvent* e) override {
    if (e->key() == Qt::Key_Space && !image.isNull()) { if (openResult) openResult(); }
    else QWidget::keyPressEvent(e);
  }
  void hideEvent(QHideEvent* e) override {
    welcome_visible_ = false;
    movie.stop();
    QWidget::hideEvent(e);
  }
  void showEvent(QShowEvent* e) override {
    QWidget::showEvent(e);
    if (!movie.fileName().isEmpty() && movie.isValid()) movie.start();
  }
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    if (image.isNull()) {
      if (!idle_) {
        const auto frame = movie.currentPixmap();
        if (!frame.isNull()) {
          const int side = std::max(1, std::min({width(), height(), 288}));
          const QRect box((width()-side)/2, (height()-side)/2, side, side);
          painter.setRenderHint(QPainter::SmoothPixmapTransform);
          painter.drawPixmap(box, frame);
        }
        return;
      }
      const auto& image = welcome_;
      if (welcome_visible_ && !image.isNull()) {
        const QRectF viewport = QRectF(rect()).adjusted(1, 1, -1, -1);
        QPainterPath clip;
        clip.addRoundedRect(viewport, 6, 6);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        painter.setClipPath(clip);
        const qreal scale = std::max(viewport.width() / image.width(), viewport.height() / image.height());
        QRectF target(QPointF(), QSizeF(image.size()) * scale);
        target.moveCenter(viewport.center());
        painter.drawPixmap(target, image, QRectF(image.rect()));
        return;
      }
      painter.fillRect(rect(), theme().field_bg_large);
      return;
    }
    const auto scale = image.size().scaled(size() - QSize(20, 20), Qt::KeepAspectRatio);
    if (scale.isEmpty()) return;
    const QRect target((width() - scale.width()) / 2, (height() - scale.height()) / 2,
                       scale.width(), scale.height());
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(target, image);
  }

private:
  QPixmap welcome_;
  bool idle_ = true;
  bool welcome_visible_ = false;
};

}  // namespace

void MainWindow::open_image_generation_accounts(QWidget* owner) {
  auto* panel = findChild<QDialog*>("studioImageGenerationWindow", Qt::FindDirectChildrenOnly);
  if (!panel) {
    open_image_generation_studio();
    panel = findChild<QDialog*>("studioImageGenerationWindow", Qt::FindDirectChildrenOnly);
  }
  if (!panel) return;
  panel->setProperty("returnToCaller",owner != nullptr);
  auto* targetOwner = owner ? owner->windowHandle() : windowHandle();
  if (auto* handle = panel->windowHandle(); handle && handle->transientParent() != targetOwner) {
    panel->hide();
    handle->setTransientParent(targetOwner);
  }
  if (auto* pages = panel->findChild<QStackedWidget*>("imageStudioPages")) pages->setCurrentIndex(1);
  if (auto* image = panel->findChild<QToolButton*>("apiAccountsImageTab")) image->click();
  panel->show();
  panel->raise();
  panel->activateWindow();
}

void MainWindow::open_image_generation_studio() {
  if (auto* existing = findChild<QDialog*>("studioImageGenerationWindow", Qt::FindDirectChildrenOnly)) {
    // The account console is a page of this dialog. Opening the Studio from its
    // own command must not reuse the last page or the caller from an API button.
    existing->setProperty("returnToCaller", false);
    if (auto* handle = existing->windowHandle(); handle && handle->transientParent() != windowHandle()) {
      existing->hide();
      handle->setTransientParent(windowHandle());
    }
    if (auto* pages = existing->findChild<QStackedWidget*>("imageStudioPages")) pages->setCurrentIndex(0);
    existing->show();
    existing->raise();
    existing->activateWindow();

    return;
  }
  class StudioDialog final : public QDialog {
  public:
    using QDialog::QDialog;
    std::function<void()> refreshLanguage;
  protected:
    void hideEvent(QHideEvent* event) override {
      auto* pages = findChild<QStackedWidget*>("imageStudioPages");
      if (pages && pages->currentIndex() == 0 && !isMinimized() && !isFullScreen())
        app_settings().setValue("studio/creatorSize", size());
      QDialog::hideEvent(event);
    }
    void changeEvent(QEvent* event) override {
      QDialog::changeEvent(event);
      if (event->type()==QEvent::LanguageChange && refreshLanguage)
        QTimer::singleShot(0,this,[this]{ refreshLanguage(); });
    }
  };
  auto* panel = new StudioDialog(this, Qt::Dialog | Qt::WindowTitleHint | Qt::WindowCloseButtonHint);
#ifdef Q_OS_MACOS
  panel->setAttribute(Qt::WA_MacAlwaysShowToolWindow);
#endif
  panel->setObjectName("studioImageGenerationWindow");
  const auto l = [](const char* chinese, const char* english) {
    const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
    return QString::fromUtf8(zh ? chinese : english);
  };
  panel->setAccessibleName(l("AI创作台", "AI Studio"));
  panel->resize(1100, std::min(900, panel->screen()->availableGeometry().height() - 40));
  studio_dialog_title(panel);
  set_themed_style(*panel, QStringLiteral(
      "QDialog#studioImageGenerationWindow {background:@window_bg;}"
      "QFrame#imageStudioComposer, QFrame#imageStudioResults {background:@field_bg_large;border:1px solid @field_border;border-radius:10px;}"
      "QPlainTextEdit#imageStudioPrompt, QWidget#imageStudioPreview {background:@panel_inset_bg;border:1px solid @field_border;border-radius:7px;}"
      "QPlainTextEdit#imageStudioPrompt {padding:8px;}"
      "QFrame#imageStudioComposer QComboBox, QFrame#imageStudioComposer QSpinBox "
      "{border:1px solid @field_border;border-radius:0;padding:4px 6px;}"
      "QWidget#imageStudioParameters, QWidget#imageStudioParameters QLabel "
      "{background:transparent;}"
      "QFrame#imageStudioComposer QPushButton, QFrame#imageStudioResults QPushButton "
      "{border:1px solid @field_border;border-radius:6px;padding:4px 7px;}"
      "QFrame#imageStudioComposer QPushButton:hover:enabled, QFrame#imageStudioResults QPushButton:hover:enabled "
      "{background:@button_hover_bg;}"
      "QPushButton#imageStudioGenerate:enabled {font-weight:bold;color:@text_primary;background:@button_hover_bg;border:1px solid @accent;}"));

  keep_dialog_above_parent_window(*panel);
  auto* shell = new QVBoxLayout(panel);
  shell->setContentsMargins(0,0,0,0);
  auto* pages = new QStackedWidget(panel);
  pages->setObjectName("imageStudioPages");
  shell->addWidget(pages);
  auto* studioPage = new QWidget(pages);
  pages->addWidget(studioPage);
  auto* accountPage = new QWidget(pages);
  pages->addWidget(accountPage);
  auto* accountLayout = new QVBoxLayout(accountPage);
  accountLayout->setContentsMargins(20,15,20,18);
  auto* accountHeader = new QHBoxLayout;
  auto* back = new QPushButton(l("返回AI创作台", "Back to AI Studio"),accountPage);
  accountHeader->addStretch();
  accountHeader->addWidget(back);
  auto* accountTitleArea = new QWidget(accountPage);
  accountHeader->setContentsMargins(0,0,0,0);
  accountTitleArea->setLayout(accountHeader);
  accountLayout->addWidget(accountTitleArea);
  bind_window_drag_area(*panel,*accountTitleArea);
  auto* imageAccounts = new QToolButton(accountPage);
  imageAccounts->setObjectName("apiAccountsImageTab");
  auto* assistantAccounts = new QToolButton(accountPage);
  assistantAccounts->setObjectName("apiAccountsAssistantTab");
  auto* accountCategories = new QButtonGroup(accountPage);
  imageAccounts->hide();
  assistantAccounts->hide();
  accountCategories->addButton(imageAccounts, 0);
  accountCategories->addButton(assistantAccounts, 1);
  imageAccounts->setCheckable(true);
  assistantAccounts->setCheckable(true);
  imageAccounts->setChecked(true);
  const auto accountText = [=] {
    const bool chinese = LocalizationManager::instance().current_language().startsWith("zh");
    imageAccounts->setText(chinese ? QStringLiteral("图像模型") : QStringLiteral("Image models"));
    assistantAccounts->setText(chinese ? QStringLiteral("问答模型") : QStringLiteral("Chat models"));
  };
  accountText();
  auto* accountsStack = new QStackedWidget(accountPage);
  accountLayout->addWidget(accountsStack,1);
  auto* accountHost = new QScrollArea(accountsStack);
  accountHost->setWidgetResizable(true);
  accountHost->setFrameShape(QFrame::NoFrame);
  accountsStack->addWidget(accountHost);
  auto* assistantHost = new QScrollArea(accountsStack);
  assistantHost->setWidgetResizable(true);
  assistantHost->setFrameShape(QFrame::NoFrame);
  assistantHost->setWidget(make_ai_settings_page(assistantHost, true));
  accountsStack->addWidget(assistantHost);
  connect(accountCategories, &QButtonGroup::idClicked, accountsStack, &QStackedWidget::setCurrentIndex);
  auto* layout = new QVBoxLayout(studioPage);
  layout->setContentsMargins(20, 15, 20, 18);
  layout->setSpacing(12);
  auto* top = new QHBoxLayout;
  auto* studioIconLabel = new QLabel(panel);
  const QPixmap studioPixmap(QStringLiteral(":/patchy/studio/ai-studio.png"));
  if (!studioPixmap.isNull()) {
    studioIconLabel->setPixmap(studioPixmap.scaled(30, 30, Qt::KeepAspectRatio,
                                                   Qt::SmoothTransformation));
  }
  studioIconLabel->setFixedSize(30, 30);
  bind_window_drag_area(*panel, *studioIconLabel);
  top->addWidget(studioIconLabel);
  auto* title = new QLabel(l("AI创作台", "AI Studio"),panel);
  auto titleFont = title->font();
  titleFont.setPixelSize(22);
  title->setStyleSheet(QStringLiteral("font-size: 22px; font-weight: 600;"));
  titleFont.setWeight(QFont::DemiBold);
  title->setFont(titleFont);
  bind_window_drag_area(*panel,*studioPage);
  bind_window_drag_area(*panel,*title);
  bind_window_drag_area(*panel,*accountPage);
  top->addWidget(title);
  top->addStretch();
  auto* split = new QSplitter(Qt::Horizontal,panel);
  auto* formPane = new QWidget(split);
  auto* formLayout = new QVBoxLayout(formPane);
  formLayout->setContentsMargins(0,0,0,0);
  auto* composerScroll = new QScrollArea(formPane);
  formLayout->addWidget(composerScroll,1);
  composerScroll->setWidgetResizable(true);
  composerScroll->setFrameShape(QFrame::NoFrame);
  auto* composer = new QFrame;
  composerScroll->setWidget(composer);
  composer->setObjectName("imageStudioComposer");
  auto* left = new QVBoxLayout(composer);
  left->setContentsMargins(14,14,14,14);
  left->setSpacing(9);
  auto* results = new QFrame(split);
  results->setObjectName("imageStudioResults");
  auto* right = new QVBoxLayout(results);
  right->setContentsMargins(14,14,14,14);
  right->setSpacing(9);
  auto* modelRow = new QHBoxLayout;
  auto* modelLabel = new QLabel(l("模型", "Model"),composer);
  left->addWidget(modelLabel);
  left->addLayout(modelRow);
  auto* service = new StudioAccountPicker(panel);
  service->setObjectName("imageStudioService");
  auto* model = new QComboBox(panel);
  model->setObjectName("imageStudioModel");
  model->setEditable(true);
  model->setInsertPolicy(QComboBox::NoInsert);
  model->completer()->setFilterMode(Qt::MatchContains);
  model->lineEdit()->setPlaceholderText(l("搜索模型或输入模型 ID", "Search models or enter a model ID"));
  auto* refresh = new QPushButton(l("检查连接 / 刷新模型", "Check connection / Refresh models"), panel);
  refresh->setObjectName("imageStudioRefresh");
  refresh->setAutoDefault(false);
  refresh->setDefault(false);
  auto* configure = new QPushButton(l("账户配置", "Accounts"), panel);
  configure->setAutoDefault(false);
  auto* modelPortrait = model->lineEdit()->addAction(QIcon(), QLineEdit::LeadingPosition);
  modelPortrait->setObjectName("imageStudioModelPortrait");
  modelRow->addWidget(service);
  modelRow->addWidget(model, 1);
  const auto refreshPortrait = [=] {
    const auto identity = model->property("accountPortrait").toString();
    modelPortrait->setIcon(model_portrait(identity));
  };
  top->addWidget(refresh);
  top->addWidget(configure);
  layout->addLayout(top);

  auto* selectedModels = new QWidget(composer);
  selectedModels->setObjectName("imageStudioSelectedModels");
  auto* selectedRows = new QVBoxLayout(selectedModels);
  selectedRows->setContentsMargins(0,0,0,0);
  selectedRows->setSpacing(4);
  set_themed_style(*selectedModels, QStringLiteral(
      "QFrame#studioChoice {background:@field_bg_large;border:1px solid @field_border;border-radius:5px;}"
      "QFrame#studioChoice QLabel {background:transparent;color:@text_secondary;}"
      "QFrame#studioChoice QCheckBox {font-weight:bold;background:transparent;spacing:7px;}"
      "QFrame#studioChoice QCheckBox::indicator {width:16px;height:16px;border-radius:3px;}"));
  left->addWidget(selectedModels);
  auto* status = new QLabel(panel);
  status->setObjectName("imageStudioStatus");
  status->setWordWrap(true);
  left->addWidget(status);
  auto* list = new QListWidget(results);
  list->setObjectName("imageStudioTasks");
  list->setIconSize({22,22});
  list->setUniformItemSizes(true);
  list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  list->setTextElideMode(Qt::ElideRight);
  list->setFixedHeight(80);
  list->hide();
  auto* preview = new ImageStudioPreview(results);
  preview->setObjectName("imageStudioPreview");
  preview->setAttribute(Qt::WA_StyledBackground);
  auto* previewHeader = new QHBoxLayout;
  auto* previewBadge = new QLabel(results);
  previewHeader->addWidget(previewBadge);
  auto* previewLabel = new QLabel(l("预览", "Preview"),results);
  previewHeader->addWidget(previewLabel);
  previewHeader->addStretch();
  auto* grid = new QPushButton(l("网格","Grid"),results);
  auto* large = new QPushButton(l("大图","Large"),results);
  auto* viewGroup = new QButtonGroup(results);
  for (auto* b : {grid,large}) {
    b->setCheckable(true);
    viewGroup->addButton(b);
    previewHeader->addWidget(b);
  }
  (app_settings().value("studio/grid",false).toBool()?grid:large)->setChecked(true);
  auto* previewSize = new QLabel(results);
  previewHeader->addWidget(previewSize);
  auto* removeResult = new QPushButton(results);
  removeResult->setObjectName("imageStudioRemoveResult");
  previewHeader->addWidget(removeResult);
  auto* taskStatus = new QLabel(results);
  taskStatus->setObjectName("imageStudioTaskStatus");
  taskStatus->setWordWrap(true);
  taskStatus->setTextFormat(Qt::PlainText);
  right->addLayout(previewHeader);
  auto detailFont = taskStatus->font();
  detailFont.setPixelSize(11);
  taskStatus->setFont(detailFont);
  previewSize->setFont(detailFont);
  auto* batchResults = new StudioBatchGallery(results);
  batchResults->setObjectName("imageStudioBatchResults");
  batchResults->hide();
  right->addWidget(preview,1);
  right->addWidget(batchResults);
  right->addWidget(taskStatus);
  preview->setMinimumSize(220, 180);
  preview->setProperty("emptyPreviewText", l("描述你想生成的图像，或添加参考图", "Describe an image or attach a reference"));
  auto* options = new QWidget(composer);
  options->setObjectName("imageStudioParameters");
  auto* form = new QGridLayout(options);
  form->setContentsMargins(0,0,0,0);
  form->setColumnStretch(1,1);
  auto* quality = new QComboBox(options);
  quality->setObjectName("imageStudioQuality");
  auto* size = new QComboBox(options);
  size->setObjectName("imageStudioSize");
  for (auto* combo : {quality, size}) {
    use_scrolling_list_popup(*combo);
    fit_combo_popup_to_entries(*combo);
  }
  auto* width = new QSpinBox(options);
  auto* height = new QSpinBox(options);
  auto* count = new QSpinBox(options);
  for (auto* control : {width, height, count}) control->setButtonSymbols(QAbstractSpinBox::NoButtons);
  for (auto* control : {width, height}) {
    control->setRange(16, 3840);
    control->setSingleStep(16);
  }
  width->setValue(1024);
  height->setValue(1024);
  count->setRange(1, openai::kMaxImagesPerRequest);
  const char* chinese[] = {"画质","尺寸","数量","宽度","高度"};
  const char* english[] = {"Quality","Size","Count","Width","Height"};
  QWidget* parameters[]{quality,size,count,width,height};
  QLabel* labels[5];
  for (int i = 0; i < 5; ++i) {
    const int column = i < 3 ? i : i-3;
    const int row = i < 3 ? 0 : 2;
    labels[i] = new QLabel(l(chinese[i],english[i]),options);
    labels[i]->setBuddy(parameters[i]);
    form->addWidget(labels[i],row,column);
    form->addWidget(parameters[i],row+1,column);
  }
  auto* capability = new QLabel(options);
  capability->setWordWrap(true);
  form->addWidget(capability,4,0,1,3);
  const auto widthLabel = labels[3];
  const auto heightLabel = labels[4];
  split->setChildrenCollapsible(false);
  split->setStretchFactor(0, 0);
  split->setStretchFactor(1, 1);
  split->setSizes({385, 620});
  layout->addWidget(split, 1);

  auto* actions = new QHBoxLayout;
  auto* exportBeside = new QPushButton(tr("Save Beside Reference"), panel);
  exportBeside->setObjectName("imageStudioExportBesideReference");
  auto* exportImage = new QPushButton(l("导出 PNG", "Export PNG"), panel);
  auto* newDocument = new QPushButton(l("打开为新文档", "Open as new document"), panel);
  auto* addLayer = new QPushButton(l("放入当前文档", "Insert into current document"), panel);
  auto* smartLayer = new QPushButton(l("作为智能对象置入", "Insert as Smart Object"), panel);
  actions->addStretch();
  for (auto* button : {exportBeside, exportImage, newDocument, addLayer, smartLayer}) actions->addWidget(button);
  right->addLayout(actions);
  auto* historyHeader = new QHBoxLayout;
  auto* historyLabel = new QLabel(l("生成记录", "Generation history"),results);
  historyHeader->addWidget(historyLabel);
  historyHeader->addStretch();
  right->addLayout(historyHeader);
  right->addWidget(list);

  class StudioPrompt final : public QPlainTextEdit {
   public:
    using QPlainTextEdit::QPlainTextEdit;
    void followHeight(QWidget* host) {
      host_ = host;
      host->installEventFilter(this);
      connect(document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged,
              this, [this] { fitPrompt(); });
      fitPrompt();
    }
   protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
      if (watched == host_ && event->type() == QEvent::Resize) fitPrompt();
      return QPlainTextEdit::eventFilter(watched, event);
    }
    void insertFromMimeData(const QMimeData* source) override {
      if (source->hasText()) insertPlainText(prompt_from_layer_name(source->text()));
      else QPlainTextEdit::insertFromMimeData(source);
    }
    void inputMethodEvent(QInputMethodEvent* event) override {
      if (!placeholderText().isEmpty()) hint = placeholderText();
      setPlaceholderText(event->preeditString().isEmpty() ? hint : QString());
      QPlainTextEdit::inputMethodEvent(event);
    }
   private:
    QWidget* host_{};
    void fitPrompt() {
      const int limit = std::clamp(host_->height() * 45 / 100, 110, 420);
      const int rows = std::clamp(document()->lineCount(), 1, 50);
      setMinimumHeight(std::clamp(rows * fontMetrics().lineSpacing() + 28, 110, limit));
    }
    QString hint;
  };
  auto* prompt = new StudioPrompt(panel);
  install_prompt_menu(prompt);
  prompt->setObjectName("imageStudioPrompt");
  prompt->setPlaceholderText(l("输入提示词", "Enter a prompt"));
  prompt->followHeight(composerScroll->viewport());
  auto* promptLabel = new QLabel(l("提示词", "Prompt"),composer);
  auto* promptRow=new QHBoxLayout;
  promptRow->addWidget(promptLabel);
  auto* resetPrompt=new QPushButton(l("清空","Clear"),composer);
  promptRow->addWidget(resetPrompt);
  connect(resetPrompt,&QPushButton::clicked,prompt,&QPlainTextEdit::clear);
  left->addLayout(promptRow);
  left->addWidget(prompt,1);
  auto* library = new QPushButton(l("提示词库", "Prompt library"), composer);
  library->setObjectName("imageStudioPromptLibrary");
  library->setAutoDefault(false);
  auto* libraryMenu = new QMenu(library);
  library->setMenu(libraryMenu);
  set_themed_style(*library, "QPushButton {padding:4px 23px 4px 8px;} QPushButton::menu-indicator {subcontrol-origin:padding;subcontrol-position:center right;right:6px;}");
  promptRow->addWidget(library);
  promptRow->addStretch();
  const auto addPhrase = [prompt](QMenu* category, const QString& label, const QString& phrase) {
    auto* phrases = category->addMenu(label);
    auto* action = phrases->addAction(phrase);
    QObject::connect(action, &QAction::triggered, prompt, [prompt, phrase] {
      auto cursor = prompt->textCursor();
      cursor.movePosition(QTextCursor::End);
      cursor.beginEditBlock();
      if (cursor.positionInBlock() > 0) cursor.insertBlock();
      cursor.insertText(phrase);
      cursor.endEditBlock();
      prompt->setTextCursor(cursor);
      prompt->setFocus(Qt::PopupFocusReason);
    });
  };
  const auto populateLibrary = [=] {
    libraryMenu->clear();
    auto* composition = libraryMenu->addMenu(l("镜头与构图", "Lens and composition"));
    addPhrase(composition, l("背景虚化", "Shallow depth of field"),
              l("主体清晰对焦，背景逐渐虚化，远处光点形成柔和散景。", "Keep the subject in sharp focus, with a softly blurred background and distant bokeh."));
    addPhrase(composition, l("环境远景", "Wide establishing shot"),
              l("采用广角远景，让主体与周围环境的空间关系清晰可见。", "Use a wide shot that clearly shows the subject in its surroundings."));
    addPhrase(composition, l("留白构图", "Negative space"),
              l("主体偏向画面一侧，另一侧保留干净的留白。", "Place the subject off center and leave uncluttered space on the other side."));
    auto* lighting = libraryMenu->addMenu(l("光线与色彩", "Lighting and color"));
    addPhrase(lighting, l("电影感光影", "Cinematic light"),
              l("以侧逆光勾勒主体轮廓，保留暗部层次，让高光柔和过渡。", "Outline the subject with side backlighting, layered shadows and a gentle highlight roll-off."));
    addPhrase(lighting, l("窗边柔光", "Soft window light"),
              l("让漫射窗光从一侧照入，阴影边缘柔和。", "Use diffused window light from one side with soft-edged shadows."));
    addPhrase(lighting, l("日落暖调", "Golden hour"),
              l("使用低角度的金色夕阳，阴影略带冷色。", "Use low golden sunlight with slightly cooler shadows."));
    auto* texture = libraryMenu->addMenu(l("质感与风格", "Texture and style"));
    addPhrase(texture, l("清晰细节", "Fine detail"),
              l("保留细小纹理和自然的边缘，让主体细节清晰可辨。", "Resolve fine textures and natural edges so small details remain legible."));
    addPhrase(texture, l("产品棚拍", "Studio product shot"),
              l("使用简洁的无缝背景，以柔光描出产品轮廓和材质反射。", "Use a seamless backdrop and soft lighting that reveals the product shape and reflections."));
    addPhrase(texture, l("手绘水彩", "Watercolor"),
              l("用透明水彩叠色，保留纸纹和颜料晕开的边缘。", "Build translucent watercolor washes with visible paper grain and softly bleeding edges."));
    auto* retouch = libraryMenu->addMenu(l("人像与参考图", "Portraits and reference images"));
    addPhrase(retouch, l("自然肤质", "Natural skin"),
              l("保留毛孔、细小发丝和肤色变化，轻微修饰临时瑕疵。", "Preserve pores, fine hair and subtle skin tones while gently retouching temporary blemishes."));
    addPhrase(retouch, l("保持人物特征", "Preserve likeness"),
              l("保留参考图中人物的五官比例、表情和发型。", "Preserve the facial proportions, expression and hairstyle in the reference image."));
    addPhrase(retouch, l("保持原构图", "Keep framing"),
              l("保留参考图的画幅比例、拍摄角度和主体位置。", "Retain the aspect ratio, camera angle and subject placement of the reference image."));
    auto* exclusions = libraryMenu->addMenu(l("排除项（负面提示）", "Exclusions"));
    addPhrase(exclusions, l("避免手指异常", "Avoid malformed fingers"),
              l("手指结构自然，避免多指、缺指或手指粘连。", "Keep hand anatomy natural and avoid extra, missing or fused fingers."));
    addPhrase(exclusions, l("避免额外文字", "Avoid extra text"),
              l("画面中不要添加额外的文字、签名或水印。", "Avoid adding extra text, signatures or watermarks."));
    addPhrase(exclusions, l("避免过度锐化", "Avoid processing artifacts"),
              l("避免过度锐化、边缘光晕和不自然的皮肤平滑。", "Avoid oversharpening, edge halos and unnaturally smooth skin."));
  };
  populateLibrary();
  auto* referenceLabel = new QLabel(l("参考图", "Reference images"),composer);
  left->addWidget(referenceLabel);
  auto* bottom = new QHBoxLayout;
  auto* files = new QPushButton(l("添加参考图", "Add reference images"), panel);
  auto* useCanvas = new QPushButton(l("使用画布／选区", "Use canvas / selection"), panel);
  auto* clear = new QPushButton(l("清空参考图", "Clear references"), panel);
  auto* references = new QLabel(panel);
  auto* retry = new QPushButton(l("重试选中任务", "Retry selected task"), panel);
  auto* generate = new QPushButton(l("生成", "Generate"), panel);
  generate->setObjectName("imageStudioGenerate");
  auto* fromLayers = new QPushButton(l("从图层选择", "Choose layers"), panel);
  for (auto* button : {files, fromLayers, useCanvas, clear}) bottom->addWidget(button);
  bottom->addStretch();
  left->addLayout(bottom);
  auto* referenceStrip = new QListWidget(composer);
  referenceStrip->setObjectName("imageStudioReferenceStrip");
  use_scrolling_list_popup(*service);
  fit_combo_popup_to_entries(*service);
  fit_combo_popup_to_entries(*model);
  referenceStrip->setViewMode(QListView::IconMode);
  referenceStrip->setFlow(QListView::LeftToRight);
  referenceStrip->setWrapping(false);
  referenceStrip->setMovement(QListView::Static);
  referenceStrip->setIconSize({126,100});
  referenceStrip->setGridSize({138,110});
  referenceStrip->setMinimumHeight(132);
  referenceStrip->setMaximumHeight(164);
  referenceStrip->setSelectionMode(QAbstractItemView::SingleSelection);
  auto* dropHint = new QLabel(l("拖入参考图", "Drop reference images here"), referenceStrip->viewport());
  dropHint->setAlignment(Qt::AlignCenter);
  dropHint->setAttribute(Qt::WA_TransparentForMouseEvents);
  auto* dropHintLayout = new QVBoxLayout(referenceStrip->viewport());
  dropHintLayout->addWidget(dropHint);
  auto* referenceUrl = new QLineEdit(composer);
  referenceUrl->setObjectName("imageStudioHiapiReferenceUrl");
  referenceUrl->setPlaceholderText(l("备用图片直链（HTTPS）；留空则上传本地参考图", "Optional HTTPS image URL; leave empty to upload the local reference"));
  referenceUrl->setClearButtonEnabled(true);
  left->addWidget(referenceUrl);
  left->addWidget(referenceStrip);
  left->addWidget(references);
  left->addWidget(options);
  auto* reuse = new QPushButton(l("复用提示词","Reuse prompt"),panel);
  historyHeader->addWidget(reuse);
  historyHeader->addWidget(retry);
  generate->setMinimumHeight(38);
  formLayout->addWidget(generate);
  composerScroll->setMinimumWidth(std::max(370,composer->minimumSizeHint().width()+composerScroll->verticalScrollBar()->sizeHint().width()));
  split->setStretchFactor(0, 1);
  split->setStretchFactor(1, 2);

  struct Task {
    QString account;
    openai::GenerateRequest request;
    QImage result;
    bool failed{};
    QString status;
    int batch{};
    QString waitingModel;
    QString referenceDirectory;
    bool removed{};
    QString history{};
    bool ready() const {return !history.isEmpty() || !result.isNull();}
    QImage image() const {return result.isNull() && !history.isEmpty()?QImage(history+".png"):result;}
    bool setRemoved(bool value) {
      if (!history.isEmpty() && value!=removed &&
          !QFile::rename(history+(removed?".hidden":".json"),history+(value?".hidden":".json"))) return false;
      removed=value;
      return true;
    }
  };
  struct Reference {
    QImage image;
    QString directory;
  };
  struct State {
    explicit State(QWidget* owner) : client(owner) {}
    openai::Client client;
    QList<OpenAiImagesDialog::GenerationAccount> accounts;
    QList<Task> tasks;
    std::vector<std::unique_ptr<openai::Client>> active;
    std::vector<Reference> references;
    QImage automaticReference;
    QImage lastSelection;
    bool refreshing{};
    int batch{};
    QHash<QString, QString> draftModels;
  };
  auto state = std::make_shared<State>(panel);
  auto* donor = new OpenAiImagesDialog(nullptr, accountHost, true);
  accountHost->setWidget(donor);
  donor->set_account_page_only(true);
  if (auto* dockEditor = qobject_cast<OpenAiImagesDialog*>(openai_images_dialog_.data())) {
    donor->sync_saved_accounts_from(*dockEditor);
  }
  connect(donor, &OpenAiImagesDialog::account_configuration_saved, panel, [this, donor] {
    if (auto* dockEditor = qobject_cast<OpenAiImagesDialog*>(openai_images_dialog_.data())) {
      dockEditor->sync_saved_accounts_from(*donor);
    }
  });
  const auto loadAccounts = [state, service, donor] {
    const QString selected = service->currentData().toString();
    state->accounts = donor->generation_accounts();
    const auto settings = app_settings();
    state->accounts.removeIf([&](const auto& account) {
      return !settings.value(account.id+"studioEnabled",true).toBool();
    });
    QSet<QString> checked;
    for (int i=0; i<service->count(); ++i)
      if (service->itemData(i,Qt::CheckStateRole).toInt()==Qt::Checked) checked.insert(service->itemData(i).toString());
    QSignalBlocker guard(service);
    service->clear();
    for (const auto& account : state->accounts) {
      service->addItem(model_portrait(account.model), account.name, account.id);
      auto* item = static_cast<QStandardItemModel*>(service->model())->item(service->count()-1);
      item->setCheckable(true);
      item->setCheckState(checked.contains(account.id) ? Qt::Checked : Qt::Unchecked);
    }
    service->setCurrentIndex(std::max(0, service->findData(selected)));
  };
  loadAccounts();
  if (service->count()) service->setItemData(0, Qt::Checked, Qt::CheckStateRole);
  const auto updateOptions = [=] {
    const auto previousQuality = quality->currentData();
    const auto previousSize = size->currentData();
    const bool extended = model->currentText().trimmed().startsWith("gpt-image-2.5", Qt::CaseInsensitive);
    QSignalBlocker q(quality), s(size);
    quality->clear();
    quality->addItem(l("自动", "Auto"), "auto");
    quality->addItem(l("低", "Low"), "low");
    quality->addItem(l("中", "Medium"), "medium");
    quality->addItem(l("高", "High"), "high");
    if (extended) {
      quality->addItem(l("极高", "Extra high"), "xhigh");
      quality->addItem(l("最高", "Maximum"), "max");
    }
    size->clear();
    size->addItem(l("自动", "Auto"), "");
    for (const auto* dimensions : {"1024x1024", "1536x1024", "1024x1536"}) size->addItem(dimensions, dimensions);
    if (extended) {
      for (const auto* dimensions : {"2048x1152", "1152x2048"}) size->addItem(dimensions, dimensions);
      for (const auto* dimensions : {"2048x2048", "3840x2160", "2160x3840"})
        size->addItem(QString::fromLatin1(dimensions) + l("（实验）", " (experimental)"), dimensions);
      size->addItem(l("自定义", "Custom"), "custom");
    }
    quality->setCurrentIndex(std::max(0, quality->findData(previousQuality)));
    size->setCurrentIndex(std::max(0, size->findData(previousSize)));
    const bool custom = size->currentData().toString() == "custom";
    for (auto* field : QList<QWidget*>{width,height,widthLabel,heightLabel}) field->setVisible(custom);
    capability->setText(extended ? l("自定义尺寸要求 16 像素对齐，长边最多 3840 像素。", "Custom sizes use multiples of 16, up to 3840 px.")
                                 : l("实际可用参数取决于所选服务和模型。", "Available parameters depend on the selected provider and model."));
  };
  const auto updateRefresh = [=] {
    const int index = service->currentIndex();
    refresh->setEnabled(!state->refreshing && index >= 0 && index < state->accounts.size() &&
                        !state->accounts[index].key.isEmpty());
  };
  const auto acceptsReferenceUrl = [](const auto& account, const QString& choice) {
    const auto host = QUrl(account.endpoint).host();
    return (host == "api.hiapi.sh" || host == "api.hiapi.ai") && choice == "grok-imagine-image-2.0/image-to-image";
  };
  const auto showSelection = [=] {
    bool showUrl = false;
    int count = 0;
    for (int i = 0; i < service->count(); ++i) {
      if (service->itemData(i, Qt::CheckStateRole).toInt() != Qt::Checked) continue;
      const auto& account = state->accounts.at(i);
      const auto choice = i == service->currentIndex() ? model->currentText()
          : state->draftModels.value(account.id, account.model);
      showUrl |= acceptsReferenceUrl(account, choice);
      QFrame* row;
      if (count < selectedRows->count()) {
        row = static_cast<QFrame*>(selectedRows->itemAt(count)->widget());
      } else {
        row = new QFrame(selectedModels);
        row->setObjectName("studioChoice");
        auto* column = new QVBoxLayout(row);
        column->setContentsMargins(8,5,8,5);
        column->setSpacing(2);
        auto* box = new QCheckBox(row);
        box->setObjectName("studioChoiceCheck");
        box->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        auto* detail = new QLabel(row);
        detail->setTextFormat(Qt::PlainText);
        detail->setWordWrap(true);
        detail->setIndent(25);
        detail->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        column->addWidget(box);
        column->addWidget(detail);
        selectedRows->addWidget(row);
        connect(box,&QCheckBox::clicked,service,[service,box](bool checked){
          const auto index = service->findData(box->property("accountId"));
          if (index >= 0) service->setItemData(index,checked ? Qt::Checked : Qt::Unchecked,Qt::CheckStateRole);
        });
      }
      auto* box = row->findChild<QCheckBox*>();
      box->setProperty("accountId",account.id);
      box->setIcon(model_portrait(choice));
      box->setText(QString(account.name).replace("&","&&"));
      box->setToolTip(account.name);
      box->setChecked(true);
      row->findChild<QLabel*>()->setText(choice);
      row->setToolTip(choice);
      row->show();
      ++count;
    }
    while (selectedRows->count() > count) {
      auto* item = selectedRows->takeAt(count);
      item->widget()->hide();
      item->widget()->deleteLater();
      delete item;
    }
    referenceUrl->setVisible(showUrl);
    generate->setEnabled(count > 0);
    selectedModels->setVisible(count > 0);
  };
  connect(service->model(), &QAbstractItemModel::dataChanged, panel, showSelection);
  connect(model, &QComboBox::currentTextChanged, panel, showSelection);
  const auto loadModels = [=] {
    updateRefresh();
    if (service->currentIndex() < 0 || service->currentIndex() >= state->accounts.size()) return;
    const auto& account = state->accounts[service->currentIndex()];
    QSignalBlocker guard(model);
    model->clear();
    if (!account.model.isEmpty()) model->addItem(account.model);
    for (const auto& id : openai::qwen_models(account.endpoint.toString()))
      if (model->findText(id)<0) model->addItem(id);
    for (const auto& id : app_settings().value(account.id+"imageModelChoices").toStringList())
      if (model->findText(id)<0) model->addItem(id);
    for (const auto& extra : app_settings().value(account.id+"extraModels").toStringList())
      if (model->findText(extra)<0) model->addItem(extra);
    if (account.provider == openai::Provider::OpenAI) {
      for (const auto& id : openai::image_model_choices())
        if (model->findText(id) < 0) model->addItem(id);
    }
    model->setProperty("accountPortrait", account.artwork_identity());
    model->setEditText(state->draftModels.value(account.id, account.model));
    status->setText(account.key.isEmpty() ? l("请先在账户配置里填写 API 密钥", "Add an API key in account settings")
                                         : l("可以检查连接并刷新模型", "Check the connection to refresh models"));
    refreshPortrait();
    showSelection();
    updateOptions();
  };
  loadModels();
  const auto rememberModel = [=](const QString& text) {
    state->draftModels.insert(service->currentData().toString(), text);
  };
  connect(model->lineEdit(), &QLineEdit::textEdited, panel, rememberModel);
  connect(model, &QComboBox::textActivated, panel, rememberModel);
  connect(service, &QComboBox::currentIndexChanged, panel, [=] { loadModels(); });
  connect(model, &QComboBox::currentTextChanged, panel, [=] { refreshPortrait(); updateOptions(); });
  connect(size, &QComboBox::currentIndexChanged, panel, [=] { updateOptions(); });
  connect(configure, &QPushButton::clicked, panel, [pages,imageAccounts] {
    pages->setCurrentIndex(1);
    imageAccounts->click();
  });
  const auto returnFromAccounts = [=] {
    if (panel->property("returnToCaller").toBool()) panel->close();
    else pages->setCurrentIndex(0);
  };
  connect(back,&QPushButton::clicked,panel,returnFromAccounts);
  auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape),panel);
  connect(escape,&QShortcut::activated,panel,[=] {
    panel->close();
  });
  const auto studioHeight = [=] {
    const int available = panel->screen()->availableGeometry().height();
    const int floor = std::min(900, available - 40);
    const int needed = studioPage->layout()->totalMinimumSize().height() + 2;
    return std::min(available - 40, std::max(floor, needed));
  };
  const auto restoreStudioSize = [=] {
    const QSize saved = app_settings().value("studio/creatorSize").toSize();
    const QSize limit = panel->screen()->availableGeometry().size() - QSize(16,40);
    panel->resize((saved.isEmpty() ? QSize(1100, studioHeight()) : saved).boundedTo(limit));
  };
  connect(pages, &QStackedWidget::currentChanged, panel, [=](int index) {
    if (index == 1) {
      if (panel->isVisible() && !panel->isMinimized() && !panel->isFullScreen())
        app_settings().setValue("studio/creatorSize", panel->size());
      const auto area = panel->screen()->availableGeometry().adjusted(8, 24, -8, -8);
      panel->setWindowTitle(l("API 控制台","API Console"));
      auto* accountWidget = accountHost->widget();
      int needed = accountWidget->sizeHint().height();
      if (auto* accounts = accountWidget->findChild<QListWidget*>(QStringLiteral("apiAccountList"))) {
        int rows = 2 * accounts->frameWidth();
        for (int row = 0; row < accounts->count(); ++row) rows += std::max(32, accounts->sizeHintForRow(row));
        needed = needed - accounts->sizeHint().height() + rows;
      }
      const int height = std::min(area.height()-16, needed + 100);
      panel->resize(std::min(panel->width(), area.width()),height);
      panel->move(std::clamp(panel->x(), area.left(), std::max(area.left(), area.right() - panel->width() + 1)), area.center().y()-panel->height()/2);
      return;
    }
    panel->setWindowTitle(QString());
    restoreStudioSize();
    const auto draftModel = model->currentText();
    const auto account = service->currentData();
    loadAccounts();
    loadModels();
    if (service->currentData() == account && !draftModel.isEmpty()) model->setEditText(draftModel);
  });
  const auto configureClient = [=](const auto& account) {
    if (account.key.isEmpty()) {
      status->setText(l("请先在账户配置里填写 API 密钥", "Add an API key in account settings"));
      return false;
    }
    state->client.set_provider(account.provider);
    state->client.set_base_url(account.endpoint);
    state->client.set_api_key(account.key);
    return true;
  };
  connect(refresh, &QPushButton::clicked, panel, [=] {
    loadAccounts();
    if (service->currentIndex() < 0) return;
    const auto& account = state->accounts[service->currentIndex()];
    if (!configureClient(account)) return;
    state->refreshing = true;
    updateRefresh();
    status->setText(l("正在读取模型列表…", "Reading the model list…"));
    state->client.list_models([=](const QStringList& discovered) {
      state->refreshing = false;
      updateRefresh();
      if (service->currentData().toString() != account.id) return;
      if (discovered.isEmpty()) {
        status->setText(l("未获取到图像模型，保留已配置的模型。","No image models returned. Existing choices kept."));
        return;
      }
      const auto current = model->currentText();
      QSignalBlocker guard(model);
      app_settings().setValue(account.id+"imageModelChoices", discovered);
      for (const auto& id : discovered)
        if (model->findText(id) < 0) model->addItem(id);
      model->setEditText(current);
      status->setText(l("已连通模型列表。生成权限以实际请求为准。", "Models reachable. Generation access is confirmed by a request."));
    }, [=](const QString& error) { state->refreshing = false; updateRefresh(); if (service->currentData().toString() == account.id) status->setText(error); });
  });

  const auto referenceCount = [=] {
    return state->references.size() + size_t(!state->automaticReference.isNull());
  };
  const auto updateReferences = [=] {
    references->setText(l("参考图 %1", "%1 reference images").arg(referenceCount()));
    referenceStrip->clear();
    const auto addThumbnail = [=](const QImage& image, const QString& title) {
      const auto thumbnail = QPixmap::fromImage(image.scaled(referenceStrip->iconSize(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
      auto* item = new QListWidgetItem(QIcon(thumbnail), QString{}, referenceStrip);
      item->setToolTip(title + QStringLiteral("%1 × %2").arg(image.width()).arg(image.height()));
    };
    if (!state->automaticReference.isNull()) addThumbnail(state->automaticReference, l("当前选区 · ", "Current selection · "));
    for (const auto& reference : state->references) addThumbnail(reference.image, QString{});
    dropHint->setVisible(referenceCount() == 0);
    clear->setEnabled(referenceCount() != 0);
  };
  const auto addReference = [=](QImage image, QString directory = {}) {
    if (image.isNull() || referenceCount() >= size_t(openai::kMaxReferenceImages)) return;
    if (std::max(image.width(), image.height()) > 2048)
      image = image.scaled(2048, 2048, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    state->references.push_back({std::move(image), std::move(directory)});
  };
  connect(fromLayers, &QPushButton::clicked, panel, [=,this]{
    const auto layers = choose_reference_layers(panel, int(openai::kMaxReferenceImages) - int(referenceCount()));
    for (const auto& entry : layers) addReference(entry.second);
    updateReferences();
  });
  const auto addFiles = [=](const QStringList& paths) {
    for (const auto& path : paths) {
      if (referenceCount() >= size_t(openai::kMaxReferenceImages)) break;
      QString error;
      auto image = openai::load_reference_image_file(path, &error);
      if (image.isNull()) status->setText(error);
      else addReference(std::move(image), QFileInfo(path).absolutePath());
    }
  };
  new ImageReferenceDrop(*referenceStrip->viewport(), [=](const QMimeData* mime) {
    const auto paths = clipboard_image_files(mime);
    if (!paths.empty()) addFiles(paths);
    else addReference(qvariant_cast<QImage>(mime->imageData()));
    updateReferences();
  });
  referenceStrip->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(referenceStrip, &QWidget::customContextMenuRequested, panel, [=](QPoint point) {
    const int row = referenceStrip->row(referenceStrip->itemAt(point));
    if (row < 0) return;
    QMenu menu(referenceStrip);
    auto* remove = menu.addAction(l("删除参考图", "Remove reference image"));
    if (menu.exec(referenceStrip->viewport()->mapToGlobal(point)) != remove) return;
    if (!state->automaticReference.isNull()) {
      if (row == 0) {
        state->automaticReference = {};
        updateReferences();
        return;
      }
    }
    const int manualRow = row - int(!state->automaticReference.isNull());
    if (size_t(manualRow) < state->references.size()) state->references.erase(state->references.begin() + manualRow);
    updateReferences();
  });
  connect(files, &QPushButton::clicked, panel, [=] {
    addFiles(QFileDialog::getOpenFileNames(panel, files->text(), {},
        l("图像 (*.png *.jpg *.jpeg *.webp *.tif)", "Images (*.png *.jpg *.jpeg *.webp *.tif)")));
    updateReferences();
  });
  const auto canvasReference = [this](bool onlySelection, QString* error) {
    if (!canvas_ || !has_active_document()) return QImage{};
    const auto selection = canvas_->selected_document_rect();
    if (onlySelection && !selection) return QImage{};
    auto image = openai_reference_from_visible_image(error);
    if (selection && !image.isNull()) image = image.copy(selection->intersected(image.rect()));
    return image;
  };
  const auto refreshSelection = [=] {
    auto image = canvasReference(true, nullptr);
    if (image == state->lastSelection) return;
    state->lastSelection = image;
    if (!image.isNull() && std::max(image.width(), image.height()) > 2048)
      image = image.scaled(2048, 2048, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    state->automaticReference = state->references.size() < size_t(openai::kMaxReferenceImages) ? image : QImage{};
    updateReferences();
  };

  connect(useCanvas, &QPushButton::clicked, panel, [=] {
    QString error;
    auto image = canvasReference(false, &error);
    if (image.isNull()) status->setText(error);
    else addReference(std::move(image));
    updateReferences();
  });
  connect(clear, &QPushButton::clicked, panel, [=] {
    state->references.clear();
    state->automaticReference = {};
    updateReferences();
  });
  updateReferences();
  refreshSelection();
  const QDir historyDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/StudioHistory");
  const auto persist = [=](Task& task, const QIcon& icon) {
    if (!historyDir.mkpath(".")) return false;
    const QString path=historyDir.filePath(QDateTime::currentDateTimeUtc().toString("yyyyMMddhhmmsszzz")+"-"+QUuid::createUuid().toString(QUuid::WithoutBraces));
    QSaveFile png(path+".png"),meta(path+".json");
    if (!png.open(QIODevice::WriteOnly) || !task.result.save(&png,"PNG") || !png.commit()) return false;
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    icon.pixmap(256,192).save(&buf,"PNG");
    const auto data=QJsonDocument(QJsonObject{{"model",task.request.model},{"prompt",task.request.prompt},
        {"thumbnail",QString::fromLatin1(buf.data().toBase64())}}).toJson(QJsonDocument::Compact);
    if (!meta.open(QIODevice::WriteOnly) || meta.write(data)!=data.size() || !meta.commit()) {
      QFile::remove(path+".png");
      return false;
    }
    task.history=path;
    return true;
  };
  const auto updatePreview = [=](int row) {
    QSignalBlocker guard(batchResults);
    batchResults->clear();
    if (row >= 0 && row < state->tasks.size()) {
      for (int i=0;i<state->tasks.size();++i) {
        auto& t=state->tasks[i];
        if (t.history.isEmpty()) continue;
        if (i!=row) t.result=QImage();
        else if (t.result.isNull()) {
          t.result=t.image();
          if (t.result.isNull()) t.status=l("无法读取历史图片","History image unavailable");
        }
      }
      for (int i = 0; i < state->tasks.size(); ++i) {
        const auto& task = state->tasks[i];
        if (task.removed) continue;

        auto icon = list->item(i)->data(Qt::UserRole + 2).value<QIcon>();
        if (icon.isNull()) icon = model_portrait(task.request.model);
        auto* item = new QListWidgetItem(icon, task.request.model + "\n" +
            (task.failed ? l("生成失败", "Failed") : task.status), batchResults);
        item->setData(Qt::UserRole, i);
        if (!task.ready() && !task.failed) {
          const auto brand = QString::fromLatin1(model_brand(task.waitingModel).id);
          if (brand == "openai" || brand == "seed" || brand == "grok") item->setData(Qt::UserRole + 3, brand);
        }
        item->setToolTip(task.request.model + "\n" + task.status);
        if (i == row) batchResults->setCurrentItem(item);
      }
    }
    const bool removed = row >= 0 && row < state->tasks.size() && state->tasks[row].removed;
    const bool tiled=grid->isChecked() && batchResults->count()>0;
    batchResults->setWrapping(tiled);
    batchResults->setMinimumHeight(tiled?180:95);
    batchResults->setMaximumHeight(tiled?QWIDGETSIZE_MAX:95);
    batchResults->setVerticalScrollBarPolicy(tiled?Qt::ScrollBarAsNeeded:Qt::ScrollBarAlwaysOff);
    batchResults->setHorizontalScrollBarPolicy(tiled?Qt::ScrollBarAlwaysOff:Qt::ScrollBarAsNeeded);
    right->setStretchFactor(batchResults,tiled?1:0);
    batchResults->setVisible(tiled || batchResults->count() > (removed ? 0 : 1));
    if (batchResults->currentItem()) batchResults->scrollToItem(batchResults->currentItem());
    batchResults->syncMovies();
    preview->setVisible(!tiled);
    preview->setIdle(state->tasks.isEmpty());
    removeResult->setText(removed ? l("恢复图片", "Restore image") : l("移除当前图", "Remove image"));
    removeResult->setEnabled(row >= 0 && row < state->tasks.size() && !state->tasks[row].result.isNull());
    preview->image = row >= 0 && row < state->tasks.size() && !removed ? state->tasks[row].result : QImage();
    preview->setPending(row >= 0 && row < state->tasks.size() && !removed && !state->tasks[row].ready() && !state->tasks[row].failed ? state->tasks[row].waitingModel : QString{});
    preview->update();
    const auto* task = row >= 0 && row < state->tasks.size() ? &state->tasks.at(row) : nullptr;
    preview->portrait = task ? list->item(row)->icon() : QIcon();
    previewBadge->setPixmap(preview->portrait.pixmap(QSize(22,22),panel->devicePixelRatioF()));
    previewBadge->setVisible(task != nullptr);
    taskStatus->setText(task ? task->status : QString{});
    previewSize->setText(preview->image.isNull() ? QString{} :
                         QStringLiteral("%1 × %2").arg(preview->image.width()).arg(preview->image.height()));
    reuse->setEnabled(task != nullptr);
    retry->setEnabled(row >= 0 && row < state->tasks.size() && state->tasks[row].failed);
    for (auto* button : {exportImage, newDocument, addLayer, smartLayer}) button->setEnabled(!preview->image.isNull());
    exportBeside->setEnabled(task && !removed && !task->result.isNull() && !task->referenceDirectory.isEmpty());
    exportBeside->setToolTip(task ? QDir::toNativeSeparators(task->referenceDirectory) : QString{});
  };
  connect(removeResult, &QPushButton::clicked, panel, [=] {
    const int row = list->currentRow();
    if (row < 0 || row >= state->tasks.size() || state->tasks[row].result.isNull()) return;
    auto& current = state->tasks[row];
    if (!current.setRemoved(!current.removed)) {status->setText(l("历史记录更新失败","Could not update history"));return;}
    if (current.removed) {
      for (int distance = 1; distance < state->tasks.size(); ++distance) {
        for (int next : {row + distance, row - distance}) {
          if (next < 0 || next >= state->tasks.size()) continue;
          const auto& other = state->tasks.at(next);
          if (!other.removed && other.ready()) {
            list->setCurrentRow(next);
            return;
          }
        }
      }
    }
    updatePreview(row);
  });
  preview->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(preview, &QWidget::customContextMenuRequested, panel, [=](const QPoint& pos) {
    if (preview->image.isNull()) return;
    const int row = list->currentRow();
    auto* menu = new QMenu(preview);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    for (auto* button : {exportImage, newDocument, removeResult}) {
      menu->addAction(button->text(), button, [=] {
        if (list->currentRow() == row && !preview->image.isNull()) button->click();
      });
    }
    menu->popup(preview->mapToGlobal(pos));
  });
  connect(batchResults, &QListWidget::itemClicked, panel, [=](QListWidgetItem* item) {
    const int row = item->data(Qt::UserRole).toInt();
    QTimer::singleShot(0, panel, [=]{
      list->setCurrentRow(row);
      if (grid->isChecked()) large->click();
      batchResults->setFocus();
    });
  });
  const auto openRow = [=](int row){
    if (row<0 || row>=state->tasks.size()) return;
    const auto& task=state->tasks.at(row);
    if (task.removed) return;
    const auto ref=task.request.references.empty()?QImage{}:task.request.references.front();
    show_studio_result(panel, task.image(),list->item(row)->icon(),ref,l("单图","Single"),l("对比参考图","Compare reference"),
      list->item(row)->text(),{newDocument,exportBeside,exportImage,removeResult},[=]{list->setCurrentRow(row);});
  };
  preview->openResult=[=]{openRow(list->currentRow());};
  for (QListWidget* view : {static_cast<QListWidget*>(batchResults), static_cast<QListWidget*>(list)}) {
    auto* look = new QShortcut(QKeySequence(Qt::Key_Space), view);
    look->setAutoRepeat(false);
    look->setContext(Qt::WidgetWithChildrenShortcut);
    connect(look, &QShortcut::activated, panel, [=]{
      const int row = view == batchResults && view->currentItem()
          ? view->currentItem()->data(Qt::UserRole).toInt() : list->currentRow();
      openRow(row);
    });
  }
  connect(reuse,&QPushButton::clicked,panel,[=]{
    const int row = list->currentRow();
    if (row >= 0 && row < state->tasks.size()) prompt->setPlainText(state->tasks[row].request.prompt);
  });
  connect(viewGroup,&QButtonGroup::buttonClicked,panel,[=]{
    app_settings().setValue("studio/grid",grid->isChecked());
    updatePreview(list->currentRow());
  });
  for (const auto& file : historyDir.entryInfoList({"*.json"},QDir::Files,QDir::Name)) {
    QFile meta(file.absoluteFilePath());
    if (!meta.open(QIODevice::ReadOnly)) continue;
    const auto obj=QJsonDocument::fromJson(meta.readAll()).object();
    Task task{};
    task.history=historyDir.filePath(file.completeBaseName());
    if (obj.isEmpty() || !QFileInfo::exists(task.history+".png")) continue;
    task.request.model=obj.value("model").toString();
    task.request.prompt=obj.value("prompt").toString();
    task.status=l("生成完成","Generation complete");
    auto* item=new QListWidgetItem(model_portrait(task.request.model),task.request.model+" · "+file.lastModified().toString("yyyy-MM-dd hh:mm"),list);
    QPixmap thumb;
    thumb.loadFromData(QByteArray::fromBase64(obj.value("thumbnail").toString().toLatin1()));
    item->setData(Qt::UserRole+2,QIcon(thumb));
    state->tasks.append(task);
  }
  list->setVisible(list->count()>0);
  list->setCurrentRow(list->count()-1);
  updatePreview(list->currentRow());
  connect(list, &QListWidget::currentRowChanged, panel, updatePreview);
  const auto submit = [=](openai::GenerateRequest request, QString accountId, int batch, QString referenceDirectory) {

    auto it = std::find_if(state->accounts.cbegin(), state->accounts.cend(), [&](const auto& account) { return account.id == accountId; });
    if (it == state->accounts.cend()) return;
    const auto account = *it;
    const auto waitingModel = account.custom_gateway() ? QStringLiteral("grok") : request.model;
    request.compatible_fields = it->provider == openai::Provider::Compatible;
    const int row = static_cast<int>(state->tasks.size());
    state->tasks.append(Task{accountId, request, {}, false, l("生成中…","Generating…"), batch, waitingModel,
                            referenceDirectory});
    list->show();
    list->addItem(new QListWidgetItem(model_portrait(request.model), request.model + " · " + l("生成中…", "Generating…")));
    list->setCurrentRow(row);
    const auto fail = [=](const QString& error) {
      auto& task = state->tasks[row];
      task.failed = true;
      task.status = error;
      list->item(row)->setText(request.model + " · " + l("生成失败","Failed"));
      list->item(row)->setData(Qt::UserRole + 1,true);
      list->item(row)->setToolTip(error);
      updatePreview(list->currentRow());
    };
    if (account.key.isEmpty()) { fail(l("请先填写 API 密钥","Add an API key first")); return; }
    auto* client = state->active.emplace_back(std::make_unique<openai::Client>(panel)).get();
    client->set_provider(account.provider);
    client->set_base_url(account.endpoint);
    client->set_api_key(account.key);
    const auto finished = [=] {
      QTimer::singleShot(0,panel,[=] {
        std::erase_if(state->active,[client](const auto& entry) {return entry.get()==client;});

      });
    };
    client->generate(request, [=](openai::GenerateResult result) {
      if (result.images.empty()) {
        fail(l("没有返回图片","No image returned"));
      } else {
        for (size_t i = 0; i < result.images.size(); ++i) {
          const int index = i == 0 ? row : static_cast<int>(state->tasks.size());
          if (i != 0) {
            state->tasks.append(Task{accountId, request, {}, false, l("生成中…","Generating…"), batch, waitingModel,
                                    referenceDirectory});
            list->addItem(QString());
          }
          auto& task = state->tasks[index];
          task.status = l("生成完成","Generation complete");
          task.result = result.images[i];
          list->item(index)->setText(request.model + QStringLiteral(" · %1×%2").arg(task.result.width()).arg(task.result.height()));
          const QIcon thumbnail(QPixmap::fromImage(task.result.scaled(360, 360, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
          list->item(index)->setIcon(list->item(row)->icon());
          list->item(index)->setData(Qt::UserRole + 2, thumbnail);
          if (!persist(task,thumbnail)) task.status=l("生成完成，历史记录保存失败","Generated, could not save history");
        }
        updatePreview(list->currentRow());
      }
      finished();
    }, [=](const QString& error) { fail(error); finished();
    });
  };
  connect(generate, &QPushButton::clicked, panel, [=] {
    if (service->currentIndex() < 0) return;
    openai::GenerateRequest request;
    request.model = model->currentText().trimmed();
    request.prompt = prompt->toPlainText().trimmed();
    if (request.model.isEmpty() || request.prompt.isEmpty()) {
      status->setText(l("请选择模型并输入提示词", "Choose a model and enter a prompt"));
      return;
    }
    const auto selectedSize = size->currentData().toString();
    if (selectedSize == "custom") {
      const int w = width->value(), h = height->value();
      if (w % 16 || h % 16 || std::max(w, h) > 3 * std::min(w, h) || w * h < 655360 || w * h > openai::kMaxRequestPixels) {
        status->setText(l("尺寸需为 16 的倍数，宽高比不超过 3:1，并符合模型像素范围。", "Use multiples of 16 within a 3:1 ratio and the model pixel range."));
        return;
      }
      request.size = QSize(w, h);
    } else if (!selectedSize.isEmpty()) {
      const auto parts = selectedSize.split('x');
      request.size = QSize(parts.value(0).toInt(), parts.value(1).toInt());
    }
    request.quality = quality->currentData().toString();
    request.count = count->value();
    if (!state->automaticReference.isNull()) request.references.push_back(state->automaticReference);
    QString referenceDirectory;
    for (const auto& reference : state->references) {
      request.references.push_back(reference.image);
      if (referenceDirectory.isEmpty()) referenceDirectory = reference.directory;
    }
    const auto id = service->currentData().toString();
    state->draftModels.insert(id, request.model);
    const int batch = ++state->batch;
    for (int i=0; i<service->count(); ++i) {
      if (service->itemData(i,Qt::CheckStateRole).toInt()!=Qt::Checked) continue;
      const auto& account = state->accounts.at(i);
      request.model = state->draftModels.value(account.id, account.model);
      request.hiapi_reference_url = acceptsReferenceUrl(account,request.model) ? referenceUrl->text().trimmed() : QString();
      submit(request, account.id, batch, referenceDirectory);
    }

  });
  connect(retry, &QPushButton::clicked, panel, [=] {
    const int row = list->currentRow();
    if (row >= 0 && row < state->tasks.size() && state->tasks[row].failed) {
      const auto& task = state->tasks.at(row);
      submit(task.request, task.account, ++state->batch, task.referenceDirectory);
    }
  });
  connect(exportBeside, &QPushButton::clicked, panel, [=] {
    const int row = list->currentRow();
    if (row < 0 || row >= state->tasks.size()) return;
    const auto& task = state->tasks.at(row);
    if (task.result.isNull() || task.referenceDirectory.isEmpty()) return;
    const auto stem = studio_result_file_stem(task.request.model, task.request.prompt);
    QFile reservation;
    if (!reserve_studio_file(reservation, task.referenceDirectory, stem, QStringLiteral("png"))) {
      taskStatus->setText(l("无法保存图像", "Could not save image"));
      return;
    }
    QSaveFile destination(reservation.fileName());
    if (!destination.open(QIODevice::WriteOnly) || !task.result.save(&destination, "PNG") ||
        !destination.commit()) {
      destination.cancelWriting();
      reservation.remove();
      taskStatus->setText(l("无法保存图像", "Could not save image"));
      return;
    }
    taskStatus->setText(tr("Exported %1").arg(QDir::toNativeSeparators(reservation.fileName())));
  });
  const auto exportStudioRow = [=](int row) {
    if (row < 0 || row >= state->tasks.size()) return;
    const auto& task = state->tasks[row];
    const auto image = task.image();
    const auto name = studio_result_file_stem(task.request.model, task.request.prompt) + ".png";
    const auto path = QFileDialog::getSaveFileName(panel, exportImage->text(), name, "PNG (*.png)");
    if (!path.isEmpty() && !image.save(path, "PNG")) status->setText(l("无法保存图像", "Could not save image"));
  };
  connect(exportImage, &QPushButton::clicked, panel, [=] { exportStudioRow(list->currentRow()); });
  batchResults->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(batchResults, &QWidget::customContextMenuRequested, panel, [=](QPoint pos) {
    const auto* item = batchResults->itemAt(pos);
    if (!item) return;
    const int row = item->data(Qt::UserRole).toInt();
    if (row < 0 || row >= state->tasks.size() || !state->tasks[row].ready()) return;
    auto* menu = new QMenu(batchResults);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->addAction(exportImage->text(), panel, [=] { exportStudioRow(row); });
    menu->addAction(newDocument->text(), panel, [=] { list->setCurrentRow(row);newDocument->click(); });
    menu->addAction(l("移除此图","Remove image"), panel, [=] {
      if (state->tasks[row].removed) return;
      if (row == list->currentRow()) {
        removeResult->click();
      } else {
        if (!state->tasks[row].setRemoved(true)) status->setText(l("历史记录更新失败","Could not update history"));
        updatePreview(list->currentRow());
      }
    });
    menu->popup(batchResults->viewport()->mapToGlobal(pos));
  });
  const auto insertPreview = [=,this](std::int64_t session, LayerId* id = nullptr) {
    const int row = list->currentRow();
    if (row < 0 || row >= state->tasks.size() || preview->image.isNull()) return 0;
    const auto& request = state->tasks[row].request;
    return add_openai_generated_layers(session, {preview->image}, request.prompt, false, id, request.model);
  };
  connect(newDocument, &QPushButton::clicked, panel, [=] {
    insertPreview(-1);
  });
  connect(addLayer, &QPushButton::clicked, panel, [=, this] {
    if (preview->image.isNull()) return;
    if (!has_active_document()) { status->setText(l("请先打开一个文档", "Open a document first")); return; }
    insertPreview(openai_target_session_id());
  });
  connect(smartLayer,&QPushButton::clicked,panel,[=,this]{
    if (preview->image.isNull()) return;
    if (!has_active_document()) { status->setText(l("请先打开一个文档","Open a document first")); return; }
    const auto& request = state->tasks[list->currentRow()].request;
    const QString name = studio_result_file_stem(request.model, request.prompt);
    QByteArray bytes;
    QBuffer output(&bytes);
    if (!output.open(QIODevice::WriteOnly) || !preview->image.save(&output, "PNG")) return;
    SmartObjectSource source;
    source.filename = (name + ".png").toStdString();
    source.filetype = "png ";
    source.file_bytes = std::make_shared<const std::vector<std::uint8_t>>(bytes.begin(), bytes.end());
    SmartObjectPlaceOptions options;
    options.width = document().width();
    options.name = name;
    QString error;
    if (!place_file_as_smart_object(session(), name + ".png", options, [this]{
          push_undo_snapshot(tr("Place Embedded")); return true;
        }, &error, &source)) { status->setText(error); return; }
    refresh_layer_list();
    refresh_layer_controls();
    canvas_->document_changed();
  });
  panel->refreshLanguage = [=] {
    panel->setWindowTitle(pages->currentIndex()==0 ? QString() : l("API 控制台","API Console"));
    back->setText(l("返回AI创作台", "Back to AI Studio"));
    title->setText(l("AI创作台", "AI Studio"));
    modelLabel->setText(l("模型", "Model"));
    refresh->setText(l("检查连接 / 刷新模型", "Check connection / Refresh models"));
    configure->setText(l("账户配置", "Accounts"));
    previewLabel->setText(l("预览", "Preview"));
    exportBeside->setText(tr("Save Beside Reference"));
    exportImage->setText(l("导出 PNG", "Export PNG"));
    newDocument->setText(l("打开为新文档", "Open as new document"));
    addLayer->setText(l("放入当前文档", "Insert into current document"));
    smartLayer->setText(l("作为智能对象置入", "Insert as Smart Object"));
    historyLabel->setText(l("生成记录", "Generation history"));
    resetPrompt->setText(l("清空","Clear"));
    grid->setText(l("网格","Grid"));
    large->setText(l("大图","Large"));
    promptLabel->setText(l("提示词", "Prompt"));
    library->setText(l("提示词库", "Prompt library"));
    referenceLabel->setText(l("参考图", "Reference images"));
    files->setText(l("添加参考图", "Add reference images"));
    useCanvas->setText(l("使用画布／选区", "Use canvas / selection"));
    clear->setText(l("清空参考图", "Clear references"));
    retry->setText(l("重试选中任务", "Retry selected task"));
    generate->setText(l("生成", "Generate"));
    fromLayers->setText(l("从图层选择", "Choose layers"));
    dropHint->setText(l("拖入参考图", "Drop reference images here"));
    model->lineEdit()->setPlaceholderText(l("搜索模型或输入模型 ID", "Search models or enter a model ID"));
    preview->setProperty("emptyPreviewText", l("描述你想生成的图像，或添加参考图", "Describe an image or attach a reference"));
    prompt->setPlaceholderText(l("输入提示词", "Enter a prompt"));
    referenceUrl->setPlaceholderText(l("备用图片直链（HTTPS）；留空则上传本地参考图", "Optional HTTPS image URL; leave empty to upload the local reference"));
    for (int i=0; i<5; ++i) labels[i]->setText(l(chinese[i], english[i]));
    accountText();
    populateLibrary();
    updateOptions();
    updateReferences();
    const auto localized = [l](QString text, const char* cn, const char* en) {
      return text==QString::fromUtf8(cn) || text==QString::fromUtf8(en) ? l(cn,en) : text;
    };
    QString connection = status->text();
    connection = localized(connection,"请先在账户配置里填写 API 密钥","Add an API key in account settings");
    connection = localized(connection,"正在读取模型列表…","Reading the model list…");
    connection = localized(connection,"可以检查连接并刷新模型","Check the connection to refresh models");
    connection = localized(connection,"已连通模型列表。生成权限以实际请求为准。","Models reachable. Generation access is confirmed by a request.");
    status->setText(connection);
    for (int i=0; i<state->tasks.size(); ++i) {
      auto& task=state->tasks[i];
      if (task.failed) {
        task.status=localized(task.status,"HiAPI 上传响应缺少有效的图片地址。可在参考图区粘贴 HTTPS 图片直链后重新生成。","HiAPI returned no usable image URL. Paste an HTTPS image URL in References and generate again.");
        list->item(i)->setToolTip(task.status);
      } else {
        task.status=!task.ready() ? l("生成中…","Generating…") : l("生成完成","Generation complete");
      }
      if (!task.ready()) list->item(i)->setText(task.request.model+" · "+(task.failed ? l("生成失败","Failed") : task.status));
    }
    updatePreview(list->currentRow());
  };
  // Closing hides the studio. In-flight jobs belong to this application session.
  connect(panel, &QObject::destroyed, [state] { state->client.cancel(); for (auto& client : state->active) client->cancel(); });
  restoreStudioSize();
  panel->show();
}

}  // namespace patchy::ui
