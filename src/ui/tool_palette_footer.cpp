#include "ui/tool_palette_footer.hpp"

#include "ui/theme_palette.hpp"
#include "ui/app_settings.hpp"
#include "ui/action_icons.hpp"
#include "ui/icon_theme.hpp"
#include "ui/project_ledger.hpp"
#include "ui/theme_qss.hpp"
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QUrl>

#include <QAction>
#include <QApplication>
#include <QMouseEvent>
#include <QTimer>
#include <QEvent>
#include <QFileInfo>
#include <QScreen>
#include <QStyleOptionToolButton>
#include <QStylePainter>
#include <QResizeEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPropertyAnimation>
#include <QTimer>

#include <algorithm>

namespace patchy::ui {

namespace {

constexpr int kSwatchSize = 22;
constexpr int kGlyphSize = 14;
// QToolBar#toolPalette's border-right (main_window_theme.cpp).
constexpr int kPaletteBorder = 1;
constexpr int kLedgerHeight = 30;
constexpr int kCompactLedgerHeight = 32;
constexpr int kArchiveHeight = 89;
constexpr int kCompactArchiveHeight = 77;
constexpr int kArchiveGap = 28;

class ArchivePreviewButton final : public QToolButton {
public:
  using QToolButton::QToolButton;

  void set_preview(QPixmap image) {
    image_ = std::move(image);
    update();
  }

  void set_compact(bool compact) {
    compact_ = compact;
    update();
  }

  QRect thumbnail_rect() const {
    const auto [font, label, height] = caption();
    Q_UNUSED(font);
    Q_UNUSED(label);
    const int inset = compact_ ? 4 : 6;
    const QRect area = rect().adjusted(inset, 3, -inset, -height - 2);
    if (area.isEmpty() || image_.isNull()) return area;
    QRect photo(QPoint(), image_.size().scaled(area.size(), Qt::KeepAspectRatio).expandedTo({1, 1}));
    photo.moveCenter(area.center());
    return photo;
  }

  void conceal_preview(bool concealed) {
    concealed_ = concealed;
    update();
  }

private:
  struct Caption {
    QFont font;
    QString text;
    int height;
  };

  Caption caption() const {
    const int inset = compact_ ? 4 : 6;
    const int available = std::max(1, width() - 2 * inset);
    auto font = this->font();
    font.setPixelSize(std::max(9, std::min(fontMetrics().height() - 3, 12)));
    const QFontMetrics metrics(font);
    QString label = accessibleName();
    if (compact_) {
      label = project_ledger::label("最近\n保存的\nPSD", "Last\nsaved\nPSD");
    } else if (metrics.horizontalAdvance(label) > available) {
      label = project_ledger::label("最近保存的\nPSD", "Last saved\nPSD");
    }
    const QStringList lines = label.split(u'\n');
    int label_width = 1;
    for (const auto& line : lines) label_width = std::max(label_width, metrics.horizontalAdvance(line));
    if (label_width > available) {
      font.setPixelSize(std::max(8, font.pixelSize() * available / label_width));
    }
    return {font, label, int(QFontMetrics(font).lineSpacing() * lines.size() + 5)};
  }

protected:
  void paintEvent(QPaintEvent*) override {
    QStylePainter painter(this);
    QStyleOptionToolButton option;
    initStyleOption(&option);
    option.text.clear();
    option.icon = {};
    painter.drawComplexControl(QStyle::CC_ToolButton, option);
    const auto [font, label, label_height] = caption();
    const int inset = compact_ ? 4 : 6;
    const int available = std::max(1, width() - 2 * inset);
    const QRect photo = thumbnail_rect();
    if (!concealed_ && !photo.isEmpty()) {
      painter.fillRect(photo, theme().field_bg);
      if (image_.isNull()) {
        icon().paint(&painter, photo.adjusted(2, 2, -2, -2), Qt::AlignCenter,
                     isEnabled() ? QIcon::Normal : QIcon::Disabled);
      } else {
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawPixmap(photo, image_, image_.rect());
      }
    }
    painter.setFont(font);
    painter.drawItemText(QRect(inset, height() - label_height, available, label_height),
                         Qt::AlignCenter, palette(), isEnabled(), label, QPalette::ButtonText);
  }

private:
  QPixmap image_;
  bool compact_{};
  bool concealed_{};
};

QColor ink_for(const QWidget& widget) {
  const auto& palette = theme();
  if (!widget.isEnabled()) {
    QColor dim = palette.icon_ink;
    dim.setAlphaF(0.4F);
    return dim;
  }
  return widget.underMouse() ? palette.accent_bright : palette.icon_ink;
}

}  // namespace

int tool_palette_length(int normal_px, double factor) {
  return qRound(normal_px * factor);
}

int tool_palette_collapsed_width(double factor) {
  return tool_palette_length(31, factor) + (ToolPaletteFooter::kWidth - 31);
}

double tool_palette_footer_factor(double factor) {
  return static_cast<double>(tool_palette_collapsed_width(factor)) / ToolPaletteFooter::kWidth;
}

ColorWellSwatch::ColorWellSwatch(QWidget* parent) : QPushButton(parent), side_(kSwatchSize) {
  setFlat(true);
  setFocusPolicy(Qt::NoFocus);
  setCursor(Qt::PointingHandCursor);
  setFixedSize(kSwatchSize, kSwatchSize);
  setAttribute(Qt::WA_Hover, true);
}

void ColorWellSwatch::set_color(QColor color) {
  if (color_ == color) {
    return;
  }
  color_ = color;
  update();
}

void ColorWellSwatch::set_side(int side) {
  side_ = side;
  setFixedSize(side, side);
}

QSize ColorWellSwatch::sizeHint() const {
  return {side_, side_};
}

void ColorWellSwatch::paintEvent(QPaintEvent* /*event*/) {
  QPainter painter(this);
  const QRect box = rect().adjusted(0, 0, -1, -1);
  // Always opaque: with no document the swatches are disabled, and a translucent
  // pair read as one odd overlapping shape. Only the border dims.
  painter.fillRect(box, color_);
  // A hairline of the opposite tone inside the ink border keeps a swatch that
  // matches the palette background visible.
  painter.setPen(QPen(color_.lightness() < 128 ? QColor(255, 255, 255, 60) : QColor(0, 0, 0, 60), 1.0));  // color-literal-ok: contrast against the selected swatch color
  painter.drawRect(box.adjusted(1, 1, -1, -1));
  painter.setPen(QPen(ink_for(*this), 1.0));
  painter.drawRect(box);
}

ColorWellGlyphButton::ColorWellGlyphButton(Glyph glyph, QWidget* parent)
    : QToolButton(parent), glyph_(glyph), side_(kGlyphSize) {
  setAutoRaise(true);
  setFocusPolicy(Qt::NoFocus);
  setCursor(Qt::PointingHandCursor);
  setFixedSize(kGlyphSize, kGlyphSize);
  setAttribute(Qt::WA_Hover, true);
}

void ColorWellGlyphButton::set_side(int side) {
  side_ = side;
  setFixedSize(side, side);
}

QSize ColorWellGlyphButton::sizeHint() const {
  return {side_, side_};
}

void ColorWellGlyphButton::paintEvent(QPaintEvent* /*event*/) {
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing, true);
  // The glyphs are drawn on the Normal 14 px grid and scaled with the toolbar icon size.
  if (side_ != kGlyphSize) {
    painter.scale(static_cast<double>(side_) / kGlyphSize, static_cast<double>(side_) / kGlyphSize);
  }
  const QColor ink = ink_for(*this);
  if (glyph_ == Glyph::Default) {
    // A tiny black-over-white pair: the default colors.
    painter.setPen(QPen(ink, 1.0));
    painter.setBrush(Qt::white);
    painter.drawRect(QRectF(5.5, 5.5, 7.0, 7.0));
    painter.setBrush(Qt::black);
    painter.drawRect(QRectF(1.5, 1.5, 7.0, 7.0));
    return;
  }
  // A double-headed arrow bending around the free upper-right corner, as in
  // Photoshop: one head points left at the foreground swatch beside it, the
  // other down at the background swatch below it (GitHub issue 115 reported the
  // earlier glyph, which bulged the other way, as rotated by 90 degrees).
  QPen pen(ink, 1.3);
  pen.setCapStyle(Qt::RoundCap);
  pen.setJoinStyle(Qt::RoundJoin);
  painter.setPen(pen);
  painter.setBrush(Qt::NoBrush);
  QPainterPath arc;
  arc.moveTo(2.5, 3.5);
  arc.quadTo(10.5, 3.5, 10.5, 11.5);
  painter.drawPath(arc);
  painter.drawLine(QPointF(2.5, 3.5), QPointF(5.0, 1.5));
  painter.drawLine(QPointF(2.5, 3.5), QPointF(5.0, 5.5));
  painter.drawLine(QPointF(10.5, 11.5), QPointF(8.5, 9.5));
  painter.drawLine(QPointF(10.5, 11.5), QPointF(12.5, 9.5));
}

ToolPaletteFooter::ToolPaletteFooter(QAction* default_colors, QAction* swap_colors, QAction* quick_mask,
                                     QWidget* parent)
    : QWidget(parent) {
  setObjectName(QStringLiteral("toolPaletteFooter"));
  setFixedHeight(kHeight);
  setMinimumWidth(kWidth);

  // The well: background square to the lower right, foreground square over
  // it, swap glyph in the free upper-right corner, default glyph in the free
  // lower-left corner. Everything is placed by hand inside a 43 x 42 cell.
  background_ = new ColorWellSwatch(this);
  background_->setObjectName(QStringLiteral("backgroundColorButton"));
  background_->setText(QStringLiteral("BG"));
  foreground_ = new ColorWellSwatch(this);
  foreground_->setObjectName(QStringLiteral("foregroundColorButton"));
  foreground_->setText(QStringLiteral("FG"));
  foreground_->raise();

  swap_ = new ColorWellGlyphButton(ColorWellGlyphButton::Glyph::Swap, this);
  swap_->setObjectName(QStringLiteral("colorSwapButton"));
  swap_->setDefaultAction(swap_colors);
  default_ = new ColorWellGlyphButton(ColorWellGlyphButton::Glyph::Default, this);
  default_->setObjectName(QStringLiteral("colorDefaultButton"));
  default_->setDefaultAction(default_colors);

  quick_mask_ = new QToolButton(this);
  quick_mask_->setObjectName(QStringLiteral("quickMaskButton"));
  quick_mask_->setDefaultAction(quick_mask);
  quick_mask_->setAutoRaise(true);
  // The action's two-state icon (GitHub issue 224) at 22 px: its frame fills less
  // of the 32 px art than the tool glyphs do. QSS sizes the button (32 x 22
  // content, 36 x 26 with padding and border) so the checked box, border
  // included, fits the footer on every side; place_controls centers it.
  quick_mask_->setToolButtonStyle(Qt::ToolButtonIconOnly);
  quick_mask_->setIconSize(QSize(22, 22));
  // The QSS polish resizes the button after construction.
  quick_mask_->installEventFilter(this);
  quick_mask_click_timer_ = new QTimer(this);
  quick_mask_click_timer_->setSingleShot(true);
  quick_mask_click_timer_->setTimerType(Qt::PreciseTimer);
  connect(quick_mask_click_timer_, &QTimer::timeout, quick_mask_, &QToolButton::click);
  set_scale(1.0);
}

void ToolPaletteFooter::configure_archive(std::function<void(const QString&)> open,
                                          std::function<QString()> latest,
                                          std::function<QImage(const QString&)> thumbnail) {
  latest_psd_ = std::move(latest);
  archive_thumbnail_ = std::move(thumbnail);
  archive_button_ = new ArchivePreviewButton(parentWidget());
  archive_button_->setObjectName(QStringLiteral("projectLedgerReopenArchive"));
  set_themed_style(*archive_button_, QStringLiteral(
      "QToolButton#projectLedgerReopenArchive{min-width:0;min-height:0;max-width:512px;max-height:256px;"
      "padding:0;background:transparent;border:1px solid transparent;border-radius:5px;}"
      "QToolButton#projectLedgerReopenArchive:hover{background:@button_hover_bg;border-color:@accent;}"
      "QToolButton#projectLedgerReopenArchive:focus{border-color:@accent;}"));
  archive_button_->setAutoRaise(true);
  archive_button_->setCursor(Qt::PointingHandCursor);
  archive_button_->setFocusPolicy(Qt::StrongFocus);
  connect(archive_button_, &QToolButton::clicked, this, [this, open = std::move(open)] {
    if (!archive_path_.isEmpty()) open(archive_path_);
  });
  refresh_archive();
}

void ToolPaletteFooter::remember_saved_psd(const QString& path) {
  if (QFileInfo(path).suffix().compare("psd", Qt::CaseInsensitive) != 0 || !QFileInfo(path).isFile()) return;
  auto settings = app_settings();
  if (settings.value("studio/recentF10Path").toString() != path)
    settings.setValue("studio/recentF10Path", path);
  if (settings.contains("studio/recentF10Thumbnail")) settings.remove("studio/recentF10Thumbnail");
  refresh_archive();
}

void ToolPaletteFooter::refresh_archive(const QString& updated_path) {
  if (!archive_button_ || (!updated_path.isEmpty() && updated_path != archive_path_)) return;
  auto settings = app_settings();
  const auto saved = settings.value("studio/recentF10Path").toString();
  const auto latest = latest_psd_();
  const bool from_f10 = !saved.isEmpty() && (latest.isEmpty() || QFileInfo(saved).isFile());
  archive_path_ = from_f10 ? saved : latest;
  QPixmap thumbnail;
  if (from_f10) thumbnail.loadFromData(settings.value("studio/recentF10Thumbnail").toByteArray());
  if (thumbnail.isNull() && !archive_path_.isEmpty()) {
    thumbnail = QPixmap::fromImage(archive_thumbnail_(archive_path_));
  }
  static_cast<ArchivePreviewButton*>(archive_button_)->set_preview(thumbnail);
  const auto title = project_ledger::label("最近保存的PSD", "Last saved PSD");
  const auto destination = from_f10 ? title : project_ledger::label("最近打开的PSD", "Recently opened PSD");
  archive_button_->setIcon(thumbnail.isNull() ? style()->standardIcon(QStyle::SP_FileIcon) : QIcon(thumbnail));
  archive_button_->setAccessibleName(title);
  archive_button_->setToolTip(archive_path_.isEmpty() ? title : destination + QLatin1Char('\n') + QFileInfo(archive_path_).fileName());
  archive_button_->setEnabled(!archive_path_.isEmpty());
  apply_rows();
}

QRect ToolPaletteFooter::archive_thumbnail_bounds(const QWidget* window) const {
  if (!archive_button_ || !archive_button_->isVisible()) return {};
  const auto photo = static_cast<ArchivePreviewButton*>(archive_button_)->thumbnail_rect();
  return QRect(archive_button_->mapToGlobal(photo.topLeft()) - window->mapToGlobal(QPoint()), photo.size());
}

void ToolPaletteFooter::conceal_archive_thumbnail(bool concealed) {
  if (archive_button_) static_cast<ArchivePreviewButton*>(archive_button_)->conceal_preview(concealed);
}

void ToolPaletteFooter::configure_ledger(std::function<QJsonObject()> current, std::function<bool(QJsonObject)> save) {
  ledger_current_=std::move(current);
  ledger_save_=std::move(save);
  ledger_rows_=new QWidget(parentWidget());
  ledger_button_ = new QToolButton(parentWidget());
  ledger_button_->setObjectName("projectLedgerCompactButton");
  ledger_button_->setText(QStringLiteral("¥"));
  ledger_button_->setAutoRaise(true);
  ledger_button_->setCursor(Qt::PointingHandCursor);
  ledger_popup_ = new QWidget(parentWidget(), Qt::Popup);
  ledger_popup_->setObjectName("projectLedgerPopup");
  auto* popup_layout = new QVBoxLayout(ledger_popup_);
  popup_layout->setContentsMargins(6, 5, 6, 5);
  set_themed_style(*ledger_popup_, QStringLiteral("QWidget#projectLedgerPopup{background:@panel_bg;}"));
  connect(ledger_button_, &QToolButton::clicked, this, [this] {
    if (ledger_popup_->isVisible()) {
      ledger_popup_->hide();
      return;
    }
    const auto area = ledger_button_->screen()->availableGeometry();
    ledger_popup_->resize(std::min(220, area.width()),
                          std::min(ledger_popup_->sizeHint().height(), area.height()));
    const auto anchor = ledger_button_->mapToGlobal(QPoint(ledger_button_->width() + 5,
                                                           ledger_button_->height()));
    ledger_popup_->move(std::clamp(anchor.x(), area.left(), area.right() - ledger_popup_->width() + 1),
                       std::clamp(anchor.y() - ledger_popup_->height(), area.top(),
                                  area.bottom() - ledger_popup_->height() + 1));
    ledger_popup_->show();
    ledger_fee_->setFocus(Qt::PopupFocusReason);
  });
  ledger_rows_->setObjectName("projectLedgerFields");
  auto* rows=new QVBoxLayout(ledger_rows_);
  rows->setContentsMargins(3,3,3,2);
  rows->setSpacing(3);
  ledger_fee_=new QLineEdit(ledger_rows_);
  ledger_fee_->setObjectName("projectLedgerFee");
  ledger_fee_->setMaxLength(20);
  set_themed_style(*ledger_rows_,QStringLiteral(
      "QWidget#projectLedgerFields{background:transparent;border:0;}"
      "QLabel#projectLedgerCurrency{color:@text_secondary;font-weight:600;}"
      "QLineEdit{min-width:0;min-height:0;padding:1px 4px;background:@field_bg;color:@text_primary;"
      "border:1px solid @field_border;border-radius:5px;} QLineEdit:focus{border-color:@accent;}"
      "QLineEdit#projectLedgerFee{padding:1px 2px;}"
      "QToolButton#projectLedgerSave{min-width:0;min-height:0;padding:0;background:transparent;border:1px solid transparent;border-radius:5px;}"
      "QToolButton#projectLedgerSave:hover{background:@button_hover_bg;border-color:@accent;}"));
  auto* paymentRow = new QHBoxLayout;
  paymentRow->setSpacing(2);
  auto* yuan = new QLabel(QStringLiteral("¥"),ledger_rows_);
  yuan->setObjectName("projectLedgerCurrency");
  yuan->setAlignment(Qt::AlignCenter);
  yuan->setFixedWidth(11);
  yuan->setToolTip(QStringLiteral("人民币"));
  paymentRow->addWidget(yuan);
  paymentRow->addWidget(ledger_fee_,1);
  auto* saveButton=new QToolButton(ledger_rows_);
  saveButton->setObjectName("projectLedgerSave");
  saveButton->setAutoRaise(true);
  saveButton->setFixedSize(17,18);
  saveButton->setIconSize({12,12});
  saveButton->setCursor(Qt::PointingHandCursor);
  const auto makeCheck = [](bool saved) {
    return themed_glyph_icon(saved ? "ledger-confirmed" : "ledger-confirm", 12,
        saved ? &ThemePalette::icon_success : &ThemePalette::icon_ink,
        [](QPainter& painter, const QColor& ink) {
          painter.setPen(QPen(ink, 1.45, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
          painter.drawPolyline(QPolygonF{{2.2, 6.1}, {4.8, 8.7}, {9.8, 3.6}});
        });
  };
  saveButton->setIcon(makeCheck(false));
  auto* bounce = new QPropertyAnimation(saveButton, "iconSize", saveButton);
  bounce->setDuration(250);
  bounce->setStartValue(QSize(11, 11));
  bounce->setKeyValueAt(0.45, QSize(16, 16));
  bounce->setEndValue(QSize(12, 12));
  {
    connect(ledger_fee_, &QLineEdit::textEdited, saveButton, [saveButton, makeCheck, bounce] {
      bounce->stop();
      saveButton->setIconSize({12, 12});
      saveButton->setIcon(makeCheck(false));
    });
  }
  paymentRow->addWidget(saveButton);
  rows->addLayout(paymentRow,1);
  ledger_fee_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
  const auto commit = [this, saveButton, makeCheck, bounce] {
    if (!ledger_rows_->isVisible()) return;
    auto order=ledger_current_();
    if (ledger_fee_->isModified()) {
      order["currency"] = QStringLiteral("CNY");
      if (ledger_fee_->text().trimmed().isEmpty()) order.remove("fee");
      else if (const auto amount=project_ledger::inputAmount(ledger_fee_->text())) order["fee"]=*amount;
      else {
        QToolTip::showText(ledger_fee_->mapToGlobal(QPoint(0,ledger_fee_->height())),
            project_ledger::label("请输入有效的订单金额","Enter a valid order amount"),ledger_fee_);
        return;
      }
    }
    if (!ledger_fee_->isModified() || !ledger_save_(order)) return;
    ledger_fee_->setModified(false);
    refresh_ledger(true);
    saveButton->setIcon(makeCheck(true));
    bounce->start();
    QToolTip::showText(saveButton->mapToGlobal(QPoint(saveButton->width(), 0)),
                       project_ledger::label("已保存", "Saved"), saveButton, QRect(), 1500);
  };
  connect(saveButton,&QToolButton::clicked,this,commit);
  connect(ledger_fee_,&QLineEdit::editingFinished,this,commit);
  refresh_ledger(false);
}

void ToolPaletteFooter::refresh_ledger(bool active, bool replaceDraft) {
  if (!ledger_rows_) return;
  const auto order=active ? ledger_current_() : QJsonObject{};
  if (!active || replaceDraft || !ledger_fee_->isModified()) ledger_fee_->setText(order["fee"].isDouble() ? project_ledger::units(order["fee"].toInteger()) : QString());
  retranslate_ledger();
  if (ledger_active_ == active) return;
  ledger_active_ = active;
  if (!active) ledger_popup_->hide();
  apply_rows();
}

void ToolPaletteFooter::retranslate_ledger() {
  if (!ledger_rows_) return;
  const auto title = project_ledger::label("项目记账", "Project ledger");
  ledger_button_->setToolTip(title);
  ledger_button_->setAccessibleName(title);
  ledger_fee_->setPlaceholderText(QStringLiteral("0.00"));
  if (auto* save=ledger_rows_->findChild<QToolButton*>("projectLedgerSave")) {
    save->setToolTip(project_ledger::label("保存记账","Save order"));
    save->setAccessibleName(save->toolTip());
  }
  ledger_fee_->setToolTip(project_ledger::label("项目记账 · 输入人民币金额并点右侧勾保存","Project ledger · Enter a CNY amount and click the checkmark to save"));
  ledger_fee_->setAccessibleName(project_ledger::label("订单金额","Agreed fee"));
}

void ToolPaletteFooter::set_scale(double palette_factor) {
  scale_ = tool_palette_footer_factor(palette_factor);
  const auto length = [this](int normal_px) { return tool_palette_length(normal_px, scale_); };
  cell_width_ = tool_palette_collapsed_width(palette_factor);
  well_height_ = length(kWellHeight);
  glyph_size_ = length(kGlyphSize);
  setMinimumWidth(cell_width_);
  foreground_->set_side(length(kSwatchSize));
  background_->set_side(length(kSwatchSize));
  swap_->set_side(glyph_size_);
  default_->set_side(glyph_size_);
  quick_mask_->setIconSize(QSize(length(22), length(22)));
  if (screen_mode_ != nullptr) {
    screen_mode_->setIconSize(QSize(length(17), length(17)));
  }
  apply_rows();
}

void ToolPaletteFooter::set_shown_rows(bool colors, bool quick_mask, bool screen_mode) {
  if (colors == shows_colors_ && quick_mask == shows_quick_mask_ && screen_mode == shows_screen_mode_) {
    return;
  }
  shows_colors_ = colors;
  shows_quick_mask_ = quick_mask;
  shows_screen_mode_ = screen_mode;
  apply_rows();
}

void ToolPaletteFooter::set_single_column(bool single_column) {
  if (ledger_compact_ == single_column) return;
  ledger_compact_ = single_column;
  apply_rows();
}

bool ToolPaletteFooter::ledger_visible() const {
  return ledger_active_ && app_settings().value("studio/showLedgerOnWelcome", false).toBool();
}

void ToolPaletteFooter::update_ledger_layout() {
  if (!ledger_rows_) return;
  if (ledger_compact_ && ledger_rows_->parentWidget() != ledger_popup_) {
    ledger_popup_->layout()->addWidget(ledger_rows_);
  } else if (!ledger_compact_ && ledger_rows_->parentWidget() == ledger_popup_) {
    ledger_popup_->hide();
    ledger_rows_->setParent(parentWidget());
  }
  if (!ledger_visible()) ledger_popup_->hide();
  ledger_rows_->setVisible(ledger_visible());
  ledger_button_->setVisible(ledger_visible() && ledger_compact_);
}

void ToolPaletteFooter::apply_rows() {
  const auto length = [this](int normal_px) { return tool_palette_length(normal_px, scale_); };
  for (QWidget* part : {static_cast<QWidget*>(foreground_), static_cast<QWidget*>(background_),
                        static_cast<QWidget*>(swap_), static_cast<QWidget*>(default_)}) {
    part->setVisible(shows_colors_);
  }
  quick_mask_->setVisible(shows_quick_mask_);
  const bool screen_mode_shown = shows_screen_mode_ && screen_mode_ != nullptr;
  if (screen_mode_ != nullptr) {
    screen_mode_->setVisible(screen_mode_shown);
  }
  update_ledger_layout();
  height_ = (shows_colors_ ? well_height_ : 0) + (shows_quick_mask_ ? length(kQuickMaskRowHeight) : 0) +
            (screen_mode_shown ? length(kScreenModeRowHeight) : 0) +
            (ledger_visible() ? length(ledger_compact_ ? kCompactLedgerHeight : kLedgerHeight) : 0) +
            (archive_button_ && !archive_button_->isHidden()
                 ? length((ledger_compact_ ? kCompactArchiveHeight : kArchiveHeight) + (ledger_visible() ? kArchiveGap : 0))
                 : 0);
  setFixedHeight(height_);
  place_controls();
  updateGeometry();
  // The palette's placer reserves the footer's height in its layout's bottom margin.
  if (parentWidget() != nullptr) {
    QCoreApplication::postEvent(parentWidget(), new QEvent(QEvent::LayoutRequest));
  }
}

void ToolPaletteFooter::set_center_x(double x) {
  center_x_ = x;
  place_controls();
}

void ToolPaletteFooter::set_border_on_left(bool on_left) {
  if (on_left == border_on_left_) {
    return;
  }
  border_on_left_ = on_left;
  place_controls();
}

void ToolPaletteFooter::place_controls() {
  if (quick_mask_ == nullptr || swap_ == nullptr) {
    return;
  }
  const auto length = [this](int normal_px) { return tool_palette_length(normal_px, scale_); };
  // The well is laid out for the collapsed column, so an expanded palette keeps
  // these under the well rather than spread across the wider bar. The footer
  // spans the palette's full width, so its last column is the palette's 1 px
  // right border. In two columns the column's cell is centered under the tools
  // (GitHub issue 499); the collapsed column's own cell has the same center.
  // On the right of the window the border is the cell's first column instead (GitHub issue 865).
  int left = border_on_left_ ? kPaletteBorder : 0;
  int cell = std::min(width(), cell_width_) - kPaletteBorder;
  if (center_x_ >= 0.0) {
    left = std::clamp(qRound(center_x_ - cell_width_ / 2.0), 0, std::max(0, width() - cell_width_));
    cell = cell_width_ - kPaletteBorder;
  }
  // Qt places the toolbar's extension button 2 px into the bottom margin, so
  // the well starts 3 px down.
  background_->move(left + length(17), length(19));
  foreground_->move(left + length(4), length(7));
  default_->move(left + 1, length(30));
  // The swap glyph stays 2 px clear of that border (GitHub issue 251: its arrow
  // ended in the column next to it and read as touching it), and sits as far
  // above the background swatch as it sits right of the foreground swatch.
  swap_->move(left + cell - glyph_size_ - 2, length(5));
  // Rows a customization hides take no height: the rows under them move up.
  const auto size = quick_mask_->size();
  const int quick_mask_top = shows_colors_ ? well_height_ : 0;
  const int quick_mask_row = shows_quick_mask_ ? length(kQuickMaskRowHeight) : 0;
  quick_mask_->move(left + std::max(0, (cell - size.width()) / 2),
                    quick_mask_top + std::max(0, (quick_mask_row - size.height()) / 2));
  if (screen_mode_ != nullptr) {
    // The screen mode button's own row under Quick Mask, centered the same way.
    const auto mode_size = screen_mode_->size();
    const int row_top = quick_mask_top + quick_mask_row;
    screen_mode_->move(left + std::max(0, (cell - mode_size.width()) / 2),
                       row_top + std::max(0, (length(kScreenModeRowHeight) - mode_size.height()) / 2));
  }
  int bottom = parentWidget()->height() - parentWidget()->contentsMargins().bottom() - 2;
  const int footer_width = std::max(1, (ledger_compact_ ? std::min(width(), cell_width_) : width()) - 3);
  if (ledger_visible()) {
    const int row_height = length(ledger_compact_ ? kCompactLedgerHeight : kLedgerHeight);
    bottom -= row_height;
    auto* row = ledger_compact_ ? static_cast<QWidget*>(ledger_button_) : ledger_rows_;
    row->setGeometry(1, std::max(0, bottom), footer_width, row_height);
    row->raise();
  }
  if (archive_button_ && !archive_button_->isHidden()) {
    const auto rowHeight = length(ledger_compact_ ? kCompactArchiveHeight : kArchiveHeight);
    const auto gap = ledger_visible() ? length(kArchiveGap) : 0;
    static_cast<ArchivePreviewButton*>(archive_button_)->set_compact(ledger_compact_);
    const auto iconSide = length(ledger_compact_ ? 30 : 44);
    archive_button_->setIconSize(QSize(iconSide, iconSide));
    archive_button_->setGeometry(1, std::max(0, bottom - rowHeight - gap),
                                 footer_width, rowHeight);
    archive_button_->raise();
  }
}

void ToolPaletteFooter::set_screen_mode_button(QToolButton* button) {
  if (screen_mode_ != nullptr) {
    screen_mode_->removeEventFilter(this);
  }
  screen_mode_ = button;
  if (screen_mode_ != nullptr) {
    screen_mode_->setParent(this);
    screen_mode_->setIconSize(QSize(tool_palette_length(17, scale_), tool_palette_length(17, scale_)));
    // The QSS polish resizes the button after it joins the footer.
    screen_mode_->installEventFilter(this);
    screen_mode_->show();
  }
  apply_rows();
}

void ToolPaletteFooter::resizeEvent(QResizeEvent* event) {
  QWidget::resizeEvent(event);
  place_controls();
}

bool ToolPaletteFooter::eventFilter(QObject* watched, QEvent* event) {
  // Delay only the icon's physical click. A double-click changes the paint convention
  // without entering or leaving Quick Mask, including when a soft mask is being edited.
  if (watched == quick_mask_ && (event->type() == QEvent::MouseButtonDblClick ||
                                 event->type() == QEvent::MouseButtonRelease)) {
    const auto* mouse = static_cast<QMouseEvent*>(event);
    if (mouse->button() == Qt::LeftButton) {
      if (event->type() == QEvent::MouseButtonDblClick) {
        quick_mask_click_timer_->stop();
        quick_mask_->setDown(false);
        emit quick_mask_double_clicked();
        return true;
      }
      if (quick_mask_->isDown() && quick_mask_->rect().contains(mouse->position().toPoint())) {
        quick_mask_->setDown(false);
        quick_mask_click_timer_->start(QApplication::doubleClickInterval());
        return true;
      }
    }
  }
  if ((watched == quick_mask_ || (screen_mode_ != nullptr && watched == screen_mode_)) &&
      event->type() == QEvent::Resize) {
    place_controls();
  }
  return QWidget::eventFilter(watched, event);
}

}  // namespace patchy::ui
