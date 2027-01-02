#include "ui/studio_prompt_menu.hpp"
#include <QInputDialog>
#include <limits>
#include "ui/dealer_card_artwork.hpp"
#include "ui/model_portraits.hpp"
#include "ui/network_link_trust.hpp"
#include "ui/image_reference_drop.hpp"
#include "ui/theme_manager.hpp"
#include <QDrag>
#include <QElapsedTimer>
#include <numbers>
#include "ui/canvas_assistant.hpp"
#include <QUuid>
#include <QScopedValueRollback>
#include <QTextLayout>
#include <QDir>
#include "ui/zoomable_image_preview.hpp"
#include "ui/studio_controls.hpp"
#include "ui/openai_images_dialog.hpp"
#include "ui/section_disclosure.hpp"
#include "ui/options_flow_layout.hpp"

#include "ui/action_icons.hpp"
#include "core/layer.hpp"
#include "ui/app_settings.hpp"
#include "ui/dialog_utils.hpp"
#include "ui/main_window.hpp"
#include "ui/theme_palette.hpp"
#include "ui/theme_qss.hpp"

#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCursor>
#include <QShortcut>
#include <QPersistentModelIndex>
#include <QRegularExpression>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QImageReader>
#include <QBuffer>
#include <QFileDialog>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProgressDialog>
#include <QPointer>
#include <QLabel>
#include <QRadioButton>
#include <QInputMethodEvent>
#include "ui/localization.hpp"
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QWidgetAction>
#include <QMimeData>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QTextDocument>
#include <QPushButton>
#include <QScreen>
#include <QKeyEvent>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QStyle>
#include <QHelpEvent>
#include <QToolTip>
#include <QStyledItemDelegate>
#include <QDockWidget>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QSlider>
#include <QSpinBox>
#include <QToolButton>
#include <QGridLayout>
#include <QGraphicsOpacityEffect>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QVariantAnimation>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>
#include <vector>

namespace patchy::ui {
namespace {

// Keep a generous mouse target around a compact rail in both the dock and the dialog.
QSlider* make_blend_slider(QWidget* parent) {
  auto* slider = new QSlider(Qt::Horizontal, parent);
  slider->setFixedHeight(20);
  set_panel_slider_style(*slider);
  return slider;
}

struct ResultMask {
  QImage coverage;
  double feather{0};
};

ResultMask result_mask(const QImage& selection, int band, double edge, int deep, bool selection_only, bool whole) {
  if (whole && edge <= 0.0 && deep == 0) {
    return {};
  }
  if (whole || selection_only) {
    return {openai::deep_blend_coverage(openai::inward_edge_coverage(selection, band, edge), deep)};
  }
  auto coverage = openai::edge_coverage(selection, band, edge);
  const double feather = openai::edge_feather(band, edge);
  if (deep != 0) {
    return {openai::deep_blend_coverage(openai::feather_coverage(coverage, feather), deep)};
  }
  return {std::move(coverage), feather};
}

// Persisted settings keys (never renamed).
constexpr char kModelKey[] = "openAiImages/model";
constexpr char kSizeKey[] = "openAiImages/size";
constexpr char kQualityKey[] = "openAiImages/quality";
constexpr char kBackgroundKey[] = "openAiImages/background";
constexpr char kCountKey[] = "openAiImages/count";
constexpr char kTargetKey[] = "openAiImages/target";
constexpr char kAnimateColorsKey[] = "openAiImages/animateColors";
constexpr char kEdgeBlendKey[] = "openAiImages/edgeBlend";
constexpr int kEdgeBlendDefault = 80;  // percent (Seth, 2026-11-06)
constexpr char kExpandBlendKey[] = "openAiImages/expandBlend";
constexpr int kExpandBlendDefault = 25;  // percent: the probe's best seam (docs/openai-images-tabs.md#expand)

// Size tokens stored in kSizeKey.
constexpr char kSizeCanvas[] = "canvas";
constexpr char kSizeAuto[] = "auto";

constexpr int kDialogFloorHeight = 480;  // the shortest the dialog gets (Seth, 2026-11-06)
constexpr int kReferenceIconSize = 48;
constexpr int kReferenceListHeight = kReferenceIconSize + 64;
constexpr int kReferenceLabelRole = Qt::UserRole + 1;  // the reference's name, without its number

// Keep the two default dealer cards and their existing pricing separate from the model picker.
constexpr const char* kModelIds[] = {"gpt-image-2.6-sunburst", "gpt-image-2.6-flare"};

// The prompt fields are five lines tall; longer text scrolls (Seth, 2026-11-06: half the
// height they had when they stretched, then shorter again so the dialog stays below the
// main window's minimum height).
constexpr int kPromptLines = 5;
constexpr int kDescribeLines = 8;  // Describe's read-only box: no reference area on its tab
void size_prompt_edit(QPlainTextEdit& edit, int lines = kPromptLines) {
  const int frame = 2 * edit.frameWidth();
  const int margins = static_cast<int>(std::ceil(2.0 * edit.document()->documentMargin()));
  edit.setFixedHeight(edit.fontMetrics().lineSpacing() * lines + frame + margins);
  edit.setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
}

// The reference list: image files or image data dropped from outside (a file manager, a
// browser) are added like Paste adds them; while empty it says it takes drops.
class ReferenceList final : public QListWidget {
 public:
  ReferenceList(QWidget* parent, bool compact, std::function<void(const QMimeData*)> dropped)
      : QListWidget(parent), compact_(compact), dropped_(std::move(dropped)) {
    setAcceptDrops(true);
    setDragDropMode(QAbstractItemView::DropOnly);
  }

  void fit_row() {
    if (!compact_) setFixedHeight(kReferenceListHeight);
    else setFixedHeight(count() == 0 ? fontMetrics().height() + 12 : kReferenceIconSize + fontMetrics().height() + 24);
  }

 protected:
  void dragEnterEvent(QDragEnterEvent* event) override { accept_if_reference(event); }
  void dragMoveEvent(QDragMoveEvent* event) override { accept_if_reference(event); }
  void dropEvent(QDropEvent* event) override {
    if (!mime_offers_reference(event->mimeData())) {
      event->ignore();
      return;
    }
    event->setDropAction(Qt::CopyAction);
    event->accept();
    dropped_(event->mimeData());
  }
  [[nodiscard]] Qt::DropActions supportedDropActions() const override { return Qt::CopyAction; }
  // One row of thumbnails with their numbers. The theme's list rule sets a minimum height when
  // it polishes the widget, which would let the layout squeeze the row: the fixed height goes
  // back on after each polish or style change.
  bool event(QEvent* event) override {
    const bool handled = QListWidget::event(event);
    if (event->type() == QEvent::Polish || event->type() == QEvent::StyleChange) {
      fit_row();
    }
    return handled;
  }
  void paintEvent(QPaintEvent* event) override {
    QListWidget::paintEvent(event);
    if (count() > 0) {
      return;
    }
    QPainter painter(viewport());
    painter.setPen(theme().text_secondary);
    painter.drawText(viewport()->rect().adjusted(8, 4, -8, -4), Qt::AlignCenter | Qt::TextWordWrap,
                     compact_ ? QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Drop reference images here")
                              : QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Drop image files here, or use Add or Paste"));
  }

 private:
  static void accept_if_reference(QDragMoveEvent* event) {
    if (mime_offers_reference(event->mimeData())) {
      event->setDropAction(Qt::CopyAction);
      event->accept();
    } else {
      event->ignore();
    }
  }
  bool compact_;
  std::function<void(const QMimeData*)> dropped_;
};

// Refit after Qt has measured wrapped model status text and reference tiles.
void fit_dealer_board(QDialog* board) {
  // After opening, use the same screen-bounded sizing as a seat change.
  // Wait for the reference tray and receipt to publish their new size hints.
  if (auto* refit = board->findChild<QTimer*>("dealerHeightRefit", Qt::FindDirectChildrenOnly)) {
    refit->start(0);
    return;
  }
  const int width = std::max(board->width(),board->minimumWidth());
  const auto* layout = board->layout();
  const int height = layout->hasHeightForWidth() ? layout->totalHeightForWidth(width) : board->sizeHint().height();
  board->resize(width, std::max(height, board->minimumSizeHint().height()));
}

QString panel_text(const char* en, const char* zh);
static constexpr auto uploadedPortraitsKey = "imageServices/uploadedPortraits";
static bool deleteUploadedPortrait(QWidget* owner, const QString& value) {
    if (!value.startsWith("portrait-png:")) return false;
    QMessageBox confirm(QMessageBox::Question, panel_text("Delete avatar", "删除头像"),
                        panel_text("Delete this avatar? Accounts using it will revert to their defaults. The original file is kept.",
                                   "删除这个头像？使用它的账户将恢复默认头像，原图会保留。"),
                        QMessageBox::Cancel,owner);
    confirm.setIconPixmap(model_portrait(value).pixmap(56,56));
    auto* remove = confirm.addButton(panel_text("Delete avatar", "删除头像"), QMessageBox::DestructiveRole);
    confirm.setDefaultButton(QMessageBox::Cancel);
    confirm.exec();
    if (confirm.clickedButton()!=remove) return false;
    auto settings = app_settings();
    auto uploads = settings.value(uploadedPortraitsKey).toStringList();
    uploads.removeAll(value);
    settings.setValue(uploadedPortraitsKey, uploads);
    for (const auto& key : settings.allKeys()) {
      if (key.startsWith("imageAccounts/") && key.endsWith("/portraitOverride") &&
          settings.value(key).toString() == value) settings.remove(key);
    }
    settings.sync();
    if (settings.status()==QSettings::NoError) return true;
    QMessageBox::warning(owner, panel_text("Delete avatar","删除头像"),
                         panel_text("Could not save avatar settings.","头像设置保存失败。"));
    return false;
}

static void addPortraitDeletion(QMenu* menu, const QString& key) {
  const auto value=app_settings().value(key).toString();
  if (!value.startsWith("portrait-png:")) return;
  auto* action=menu->addAction(model_portrait(value),panel_text("Delete current avatar…","删除当前头像…"));
  action->setProperty("deletePortrait",value);
}

class PortraitLibraryMenu final : public QMenu {
 public:
  explicit PortraitLibraryMenu(QMenu* parent, std::function<void()> changed)
      : QMenu(parent), changed_(std::move(changed)) { parent->addMenu(this); }
 protected:
  void mousePressEvent(QMouseEvent* event) override {
    if (event->button() == Qt::RightButton) { event->accept(); return; }
    QMenu::mousePressEvent(event);
  }
  void mouseReleaseEvent(QMouseEvent* event) override {
    if (event->button() != Qt::RightButton) { QMenu::mouseReleaseEvent(event); return; }
    event->accept();
    const auto* item = actionAt(event->pos());
    if (!item) return;
    const auto value = item->data().toString();
    if (!value.startsWith("portrait-png:")) return;
    if (!deleteUploadedPortrait(this,value)) return;
    auto changed = changed_;
    auto* parent = parentWidget();
    close();
    parent->close();
    changed();
  }
 private:
  std::function<void()> changed_;
};

static void fillPortraitLibrary(QMenu* menu) {
  menu->clear();
  for (const auto* id : {"seed","openai","qwen","grok","gemini","hunyuan","claude","kimi","glm","minimax","baidu","deepseek","mimo","flux"}) {
    const QString value = QStringLiteral("appicon-")+QString::fromLatin1(id);
    menu->addAction(model_portrait(value),value=="appicon-seed" ? panel_text("Doubao","豆包") : QString::fromLatin1(id))->setData(value);
  }
  const auto uploads = app_settings().value(uploadedPortraitsKey).toStringList();
  if (!uploads.isEmpty()) menu->addSeparator();
  int n=0;
  for (const auto& value:uploads)
    menu->addAction(model_portrait(value),panel_text("Uploaded %1","已上传 %1").arg(++n))->setData(value);
  if (n) {
    auto* erase = menu->addMenu(panel_text("Delete uploaded avatar…","删除已上传头像…"));
    int i=0;
    for (const auto& value:uploads)
      erase->addAction(model_portrait(value),panel_text("Uploaded %1","已上传 %1").arg(++i))->setProperty("deletePortrait",value);
  }
  for (auto* action : menu->actions()) action->setIconVisibleInMenu(true);
  menu->setStyleSheet("QMenu::icon {left:9px;width:26px;height:26px;} QMenu::item {min-height:30px;}");
}

class PortraitCropPreview final : public QWidget {
 public:
  QImage image;
  QPointF center;
  QPointF last;
  int side=1;
  QRect crop() const {
    return {qBound(0,qRound(center.x()-side*0.5),image.width()-side),
            qBound(0,qRound(center.y()-side*0.5),image.height()-side),side,side};
  }
  void refresh() {
    center=QRectF(crop()).center();
    update();
  }
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addEllipse(QRectF(rect()));
    painter.setClipPath(clip);
    painter.drawImage(rect(),image,crop());
  }
  void mousePressEvent(QMouseEvent* event) override { last=event->position(); }
  void mouseMoveEvent(QMouseEvent* event) override {
    center-=(event->position()-last)*(double(side)/width());
    last=event->position();
    refresh();
  }
};

static QString chooseAccountPortrait(QWidget* parent) {
  const auto path = QFileDialog::getOpenFileName(parent,panel_text("Upload portrait","上传头像"),{}, "Images (*.png *.jpg *.jpeg *.webp)");
  if (path.isEmpty()) return {};
  QImageReader reader(path);
  reader.setAutoTransform(true);
  const auto size = reader.size();
  if (!size.isEmpty() && qint64(size.width()) * size.height() <= 64000000) {
    const auto img = reader.read();
    const auto side = qMin(img.width(),img.height());
    if (side>0) {
      QDialog dialog(parent);
      dialog.setWindowTitle(panel_text("Crop portrait","裁切头像"));
      QVBoxLayout layout(&dialog);
      layout.addWidget(new QLabel(panel_text("Drag to reposition · Slide to zoom","拖动调整位置，滑动缩放"),&dialog));
      PortraitCropPreview preview;
      preview.setFixedSize(224,224);
      preview.setCursor(Qt::OpenHandCursor);
      preview.image=img;
      preview.side=side;
      preview.center=QRectF(img.rect()).center();
      layout.addWidget(&preview,0,Qt::AlignCenter);
      QSlider zoom(Qt::Horizontal);
      zoom.setRange(100,500);
      layout.addWidget(&zoom);
      QObject::connect(&zoom,&QSlider::valueChanged,&dialog,[&](int v){
        preview.side=qMax(1,qRound(side*100.0/v));
        preview.refresh();
      });
      QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel|QDialogButtonBox::Reset);
      layout.addWidget(&buttons);
      QObject::connect(buttons.button(QDialogButtonBox::Reset),&QPushButton::clicked,&dialog,[&]{
        zoom.setValue(100);
        preview.center=QRectF(img.rect()).center();
        preview.refresh();
      });
      QObject::connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
      QObject::connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
      if (dialog.exec()!=QDialog::Accepted) return {};
      QByteArray bytes;
      QBuffer out(&bytes);
      out.open(QIODevice::WriteOnly);
      if (img.copy(preview.crop()).scaled(192,192,Qt::KeepAspectRatio,Qt::SmoothTransformation).save(&out,"PNG")) {
        const auto portrait="portrait-png:"+QString::fromLatin1(bytes.toBase64());
        auto uploads=app_settings().value(uploadedPortraitsKey).toStringList();
        uploads.removeAll(portrait);
        uploads.prepend(portrait);
        app_settings().setValue(uploadedPortraitsKey,uploads);
        return portrait;
      }
    }
  }
  QMessageBox::warning(parent,panel_text("Portrait","头像"),panel_text("Image too large or unreadable.","图片过大或无法读取。"));
  return {};
}

QString expansion_label_text(QSize bounds, int mode) {
  const QSize grow = openai::selection_expansion_pixels(bounds, mode);
  return panel_text("Each side: %1 px horizontally, %2 px vertically", "左右各 %1 px，上下各 %2 px").arg(grow.width()).arg(grow.height());
}


class DealerDeckScroll final : public QScrollArea {
 public:
  using QScrollArea::QScrollArea;
  // The preview height depends on its width. Reserve the scrollbar even when
  // hidden so crossing the scroll threshold cannot resize the preview again.
  int stableDeckWidth() const {
    return contentsRect().width() - style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, this);
  }
  std::function<void(int)> widthChanged;
 protected:
  void resizeEvent(QResizeEvent* event) override {
    QScrollArea::resizeEvent(event);
    if (widthChanged && event->size().width() != event->oldSize().width())
      widthChanged(stableDeckWidth());
  }
};

QString dealer_card_text(const char* en, const char* zh) {
  const auto translated = QCoreApplication::translate("DealerCards", en);
  return translated != QString::fromUtf8(en) ? translated : panel_text(en, zh);
}

QString dealer_card_title() {
  return dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Card artwork"), "卡牌图片");
}

bool confirm_dealer_art(QWidget* parent, const QString& text, const QString& button, const QImage& preview = {}) {
  QMessageBox box(QMessageBox::Warning, dealer_card_title(), text, QMessageBox::Cancel, parent);
  box.setTextFormat(Qt::PlainText);
  if (!preview.isNull()) box.setIconPixmap(QPixmap::fromImage(preview.scaled(144, 196, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
  auto* proceed = box.addButton(button, QMessageBox::AcceptRole);
  box.setDefaultButton(QMessageBox::Cancel);
  box.exec();
  return box.clickedButton() == proceed;
}

constexpr auto dealer_theme_folder_key = "imageServices/dealerCardThemeFolder";

QString dealer_app_data() {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

bool confirm_local_dealer_art(QWidget* parent) {
  return confirm_dealer_art(parent, dealer_card_text(
      QT_TRANSLATE_NOOP("DealerCards", "Only use images or packs you own or have permission to use. The selected card stays on this device."),
      "只可使用您拥有权利或已获授权的图片或素材包。选中的卡牌仅保存在本机。"),
      dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Continue to file selection"), "继续选择"));
}

void warn_invalid_dealer_pack(QWidget* parent) {
  QMessageBox::warning(parent, dealer_card_title(), dealer_card_text(
      QT_TRANSLATE_NOOP("DealerCards", "The artwork pack is unreadable, unsafe, or exceeds the size limits."),
      "素材包无法读取、不安全或超出大小限制。"));
}

std::shared_ptr<dealer_card::CardPack> load_dealer_pack(const QString& source, bool directory) {
  if (source.isEmpty() || !network_link_path_allowed(source, {}, nullptr) || !QFileInfo::exists(source)) return {};
  try {
    if (directory) return std::make_shared<dealer_card::CardPack>(source);
    return std::make_shared<dealer_card::CardPack>(dealer_card::read_local_payload(source, dealer_card::max_pack_bytes));
  } catch (const std::runtime_error&) {
    return {};
  }
}

QImage pick_dealer_art(QWidget* parent, dealer_card::CardPack& pack, const QStringList& paths,
                       const QString& noteText, const QString& buttonText) {
  if (paths.isEmpty()) return {};
  QImage selected;
  QDialog picker(parent);
  picker.setObjectName("dealerCardArtworkPreview");
  picker.setWindowTitle(dealer_card_title());
  picker.resize(720, 420);
  auto* layout = new QVBoxLayout(&picker);
  auto* note = new QLabel(noteText, &picker);
  note->setTextFormat(Qt::PlainText);
  note->setWordWrap(true);
  layout->addWidget(note);
  auto* row = new QHBoxLayout;
  auto* list = new QListWidget(&picker);
  list->setObjectName("dealerPackPaths");
  for (const auto& path : paths) {
    auto* item = new QListWidgetItem(path, list);
    item->setToolTip(path);  // Pack paths cannot contain markup delimiters.
  }
  row->addWidget(list, 1);
  auto* preview = new QLabel(&picker);
  preview->setTextFormat(Qt::PlainText);
  preview->setFixedSize(192, 268);
  preview->setWordWrap(true);
  preview->setAlignment(Qt::AlignCenter);
  row->addWidget(preview);
  layout->addLayout(row, 1);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &picker);
  auto* apply = buttons->addButton(buttonText, QDialogButtonBox::AcceptRole);
  buttons->button(QDialogButtonBox::Cancel)->setDefault(true);
  apply->setAutoDefault(false);
  apply->setEnabled(false);
  layout->addWidget(buttons);
  QObject::connect(list, &QListWidget::currentRowChanged, &picker, [&](int index) {
    selected = index >= 0 ? pack.preview(paths.at(index)) : QImage();
    apply->setEnabled(!selected.isNull());
    if (selected.isNull()) {
      preview->setText(dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "This image could not be previewed."), "无法预览此图片。"));
    } else {
      preview->setPixmap(QPixmap::fromImage(selected.scaled(preview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }
  });
  QObject::connect(buttons, &QDialogButtonBox::rejected, &picker, &QDialog::reject);
  QObject::connect(apply, &QPushButton::clicked, &picker, &QDialog::accept);
  list->setCurrentRow(0);
  if (picker.exec() == QDialog::Accepted) return selected;
  return {};
}

bool preview_dealer_library(QWidget* parent, dealer_card::CardPack& pack, bool directory) {
  const auto sourceNote = directory ? dealer_card_text(QT_TRANSLATE_NOOP("DealerCards",
      "Preview the folder before adding it. The files will be read from this folder, not copied."),
      "添加文件夹前请先预览。程序会从此文件夹读取，不会复制这些文件。") : dealer_card_text(QT_TRANSLATE_NOOP("DealerCards",
      "Preview the pack before installing it. Installing replaces any previously installed card ZIP on this device."),
      "安装素材包前请先预览。安装后将替换本机之前安装的卡牌 ZIP。");
  const auto applyNote = dealer_card_text(QT_TRANSLATE_NOOP("DealerCards",
      "No cards change when you add a pack. Right-click a card and choose Replace card face to apply artwork to it."),
      "添加素材包不会更换卡牌。右键单击卡牌并选择替换卡面，即可应用图片。");
  const auto button = directory ? dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Use this folder"), "使用此文件夹")
                                : dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Install ZIP"), "安装 ZIP");
  return !pick_dealer_art(parent, pack, pack.all_paths(), sourceNote + QStringLiteral("\n\n") + applyNote, button).isNull();
}

bool save_dealer_library(QWidget* parent, const QByteArray& bytes) {
  if (dealer_card::save_library(dealer_card::library_path(dealer_app_data()), bytes)) return true;
  QMessageBox::warning(parent, dealer_card_title(), dealer_card_text(
      QT_TRANSLATE_NOOP("DealerCards", "Could not save the supplemental pack on this device."), "无法在本机保存补充素材包。"));
  return false;
}

void import_dealer_library(QWidget* parent, bool directory) {
  if (!confirm_local_dealer_art(parent)) return;
  const auto source = directory ? QFileDialog::getExistingDirectory(parent, dealer_card_title())
      : QFileDialog::getOpenFileName(parent, dealer_card_title(), {},
            dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "ZIP artwork packs"), "ZIP 素材包") + QStringLiteral(" (*.zip)"));
  if (source.isEmpty()) return;
  if (directory) {
    const auto pack = load_dealer_pack(source, true);
    if (!pack || pack->all_paths().isEmpty()) { warn_invalid_dealer_pack(parent); return; }
    if (preview_dealer_library(parent, *pack, true)) app_settings().setValue(dealer_theme_folder_key, source);
    return;
  }
  if (!network_link_path_allowed(source, {}, nullptr)) { warn_invalid_dealer_pack(parent); return; }
  const auto bytes = dealer_card::read_local_payload(source, dealer_card::max_pack_bytes);
  try {
    dealer_card::CardPack pack(bytes);
    if (pack.verify_zip_cards()) {
      if (preview_dealer_library(parent, pack, false)) save_dealer_library(parent, bytes);
      return;
    }
  } catch (const std::runtime_error&) {
    // Invalid directory or corrupt entries.
  }
  warn_invalid_dealer_pack(parent);
}

class DealerCheckBox final : public QCheckBox {
 public:
  QColor accent;
  QSize sizeHint() const override { return {18,22}; }
 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF box(2,height()/2.-7,14,14);
    p.setPen(QPen(accent,1.5));
    p.setBrush(isChecked()?QBrush(accent):Qt::NoBrush);
    p.drawRoundedRect(box,2,2);
    if (isChecked()) {
      p.setPen(QPen(accent.lightnessF()>.55 ? Qt::black : Qt::white,1.6)); // color-literal-ok: contrast against the individual card artwork accent
      p.drawPolyline(QPolygonF{box.center()+QPointF(-4,0),box.center()+QPointF(-1,3),box.center()+QPointF(5,-4)});
    }
  }
  bool hitButton(const QPoint& position) const override { return rect().contains(position); }
};

class DealerVersionButton final : public QPushButton {
 public:
  using QPushButton::QPushButton;
  QColor accent;
  QSize sizeHint() const override {
    return {fontMetrics().horizontalAdvance(text()) + 22, fontMetrics().height() + 8};
  }
 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QString shown = fontMetrics().elidedText(text(), Qt::ElideRight, std::max(0,width()-20));
    p.setPen(isEnabled() ? theme().text_primary : theme().text_secondary);
    p.drawText(rect(), Qt::AlignVCenter | Qt::AlignLeft, shown);
    const qreal x = fontMetrics().horizontalAdvance(shown) + 6, y = height()/2.0;
    p.setPen(QPen(accent,1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.drawPolyline(QPolygonF{QPointF(x,y-2),QPointF(x+4,y+2),QPointF(x+8,y-2)});
  }
};

// Use child geometry directly: native button layout margins vary with the style.
class DealerModelRow final : public QWidget {
 public:
  DealerModelRow(QWidget* parent) : QWidget(parent), check(new DealerCheckBox), version(new DealerVersionButton) {
    check->setParent(this);
    version->setParent(this);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  }
  QSize sizeHint() const override {
    return {check->sizeHint().width()+6+version->sizeHint().width(),
            std::max(check->sizeHint().height(),version->sizeHint().height())};
  }
  DealerCheckBox* check;
  DealerVersionButton* version;
 protected:
  void resizeEvent(QResizeEvent*) override {
    const int side = check->sizeHint().width();
    check->setGeometry(0,0,side,height());
    version->setGeometry(side+6,0,std::max(0,width()-side-6),height());
  }
};

static QRect dealerCardBody(const QWidget& card) {
  const int x = qRound(card.width() * .075);
  const int y = qRound(card.height() * .075);
  return card.rect().adjusted(x, y, -x, -y);
}

class DealerOutline final : public QWidget {
 public:
  DealerOutline(QWidget* parent, QPixmap artwork, const QString& id) : QWidget(parent), artwork_(std::move(artwork)), id_(id) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setAutoFillBackground(false);
  }

 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    if (id_ == "relay") {
      painter.drawPixmap(dealerCardBody(*this), artwork_, artwork_.rect());
      return;
    }
    // Coordinates of the left/right and top/bottom rail centres in the 1060 × 1484 masters.
    static const QHash<QString,QRectF> rails{
      {"openai",{65,162,930,1256}}, {"seed",{67,68,920,1255}}, {"gemini",{56,64,948,1351}},
      {"grok",{86,65,888,1355}}, {"qwen",{110,148,841,1185}}, {"minimax",{67,80,926,1319}},
      {"hunyuan",{59,59,942,1365}}, {"flux",{77,79,904,1333}}, {"deepseek",{68,94,922,1296}}};
    const auto rail=rails.value(id_,QRectF(60,70,940,1340));
    const QRectF base=dealerCardBody(*this);
    const qreal unit = std::min({width()/1300., (base.left()-1)/rail.left(),
        (width()-base.right()-1)/(1060-rail.right()), (base.top()-1)/rail.top(),
        (height()-base.bottom()-1)/(1484-rail.bottom())});
    const std::array<qreal,6> xs{0,300,410,650,760,1060}, ys{0,470,570,840,940,1484};
    const auto axis=[unit](const auto& src,qreal first,qreal length,qreal at,qreal span){
      auto result=src;
      for(int i=0;i<6;++i) result[i]=at+(src[i]-first)*unit+(i<2?0.:i<4?.5:1.)*(span-length*unit);
      return result;
    };
    const auto dx=axis(xs,rail.x(),rail.width(),base.x(),base.width());
    const auto dy=axis(ys,rail.y(),rail.height(),base.y(),base.height());
    for(int j=0;j<5;++j) for(int i=0;i<5;++i) {
      if(i>0 && i<4 && j>0 && j<4) continue;
      painter.drawPixmap(QRectF(dx[i],dy[j],dx[i+1]-dx[i],dy[j+1]-dy[j]),artwork_,
                         QRectF(xs[i]*artwork_.width()/1060.,ys[j]*artwork_.height()/1484.,(xs[i+1]-xs[i])*artwork_.width()/1060.,(ys[j+1]-ys[j])*artwork_.height()/1484.));
    }
  }

 private:
  QPixmap artwork_;
  QString id_;
};

// Match the physical card stock across illustrations. Transparent PNG padding
// (including isolated almost-invisible pixels) is not part of the printed edge.
static QPixmap normalizeDealerBack(const QPixmap& artwork) {
  if (artwork.isNull()) return {};
  const QImage image = artwork.toImage().convertToFormat(QImage::Format_ARGB32);
  int left=image.width(), top=image.height(), right=-1, bottom=-1;
  for (int y=0; y<image.height(); ++y) {
    const auto* row=reinterpret_cast<const QRgb*>(image.constScanLine(y));
    for (int x=0; x<image.width(); ++x) if (qAlpha(row[x])>=128) {
      left=std::min(left,x); right=std::max(right,x);
      top=std::min(top,y); bottom=std::max(bottom,y);
    }
  }
  if (right<left || bottom<top) return artwork;
  const QRect bounds(QPoint(left,top),QPoint(right,bottom));
  QPixmap stock(1000,1400);
  stock.fill(Qt::transparent);
  QPainter painter(&stock);
  painter.setRenderHint(QPainter::SmoothPixmapTransform);
  const qreal scale=std::min(qreal(stock.width())/bounds.width(),qreal(stock.height())/bounds.height());
  // The central portrait scales uniformly. Only the outer border absorbs
  // differences between the aspect ratios of the individual printed cards.
  const auto cuts=[](qreal extent, qreal centerExtent) {
    return std::array<qreal,4>{0.,(extent-centerExtent)/2,(extent+centerExtent)/2,extent};
  };
  const auto sx=cuts(bounds.width(),bounds.width()*.8), sy=cuts(bounds.height(),bounds.height()*.8);
  const auto dx=cuts(stock.width(),bounds.width()*.8*scale), dy=cuts(stock.height(),bounds.height()*.8*scale);
  for (int y=0;y<3;++y) for (int x=0;x<3;++x)
    painter.drawImage(QRectF(dx[x],dy[y],dx[x+1]-dx[x],dy[y+1]-dy[y]),
                      image,QRectF(left+sx[x],top+sy[y],sx[x+1]-sx[x],sy[y+1]-sy[y]));
  painter.end();
  return stock;
}

struct DealerTone { QColor night, paper, jewel; };
DealerTone dealerTone(const QString& brand) {
  static const QHash<QString,DealerTone> tones{
    {"openai",{QColor("#172B34"),QColor("#EDF7F8"),QColor("#8EDCE1")}},
    {"seed",{QColor("#371D2A"),QColor("#FFF2EE"),QColor("#FFB28D")}},
    {"gemini",{QColor("#251A40"),QColor("#F6F1FF"),QColor("#C9ABFF")}},
    {"deepseek",{QColor("#122446"),QColor("#EDF4FF"),QColor("#95BBFF")}},
    {"grok",{QColor("#33232B"),QColor("#FFF4EA"),QColor("#F7C28F")}},
    {"claude",{QColor("#382421"),QColor("#FFF2E9"),QColor("#FFAF8F")}},
    {"qwen",{QColor("#181B38"),QColor("#F1F2FF"),QColor("#ACB6FF")}},
    {"hunyuan",{QColor("#102E40"),QColor("#E8F8FF"),QColor("#8BDAFA")}},
    {"flux",{QColor("#102F2C"),QColor("#EBFAF3"),QColor("#79E3BD")}},
    {"glm",{QColor("#242437"),QColor("#F5F5FC"),QColor("#C1BCEB")}},
    {"kimi",{QColor("#20203A"),QColor("#F1F1FC"),QColor("#ACB0FF")}},
    {"mimo",{QColor("#352619"),QColor("#FFF6E6"),QColor("#FFC26D")}},
    {"minimax",{QColor("#39211F"),QColor("#FFF1EC"),QColor("#FFAB89")}},
    {"baidu",{QColor("#182849"),QColor("#EFF4FF"),QColor("#A1BCFF")}},
    {"relay",{QColor("#112F40"),QColor("#E2F4FA"),QColor("#79DCDF")}},
  };
  return tones.value(brand,tones.value("relay"));
}

QString dealerJuniorLabel(QString key) {
  if (key=="openai") return "OpenAI";
  if (key=="seed") return panel_text("doubao","豆包");
  if (key=="original-seed") return panel_text("Doubao · Original","Seed/豆包");
  if (key=="hunyuan") return panel_text("Hunyuan","腾讯混元");
  if (key=="qwen") return panel_text("Qwen","千问");
  if (key=="grok") return "Grok";
  if (key=="minimax") return "MiniMax";
  if (key=="flux") return "FLUX";
  if (key=="gemini") return "Gemini";
  if (key=="relay") return panel_text("Custom","自定义");
  return {};
}

class DealerCover final : public QWidget {
 public:
  using QWidget::QWidget;

  QPixmap back;
  QPixmap front;
  qreal progress = 0;
  bool turning = false;
  bool showingFace = false;
  bool fitBack = false;

 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter.fillRect(rect(), theme().panel_bg);
    const bool secondHalf = progress >= .5;
    const auto& image = turning && (secondHalf == showingFace) ? front : back;
    const qreal factor = turning ? std::abs(std::cos(progress * std::numbers::pi)) : 1;
    const bool backImage = &image == &back;
    QRectF target(rect());
    painter.translate(target.center().x(), 0);
    painter.scale(factor, 1);
    painter.translate(-target.center().x(), 0);
    if (backImage) {
      target = dealerCardBody(*this);
      QPainterPath silhouette;
      silhouette.addRoundedRect(target, 8, 8);
      painter.setClipPath(silhouette);
      if (fitBack && !image.isNull()) {
        const QSizeF fit = QSizeF(image.size()).scaled(target.size(), Qt::KeepAspectRatio);
        const auto center = target.center();
        target.setSize(fit);
        target.moveCenter(center);
      }
    }
    painter.drawPixmap(target, image, image.rect());
    if (backImage && !fitBack) {
      const auto accent = property("juniorAccent").value<QColor>();
      painter.setPen(QPen(accent,1.25));
      painter.setBrush(Qt::NoBrush);
      painter.drawRoundedRect(target.adjusted(0.75,0.75,-0.75,-0.75),8,8);
    }
  }
};

class DealerModelCard final : public QFrame {
 public:
  using QFrame::QFrame;
  QCheckBox* choice = nullptr;
  std::function<void(DealerModelCard*)> moveSeat;

  QFrame* createFace() {
    surface_ = new QFrame(this);
    surface_->setObjectName("dealerFace");
    surface_->setAttribute(Qt::WA_TransparentForMouseEvents);
    positionFace();
    return surface_;
  }

  void setArtwork(const QString& identity) {
    const auto brand = model_brand(identity);
    packModelId_ = brand.id ? QString::fromLatin1(brand.id) : QString();
    artworkId_ = packModelId_.isEmpty() ? QStringLiteral("relay") : packModelId_;
    const auto border = load_model_artwork(dealer_card::front_filename(artworkId_));
    if (!border.isNull() && !outline_) {
      outline_ = new DealerOutline(this, border, artworkId_);
      outline_->setGeometry(rect());
      outline_->raise();
      outline_->show();
    }
    if (!cover_) {
      cover_ = new DealerCover(this);
      cover_->setGeometry(rect());
      cover_->installEventFilter(this);
      cover_->setMouseTracking(true);
      cover_->setObjectName("dealerCardBack");
      cover_->setAccessibleName(identity);
      cover_->setToolTip(identity);
      animation_ = new QVariantAnimation(this);
      animation_->setStartValue(0.);
      animation_->setEndValue(1.);
      animation_->setDuration(370);
      connect(animation_, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        cover_->progress = value.toReal();
        cover_->update();
      });
      connect(animation_, &QVariantAnimation::finished, this, [this] {
        cover_->turning = false;
        cover_->front = {};
        cover_->setVisible(!face_ && !cover_->back.isNull());
        cover_->update();
      });
      connect(choice, &QCheckBox::clicked, this, [this]{activated_=true;});
      connect(choice, &QCheckBox::toggled, this, &DealerModelCard::showFace);
      connect(&ThemeManager::instance(), &ThemeManager::color_scheme_changed, cover_, [this] { cover_->update(); });
    }
    refreshArtwork();
    const int top = qRound(height() * .115);
    layout()->setContentsMargins(qRound(width() * (artworkId_=="qwen" ? .15 : .12)), top + 4,
                                qRound(width() * (artworkId_=="qwen" ? .15 : .12)), qRound(height() * .105));
  }

  QString localBackPath() const {
    return dealer_card::custom_path(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation),
                                    property("dealerSeatId").toString());
  }

  QString localCandidatePath() const {
    return dealer_card::candidate_path(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation), artworkId_);
  }

  QString customKey() const {
    return "imageServices/juniorOverrides/" + QFileInfo(localBackPath()).completeBaseName();
  }
  void restoreDefault() {
    if (!dealer_card::restore_custom(localBackPath())) {
      QMessageBox::warning(this, dealer_card_title(), dealer_card_text(
          QT_TRANSLATE_NOOP("DealerCards", "Could not restore the default card."), "无法恢复默认卡牌。"));
      return;
    }
    app_settings().remove(customKey());
    refreshArtwork();
  }

  void chooseLocalCard() {
    if (!confirm_local_dealer_art(this)) return;
    const auto file = QFileDialog::getOpenFileName(this, dealer_card_title(), {},
        dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Images and ZIP packs"), "图片和 ZIP 素材包") +
        QStringLiteral(" (*.png *.jpg *.jpeg *.webp *.bmp *.zip)"));
    if (file.isEmpty()) return;
    if (!network_link_path_allowed(file, {}, nullptr)) { invalidArtwork(); return; }
    if (QFileInfo(file).suffix().compare(QStringLiteral("zip"), Qt::CaseInsensitive) == 0) choosePack(file, false);
    else previewAndApply(dealer_card::read_local(file), QFileInfo(file).fileName());
  }

  void chooseLocalFolder() {
    if (!confirm_local_dealer_art(this)) return;
    const auto folder = QFileDialog::getExistingDirectory(this, dealer_card_title());
    if (!folder.isEmpty()) choosePack(folder, true);
  }

  void populateCardFaceMenu(QMenu& menu) {
    const auto mode = [this,&menu](QString label,QString value) {
      auto* option=menu.addAction(label);
      connect(option,&QAction::triggered,this,[this,value]{
        app_settings().remove(customKey());
        app_settings().setValue(customKey()+"/mode", value);
        refreshArtwork();
      });
    };
    mode(panel_text("Follow API setup","跟随 API 配置"),"auto");
    mode(panel_text("Provider icon","厂商图标"),"icon");
    mode(panel_text("Character","角色卡"),"character");
    if (property("juniorBrand").toString().contains("seed") || property("dealerArk").toBool()) {
      mode(panel_text("Doubao","豆包·豆姐"),"seed");
      mode("Seed","original-seed");
    }
    menu.addSeparator();
    const auto purpleFile = QStringLiteral("original-seed-C-revised.webp");
    if (model_artwork_directory().exists(purpleFile)) {
      const auto name = panel_text("Doubao · Purple & Doll", "豆包 · 紫发与玩偶");
      auto* purple = menu.addAction(name + QChar(0x2026));
      purple->setObjectName("dealerSeedPurpleDoll");
      connect(purple, &QAction::triggered, this, [this, purpleFile, name] {
        previewAndApply(load_model_artwork(purpleFile).toImage(), name);
      });
    }
    auto* juniors = menu.addMenu(panel_text("Junior cards", "幼年卡牌"));
    juniors->setObjectName("dealerJuniorCards");
    const auto dir = model_artwork_directory();
    auto faces = dir.entryList({"*-junior*.webp"}, QDir::Files, QDir::Name);
    for (const auto& name : {QStringLiteral("seed-junior.webp"), QStringLiteral("original-seed-junior.webp")}) {
      if (faces.removeOne(name)) faces.append(name);
    }
    for (const auto& file : faces) {
      if (file.startsWith("front-")) continue;
      const auto name = dealerJuniorLabel(QString(file).replace("-junior", "").chopped(5));
      if (name.isEmpty()) continue;
      auto* action = juniors->addAction(name);
      connect(action, &QAction::triggered, this, [this, file, name] {
        previewAndApply(load_model_artwork(file).toImage(), name);
      });
    }
    if (!app_settings().value(customKey()).toBool() && QFileInfo::exists(localBackPath())) {
      auto* prior = menu.addAction(panel_text("Use previous card", "使用之前的卡背"));
      connect(prior, &QAction::triggered, this, [this] {
        app_settings().setValue(customKey(),true);
        refreshArtwork();
      });
    }
    const auto library = load_dealer_pack(dealer_card::library_path(dealer_app_data()), false);
    const auto folderPack = load_dealer_pack(app_settings().value(dealer_theme_folder_key).toString(), true);
    const auto addPack = [this](QMenu& target, const auto& pack, const QString& model, bool directory) {
      if (!pack) return false;
      const auto paths = pack->paths_for(model);
      if (paths.isEmpty()) return false;
      target.addSection(directory ? dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Local folder"), "本地文件夹")
                                  : dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Installed ZIP"), "已安装的 ZIP"));
      for (const auto& path : paths) {
        const auto name = pack->candidate_label(path);
        auto text = name;
        text.replace(u'&', QStringLiteral("&&"));
        auto* action = target.addAction(text + QChar(0x2026));
        action->setToolTip(path);
        action->setObjectName(directory ? "dealerLocalCardCandidate" : "dealerInstalledCardCandidate");
        action->setData(path);
        connect(action, &QAction::triggered, this, [this, pack, path, name] { previewAndApply(pack->preview(path), name); });
      }
      return true;
    };
    if (artworkId_ == "relay") {
      // Keep artwork overrides scoped to the seat, independent of the gateway and model.
      for (const auto& [group, id] : dealer_card::pack_groups) {
        const auto model = QString::fromLatin1(id);
        if (model == artworkId_) continue;
        const auto name = dealerJuniorLabel(model);
        if (name.isEmpty()) continue;
        auto* brand = menu.addMenu(name);
        brand->setObjectName("dealerArtworkBrand_" + model);
        brand->setToolTipsVisible(true);
        auto* original = brand->addAction(name + QChar(0x2026));
        original->setObjectName("dealerBrandDefault");
        connect(original, &QAction::triggered, this, [this, model, name] {
          previewAndApply(normalizeDealerBack(load_model_artwork(model + "-junior.webp")).toImage(), name);
        });
        addPack(*brand, library, model, false);
        addPack(*brand, folderPack, model, true);
      }
    }
    const bool installed = addPack(menu, library, packModelId_, false);
    const bool localFolder = addPack(menu, folderPack, packModelId_, true);
    const auto seedPath = localCandidatePath();
    const QFileInfo seedFile(seedPath);
    const bool localSeed = !seedPath.isEmpty() && !seedFile.isSymLink() && seedFile.isFile();
    if (localSeed) {
      menu.addSection(dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Local candidate"), "本机候选"));
      const auto name = dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "08 Seed · Original C Revised (local only)"),
                                         "08 豆包 · 原设 C 修订（仅本机）");
      auto* action = menu.addAction(name + QChar(0x2026));
      action->setObjectName("dealerUseLocalSeedCandidate");
      connect(action, &QAction::triggered, this, [this, seedPath, name] {
        previewAndApply(dealer_card::read_local(seedPath), name);
      });
    }
    if (artworkId_ != "relay" && !installed && !localFolder && !localSeed) {
      menu.addAction(dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "No matching artwork. Add a pack in Card themes."),
                                     "没有匹配卡面。可在卡牌主题中添加素材包。"))->setEnabled(false);
    }
    menu.addSeparator();
    auto* local = menu.addAction(dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Add custom card…"), "添加自定义卡牌…"));
    local->setObjectName("dealerAddCustomCard");
    connect(local, &QAction::triggered, this, &DealerModelCard::chooseLocalCard);
    auto* folder = menu.addAction(dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Choose local artwork folder…"), "选择本地素材文件夹…"));
    folder->setObjectName("dealerChooseLocalArtworkFolder");
    connect(folder, &QAction::triggered, this, &DealerModelCard::chooseLocalFolder);
    auto* restore = menu.addAction(panel_text("Use default junior card", "恢复默认幼年卡牌"));
    restore->setObjectName("dealerRestoreDefaultCard");
    const auto backPath = localBackPath();
    restore->setEnabled(!backPath.isEmpty() && QFileInfo::exists(backPath));
    connect(restore, &QAction::triggered, this, &DealerModelCard::restoreDefault);
  }

  QPixmap dispatchArt() const { return cover_ ? cover_->back : QPixmap(); }
  bool hasOrnament() const { return outline_ != nullptr; }

  void applyPanelFace(bool front) { showFace(front); }

  void demonstrateFace(bool front) {
    if (!activated_) showFace(front);
  }

  void watchCardSurface() {
    setAcceptDrops(true);
    for (auto* child : findChildren<QWidget*>()) {
      if (!isControl(child)) child->installEventFilter(this);
    }
  }

 protected:
  void resizeEvent(QResizeEvent* event) override {
    positionFace();
    if (outline_) outline_->setGeometry(rect());
    if (cover_) cover_->setGeometry(rect());
    QFrame::resizeEvent(event);
  }
  bool eventFilter(QObject* watched, QEvent* event) override {
    if (event->type() == QEvent::MouseMove && startReorder(static_cast<QMouseEvent*>(event))) return true;
    if ((event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonRelease) &&
        handleClick(static_cast<QMouseEvent*>(event))) return true;
    return QFrame::eventFilter(watched, event);
  }

  void mousePressEvent(QMouseEvent* event) override {
    if (!handleClick(event)) QFrame::mousePressEvent(event);
  }
  void mouseReleaseEvent(QMouseEvent* event) override {
    if (!handleClick(event)) QFrame::mouseReleaseEvent(event);
  }
  void mouseMoveEvent(QMouseEvent* event) override {
    if (!startReorder(event)) QFrame::mouseMoveEvent(event);
  }
  void dragEnterEvent(QDragEnterEvent* event) override {
    if (validDrag(event)) event->acceptProposedAction();
  }
  void dragMoveEvent(QDragMoveEvent* event) override {
    if (validDrag(event)) event->acceptProposedAction();
  }
  void dropEvent(QDropEvent* event) override {
    if (!validDrag(event)) return;
    moveSeat(static_cast<DealerModelCard*>(event->source()));
    event->acceptProposedAction();
  }

 private:
  void positionFace() {
    if (!surface_) return;
    surface_->setGeometry(dealerCardBody(*this));
    surface_->lower();
  }

  void choosePack(const QString& source, bool directory) {
    const auto pack = load_dealer_pack(source, directory);
    if (!pack) { warn_invalid_dealer_pack(this); return; }
    const auto paths = artworkId_ == "relay" ? pack->all_paths() : pack->paths_for(packModelId_);
    if (paths.isEmpty()) {
      QMessageBox::warning(this, dealer_card_title(), dealer_card_text(
          QT_TRANSLATE_NOOP("DealerCards", "This pack has no artwork for this card’s model."), "此素材包没有当前卡牌模型的图片。"));
      return;
    }
    const auto image = pick_dealer_art(this, *pack, paths, dealer_card_text(
        QT_TRANSLATE_NOOP("DealerCards", "Preview a matching image, then apply it to this card only."), "预览匹配图片后，可仅应用到当前卡牌。"),
        dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Apply card"), "应用卡牌"));
    if (!image.isNull()) applyCard(image);
  }

  void previewAndApply(const QImage& image, const QString& name) {
    if (image.isNull()) { invalidArtwork(); return; }
    if (confirm_dealer_art(this, dealer_card_text(
        QT_TRANSLATE_NOOP("DealerCards", "%1\n\nApply this artwork to this card only. Use it only if you have permission."),
        "%1\n\n仅将此图片应用到当前卡牌。请仅使用已获授权的图片。").arg(name),
        dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Apply card"), "应用卡牌"), image)) applyCard(image);
  }

  void invalidArtwork() {
    QMessageBox::warning(this, dealer_card_title(), dealer_card_text(
        QT_TRANSLATE_NOOP("DealerCards", "Choose a readable PNG, JPEG, WebP or BMP still image (at most 12 MiB, 4096 pixels per side and 12 million pixels)."),
        "请选择可读取的 PNG、JPEG、WebP 或 BMP 静态图片（不超过 12 MiB、每边 4096 像素、总计 1200 万像素）。"));
  }

  void applyCard(const QImage& image) {
    if (image.isNull()) { invalidArtwork(); return; }
    if (!dealer_card::save_custom(localBackPath(), image)) {
      QMessageBox::warning(this, dealer_card_title(), dealer_card_text(
          QT_TRANSLATE_NOOP("DealerCards", "Could not save the card image."), "无法保存卡牌图片。"));
      return;
    }
    app_settings().setValue(customKey(),true);
    refreshArtwork();
  }

 public:
  void refreshArtwork() {
    if (!cover_) return;
    cover_->back = app_settings().value(customKey(),false).toBool()
        ? QPixmap::fromImage(dealer_card::read_local(localBackPath())) : QPixmap();
    cover_->setProperty("juniorAccent", dealerTone(property("juniorBrand").toString()).jewel);
    cover_->setProperty("juniorAsset", QString());
    cover_->fitBack = !cover_->back.isNull();
    if (cover_->back.isNull()) {
      const auto mode=app_settings().value(customKey()+"/mode","auto").toString();
      const auto role=(mode=="seed" || mode=="original-seed") ? mode : property("juniorBrand").toString();
      const auto junior = role + "-junior.webp";
      if(mode=="icon" || (mode=="auto" && !property("dealerConfigured").toBool())) {
        cover_->back=QPixmap(250,350);
        cover_->back.fill(model_brand_accent(artworkId_,artworkId_).darker(180));
        QPainter paint(&cover_->back);
        paint.setRenderHint(QPainter::SmoothPixmapTransform);
        paint.drawPixmap(QRect(76,112,98,98),property("dealerLogo").value<QPixmap>());
        paint.setPen(Qt::white);
        auto labelFont=font();labelFont.setPixelSize(17);labelFont.setBold(true);paint.setFont(labelFont);
        paint.drawText(QRect(8,232,234,52),Qt::AlignCenter,paint.fontMetrics().elidedText(property("dealerLabel").toString(),Qt::ElideRight,226));
      } else {
      cover_->back = load_model_artwork(junior);
      cover_->setProperty("juniorAsset", cover_->back.isNull() ? QString() : junior);
      if (cover_->back.isNull()) cover_->back = normalizeDealerBack(load_model_artwork(dealer_card::default_filename(artworkId_)));
      if (cover_->back.isNull()) {
        // Keep a usable flip side on installs without optional artwork.
        cover_->back = QPixmap(250, 350);
        const auto accent = model_brand_accent(artworkId_, artworkId_);
        cover_->back.fill(accent.darker(240));
        QPainter painter(&cover_->back);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(accent, 2));
        painter.drawRoundedRect(QRect(12, 12, 225, 325), 12, 12);
        painter.drawText(cover_->back.rect(), Qt::AlignCenter, artworkId_.toUpper());
      }
    }
      }
    cover_->setVisible(!face_ || cover_->turning);
    cover_->raise();
    cover_->update();
  }

 private:
  void showFace(bool face) {
    if (!cover_ || cover_->back.isNull() || face == face_) return;
    face_ = face;
    animation_->stop();
    cover_->hide();
    cover_->front = grab();
    cover_->showingFace = face;
    cover_->progress = 0;
    cover_->turning = true;
    cover_->raise();
    cover_->show();
    animation_->start();
  }

  bool isControl(const QWidget* widget) const {
    for (auto* item = widget; item && item != this; item = item->parentWidget()) {
      if (qobject_cast<const QAbstractButton*>(item) || qobject_cast<const QAbstractItemView*>(item))
        return true;
    }
    return false;
  }

  bool validDrag(const QDropEvent* event) const {
    const auto* source = dynamic_cast<const DealerModelCard*>(event->source());
    return moveSeat && source && source != this && source->parentWidget() == parentWidget() &&
           event->mimeData()->hasFormat("application/x-patchy-dealer-seat");
  }

  bool startReorder(QMouseEvent* event) {
    if (!pressing_ || !moveSeat || !(event->buttons() & Qt::LeftButton) || pressedAt_.elapsed() < 360 ||
        (event->globalPosition().toPoint() - pressPoint_).manhattanLength() < QApplication::startDragDistance())
      return false;
    pressing_ = false;
    auto* mime = new QMimeData;
    mime->setData("application/x-patchy-dealer-seat", {});
    QDrag drag(this);
    drag.setMimeData(mime);
    drag.setPixmap(grab().scaled(120, 168, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    drag.setHotSpot(QPoint(60, 40));
    drag.exec(Qt::MoveAction);
    return true;
  }

  bool handleClick(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton || !choice) return false;
    const auto point = mapFromGlobal(event->globalPosition().toPoint());
    const bool blank = rect().contains(point) && !isControl(childAt(point));
    if (event->type() == QEvent::MouseButtonPress) {
      pressing_ = blank;
      if (blank) {
        pressPoint_ = event->globalPosition().toPoint();
        pressedAt_.start();
      }
    } else {
      if (!std::exchange(pressing_, false)) return false;
      if (blank) {
        activated_ = true;
        const bool onFront = face_ || !cover_ || cover_->back.isNull();
        if (choice->isEnabled()) choice->setChecked(!onFront);
        showFace(!onFront);
      }
    }
    if (!blank) return false;
    event->accept();
    return true;
  }

  QElapsedTimer pressedAt_;
  QPoint pressPoint_;
  bool pressing_ = false;
  bool face_ = false;
  bool activated_ = false;
  QString artworkId_;
  QString packModelId_;
  QFrame* surface_ = nullptr;
  DealerOutline* outline_ = nullptr;
  DealerCover* cover_ = nullptr;
  QVariantAnimation* animation_ = nullptr;
};

class DealerResultList final : public QListWidget {
 public:
  using QListWidget::QListWidget;

  void fitResultColumns() {
    if (!count()) return;
    setGridSize({std::max(1, viewport()->width() / count()), viewport()->height()});
  }

 protected:
  void resizeEvent(QResizeEvent* event) override {
    QListWidget::resizeEvent(event);
    fitResultColumns();
  }
};

class DealerPreviewDelegate final : public QStyledItemDelegate {
 public:
  explicit DealerPreviewDelegate(QListWidget* list) : QStyledItemDelegate(list), list_(list) {}

  QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
    const auto grid = list_->gridSize();
    return grid.isEmpty() ? QStyledItemDelegate::sizeHint(option, index) : grid;
  }

  void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
    const auto preview = index.data(Qt::UserRole).value<QPixmap>();
    const auto tile = QRectF(option.rect).adjusted(2, 2, -2, -2);
    if (preview.isNull() || tile.isEmpty()) return;
    const auto size = QSizeF(preview.size()).scaled(tile.size(), Qt::KeepAspectRatioByExpanding);
    const QRectF image(tile.center() - QPointF(size.width()/2, size.height()/2), size);
    painter->save();
    painter->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addRoundedRect(tile, 4, 4);
    painter->setClipPath(clip);
    painter->drawPixmap(image, preview, preview.rect());
    const QRectF number(tile.x() + 2, tile.bottom() - 15, 14, 14);
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(0, 0, 0, 180));  // color-literal-ok: legible index over photo
    painter->drawRoundedRect(number, 2, 2);
    painter->setPen(Qt::white);  // color-literal-ok: index over dark label backing
    painter->drawText(number, Qt::AlignCenter, QString::number(index.row() + 1));
    if (option.state & QStyle::State_Selected || list_->currentIndex() == index) {
      painter->setPen(QPen(theme().accent, 2));
      painter->setBrush(Qt::NoBrush);
      painter->drawRoundedRect(tile.adjusted(1, 1, -1, -1), 4, 4);
    }
    painter->restore();
  }

 private:
  QListWidget* list_;
};

class DealerMainPreview final : public QPushButton {
 public:
  using QPushButton::QPushButton;

  void setPreview(QPixmap preview) {
    preview_ = std::move(preview);
    update();
  }

 protected:
  void paintEvent(QPaintEvent*) override {
    if (preview_.isNull()) return;
    const QRectF tile = QRectF(rect()).adjusted(1, 1, -1, -1);
    const auto size = QSizeF(preview_.size()).scaled(tile.size(), Qt::KeepAspectRatio);
    const QRectF image(QPointF(tile.center().x() - size.width()/2, tile.top()), size);
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addRoundedRect(image, 4, 4);
    painter.setClipPath(clip);
    painter.drawPixmap(image, preview_, preview_.rect());
    if (underMouse() || hasFocus()) {
      painter.setPen(QPen(theme().accent, 2));
      painter.drawRoundedRect(image.adjusted(1, 1, -1, -1), 4, 4);
    }
  }

 private:
  QPixmap preview_;
};

// Each flight repaints only its small moving tile, independently of the network response.
class DealerFlight final : public QWidget {
 public:
  DealerFlight(QWidget* board, const QPixmap& artwork, QColor accent)
      : QWidget(board), image_(artwork.scaled(96,134,Qt::KeepAspectRatio,Qt::SmoothTransformation)), accent_(accent) {
    setObjectName("dealerFlight");
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setFixedSize(108,108);
  }
  qreal progress = 0;
 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    p.translate(rect().center());
    if(progress>.76) {
      const auto arrival=(progress-.76)/.24;
      p.setPen(QPen(accent_,2*(1-arrival)+.5));p.setBrush(Qt::NoBrush);
      p.setOpacity(1-arrival);
      p.drawEllipse(QPointF(),10+28*arrival,10+28*arrival);
    }
    const qreal travel=std::min(1.,progress/.82);
    p.setOpacity(progress>.82?(1-progress)/.18:1);
    p.rotate(-16*(1-travel)+8*std::sin(travel*std::numbers::pi));
    const auto scale=.58+.48*std::sin(travel*std::numbers::pi);
    p.scale(scale,scale);
    const QRectF tile(-22,-31,44,62);
    p.setPen(QPen(accent_,1.4));
    if(!image_.isNull()) p.drawPixmap(tile,image_,image_.rect());
    else {p.setBrush(theme().panel_bg);p.drawRoundedRect(tile,4,4);p.drawText(tile,Qt::AlignCenter,QStringLiteral("♠"));}
  }
 private:
  QPixmap image_;
  QColor accent_;
};

void animate_deal(QDialog* board, QPushButton* submit, const QList<QWidget*>& targets) {
  for(qsizetype i=0;i<targets.size();++i) {
    const QPointer<QWidget> guarded(targets[i]);
    QTimer::singleShot(int(i)*65,board,[board,submit,guarded]{
      if (!guarded || !guarded->isVisible() || !board->isVisible()) return;
      auto* target=static_cast<DealerModelCard*>(guarded.data());
      auto* preview=target->findChild<QLabel*>("dealerPreviewSpace");
      QWidget* landing=preview && preview->isVisible()?static_cast<QWidget*>(preview):target;
      const QPointF start=submit->mapTo(board,submit->rect().center());
      const QPointF end=landing->mapTo(board,landing->rect().center());
      QPainterPath path(start);
      path.cubicTo(start+QPointF(-30,-95),QPointF(end.x(),std::max(24.,end.y()-80)),end);
      auto* tile=new DealerFlight(board,target->dispatchArt(),target->property("dealerBrandAccent").value<QColor>());
      tile->move(start.toPoint()-tile->rect().center());tile->show();tile->raise();
      auto* flight=new QVariantAnimation(tile);
      flight->setStartValue(0.);flight->setEndValue(1.);flight->setDuration(620);
      QObject::connect(flight,&QVariantAnimation::valueChanged,tile,[tile,path](const QVariant& value){
        tile->progress=value.toReal();
        const auto t=std::min(1.,tile->progress/.82);
        tile->move(path.pointAtPercent(QEasingCurve(QEasingCurve::InOutCubic).valueForProgress(t)).toPoint()-tile->rect().center());
        tile->update();
      });
      QObject::connect(flight,&QVariantAnimation::finished,tile,&QObject::deleteLater);
      flight->start();
    });
  }
}

void animate_dealer_return(QWidget* previews) {
  auto* effect = new QGraphicsOpacityEffect(previews);
  previews->setGraphicsEffect(effect);
  auto* fade = new QPropertyAnimation(effect, "opacity", effect);
  fade->setDuration(300);
  fade->setEasingCurve(QEasingCurve::OutCubic);
  fade->setStartValue(.65);
  fade->setEndValue(1.);
  QObject::connect(fade, &QPropertyAnimation::finished, effect, &QObject::deleteLater);
  fade->start();
}

// A small X in each reference thumbnail's top-right corner removes it.
class ReferenceDelegate final : public QStyledItemDelegate {
 public:
  ReferenceDelegate(QObject* parent, std::function<void(int)> remove)
      : QStyledItemDelegate(parent), remove_(std::move(remove)) {}

  QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {104, 54 + 2 * QFontMetrics(qApp->font()).height()}; }

  static QRect close_rect(const QRect& item) { return QRect(item.right() - 17, item.top() + 2, 16, 16); }

  void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
    painter->save();
    const auto tile = option.rect.adjusted(2, 2, -2, -2);
    const QRect photo(tile.x(), tile.y(), tile.width(), tile.height() - 2 * option.fontMetrics.height() - 4);
    painter->setPen(Qt::NoPen);
    painter->setBrush(theme().field_bg);
    painter->drawRoundedRect(photo, 4, 4);
    const auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
    icon.paint(painter, photo.adjusted(3, 3, -3, -3), Qt::AlignCenter);
    const auto name = index.data().toString();
    QTextLayout lines(name, option.font);
    QTextOption wrap;
    wrap.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    lines.setTextOption(wrap);
    lines.beginLayout();
    auto first = lines.createLine();
    if (first.isValid()) {
      first.setLineWidth(tile.width());
      const auto split = first.textLength();
      QRect line(tile.x(), photo.bottom()+3, tile.width(), option.fontMetrics.height());
      painter->setPen(theme().text_primary);
      painter->drawText(line, Qt::AlignCenter, name.left(split));
      line.translate(0,line.height());
      painter->drawText(line, Qt::AlignCenter, option.fontMetrics.elidedText(name.mid(split), Qt::ElideRight, line.width()));
    }
    lines.endLayout();
    painter->restore();
    const auto& palette = theme();
    const auto rect = close_rect(option.rect);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(palette.title_bar_bg);
    painter->drawEllipse(rect);
    QPen pen(palette.text_bright, 1.6);
    pen.setCapStyle(Qt::RoundCap);
    painter->setPen(pen);
    const auto inner = QRectF(rect).adjusted(5, 5, -5, -5);
    painter->drawLine(inner.topLeft(), inner.bottomRight());
    painter->drawLine(inner.topRight(), inner.bottomLeft());
    painter->restore();
  }

  bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option,
                   const QModelIndex& index) override {
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonRelease ||
        event->type() == QEvent::MouseButtonDblClick) {
      const auto* mouse = static_cast<QMouseEvent*>(event);
      if (mouse->button() == Qt::LeftButton && close_rect(option.rect).contains(mouse->position().toPoint())) {
        if (event->type() == QEvent::MouseButtonRelease) {
          remove_(index.row());
        }
        return true;  // the X never selects the item
      }
    }
    return QStyledItemDelegate::editorEvent(event, model, option, index);
  }

  bool helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option,
                 const QModelIndex& index) override {
    if (event->type() == QEvent::ToolTip && close_rect(option.rect).contains(event->pos())) {
      QToolTip::showText(event->globalPos(),
                         QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Remove this reference image"),
                         view);
      return true;
    }
    if (event->type() == QEvent::ToolTip) {
      QToolTip::showText(event->globalPos(), index.data().toString(), view);
      return true;
    }
    return QStyledItemDelegate::helpEvent(event, view, option, index);
  }

 private:
  std::function<void(int)> remove_;
};

// The operation tabs: as tall as the CURRENT page wants, not the tallest one. QTabWidget's
// own size hint counts every page, and at a text size other than 100% dialogs grow to their
// layout's height for width after each layout change (dialog_utils.cpp, GitHub issue 495), so
// every tab grew to the tallest page's height and fought the per-tab fit (stale duplicated
// controls on screen, Seth, 2026-11-06).
class CurrentPageTabWidget final : public QTabWidget {
 public:
  CurrentPageTabWidget(QWidget* parent, bool docked) : QTabWidget(parent), docked_(docked) {}

  QSize minimumSizeHint() const override {
    if (!docked_ || !currentWidget()) return QTabWidget::minimumSizeHint();
    return currentWidget()->minimumSizeHint() + QSize(2 * frameWidth(), 2 * frameWidth());
  }
  int frameWidth() const { return style()->pixelMetric(QStyle::PM_DefaultFrameWidth, nullptr, this); }
  [[nodiscard]] QSize sizeHint() const override {
    if (docked_ && currentWidget()) {
      const auto hint = currentWidget()->sizeHint();
      return {hint.width() + 2 * frameWidth(), heightForWidth(width())};
    }
    auto size = QTabWidget::sizeHint();
    if (const auto* page = currentWidget(); page != nullptr) {
      size.setHeight(tabBar()->sizeHint().height() + page->sizeHint().height());
    }
    return size;
  }
  bool hasHeightForWidth() const override { return docked_; }
  int heightForWidth(int width) const override {
    if (!docked_ || !currentWidget()) return QTabWidget::heightForWidth(width);
    const int frame = 2 * frameWidth();
    auto* page = currentWidget();
    const auto h = page->layout()->totalHeightForWidth(std::max(1, width - frame));
    return (h >= 0 ? h : page->sizeHint().height()) + frame;
  }
 private:
  bool docked_;
};

bool clipboard_offers_reference() {
  const auto* clipboard = QApplication::clipboard();
  return clipboard != nullptr && mime_offers_reference(clipboard->mimeData());
}

// The prompt field pastes text as usual; a clipboard holding an image and no text goes to
// the reference images instead of doing nothing.
QString panel_text(const char* en, const char* zh) {
  return LocalizationManager::instance().current_language().startsWith("zh") ? QString::fromUtf8(zh)
                                                                              : QString::fromUtf8(en);
}

class PromptEdit final : public QPlainTextEdit {
 public:
  PromptEdit(QWidget* parent, bool compact, std::function<void()> paste_images = {})
      : QPlainTextEdit(parent), paste_images_(std::move(paste_images)), compact_(compact) {
    install_prompt_menu(this);
    if (!compact_) return;
    setLineWrapMode(QPlainTextEdit::WidgetWidth);
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, this,
            [this] { fit_lines(); });
  }

  void fit_lines() {
    if (!compact_) return;
    const int lines = qCeil(document()->documentLayout()->documentSize().height());
    const int height = std::clamp(lines * fontMetrics().lineSpacing() + 2 * frameWidth() +
                                  qCeil(2 * document()->documentMargin()) + 3, 76, 164);
    if (minimumHeight() != height) setFixedHeight(height);
  }

 protected:
  void inputMethodEvent(QInputMethodEvent* event) override {
    if (!event->preeditString().isEmpty() && !placeholderText().isEmpty()) {
      composing_hint_ = placeholderText();
      setPlaceholderText({});
    }
    QPlainTextEdit::inputMethodEvent(event);
    if (event->preeditString().isEmpty() && !composing_hint_.isEmpty())
      setPlaceholderText(std::exchange(composing_hint_, QString{}));
  }
  void focusOutEvent(QFocusEvent* event) override {
    QPlainTextEdit::focusOutEvent(event);
    if (!composing_hint_.isEmpty()) setPlaceholderText(std::exchange(composing_hint_, QString{}));
  }
  bool canInsertFromMimeData(const QMimeData* source) const override {
    return QPlainTextEdit::canInsertFromMimeData(source) || (paste_images_ && !source->hasText() && mime_offers_reference(source));
  }
  void insertFromMimeData(const QMimeData* source) override {
    if (paste_images_ && !source->hasText() && mime_offers_reference(source)) {
      paste_images_();
      return;
    }
    if (source->hasText()) {
      insertPlainText(prompt_from_layer_name(source->text()));
      return;
    }
    QPlainTextEdit::insertFromMimeData(source);
  }

 private:
  QString composing_hint_;
  std::function<void()> paste_images_;
  bool compact_;
};

void select_data(QComboBox& combo, const QString& value) {
  const auto index = combo.findData(value);
  if (index >= 0) {
    combo.setCurrentIndex(index);
  }
}

// Full-size, zoomable view of the dealer's "Current selection" thumbnail. Clicking the
// small preview opens this; Space / Esc (or clicking the image) closes it and focus returns
// to the dealer board automatically.
static void style_panel_control(QToolButton* button) {
  button->setCursor(Qt::PointingHandCursor);
  button->setFixedHeight(24);
  button->setAutoRaise(false);
  set_themed_style(*button, QStringLiteral(
      "QToolButton { min-width:0px; min-height:0px; margin:0px; color:@text_primary; background:@field_bg_large; border:1px solid @field_border; border-radius:4px; padding:0 5px; }"
      "QToolButton#imageProviderPicker {padding-right:20px;}"
      "QToolButton:hover {background:@button_hover_bg; border-color:@accent;}"
      "QToolButton:pressed {background:@accent; color:@text_on_accent;}"));
}

class ProviderPicker final : public QToolButton {
 public:
  using QToolButton::QToolButton;
  void paintEvent(QPaintEvent* event) override {
    QToolButton::paintEvent(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(palette().color(QPalette::ButtonText), 1.5, Qt::SolidLine, Qt::RoundCap));
    painter.translate(width()-11, height()/2);
    painter.drawLine(-4,-2,0,2);
    painter.drawLine(0,2,4,-2);
  }
};

class SelectionThumbnailLabel final : public QLabel {
 public:
  using QLabel::QLabel;
  void fitPreview() {
    const auto image = pixmap();
    if (property("fitPreview").toBool() && !image.isNull() && width() > 0) {
      const int target = std::clamp(qRound(double(width()) * image.height() / image.width()), 48, 156);
      if (height() != target) setFixedHeight(target);
    }
  }
 protected:
  void resizeEvent(QResizeEvent* event) override {
    QLabel::resizeEvent(event);
    fitPreview();
  }
  void paintEvent(QPaintEvent* event) override {
    const auto image = pixmap();
    const auto room = contentsRect();
    if (image.isNull() || room.size().expandedTo(image.deviceIndependentSize().toSize()) == room.size())
      return QLabel::paintEvent(event);
    QRect target(QPoint(), image.size().scaled(room.size(), Qt::KeepAspectRatio));
    target.moveCenter(room.center());
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawPixmap(target, image);
  }
};

class ClickLabel final : public QLabel {
 public:
  using QLabel::QLabel;
  // A plain label with one left-click action. Used where a preview should open on click but
  // the host builds its layout from plain widgets (the dealer's selection sample).
  std::function<void()> on_click;

 protected:
  void mousePressEvent(QMouseEvent* event) override {
    if (on_click && event->button() == Qt::LeftButton) {
      event->accept();
      on_click();
      return;
    }
    QLabel::mousePressEvent(event);
  }
};

class SelectionZoomDialog final : public QDialog {
 public:
  explicit SelectionZoomDialog(const QImage& image, QWidget* parent, QString legendText = {})
      : QDialog(parent), preview_(new ZoomableImagePreview(this)) {
    setObjectName(QStringLiteral("dealerSelectionZoom"));
    setWindowTitle(QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Current selection"));
    setModal(true);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 8);
    layout->setSpacing(6);
    preview_->setObjectName(QStringLiteral("dealerSelectionZoomImage"));
    preview_->set_image(image);
    preview_->setFocusPolicy(Qt::StrongFocus);
    layout->addWidget(preview_, 1);
    if (!legendText.isEmpty()) {
      auto* legend = new QLabel(legendText.replace(QLatin1Char('\n'), QStringLiteral("     ")), this);
      legend->setObjectName("dealerRangeLegend");
      legend->setAlignment(Qt::AlignCenter);
      legend->setWordWrap(true);
      set_themed_style(*legend, QStringLiteral("QLabel {color:@text_secondary;}"));
      layout->addWidget(legend);
    }
    auto* hint = new QLabel(
        QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Click the image, or press Space / Esc to close"),
        this);
    hint->setAlignment(Qt::AlignCenter);
    hint->setStyleSheet(QStringLiteral("color:#888;"));
    layout->addWidget(hint);
    // Clicking anywhere on the image closes the zoom.
    preview_->installEventFilter(this);
    // A large selection would otherwise open a window taller than the screen.
    QSize limit(1280, 900);
    if (auto* screen = parent != nullptr ? parent->screen() : QGuiApplication::primaryScreen()) {
      const auto available = screen->availableGeometry().size();
      limit = QSize(available.width() * 9 / 10, available.height() * 9 / 10);
    }
    resize(QSize(std::clamp(image.width() + 40, 720, limit.width()),
                 std::clamp(image.height() + 90, 520, limit.height())));
  }

 protected:
  void keyPressEvent(QKeyEvent* event) override {
    if (event->key() == Qt::Key_Space || event->key() == Qt::Key_Escape) {
      event->accept();
      reject();
      return;
    }
    QDialog::keyPressEvent(event);
  }
  bool eventFilter(QObject* watched, QEvent* event) override {
    if (watched == preview_ && event->type() == QEvent::MouseButtonPress) {
      reject();
      return true;
    }
    return QDialog::eventFilter(watched, event);
  }

 private:
  ZoomableImagePreview* preview_{nullptr};
};

}  // namespace

OpenAiExpandFrameView::OpenAiExpandFrameView(QWidget* parent) : QWidget(parent) {
  setObjectName(QStringLiteral("openAiImagesExpandView"));
  setMouseTracking(true);
  coalesce_widget_drag_moves(*this);
  setMinimumHeight(180);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void OpenAiExpandFrameView::set_image(const QImage& thumbnail, QSize canvas) {
  thumbnail_ = thumbnail;
  canvas_ = canvas;
  update();
}

void OpenAiExpandFrameView::set_margins(QMargins margins) {
  if (margins_ == margins) {
    return;
  }
  margins_ = margins;
  update();
}

double OpenAiExpandFrameView::layout_scale() const {
  const double total_width = canvas_.width() + margins_.left() + margins_.right();
  const double total_height = canvas_.height() + margins_.top() + margins_.bottom();
  constexpr double kPadding = 14.0;
  if (total_width <= 0 || total_height <= 0) {
    return 1.0;
  }
  return std::max(1e-6, std::min((width() - 2 * kPadding) / total_width, (height() - 2 * kPadding) / total_height));
}

QRectF OpenAiExpandFrameView::frame_rect() const {
  const double scale = layout_scale();
  const QSizeF size((canvas_.width() + margins_.left() + margins_.right()) * scale,
                    (canvas_.height() + margins_.top() + margins_.bottom()) * scale);
  return QRectF(QPointF((width() - size.width()) / 2.0, (height() - size.height()) / 2.0), size);
}

void OpenAiExpandFrameView::paintEvent(QPaintEvent*) {
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  const auto& palette = theme();
  painter.fillRect(rect(), palette.field_bg_large);
  if (canvas_.isEmpty()) {
    return;
  }
  const double scale = layout_scale();
  const auto frame = frame_rect();
  // The new area, tinted with the accent; the image on top of it.
  auto tint = palette.accent;
  tint.setAlpha(60);
  painter.fillRect(frame, tint);
  const QRectF image(frame.left() + margins_.left() * scale, frame.top() + margins_.top() * scale,
                     canvas_.width() * scale, canvas_.height() * scale);
  if (!thumbnail_.isNull()) {
    painter.drawImage(image, thumbnail_);
  }
  painter.setPen(QPen(palette.text_secondary, 1.0, Qt::DashLine));
  painter.setBrush(Qt::NoBrush);
  painter.drawRect(image);
  painter.setPen(QPen(palette.accent, 1.5));
  painter.drawRect(frame);
  // Handles on the corners and the middle of each edge.
  painter.setBrush(palette.accent);
  painter.setPen(Qt::NoPen);
  constexpr double kHandle = 7.0;
  for (const auto x : {frame.left(), frame.center().x(), frame.right()}) {
    for (const auto y : {frame.top(), frame.center().y(), frame.bottom()}) {
      if (x == frame.center().x() && y == frame.center().y()) {
        continue;
      }
      painter.drawRect(QRectF(x - kHandle / 2.0, y - kHandle / 2.0, kHandle, kHandle));
    }
  }
}

int OpenAiExpandFrameView::edges_at(QPointF position) const {
  if (canvas_.isEmpty()) {
    return None;
  }
  constexpr double kGrab = 7.0;
  const auto frame = frame_rect();
  if (!frame.adjusted(-kGrab, -kGrab, kGrab, kGrab).contains(position)) {
    return None;
  }
  int edges = None;
  if (std::abs(position.x() - frame.left()) <= kGrab) {
    edges |= Left;
  } else if (std::abs(position.x() - frame.right()) <= kGrab) {
    edges |= Right;
  }
  if (std::abs(position.y() - frame.top()) <= kGrab) {
    edges |= Top;
  } else if (std::abs(position.y() - frame.bottom()) <= kGrab) {
    edges |= Bottom;
  }
  return edges;
}

void OpenAiExpandFrameView::update_cursor(int edges) {
  const bool horizontal = (edges & (Left | Right)) != 0;
  const bool vertical = (edges & (Top | Bottom)) != 0;
  if (horizontal && vertical) {
    const bool main_diagonal = (edges == (Left | Top)) || (edges == (Right | Bottom));
    setCursor(main_diagonal ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor);
  } else if (horizontal) {
    setCursor(Qt::SizeHorCursor);
  } else if (vertical) {
    setCursor(Qt::SizeVerCursor);
  } else {
    unsetCursor();
  }
}

void OpenAiExpandFrameView::mousePressEvent(QMouseEvent* event) {
  drag_edges_ = event->button() == Qt::LeftButton ? edges_at(event->position()) : None;
  if (drag_edges_ == None) {
    QWidget::mousePressEvent(event);
    return;
  }
  drag_start_ = event->position();
  drag_start_margins_ = margins_;
  // The scale is held for the whole drag, so the frame tracks the pointer even as it grows.
  drag_scale_ = layout_scale();
  event->accept();
}

void OpenAiExpandFrameView::mouseMoveEvent(QMouseEvent* event) {
  if (drag_edges_ == None) {
    update_cursor(edges_at(event->position()));
    return;
  }
  const auto delta = (event->position() - drag_start_) / drag_scale_;
  const auto clamp_side = [](double value) { return std::clamp(static_cast<int>(std::lround(value)), 0, 10000); };
  auto margins = drag_start_margins_;
  if ((drag_edges_ & Left) != 0) {
    margins.setLeft(clamp_side(drag_start_margins_.left() - delta.x()));
  }
  if ((drag_edges_ & Right) != 0) {
    margins.setRight(clamp_side(drag_start_margins_.right() + delta.x()));
  }
  if ((drag_edges_ & Top) != 0) {
    margins.setTop(clamp_side(drag_start_margins_.top() - delta.y()));
  }
  if ((drag_edges_ & Bottom) != 0) {
    margins.setBottom(clamp_side(drag_start_margins_.bottom() + delta.y()));
  }
  if (margins != margins_) {
    margins_ = margins;
    update();
    if (on_changed_) {
      on_changed_(margins_);
    }
  }
  event->accept();
}

void OpenAiExpandFrameView::mouseReleaseEvent(QMouseEvent* event) {
  if (drag_edges_ != None && event->button() == Qt::LeftButton) {
    drag_edges_ = None;
    update();
    event->accept();
    return;
  }
  QWidget::mouseReleaseEvent(event);
}

void OpenAiExpandFrameView::leaveEvent(QEvent* event) {
  if (drag_edges_ == None) {
    unsetCursor();
  }
  QWidget::leaveEvent(event);
}

OpenAiImagesDialog::OpenAiImagesDialog(MainWindow* window, QWidget* parent, bool docked)
    : QDialog(parent, docked ? Qt::Widget : Qt::Dialog), docked_(docked), window_(window), client_(std::make_unique<openai::Client>(this)),
      key_store_(openai::make_key_store()) {
  setObjectName(QStringLiteral("openAiImagesDialog"));
  setWindowTitle(tr("OpenAI Image Tools via API Key"));
  build_ui();
  load_settings();
  refresh_last_task();
}

OpenAiImagesDialog::~OpenAiImagesDialog() {
  if (layer_progress_) layer_progress_->hide();
  if (key_edit_->isModified()) save_remembered_key();
  finish_task(TaskOutcome::Stopped);
  client_->cancel();
}

static QString cost_range(double low, double high, int digits) {
  const auto a = QString::number(low, 'f', digits);
  const auto b = QString::number(high, 'f', digits);
  return a == b ? a : a + QStringLiteral("–") + b;
}

QString openai::estimated_cost_summary(double low_micro_usd, double high_micro_usd) {
  return OpenAiImagesDialog::tr("Estimated US$%1").arg(cost_range(low_micro_usd / 1e6, high_micro_usd / 1e6, 5));
}

static openai::ResultTreatment result_treatment() {
  auto s = app_settings();
  openai::ResultTreatment t;
  t.smart = s.value("aiResults/smart", false).toBool();
  t.blur = s.value("aiResults/blur", false).toBool();
  t.sharpen = s.value("aiResults/usm", false).toBool();
  t.blur_radius = s.value("aiResults/blurRadius", t.blur_radius).toDouble();
  t.sharpen_radius = s.value("aiResults/usmRadius", t.sharpen_radius).toDouble();
  t.amount = s.value("aiResults/amount", t.amount).toInt();
  t.threshold = s.value("aiResults/threshold", t.threshold).toInt();
  return t;
}

openai::Provider OpenAiImagesDialog::account_provider(int index) const {
  return static_cast<openai::Provider>(index<3 ? index : provider_combo_->itemData(index,Qt::UserRole+1).toInt());
}
QString OpenAiImagesDialog::account_path(int index) const {
  const auto id=index<3 ? QString::number(index) : provider_combo_->itemData(index).toString();
  return QStringLiteral("imageAccounts/")+id+"/";
}

// Draw the disclosure control independently of style sheets and symbol fonts.
class ModelChevron final : public QToolButton {
 public:
  explicit ModelChevron(QWidget* parent) : QToolButton(parent) {
    setStyleSheet("QToolButton { min-width: 22px; max-width: 22px; min-height: 22px; max-height: 22px; margin: 0; padding: 0; border: none; }");
    setFixedSize(22, 22);
    setCursor(Qt::PointingHandCursor);
    setAutoRaise(true);
  }
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool active = isDown() || isChecked();
    const auto ink = palette().color(active ? QPalette::HighlightedText : QPalette::WindowText);
    if (active || underMouse() || hasFocus()) {
      QColor bg = active ? palette().color(QPalette::Highlight) : ink;
      if (!active) bg.setAlpha(32);
      p.setPen(Qt::NoPen);
      p.setBrush(bg);
      p.drawRoundedRect(rect().adjusted(1,1,-1,-1),4,4);
    }
    p.setPen(QPen(ink,1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.translate(width()/2., height()/2.);
    if (active) p.rotate(180);
    p.drawPolyline(QPolygonF{QPointF(-4,-1.75),QPointF(0,1.75),QPointF(4,-1.75)});
  }
};

void OpenAiImagesDialog::add_account_check(int index) {
  auto* cell = new QWidget(account_strip_layout_->parentWidget());
  auto* layout = new QHBoxLayout(cell);
  layout->setContentsMargins(0,0,0,0);
  layout->setSpacing(0);
  cell->setFixedHeight(22);
  auto* check = new QCheckBox(provider_combo_->itemText(index), cell);
  check->setObjectName(QStringLiteral("imageAccountCheck%1").arg(index));
  account_checks_->addButton(check, index);
  check->setFixedHeight(22);
  check->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  layout->addWidget(check, 1, Qt::AlignVCenter);
  auto* versions = new ModelChevron(cell);
  versions->setObjectName(QStringLiteral("imageModelSwitch"));
  versions->setAccessibleName(panel_text("Switch model","切换模型")+" · "+check->text());
  versions->setCheckable(true);
  versions->setToolTip(panel_text("Switch model","切换模型"));
  layout->addWidget(versions, 0, Qt::AlignVCenter);
  static_cast<QGridLayout*>(account_strip_layout_)->addWidget(cell,index/2,index%2);
  connect(versions,&QToolButton::clicked,cell,[this,check,versions]{
    const int i=account_checks_->id(check);
    if (i<0) return;
    const auto path=account_path(i);
    const auto provider=account_provider(i);
    const bool original=provider==openai::Provider::OpenAI;
    const QString setting=i==0 ? QString::fromLatin1(kModelKey) : i==1 ? QStringLiteral("imageServices/arkModel") :
                          i==2 ? QStringLiteral("imageServices/customModel") : path+"model";
    auto settings=app_settings();
    auto current=active_account_==i ? (original ? model_combo_->currentData().toString() : service_model_->text().trimmed())
        : settings.value(setting,original ? openai::default_model() : provider==openai::Provider::Seedream ? QString::fromLatin1(openai::kSeedreamModel) : QString()).toString();
    auto choices=settings.value(path+"imageModelChoices").toStringList();
    if (original) choices.append(openai::image_model_choices());
    const auto url=settings.value(i==2 ? QStringLiteral("imageServices/customUrl") : path+"url").toString();
    choices = openai::qwen_models(url) + choices;
    choices.append(settings.value(path+"extraModels").toStringList());
    if (openai::image_base(url)==openai::kArkPlan) {
      choices=openai::ark_plan_models();
      current=openai::image_model(url,current);
    } else if (provider == openai::Provider::Seedream || openai::image_base(url)==openai::kArkBaseUrl) {
      choices.removeIf([](const QString& id){return openai::ark_plan_models().contains(id);});
      current=openai::image_model(openai::kArkBaseUrl,current);
      if (openai::ark_plan_models().contains(current)) current=openai::kSeedreamModel;
      choices.append(QString::fromLatin1(openai::kSeedreamModel));
    }
    if (!choices.contains(current)) choices.prepend(current);
    choices.removeAll(QString());
    choices.removeDuplicates();
    auto* menu=new QMenu(versions);
    connect(menu, &QMenu::aboutToHide, versions, [versions]{ versions->setChecked(false); });
    menu->setAttribute(Qt::WA_DeleteOnClose);
    for (const auto& model:choices) {
      auto* item=menu->addAction(model);
      item->setCheckable(true);
      item->setChecked(model==current);
      connect(item,&QAction::triggered,versions,[this,setting,model,original,check,versions]{
        const int account=account_checks_->id(check);
        if (account<0) return;
        if (active_account_==account) {
          if (original) {
            if (model_combo_->findData(model)<0) model_combo_->addItem(model,model);
            model_combo_->setCurrentIndex(model_combo_->findData(model));
          } else service_model_->setText(model);
        }
        app_settings().setValue(setting,model);
        versions->setProperty("selectedModel", model);
        versions->setToolTip(panel_text("Switch model","切换模型")+" · "+model);
      });
    }
    if (choices.size()<2) menu->addAction(panel_text("Add models in API settings","请在 API 配置中添加备选模型"))->setEnabled(false);
    menu->popup(versions->mapToGlobal(QPoint(0,versions->height())));
  });
  check->setChecked(app_settings().value(account_path(index)+"enabled", index==0).toBool());
  connect(check, &QCheckBox::toggled, this, [this,check](bool on) {
    const int index = account_checks_->id(check);
    app_settings().setValue(account_path(index)+"enabled", on);
  });
  connect(check, &QCheckBox::clicked, this, [this,check](bool on) {
    const int index = account_checks_->id(check);
    QScopedValueRollback guard(selecting_from_strip_, true);
    if (on) provider_combo_->setCurrentIndex(index);
    else if (index==active_account_) {
      for (auto* other : account_checks_->buttons()) if (other->isChecked()) {
        provider_combo_->setCurrentIndex(account_checks_->id(other));
        break;
      }
    }
  });
}

void OpenAiImagesDialog::set_account_profile(int index, int family, const QString& name) {
  provider_combo_->setItemData(index, family, Qt::UserRole+1);
  provider_combo_->setItemText(index, name);
  account_checks_->button(index)->setText(name);
  if (index == active_account_)
    if (auto* editor = findChild<QLineEdit*>("imageAccountName")) editor->setText(name);
}

int OpenAiImagesDialog::add_account_profile(const QString& id, int family, const QString& name) {
  const int index = provider_combo_->count();
  provider_combo_->addItem(name, id);
  provider_combo_->setItemData(index, family, Qt::UserRole+1);
  add_account_check(index);
  account_stores_[index] = openai::make_account_key_store(id);
  const auto settings = app_settings();
  const auto path = account_path(index);
  const auto endpoint = settings.value(path+"url").toString();
  const bool matches = family==0 || (family==1 && openai::ark_base(endpoint)==openai::ark_base(settings.value(path+"keyEndpoint").toString())) || (family==2 && (!endpoint.isEmpty() && endpoint == settings.value(path+"keyEndpoint").toString()));
  if (const auto store = account_stores_.value(index); store && matches && settings.value(path+"remember", false).toBool())
    cache_account_key(index, store->load(), QUrl(family==1 ? openai::ark_base(endpoint) : endpoint, QUrl::StrictMode));
  return index;
}

void OpenAiImagesDialog::cache_account_key(int index, const QString& key, const QUrl& endpoint) {
  service_keys_[index] = key;
  if (account_provider(index) != openai::Provider::OpenAI) service_key_urls_[index] = endpoint;
  else service_key_urls_.remove(index);
}

QString OpenAiImagesDialog::cached_account_key(int index, const QUrl& endpoint) const {
  if (account_provider(index) != openai::Provider::OpenAI && service_key_urls_.value(index) != endpoint) return {};
  return service_keys_.value(index);
}

void OpenAiImagesDialog::build_ui() {
  std::vector<std::function<void()>> languageBindings;
  const auto bindText = [&](std::function<void()> update) {
    update();
    languageBindings.push_back(std::move(update));
  };
  auto* root = new QVBoxLayout(this);
  root->setContentsMargins(0, 0, 0, 0);
  auto* content = docked_ ? root : install_dark_dialog_chrome(*this, root, tr("OpenAI Image Tools via API Key"));
  if (docked_) {
    setWindowFlags(Qt::Widget);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(4);
  }

  // Config (the last tab): the user's own key, billed by OpenAI, and the image model and
  // quality every image tab uses (Seth, 2026-11-06).
  provider_combo_ = new QComboBox(this);
  provider_combo_->setObjectName("imageServiceProvider");
  provider_combo_->setAccessibleName(tr("Image service"));
  provider_combo_->addItem(QStringLiteral("OpenAI"));
  provider_combo_->addItem(tr("Volcengine · Seedream"));
  provider_combo_->addItem(tr("Custom · OpenAI Images API"));
  auto* service_strip = new QWidget(this);
  service_strip->setObjectName("imageToolsServiceStrip");
  auto* serviceGrid = new QGridLayout(service_strip);
  serviceGrid->setHorizontalSpacing(4);
  serviceGrid->setVerticalSpacing(1);
  service_strip->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  serviceGrid->setColumnStretch(0, 1);
  serviceGrid->setColumnStretch(1, 1);
  account_strip_layout_ = serviceGrid;
  account_strip_layout_->setContentsMargins(0,0,0,0);
  provider_combo_->hide();
  account_checks_=new QButtonGroup(this);
  account_checks_->setExclusive(false);
  for (int i=0;i<3;++i) {
    const auto saved=app_settings().value(account_path(i)+"name").toString();
    if (!saved.isEmpty()) provider_combo_->setItemText(i,saved);
    add_account_check(i);
  }

  // The original compatible slot predates UUID-backed accounts.
  account_stores_[2] = openai::make_account_key_store(QStringLiteral("add43878-5370-40c9-b436-eedc756f77ae"));
  if (const auto store = account_stores_.value(2)) {
    const auto settings = app_settings();
    const auto path = account_path(2);
    const auto url = settings.value("imageServices/customUrl").toString();
    if (settings.value(path+"remember", false).toBool() && !url.isEmpty() &&
        settings.value(path+"keyEndpoint").toString() == url)
      cache_account_key(2, store->load(), QUrl(url, QUrl::StrictMode));
  }

  // Stable IDs keep per-provider credentials and existing customized profiles
  // separate across the image studio and the Dealer's default seats.
  const struct DefaultImageAccount {
    const char* identity;
    const char* name;
    const char* model;
    const char* endpoint;
  } dealerAccounts[] = {
      {"gemini", "Gemini · OpenRouter", "google/gemini-3.1-flash-image", "https://openrouter.ai/api/v1"},
      {"grok", "Grok Imagine", "grok-imagine-image-2.0", "https://api.x.ai/v1"},
      {"qwen", "Qwen Image", openai::kQwenDefault, "https://dashscope.aliyuncs.com/compatible-mode/v1"},
      {"minimax", "MiniMax Image", "MiniMax-H3-Image", "https://api.minimax.io/v1"},
      {"hunyuan", "Tencent Hunyuan · OpenRouter", "tencent/hy-image-v3.5-preview", "https://openrouter.ai/api/v1"},
      {"flux", "FLUX.2 Pro · OpenRouter", "black-forest-labs/flux.2-pro", "https://openrouter.ai/api/v1"},
  };
  auto profileSettings = app_settings();
  auto profileIds = profileSettings.value("imageAccounts/list").toStringList();
  const auto oldProfiles = profileIds;
  const QUuid dealerAccountNamespace(QStringLiteral("77d66841-f988-4c41-b479-aa2b021931cf"));
  for (const auto& profile : dealerAccounts) {
    const auto exists = std::ranges::any_of(profileIds, [&](const QString& id) {
      const auto storedModel = profileSettings.value(QStringLiteral("imageAccounts/") + id + QStringLiteral("/model")).toString();
      const auto brand = model_brand(storedModel);
      return brand.id && QLatin1String(brand.id) == QLatin1String(profile.identity);
    });
    const auto id = QUuid::createUuidV5(dealerAccountNamespace, QByteArray(profile.identity)).toString(QUuid::WithoutBraces);
    if (exists || profileIds.contains(id) || profileSettings.value("imageAccounts/suppressed/"+id).toBool()) continue;
    const auto prefix = QStringLiteral("imageAccounts/") + id + QLatin1Char('/');
    profileSettings.setValue(prefix + QStringLiteral("name"), QString::fromUtf8(profile.name));
    profileSettings.setValue(prefix + QStringLiteral("provider"), 2);
    profileSettings.setValue(prefix + QStringLiteral("model"), QString::fromLatin1(profile.model));
    profileSettings.setValue(prefix + QStringLiteral("url"), QString::fromLatin1(profile.endpoint));
    profileSettings.setValue(prefix + QStringLiteral("remember"), true);
    profileIds.append(id);
  }
  if (profileIds != oldProfiles) profileSettings.setValue("imageAccounts/list", profileIds);
  for (const auto& id : profileIds) {
    if (QUuid(id).isNull()) continue;
    const auto prefix="imageAccounts/"+id+"/";
    const int family=app_settings().value(prefix+"provider",-1).toInt();
    auto settings = app_settings();
    QString name = settings.value(prefix+"name").toString();
    static const QRegularExpression legacy(QStringLiteral("^(千问图像 · 北京|Qwen Image · Beijing) ([0-9]+)$"));
    const auto match = legacy.match(name);
    if (match.hasMatch() && settings.value(prefix+"model").toString().startsWith("qwen-image-")) {
      const QString base = panel_text("Qwen Image","千问 Image");
      name = base;
      for (int n=2;provider_combo_->findText(name)>=0;++n) name=base+QStringLiteral(" (%1)").arg(n);
      settings.setValue(prefix+"name",name);
    }
    if (family>=0 && family<=2 && provider_combo_->findData(id)<0) add_account_profile(id,family,name);
  }
  // Each open workbench has its own index-based controls and in-memory keys.
  // Remove by stable ID, then slide every cache along with its checkbox.
  const auto forgetProfile = [this](int index) {
    const int last = provider_combo_->count()-1;
    if (index < 3 || index > last) return;
    if (active_account_ == index) {
      QScopedValueRollback guard(selecting_from_strip_, true);
      key_edit_->setModified(false);
      provider_combo_->setCurrentIndex(0);
    }
    const QSignalBlocker block(provider_combo_);
    auto* removed = account_checks_->button(index);
    account_checks_->removeButton(removed);
    auto* cell=removed->parentWidget();
    account_strip_layout_->removeWidget(cell);
    cell->hide();
    cell->deleteLater();
    removed->hide();
    removed->setObjectName({});
    removed->deleteLater();
    provider_combo_->removeItem(index);
    if (active_account_ > index) --active_account_;
    verified_accounts_.remove(index);
    for (int i=index; i<last; ++i) {
      auto* check=account_checks_->button(i+1);
      account_checks_->setId(check,i);
      check->setObjectName(QStringLiteral("imageAccountCheck%1").arg(i));
      if (verified_accounts_.remove(i+1)) verified_accounts_.insert(i);
    }
    const auto shift = [index,last](auto& cache) {
      cache.remove(index);
      for (int i=index; i<last; ++i)
        if (cache.contains(i+1)) cache.insert(i,cache.take(i+1));
    };
    shift(service_keys_);
    shift(service_key_urls_);
    shift(account_stores_);
    refresh_key_state();
  };
  static auto* profilesRemoved = new QAction(qApp);
  auto* prune = new QTimer(this);
  prune->setSingleShot(true);
  connect(profilesRemoved,&QAction::triggered,this,[prune]{ prune->start(0); });
  connect(prune,&QTimer::timeout,this,[this,prune,forgetProfile] {
    if (busy()) { prune->start(500); return; }
    const auto ids=app_settings().value("imageAccounts/list").toStringList();
    bool changed=false;
    for (int i=provider_combo_->count()-1; i>=3; --i) {
      if (ids.contains(provider_combo_->itemData(i).toString())) continue;
      forgetProfile(i);
      changed=true;
    }
    if (changed) emit account_catalog_changed();
  });
  auto* syncProfiles=new QTimer(this);
  syncProfiles->setSingleShot(true);
  connect(ai_settings_changed(),&QAction::triggered,this,[syncProfiles]{syncProfiles->start(0);});
  connect(syncProfiles,&QTimer::timeout,this,[this,syncProfiles]{
    if (busy()) { syncProfiles->start(500); return; }
    const auto settings = app_settings();
    for (const auto& id : settings.value("imageAccounts/list").toStringList()) {
      const auto path = "imageAccounts/"+id+"/";
      const auto name = settings.value(path+"name").toString();
      const int family = settings.value(path+"provider",-1).toInt();
      if (QUuid(id).isNull() || family<0 || family>2) continue;
      const int index = provider_combo_->findData(id);
      if (index<0) { add_account_profile(id,family,name); continue; }
      const auto provider = static_cast<openai::Provider>(family);
      const auto url = settings.value(path+"url").toString();
      const QUrl endpoint(provider == openai::Provider::Seedream ? openai::ark_base(url) : url, QUrl::StrictMode);
      QString key;
      if (account_provider(index) == provider) {
        key = index == active_account_ && (provider == openai::Provider::OpenAI ||
                QUrl(endpoint_edit_->text().trimmed(), QUrl::StrictMode) == endpoint)
            ? key_edit_->text() : cached_account_key(index, endpoint);
      }
      if (settings.value(path+"remember").toBool() && (family==0 || (family==1 && endpoint.toString()==openai::ark_base(settings.value(path+"keyEndpoint").toString())) || (family==2 && !url.isEmpty() && url==settings.value(path+"keyEndpoint").toString()))) {
        if (const auto store = account_stores_.value(index)) {
          const auto saved_key = store->load();
          if (!saved_key.isEmpty()) key = saved_key;
        }
      }
      set_account_profile(index,family,name);
      cache_account_key(index,key,endpoint);
      if (index==active_account_) {
        const QSignalBlocker urlGuard(endpoint_edit_);
        key_edit_->setText(key);
        client_->set_api_key({});
        client_->set_provider(provider);
        if (provider != openai::Provider::OpenAI) {
          endpoint_edit_->setText(endpoint.toString());
          service_model_->setText(settings.value(path+"model").toString());
          client_->set_base_url(endpoint);
        }
      }
    }
    const int tab = mode_tabs_->currentIndex();
    if (tab == EditTab || tab == RemoveTab) {
      const auto path = settings.value(tab == EditTab ? "imageServices/edit/active" : "imageServices/remove/active").toString();
      for (int i=0; i<provider_combo_->count(); ++i) if (account_path(i)==path) {
        QScopedValueRollback guard(selecting_from_strip_,true);
        provider_combo_->setCurrentIndex(i);
        break;
      }
    }
    refresh_key_state();
    emit account_catalog_changed();
  });
  auto* headerGrid = new QGridLayout;
  headerGrid->setSpacing(3);
  for (int column=0; column<6; ++column) headerGrid->setColumnStretch(column,1);
  auto* serviceRow = new QHBoxLayout;
  serviceRow->setSpacing(4);
  if (docked_) {
    auto* picker = new ProviderPicker(this);
    picker->setObjectName("imageProviderPicker");
    bindText([picker]{ picker->setText(panel_text("Models","模型")); });
    style_panel_control(picker);
    picker->setFixedWidth(82);
    auto* menu = new QMenu(picker);
    connect(picker,&QToolButton::clicked,menu,[picker,menu]{
      menu->popup(picker->mapToGlobal(QPoint(0,picker->height())));
    });
    connect(menu,&QMenu::aboutToShow,this,[this,menu] {
      menu->clear();
      for (int i=0;i<provider_combo_->count();++i) {
        auto* check=account_checks_->button(i);
        if (!check || !check->property("configured").toBool()) continue;
        auto* action=new QWidgetAction(menu);
        auto* choice=new QCheckBox(provider_combo_->itemText(i),menu);
        choice->setChecked(check->isChecked());
        choice->setEnabled(check->isEnabled());
        choice->setContentsMargins(8,4,12,4);
        connect(choice,&QCheckBox::clicked,check,&QAbstractButton::click);
        connect(check,&QAbstractButton::toggled,choice,&QCheckBox::setChecked);
        action->setDefaultWidget(choice);
        menu->addAction(action);
      }
      if(menu->isEmpty()) menu->addAction(tr("Config"),this,[this]{
        if(window_) window_->open_image_generation_accounts();
      });
    });
    serviceRow->addWidget(picker);
    connect(account_checks_,&QButtonGroup::idToggled,this,[this](int,bool){
      QTimer::singleShot(0,this,[this]{refresh_key_state();});
    });
  }
  if (!docked_) serviceRow->addWidget(service_strip, 1);
  if (!docked_) headerGrid->addLayout(serviceRow,0,0,1,6);
  content->addLayout(headerGrid);
  openai_url_ = client_->base_url();
  auto* config_page = new QWidget(this);
  config_page->setObjectName(QStringLiteral("openAiImagesConfigPage"));
  auto* columns = new QHBoxLayout(config_page);
  columns->setContentsMargins(0,8,0,0);
  columns->setSpacing(14);
  auto* accounts = new QFrame(config_page);
  auto* editor = new QFrame(config_page);
  auto* resources = new QFrame(config_page);
  accounts->setObjectName("apiAccountSidebar");
  editor->setObjectName("apiAccountEditor");
  resources->setObjectName("apiAccountResources");
  columns->addWidget(accounts,2);
  columns->addWidget(editor,5);
  columns->addWidget(resources,3);
  accounts->hide();
  resources->hide();
  auto* config_layout = new QVBoxLayout(editor);
  config_layout->setContentsMargins(0,0,0,0);
  auto* account_title = new QLabel(editor);
  account_title->setObjectName("apiAccountTitle");
  account_title->setWordWrap(true);
  account_title->setTextFormat(Qt::PlainText);
  auto *titleRow=new QHBoxLayout;
  titleRow->addWidget(account_title,1);
  auto* presetButton=new QToolButton(editor);
  presetButton->setObjectName("imageEndpointPresets");
  presetButton->setPopupMode(QToolButton::InstantPopup);
  bindText([presetButton]{presetButton->setText(panel_text("Endpoint and model","接口与模型"));});
  auto* presetMenu=new QMenu(presetButton);
  presetButton->setMenu(presetMenu);
  titleRow->insertWidget(0,presetButton);
  auto* selectionHint = new QLabel(panel_text("Custom API: prefer a square selection","自定义接口建议使用 1:1 正方形选区"),editor);
  selectionHint->setWordWrap(true);
  selectionHint->setForegroundRole(QPalette::PlaceholderText);
  selectionHint->hide();
  config_layout->addWidget(selectionHint);
  auto* confirmKey = new QPushButton(panel_text("Use entered key for this endpoint","确认将刚输入的密钥用于此地址"),editor);
  confirmKey->hide();
  config_layout->addWidget(confirmKey);
  connect(confirmKey,&QPushButton::clicked,this,[this,confirmKey] {
    const QUrl url(endpoint_edit_->text().trimmed(),QUrl::StrictMode);
    if (!url.isValid() || url.scheme()!="https" || url.host().isEmpty() || !url.userInfo().isEmpty()) return;
    const auto key=confirmKey->property("draft").toString();
    confirmKey->setProperty("draft",QVariant());
    confirmKey->hide();
    key_edit_->setText(key);
    key_edit_->setModified(true);
    save_remembered_key();
  });
  auto* portraitButton=new QToolButton(editor);
  portraitButton->setObjectName("accountPortraitPicker");
  portraitButton->setIconSize(QSize(32,32));
  bindText([portraitButton]{portraitButton->setToolTip(panel_text("Choose portrait","选择头像"));});
  portraitButton->setPopupMode(QToolButton::InstantPopup);
  auto* portraits=new QMenu(portraitButton);
  portraitButton->setMenu(portraits);
  titleRow->addWidget(portraitButton);
  config_layout->addLayout(titleRow);
  presetButton->hide();
  portraitButton->hide();
  account_title->hide();
  auto* service_form = new QFormLayout();
  service_form->setRowWrapPolicy(QFormLayout::WrapAllRows);
  service_form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  endpoint_edit_ = new QLineEdit(config_page);
  endpoint_edit_->setObjectName("imageServiceBaseUrl");
  endpoint_edit_->setPlaceholderText(QStringLiteral("https://…/v1"));
  service_model_ = new QLineEdit(config_page);
  service_model_->setObjectName("imageServiceModel");
  const auto protectModel=[this](QLineEdit* field) {
    connect(field,&QLineEdit::textEdited,this,[this,field](const QString& text) {
      static const QRegularExpression secret("^(?:sk-|ark-|Bearer |(?=.*[A-Z])(?=.*[0-9])[a-zA-Z0-9]{32,}$)");
      if (!text.isEmpty() && (text==key_edit_->text() || secret.match(text.trimmed()).hasMatch())) {
        field->setText({});
        show_status(panel_text("Enter a model ID, not a key","疑似密钥，请在密钥栏填写"),true);
      }
    });
  };
  protectModel(service_model_);
  service_form->addRow(tr("Base URL"), endpoint_edit_);
  auto* compatible_model_form = new QFormLayout;
  compatible_model_form->setRowWrapPolicy(QFormLayout::WrapAllRows);
  compatible_model_form->addRow(tr("Model:"),service_model_);
  auto* extraModels = new QWidget;
  auto* modelRows = new QVBoxLayout(extraModels);
  modelRows->setContentsMargins(0,0,0,0);
  modelRows->setSpacing(3);
  compatible_model_form->addRow(extraModels);
  extraModels->hide();
  auto* modelList = new QListWidget(extraModels);
  modelList->setSelectionMode(QAbstractItemView::NoSelection);
  modelList->setFocusPolicy(Qt::NoFocus);
  modelList->setFrameShape(QFrame::NoFrame);
  modelRows->addWidget(modelList);
  auto appendModel = [modelList,protectModel](const QString& text) {
    auto* row = new QListWidgetItem(modelList);
    auto* field = new QLineEdit(text,modelList);
    protectModel(field);
    field->setPlaceholderText(panel_text("Add another model ID","添加另一个模型 ID"));
    row->setSizeHint(field->sizeHint());
    modelList->setItemWidget(row,field);
    modelList->setFixedHeight(std::min(4,modelList->count())*(field->sizeHint().height()+1));
    return field;
  };
  const auto populateModels = [this,modelList,appendModel](int index) {
    modelList->clear();
    for (const auto& id : app_settings().value(account_path(index)+"extraModels").toStringList()) appendModel(id);
    appendModel({});
  };
  connect(modelList->model(),&QAbstractItemModel::rowsInserted,this,[this,modelList,appendModel](const QModelIndex&,int first,int last) {
    for (int i=first;i<=last;++i) {
      const QPersistentModelIndex index(modelList->model()->index(i,0));
      QTimer::singleShot(0,modelList,[this,modelList,index,appendModel]{
        if (!index.isValid()) return;
        auto* edit=qobject_cast<QLineEdit*>(modelList->indexWidget(index));
        if (!edit) return;
        connect(edit,&QLineEdit::textEdited,this,[this,modelList,index,appendModel](const QString& value) {
          if (index.row()==modelList->count()-1 && !value.trimmed().isEmpty()) appendModel({});
          QStringList ids;
          for (int j=0;j<modelList->count();++j) {
            auto* field=qobject_cast<QLineEdit*>(modelList->itemWidget(modelList->item(j)));
            if (field && !field->text().trimmed().isEmpty() && !ids.contains(field->text().trimmed())) ids.append(field->text().trimmed());
          }
          app_settings().setValue(account_path(active_account_)+"extraModels",ids);
        });
      });
    }
  });
  service_form->setRowVisible(endpoint_edit_, false);
  compatible_model_form->setRowVisible(service_model_,false);
  auto* key_row = new QVBoxLayout();
  auto* key_inputs = new QHBoxLayout();
  auto* key_label = new QLabel(tr("API key:"), this);
  key_edit_ = new QLineEdit(this);
  key_edit_->setObjectName(QStringLiteral("openAiImagesKeyEdit"));
  key_edit_->setEchoMode(QLineEdit::Password);
  key_edit_->setPlaceholderText(QStringLiteral("sk-..."));  // the key format, not prose
  key_label->setBuddy(key_edit_);
  check_button_ = new QPushButton(tr("Check Key"), this);
  check_button_->setObjectName(QStringLiteral("openAiImagesCheckKeyButton"));
  connect(check_button_, &QPushButton::clicked, this, &OpenAiImagesDialog::check_key);
  key_row->addWidget(key_label);
  key_row->addLayout(key_inputs);
  key_inputs->addWidget(key_edit_,1);
  auto* key_buttons = new QWidget(editor);
  key_buttons->setObjectName("apiAccountKeyActions");
  auto* key_actions = new QHBoxLayout(key_buttons);
  key_actions->setContentsMargins(0,0,0,0);
  auto* paste_key = new QPushButton(key_buttons);
  bindText([paste_key] { paste_key->setText(tr("Paste")); });
  paste_key->setObjectName("apiAccountPasteKey");
  auto* reveal_key = new QPushButton(key_buttons);
  reveal_key->setObjectName("apiAccountRevealKey");
  reveal_key->setCheckable(true);
  key_actions->addWidget(paste_key);
  key_actions->addWidget(reveal_key);
  key_inputs->addWidget(key_buttons);
  key_buttons->hide();
  connect(paste_key,&QPushButton::clicked,key_edit_,[this] {
    key_edit_->selectAll();
    key_edit_->paste();
  });
  const auto mask_key = [=,this](bool revealed) {
    key_edit_->setEchoMode(revealed ? QLineEdit::Normal : QLineEdit::Password);
    reveal_key->setText(revealed ? panel_text("Hide","隐藏") : panel_text("Show","显示"));
  };
  connect(reveal_key,&QPushButton::toggled,key_edit_,mask_key);
  mask_key(false);

  provider_combo_->show();
  auto* legacy_selector = new QWidget(editor);
  auto* profile_row = new QHBoxLayout(legacy_selector);
  profile_row->setContentsMargins(0,0,0,0);
  profile_row->addWidget(provider_combo_,1);
  auto* add_account=new QToolButton(config_page);
  add_account->setObjectName("addImageAccount");
  add_account->setText(panel_text("+ Account","+ 账户"));
  add_account->setPopupMode(QToolButton::InstantPopup);
  auto* account_menu=new QMenu(add_account);
  add_account->setMenu(account_menu);
  const auto familyNames=[] {return QStringList{"OpenAI","Seedream",panel_text("OpenAI compatible","OpenAI 兼容"),panel_text("Qwen Image","千问 Image"),"Gemini 3.1 Flash Image","FLUX.2 Pro","Grok Imagine Image 2.0","腾讯混元 Image 3.5 Preview","Krea 2 Large","Microsoft MAI Image 2.7","Recraft V4.1 Pro","Riverflow V2 Pro","Gemini · Nano Banana (Google)"};};
  const auto families=familyNames();
  const QStringList routedModels={"google/gemini-3.1-flash-image","black-forest-labs/flux.2-pro",
      "x-ai/grok-imagine-image-2.0","tencent/hy-image-v3.5-preview","krea/krea-2-large",
      "microsoft/mai-image-2.7","recraft/recraft-v4.1-pro","sourceful/riverflow-v2-pro"};
  auto* routedMenu=new QMenu("OpenRouter",account_menu);
  for (int i=0;i<families.size();++i) {
    const bool nativeGemini=i==families.size()-1;
    auto* preset = (i>=4 && !nativeGemini?routedMenu:account_menu)->addAction(families[i]);
    bindText([preset,familyNames,i] {preset->setText(familyNames().at(i)); preset->setToolTip(preset->text());});
    preset->setObjectName(QStringLiteral("imageAccountPreset%1").arg(i));
    connect(preset,&QAction::triggered,this,[=,this]{
      if (busy()) return;
      auto settings=app_settings();
      const auto id=QUuid::createUuid().toString(QUuid::WithoutBraces);
      int number=2;
      QString name=preset->text();
      while(provider_combo_->findText(name)>=0) name=preset->text()+QStringLiteral(" (%1)").arg(number++);
      auto ids=settings.value("imageAccounts/list").toStringList();
      ids.append(id);
      const auto prefix="imageAccounts/"+id+"/";
      const int provider=std::min(i,2);
      if(nativeGemini){
        settings.setValue(prefix+"url","https://generativelanguage.googleapis.com/v1beta");
        settings.setValue(prefix+"model","gemini-3.1-flash-image");
      } else if(i>=4){
        settings.setValue(prefix+"url","https://openrouter.ai/api/v1");
        settings.setValue(prefix+"model",routedModels.at(i-4));
      }
      if(i==3){
        settings.setValue(prefix+"url","https://dashscope.aliyuncs.com/compatible-mode/v1");
        settings.setValue(prefix+"model",openai::kQwenDefault);
      }
      settings.setValue(prefix+"customGateway",i==2);
      settings.setValue(prefix+"provider",provider);
      settings.setValue(prefix+"name",name);
      settings.setValue("imageAccounts/list",ids);
      provider_combo_->setCurrentIndex(add_account_profile(id,provider,name));
      if (dispatch_results_) dispatch_results_->setProperty("dealerConfiguring",false);
    });
  }
  account_menu->addMenu(routedMenu);
  profile_row->addWidget(add_account);
  config_layout->addWidget(legacy_selector);
  auto* name_label = new QLabel(editor);
  bindText([name_label] { name_label->setText(panel_text("Account name","账户名称")); });
  name_label->hide();
  config_layout->addWidget(name_label);
  auto* account_name=new QLineEdit(provider_combo_->currentText(),config_page);
  account_name->setObjectName("imageAccountName");
  account_name->setPlaceholderText(panel_text("Account name","账户名称"));
  name_label->setBuddy(account_name);
  config_layout->addWidget(account_name);
  config_layout->addLayout(service_form);
  connect(account_name,&QLineEdit::editingFinished,this,[=,this]{
    const auto name=account_name->text().trimmed();
    if (name.isEmpty()) { account_name->setText(provider_combo_->currentText()); return; }
    if (name==provider_combo_->currentText()) return;
    provider_combo_->setItemText(active_account_,name);
    account_checks_->button(active_account_)->setText(name);
    app_settings().setValue(account_path(active_account_)+"name",name);
    if (dispatch_results_) dispatch_results_->setProperty("dealerConfiguring",false);
  });
  config_layout->addLayout(key_row);
  key_state_ = new QLabel(config_page);
  key_state_->setObjectName("aiKeyState");
  key_state_->setWordWrap(true);

  connect(key_edit_, &QLineEdit::textChanged, this, [this] { refresh_key_state(); });
  refresh_key_state();

  auto* remember_row = new QHBoxLayout();
  remember_row->setSpacing(4);
  remember_check_ = new QCheckBox(docked_ ? tr("Remember key") : tr("Remember the key on this computer"), this);
  const auto remember_label = [this] {
#if defined(Q_OS_MACOS)
    if (account_workbench_visible_) return panel_text("Save in the system keychain","使用系统钥匙串保存");
#endif
    return docked_ ? tr("Remember key") : tr("Remember the key on this computer");
  };
  bindText([=, this] { remember_check_->setToolTip(tr("Remember the key on this computer")); });
  remember_check_->setObjectName(QStringLiteral("openAiImagesRememberCheck"));
  remember_check_->setEnabled(key_store_->available());
  // The info mark (Clone Source's) explains where this platform keeps the key.
  auto* storage_info = new QToolButton(this);
  storage_info->setObjectName(QStringLiteral("openAiImagesKeyStorageInfoButton"));
  storage_info->setIcon(info_mark_icon());
  storage_info->setIconSize(QSize(16, 16));
  storage_info->setFixedSize(18, 18);
  storage_info->setAutoRaise(true);
  storage_info->setToolTip(tr("Where the key is saved"));
  storage_info->setAccessibleName(tr("Where the key is saved"));
  connect(storage_info, &QToolButton::clicked, this, [this] {
    show_information_message(this, tr("Where the Key Is Saved"), key_storage_note(),
                             QStringLiteral("openAiImagesKeyStorageMessage"));
  });
  connect(remember_check_, &QCheckBox::toggled, this, [this](bool remember) {
    if (active_account_>=2) {
      auto store=account_stores_.value(active_account_);
      if (!store) return;
      if (!remember && !store->clear()) {
        QSignalBlocker guard(remember_check_); remember_check_->setChecked(true);
        show_status(panel_text("Could not remove the saved key.","未能移除已保存的密钥。"),true);
        return;
      }
      app_settings().setValue(account_path(active_account_)+"remember",remember);
      if (remember) save_remembered_key();
      return;
    }
    if (client_->provider() == openai::Provider::Seedream && ark_store_) {
      app_settings().setValue("imageServices/rememberArk",remember);
      if (remember) save_remembered_key();
      else if (!ark_store_->clear()) report_key_storage_failure();
      return;
    }
    app_settings().setValue("imageServices/rememberOpenAI",remember);
    if (remember && key_store_->unencrypted_file()) {
      // No system keyring here: say plainly where the key goes and that it is not encrypted.
      show_status(tr("The key will be saved unencrypted in %1. Only your user account can open the file, but "
                     "any program running as you can read it.")
                      .arg(QDir::toNativeSeparators(openai::key_file_path())),
                  true);
    }
    if (remember) save_remembered_key();
    if (!remember && !stored_key_.isEmpty()) {
      if (!key_store_->clear()) {
        QSignalBlocker blocker(remember_check_);
        remember_check_->setChecked(true);
        app_settings().setValue("imageServices/rememberOpenAI",true);
        show_status(panel_text("Could not remove the saved key.", "未能移除已保存的密钥。"),true);
        return;
      }
      stored_key_.clear();
      show_status(tr("The key is no longer remembered on this computer."));
    }
  });
  auto* key_link = new QLabel(this);
  key_link->setObjectName(QStringLiteral("openAiImagesKeyLink"));
  key_link->setTextFormat(Qt::RichText);
  key_link->setTextInteractionFlags(Qt::TextBrowserInteraction);
  key_link->setOpenExternalLinks(true);
  set_themed_label_text(*key_link,
                        QStringLiteral("<a style=\"color:@accent\" href=\"https://platform.openai.com/api-keys\">%1</a>")
                            .arg(tr("Create an API key").toHtmlEscaped()));
  remember_row->addWidget(remember_check_);
  remember_row->addWidget(storage_info, 0, Qt::AlignVCenter);
  remember_row->addStretch(1);
  if (!docked_) remember_row->addWidget(key_link);
  config_layout->addLayout(remember_row);
  if (docked_) config_layout->addWidget(key_link);

  // One tab per operation, so each is easy to find. Create is built; the others are planned
  // and wait on their design re-checks (docs/legal-constraints.md, "Prompt-driven image
  // generation"), so they show disabled.
  mode_tabs_ = new CurrentPageTabWidget(this, docked_);
  mode_tabs_->setObjectName(QStringLiteral("openAiImagesModeTabs"));
  mode_tabs_->setDocumentMode(true);
  // No base line beside the tabs (the panel tab group's reason, main_window_theme.cpp), and the
  // planned tabs read as unavailable.
  mode_tabs_->tabBar()->setDrawBase(false);
  // The current tab is filled with the accent, as the checked Variations button is.
  set_themed_style(*mode_tabs_->tabBar(), QStringLiteral(R"(
    QTabBar::tab:disabled { color: @text_disabled; }
    QTabBar::tab:selected { background: @accent; color: @text_on_accent; }
  )"));

  auto* create_page = new QWidget(mode_tabs_);
  create_page->setObjectName(QStringLiteral("openAiImagesCreatePage"));
  auto* create_layout = new QVBoxLayout(create_page);
  create_layout->setContentsMargins(0, 8, 0, 0);
  prompt_edit_ = new PromptEdit(create_page, docked_, [this] { (void)paste_references_from_clipboard(); });
  prompt_edit_->setObjectName(QStringLiteral("openAiImagesPromptEdit"));
  prompt_edit_->setPlaceholderText(
      tr("Describe the image to create. With reference images, refer to them by their numbers, for example: the cat "
         "from image 1 wearing the hat from image 2"));
  prompt_edit_->setAccessibleName(tr("Prompt"));
  prompt_edit_->setTabChangesFocus(true);
  // The global sheet themes QTextEdit but not QPlainTextEdit (ai_setup_dialog.cpp).
  set_themed_style(*prompt_edit_, QStringLiteral(R"(
    QPlainTextEdit {
      background: @field_bg_large;
      color: @text_primary;
      border: 1px solid @field_border;
      selection-background-color: @accent;
      selection-color: @text_on_accent;
    }
  )"));
  if (docked_) static_cast<PromptEdit*>(prompt_edit_)->fit_lines();
  else size_prompt_edit(*prompt_edit_);
  create_layout->addWidget(prompt_edit_);

  // Reference images: one list below the tabs, shown on Create, Edit and Animate.
  references_box_ = new QWidget(this);
  references_box_->setObjectName(QStringLiteral("openAiImagesReferencesBox"));
  auto* references_layout = new QVBoxLayout(references_box_);
  references_layout->setContentsMargins(0, 6, 0, 0);
  auto* references_label =
      new QLabel(tr("References (up to %1; the prompt names them by number):").arg(openai::kMaxReferenceImages),
                 references_box_);
  auto* reference_buttons = new QHBoxLayout();
  reference_buttons->addWidget(references_label);
  reference_buttons->addStretch(1);
  references_layout->addLayout(reference_buttons);
  references_list_ = new ReferenceList(references_box_, docked_, [this](const QMimeData* mime) {
    if (!add_references_from_mime(mime)) {
      show_status(tr("Patchy could not read an image from what was dropped."), true);
    }
  });
  references_list_->setObjectName(QStringLiteral("openAiImagesReferenceList"));
  references_list_->setViewMode(QListView::IconMode);
  references_list_->setFlow(QListView::LeftToRight);
  references_list_->setWrapping(false);
  references_list_->setMovement(QListView::Static);
  references_list_->setIconSize(QSize(kReferenceIconSize, kReferenceIconSize));
  references_list_->setSelectionMode(QAbstractItemView::ExtendedSelection);
  // Drags arrive at the viewport, and Qt delivers them only to a widget that accepts drops;
  // setMovement(Static) above turned that off, so it is set after it.
  new ImageReferenceDrop(*references_list_->viewport(),
                         [this](const QMimeData* mime) { add_references_from_mime(mime); });
  static_cast<ReferenceList*>(references_list_)->fit_row();
  references_list_->setItemDelegate(new ReferenceDelegate(references_list_, [this](int row) {
    // Queued: the click is still being delivered to the item it removes.
    QTimer::singleShot(0, this, [this, row] { remove_reference(row); });
  }));
  references_label->setBuddy(references_list_);
  connect(references_list_, &QListWidget::itemSelectionChanged, this, &OpenAiImagesDialog::update_reference_buttons);
  connect(references_list_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
    if (!item) return;
    const auto rect = references_list_->visualItemRect(item);
    if (ReferenceDelegate::close_rect(rect).contains(references_list_->viewport()->mapFromGlobal(QCursor::pos()))) return;
    show_reference_preview(references_list_->row(item));
  });
  references_layout->addWidget(references_list_);

  // Add: one menu button for the three sources, so the buttons share the label's row.
  auto* add_button = new QPushButton(references_box_);
  add_button->setObjectName(QStringLiteral("openAiImagesAddReferenceButton"));
  add_button->setText(tr("Add") + QStringLiteral(" ▾"));
  auto* add_menu = new QMenu(add_button);
  add_layer_button_ = add_menu->addAction(tr("Add Layer"));
  add_layer_button_->setObjectName(QStringLiteral("openAiImagesAddLayerAction"));
  add_layer_button_->setToolTip(tr("Add the active layer as a reference image"));
  connect(add_layer_button_, &QAction::triggered, this, &OpenAiImagesDialog::add_reference_from_layer);
  auto* chooseLayers = add_menu->addAction(panel_text("Choose layers", "从图层选择"));
  connect(chooseLayers, &QAction::triggered, this, [this] {
    if (!window_) return;
    const auto layers = window_->choose_reference_layers(this, openai::kMaxReferenceImages - reference_count());
    for (const auto& entry : layers) add_reference(entry.second, entry.first);
  });
  add_visible_button_ = add_menu->addAction(tr("Add Visible"));
  add_visible_button_->setObjectName(QStringLiteral("openAiImagesAddVisibleAction"));
  add_visible_button_->setToolTip(tr("Add the visible image, all layers merged, as a reference image"));
  connect(add_visible_button_, &QAction::triggered, this, &OpenAiImagesDialog::add_reference_from_visible);
  add_file_button_ = add_menu->addAction(tr("Add File..."));
  add_file_button_->setObjectName(QStringLiteral("openAiImagesAddFileAction"));
  connect(add_file_button_, &QAction::triggered, this, &OpenAiImagesDialog::add_reference_from_file);
  // An explicit popup keeps the theme from adding another, independently sized arrow.
  connect(add_button, &QPushButton::clicked, add_menu, [add_button, add_menu] {
    add_menu->popup(add_button->mapToGlobal(QPoint(0, add_button->height())));
  });
  paste_reference_button_ = new QPushButton(tr("Paste"), references_box_);
  paste_reference_button_->setObjectName(QStringLiteral("openAiImagesPasteReferenceButton"));
  bindText([=, this] { paste_reference_button_->setToolTip(tr("Add the image on the clipboard as a reference image")); });
  connect(paste_reference_button_, &QPushButton::clicked, this, &OpenAiImagesDialog::paste_or_report);
  if (auto* clipboard = QApplication::clipboard(); clipboard != nullptr) {
    connect(clipboard, &QClipboard::dataChanged, this, &OpenAiImagesDialog::update_reference_buttons);
  }
  // The platform's Paste keys (Ctrl+V, Cmd+V) anywhere in the dialog but a text field add the
  // clipboard's image (eventFilter); the key and prompt fields keep their own text paste.
  qApp->installEventFilter(this);
  remove_reference_button_ = new QPushButton(tr("Remove"), references_box_);
  remove_reference_button_->setObjectName(QStringLiteral("openAiImagesRemoveReferenceButton"));
  connect(remove_reference_button_, &QPushButton::clicked, this, [this] {
    for (auto* item : references_list_->selectedItems()) {
      delete item;
    }
    number_references();
    update_reference_buttons();
  });
  reference_buttons->addWidget(add_button);
  reference_buttons->addWidget(paste_reference_button_);
  reference_buttons->addWidget(remove_reference_button_);

  auto* create_options = new QFormLayout();
  size_combo_ = new QComboBox(create_page);
  size_combo_->setObjectName(QStringLiteral("openAiImagesSizeCombo"));
  size_combo_->addItem(QString(), QString::fromLatin1(kSizeCanvas));
  size_combo_->addItem(QString(), QStringLiteral("canvasEconomy"));
  size_combo_->addItem(QString(), QStringLiteral("1024x1024"));
  size_combo_->addItem(QString(), QStringLiteral("1536x1024"));
  size_combo_->addItem(QString(), QStringLiteral("1024x1536"));
  size_combo_->addItem(QString(), QString::fromLatin1(kSizeAuto));
  bindText([this] {
    size_combo_->setItemText(0, tr("Match the canvas"));
    size_combo_->setItemText(1, tr("Match canvas (economy)"));
    size_combo_->setItemText(2, tr("Square (1024 x 1024)"));
    size_combo_->setItemText(3, tr("Landscape (1536 x 1024)"));
    size_combo_->setItemText(4, tr("Portrait (1024 x 1536)"));
    size_combo_->setItemText(5, tr("Chosen by the model"));
  });
  bindText([=, this] { size_combo_->setToolTip(tr("Match the canvas requests the canvas's shape and scales the result to fit it")); });
  // Size and Background share a row, to keep the dialog short.
  auto* create_row = new QWidget(create_page);
  auto* create_row_layout = new QHBoxLayout(create_row);
  create_row_layout->setContentsMargins(0, 0, 0, 0);
  create_row_layout->addWidget(size_combo_, 3);
  auto* create_optionsLabel = new QLabel;
  bindText([create_optionsLabel] { create_optionsLabel->setText(tr("Size:")); });
  create_options->addRow(create_optionsLabel, create_row);
  background_combo_ = new QComboBox(create_page);
  background_combo_->setObjectName(QStringLiteral("openAiImagesBackgroundCombo"));
  background_combo_->addItem(QString(), QStringLiteral("transparent"));
  background_combo_->addItem(QString(), QStringLiteral("opaque"));
  background_combo_->addItem(QString(), QStringLiteral("auto"));
  bindText([this] {
    background_combo_->setItemText(0, tr("Transparent"));
    background_combo_->setItemText(1, tr("Opaque"));
    background_combo_->setItemText(2, tr("Chosen by the model"));
  });
  auto* background_label = new QLabel(create_row);
  bindText([background_label] { background_label->setText(tr("Background:")); });
  background_label->setBuddy(background_combo_);
  create_row_layout->addSpacing(8);
  create_row_layout->addWidget(background_label);
  create_row_layout->addWidget(background_combo_, 2);
  create_layout->addLayout(create_options);
  create_layout->addStretch(1);

  // Edit and Remove work on the selection: the visible image around it goes to OpenAI with a
  // mask, and the result comes back as a new layer masked to the selection
  // (docs/openai-images.md#edit-and-remove).
  const auto add_hint = [&](QWidget* page, QVBoxLayout* layout, const std::function<QString()>& text, const char* object_name) {
    auto* hint = new QLabel(page);
    bindText([hint, text] { hint->setText(text()); });
    hint->setObjectName(QString::fromLatin1(object_name));
    hint->setWordWrap(true);
    set_themed_style(*hint, QStringLiteral("QLabel {color:@text_secondary; padding-bottom:4px;}"));
  layout->addWidget(hint);
  };
  auto* edit_page = new QWidget(mode_tabs_);
  edit_page->setObjectName(QStringLiteral("openAiImagesEditPage"));
  auto* edit_layout = new QVBoxLayout(edit_page);
  edit_layout->setContentsMargins(0, 8, 0, 0);
  add_hint(edit_page, edit_layout,
           [] {return tr("Select the area to change (Marquee, Lasso or Object Selection), or nothing to change the whole "
              "picture. The result goes on a new layer, masked to the selection; Edge blend sets how softly it meets "
              "the rest. The picture is sent as image 1, so reference images start at image 2.");},
           "openAiImagesEditHint");
  edit_prompt_edit_ = new PromptEdit(edit_page, docked_);
  edit_prompt_edit_->setObjectName(QStringLiteral("openAiImagesEditPromptEdit"));
  edit_prompt_edit_->setPlaceholderText(
      tr("Describe your edit. With a selection, leave this blank to remove its contents and fill in the background."));
  edit_prompt_edit_->setAccessibleName(tr("Prompt"));
  edit_prompt_edit_->setTabChangesFocus(true);
  auto style_masked_prompt = [this](PromptEdit* field) {
    set_themed_style(*field, QStringLiteral(R"(
      QPlainTextEdit {
        background: @field_bg_large;
        color: @text_primary;
        border: 1px solid @field_border;
        selection-background-color: @accent;
        selection-color: @text_on_accent;
      }
    )"));
    if (docked_) static_cast<PromptEdit*>(field)->fit_lines();
    else size_prompt_edit(*field);
  };
  style_masked_prompt(static_cast<PromptEdit*>(edit_prompt_edit_));
  edit_layout->addWidget(edit_prompt_edit_);
  edit_layout->addStretch(1);

  auto* remove_page = new QWidget(mode_tabs_);
  remove_page->setObjectName(QStringLiteral("openAiImagesRemovePage"));
  auto* remove_layout = new QVBoxLayout(remove_page);
  remove_layout->setContentsMargins(0, 8, 0, 0);
  add_hint(remove_page, remove_layout,
           [] {return tr("Select what to remove, with a little room around it. The area is filled from its surroundings "
              "on a new layer, masked to the selection, so the original stays underneath.");},
           "openAiImagesRemoveHint");
  auto* removal = new PromptEdit(remove_page, docked_);
  remove_prompt_edit_ = removal;
  removal->setObjectName(QStringLiteral("openAiImagesRemovePromptEdit"));
  removal->setAccessibleName(tr("Prompt"));
  removal->setPlaceholderText(tr("Prompt"));
  removal->setTabChangesFocus(true);
  style_masked_prompt(removal);
  remove_layout->addWidget(removal);
  remove_layout->addStretch(1);
  mode_tabs_->addTab(remove_page, tr("Remove"));
  mode_tabs_->addTab(edit_page, tr("Edit"));
  mode_tabs_->addTab(create_page, tr("Create"));

  // Expand grows the canvas by the pixels typed for each side (never a list of shapes, never a
  // crop) and fills the new area on a new layer masked to it.
  auto* expand_page = new QWidget(mode_tabs_);
  expand_page->setObjectName(QStringLiteral("openAiImagesExpandPage"));
  auto* expand_layout = new QVBoxLayout(expand_page);
  expand_layout->setContentsMargins(0, 8, 0, 0);
  add_hint(expand_page, expand_layout,
           [] {return tr("Add room around the image: Patchy grows the canvas by the pixels below and fills the new area on a "
              "new layer above the original, which stays untouched underneath. Blend sets how far that layer reaches "
              "into the original.");},
           "openAiImagesExpandHint");
  expand_view_ = new OpenAiExpandFrameView(expand_page);
  bindText([=, this] { expand_view_->setToolTip(tr("Drag an edge or a corner outward to add room on that side")); });
  expand_view_->set_on_margins_changed([this](QMargins margins) {
    const QSignalBlocker block_left(expand_left_);
    const QSignalBlocker block_top(expand_top_);
    const QSignalBlocker block_right(expand_right_);
    const QSignalBlocker block_bottom(expand_bottom_);
    expand_left_->setValue(margins.left());
    expand_top_->setValue(margins.top());
    expand_right_->setValue(margins.right());
    expand_bottom_->setValue(margins.bottom());
    update_expand_readout();
  });
  expand_layout->addWidget(expand_view_, 2);
  auto* sides = new QGridLayout();
  const auto make_side = [&](const std::function<QString()>& label, const char* object_name, int row, int column) {
    auto* caption = new QLabel(expand_page);
    bindText([caption, label] { caption->setText(label()); });
    auto* spin = new QSpinBox(expand_page);
    spin->setObjectName(QString::fromLatin1(object_name));
    spin->setRange(0, 10000);
    bindText([spin] { spin->setSuffix(tr(" px")); });
    caption->setBuddy(spin);
    if (docked_) { row = row * 2 + column; column = 0; }
    sides->addWidget(caption, row, column * 2);
    sides->addWidget(spin, row, column * 2 + 1);
    connect(spin, &QSpinBox::valueChanged, this, &OpenAiImagesDialog::update_expand_readout);
    return spin;
  };
  expand_left_ = make_side([] {return tr("Left:");}, "openAiImagesExpandLeft", 0, 0);
  expand_right_ = make_side([] {return tr("Right:");}, "openAiImagesExpandRight", 0, 1);
  expand_top_ = make_side([] {return tr("Top:");}, "openAiImagesExpandTop", 1, 0);
  expand_bottom_ = make_side([] {return tr("Bottom:");}, "openAiImagesExpandBottom", 1, 1);
  sides->setColumnStretch(docked_ ? 1 : 4, 1);
  expand_layout->addLayout(sides);
  expand_readout_ = new QLabel(expand_page);
  expand_readout_->setObjectName(QStringLiteral("openAiImagesExpandReadout"));
  // Blend, on the readout's row: how much of the original next to the new area the model's
  // version replaces before it fades into the original. It applies to the current result.
  auto* readout_row = new QHBoxLayout();
  if (docked_) expand_layout->addWidget(expand_readout_);
  else readout_row->addWidget(expand_readout_);
  readout_row->addStretch(1);
  auto* blend_label = new QLabel(expand_page);
  bindText([blend_label] { blend_label->setText(tr("Blend:")); });
  expand_blend_slider_ = make_blend_slider(expand_page);
  expand_blend_slider_->setObjectName(QStringLiteral("openAiImagesExpandBlendSlider"));
  expand_blend_slider_->setRange(0, 100);
  expand_blend_slider_->setValue(kExpandBlendDefault);
  expand_blend_slider_->setMinimumWidth(160);
  bindText([=, this] { expand_blend_slider_->setToolTip(
      tr("How much of the original next to the new area takes OpenAI's version before fading into the original: "
         "0% keeps the original up to its edge, 100% uses OpenAI's whole picture")); });
  blend_label->setBuddy(expand_blend_slider_);
  expand_blend_label_ = new QLabel(expand_page);
  expand_blend_label_->setMinimumWidth(40);
  expand_blend_label_->setText(tr("%1%").arg(expand_blend_slider_->value()));
  readout_row->addWidget(blend_label);
  readout_row->addWidget(expand_blend_slider_);
  readout_row->addWidget(expand_blend_label_);
  expand_layout->addLayout(readout_row);
  expand_blend_timer_ = new QTimer(this);
  expand_blend_timer_->setSingleShot(true);
  expand_blend_timer_->setInterval(40);
  connect(expand_blend_timer_, &QTimer::timeout, this, &OpenAiImagesDialog::apply_expand_blend);
  connect(expand_blend_slider_, &QSlider::valueChanged, this, [this](int value) {
    expand_blend_label_->setText(tr("%1%").arg(value));
    expand_blend_timer_->start();  // coalesce a drag's steps
  });
  expand_prompt_edit_ = new PromptEdit(expand_page, docked_);
  expand_prompt_edit_->setObjectName(QStringLiteral("openAiImagesExpandPromptEdit"));
  expand_prompt_edit_->setPlaceholderText(tr("Optional: describe what the new area shows"));
  expand_prompt_edit_->setAccessibleName(tr("Prompt"));
  expand_prompt_edit_->setTabChangesFocus(true);
  set_themed_style(*expand_prompt_edit_, QStringLiteral(R"(
    QPlainTextEdit {
      background: @field_bg_large;
      color: @text_primary;
      border: 1px solid @field_border;
      selection-background-color: @accent;
      selection-color: @text_on_accent;
    }
  )"));
  if (docked_) static_cast<PromptEdit*>(expand_prompt_edit_)->fit_lines();
  else expand_prompt_edit_->setMaximumHeight(70);
  expand_layout->addWidget(expand_prompt_edit_);
  mode_tabs_->addTab(expand_page, tr("Expand"));

  // Animate: an animated GIF from the prompt, or from the prompt and one image. Each GIF
  // opens as a new document with a layer per frame (docs/openai-images-tabs.md#animate).
  auto* animate_page = new QWidget(mode_tabs_);
  animate_page->setObjectName(QStringLiteral("openAiImagesAnimatePage"));
  auto* animate_layout = new QVBoxLayout(animate_page);
  animate_layout->setContentsMargins(0, 8, 0, 0);
  add_hint(animate_page, animate_layout,
           [] {return tr("Make a short animation. It opens as a new document with one layer per frame, frame 1 on top, ready "
              "for File > Export > Layers as Animated GIF.");},
           "openAiImagesAnimateHint");
  animate_prompt_edit_ = new PromptEdit(animate_page, docked_);
  animate_prompt_edit_->setObjectName(QStringLiteral("openAiImagesAnimatePromptEdit"));
  animate_prompt_edit_->setPlaceholderText(tr("Describe the motion, for example: the flag waves in the wind"));
  animate_prompt_edit_->setAccessibleName(tr("Prompt"));
  animate_prompt_edit_->setTabChangesFocus(true);
  set_themed_style(*animate_prompt_edit_, QStringLiteral(R"(
    QPlainTextEdit {
      background: @field_bg_large;
      color: @text_primary;
      border: 1px solid @field_border;
      selection-background-color: @accent;
      selection-color: @text_on_accent;
    }
  )"));
  if (docked_) static_cast<PromptEdit*>(animate_prompt_edit_)->fit_lines();
  else size_prompt_edit(*animate_prompt_edit_);
  animate_layout->addWidget(animate_prompt_edit_);
  // Two columns of options, to keep the dialog short.
  auto* animate_options = new QGridLayout();
  animate_options->setHorizontalSpacing(8);
  animate_options->setColumnStretch(1, 1);
  if (!docked_) animate_options->setColumnStretch(3, 1);
  const auto add_option = [&](int row, int column, const std::function<QString()>& text, QWidget* field,
                                                           int span = 1) {
    auto* label = new QLabel(animate_page);
    bindText([label, text] { label->setText(text()); });
    label->setBuddy(field);
    if (docked_) { row = row * 2 + column / 2; column = 0; span = 1; }
    animate_options->addWidget(label, row, column);
    animate_options->addWidget(field, row, column + 1, 1, span);
  };
  animate_source_combo_ = new QComboBox(animate_page);
  animate_source_combo_->setObjectName(QStringLiteral("openAiImagesAnimateSourceCombo"));
  animate_source_combo_->addItem(QString(), QStringLiteral("prompt"));
  animate_source_combo_->addItem(QString(), QStringLiteral("layer"));
  animate_source_combo_->addItem(QString(), QStringLiteral("visible"));
  bindText([this] {
    animate_source_combo_->setItemText(0, tr("The prompt only"));
    animate_source_combo_->setItemText(1, tr("The active layer"));
    animate_source_combo_->setItemText(2, tr("The visible image"));
  });
  add_option(0, 0, [] {return tr("Start from:");}, animate_source_combo_);
  // Colors: OpenAI's GIF mode (the default, Seth 2026-11-07) shares one 256-color palette
  // across all frames; Full color asks for the frames on one PNG sheet and slices it here.
  animate_colors_combo_ = new QComboBox(animate_page);
  animate_colors_combo_->setObjectName(QStringLiteral("openAiImagesAnimateColorsCombo"));
  animate_colors_combo_->addItem(QString(), QStringLiteral("gif"));
  animate_colors_combo_->addItem(QString(), QStringLiteral("sheet"));
  bindText([this] {
    animate_colors_combo_->setItemText(0, tr("GIF (256 colors)"));
    animate_colors_combo_->setItemText(1, tr("Full color (experimental)"));
  });
  bindText([=, this] { animate_colors_combo_->setToolTip(
      tr("GIF uses OpenAI's animation mode, with 256 colors shared by all frames. Full color asks for the frames "
         "as one full-color picture and cuts it into layers, with soft transparency; the frame count rounds up to "
         "fill its grid.")); });
  add_option(0, 2, [] {return tr("Colors:");}, animate_colors_combo_);
  // A starting image goes first, so the references' numbers move up by one.
  connect(animate_source_combo_, &QComboBox::currentIndexChanged, this, [this] { number_references(); });
  animate_frames_spin_ = new QSpinBox(animate_page);
  animate_frames_spin_->setObjectName(QStringLiteral("openAiImagesAnimateFramesSpin"));
  animate_frames_spin_->setRange(openai::kMinGifFrames, openai::kMaxGifFrames);
  animate_frames_spin_->setValue(9);
  add_option(1, 0, [] {return tr("Frames:");}, animate_frames_spin_);
  animate_delay_spin_ = new QSpinBox(animate_page);
  animate_delay_spin_->setObjectName(QStringLiteral("openAiImagesAnimateDelaySpin"));
  animate_delay_spin_->setRange(openai::kMinGifFrameMs, openai::kMaxGifFrameMs);
  animate_delay_spin_->setSingleStep(10);
  animate_delay_spin_->setValue(200);
  bindText([=, this] { animate_delay_spin_->setSuffix(tr(" ms")); });
  add_option(1, 2, [] {return tr("Frame delay:");}, animate_delay_spin_);
  animate_size_combo_ = new QComboBox(animate_page);
  animate_size_combo_->setObjectName(QStringLiteral("openAiImagesAnimateSizeCombo"));
  animate_size_combo_->addItem(tr("512 x 512"), 512);
  animate_size_combo_->addItem(tr("720 x 720"), 720);
  animate_size_combo_->addItem(tr("960 x 960"), 960);
  bindText([=, this] { animate_size_combo_->setToolTip(
      tr("OpenAI draws every frame on one sheet, so more than 9 frames allow at most 720 x 720")); });
  add_option(2, 0, [] {return tr("Frame size:");}, animate_size_combo_);
  // Sizes too large for the frame count are greyed out (openai::max_gif_frame_edge).
  const auto limit_sizes = [this](int frames) {
    auto* items = qobject_cast<QStandardItemModel*>(animate_size_combo_->model());
    if (items == nullptr) {
      return;
    }
    const int largest = openai::max_gif_frame_edge(frames);
    int fallback = 0;
    for (int row = 0; row < animate_size_combo_->count(); ++row) {
      const bool fits = animate_size_combo_->itemData(row).toInt() <= largest;
      items->item(row)->setEnabled(fits);
      if (fits) {
        fallback = row;
      }
    }
    if (animate_size_combo_->itemData(animate_size_combo_->currentIndex()).toInt() > largest) {
      animate_size_combo_->setCurrentIndex(fallback);
    }
  };
  connect(animate_frames_spin_, &QSpinBox::valueChanged, this, limit_sizes);
  limit_sizes(animate_frames_spin_->value());
  animate_background_combo_ = new QComboBox(animate_page);
  animate_background_combo_->setObjectName(QStringLiteral("openAiImagesAnimateBackgroundCombo"));
  animate_background_combo_->addItem(QString(), QStringLiteral("transparent"));
  animate_background_combo_->addItem(QString(), QStringLiteral("opaque"));
  bindText([this] {
    animate_background_combo_->setItemText(0, tr("Transparent"));
    animate_background_combo_->setItemText(1, tr("Opaque"));
  });
  bindText([=, this] { animate_background_combo_->setToolTip(tr("GIF transparency is on or off per pixel, so soft edges come out hard")); });
  add_option(2, 2, [] {return tr("Background:");}, animate_background_combo_);
  animate_layout->addLayout(animate_options);
  animate_layout->addStretch(1);
  mode_tabs_->addTab(animate_page, tr("Animate"));

  // Describe: the image goes to a text model and its description fills the box here. Text
  // only: nothing turns it into a prompt or adds it to the document
  // (docs/legal-constraints.md, "Prompt-driven image generation").
  auto* describe_page = new QWidget(mode_tabs_);
  describe_page->setObjectName(QStringLiteral("openAiImagesDescribePage"));
  auto* describe_layout = new QVBoxLayout(describe_page);
  describe_layout->setContentsMargins(0, 8, 0, 0);
  add_hint(describe_page, describe_layout,
           [] {return tr("The image below goes to OpenAI's %1 model, which writes a detailed description of it here. Nothing "
              "is added to the document.")
               .arg(QString::fromLatin1(openai::kDescribeModel));},
           "openAiImagesDescribeHint");
  auto* describe_options = new QFormLayout();
  describe_source_combo_ = new QComboBox(describe_page);
  describe_source_combo_->setObjectName(QStringLiteral("openAiImagesDescribeSourceCombo"));
  describe_source_combo_->addItem(QString(), QStringLiteral("visible"));
  describe_source_combo_->addItem(QString(), QStringLiteral("layer"));
  bindText([this] {
    describe_source_combo_->setItemText(0, tr("The visible image"));
    describe_source_combo_->setItemText(1, tr("The active layer"));
  });
  auto* describe_optionsLabel = new QLabel;
  bindText([describe_optionsLabel] { describe_optionsLabel->setText(tr("Image:")); });
  describe_options->addRow(describe_optionsLabel, describe_source_combo_);
  describe_layout->addLayout(describe_options);
  describe_preview_ = new QLabel(describe_page);
  describe_preview_->setObjectName(QStringLiteral("openAiImagesDescribePreview"));
  describe_preview_->setAlignment(Qt::AlignCenter);
  describe_preview_->setFixedHeight(130);
  if (docked_) describe_preview_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  describe_layout->addWidget(describe_preview_);
  describe_text_edit_ = new QPlainTextEdit(describe_page);
  describe_text_edit_->setObjectName(QStringLiteral("openAiImagesDescribeText"));
  describe_text_edit_->setReadOnly(true);
  // Read-only selects by mouse only; the keyboard too, so Ctrl+A then Ctrl+C copies it all.
  describe_text_edit_->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
  describe_text_edit_->setPlaceholderText(tr("The description appears here"));
  describe_text_edit_->setAccessibleName(tr("Description"));
  describe_text_edit_->setTabChangesFocus(true);
  set_themed_style(*describe_text_edit_, QStringLiteral(R"(
    QPlainTextEdit {
      background: @field_bg_large;
      color: @text_primary;
      border: 1px solid @field_border;
      selection-background-color: @accent;
      selection-color: @text_on_accent;
    }
  )"));
  size_prompt_edit(*describe_text_edit_, kDescribeLines);
  describe_layout->addWidget(describe_text_edit_);
  describe_layout->addStretch(1);
  connect(describe_source_combo_, &QComboBox::currentIndexChanged, this, [this] { refresh_describe_preview(); });
  mode_tabs_->addTab(describe_page, tr("Describe"));
  if (docked_) {
    mode_tabs_->tabBar()->hide();
    auto* operations = new QButtonGroup(this);

    for (int index = RemoveTab; index <= ConfigTab; ++index) {
      auto* button = new QToolButton(this);
      button->setObjectName(QStringLiteral("openAiOperation%1").arg(index));
      button->setText(index == ConfigTab ? tr("Config") : mode_tabs_->tabText(index));
      button->setCheckable(true);
      button->setChecked(index == RemoveTab);
      button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
      button->setMinimumWidth(0);
      set_themed_style(*button, QStringLiteral(
          "QToolButton { min-width: 0; min-height: 18px; padding: 1px 3px; }"
          "QToolButton:checked:enabled { color: @text_on_accent; }"));
      if (index == ConfigTab) {
        button->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        style_panel_control(button);
        button->setMinimumWidth(82);
        button->setText(panel_text("API settings","API 配置"));
        serviceRow->addWidget(button);
        serviceRow->addStretch(1);
      }
      else headerGrid->addWidget(button,0,index);
      operations->addButton(button, index);
    }
    connect(operations,&QButtonGroup::idClicked,this,[this](int index) {
      if (index == ConfigTab && window_) window_->open_image_generation_accounts();
      else if(index==ExpandTab)show_operation(ExpandTab);
      else mode_tabs_->setCurrentIndex(index);
    });
    connect(mode_tabs_, &QTabWidget::currentChanged, operations, [operations](int i) { operations->button(i)->setChecked(true); });

  }
  content->addWidget(mode_tabs_, docked_ ? 0 : 1);
  if (docked_) {
    auto* slot = new QVBoxLayout;
    slot->setObjectName("embeddedAiResultsLayout");
    content->addLayout(slot);
  }
  selection_preview_ = new SelectionThumbnailLabel(this);
  selection_preview_->setObjectName("aiSelectionPreview");
  selection_caption_ = new QLabel(tr("Current selection"), this);
  selection_caption_->hide();
  content->addWidget(selection_caption_);
  selection_preview_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
  selection_preview_->setAccessibleName(tr("Current selection"));
  selection_preview_->setToolTip(tr("Current selection"));
  selection_preview_->setAlignment(Qt::AlignCenter);
  selection_preview_->setCursor(Qt::PointingHandCursor);
  selection_preview_->installEventFilter(this);
  selection_preview_->hide();
  selection_row_ = new QWidget(this);
  auto* preview_row = new QHBoxLayout(selection_row_);
  preview_row->setContentsMargins(0,0,0,0);
  preview_row->addWidget(selection_preview_, 1);
  auto* expansion = new QVBoxLayout;
  expansion->setSpacing(3);
  auto* expansion_label = new QLabel(tr("Selection expansion"), selection_row_);
  expansion->addWidget(expansion_label);
  QHBoxLayout* expansionButtons = nullptr;
  if (docked_) {
    expansion_label->hide();
    expansionButtons = new QHBoxLayout;
    expansionButtons->setSpacing(4);
    expansion->addLayout(expansionButtons);
  }
  expansion_group_ = new QButtonGroup(this);
  expansion_group_->setObjectName("aiSelectionExpansion");
  const QStringList options{tr("No expansion"), tr("Small expansion"), tr("Large expansion")};
  for (int i = 0; i < options.size(); ++i) {
    auto* option = new QPushButton(options[i], selection_row_);
    option->setCheckable(true);
    option->setAutoDefault(false);
    option->setMinimumHeight(option->fontMetrics().height() + 8);
    option->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    expansion_group_->addButton(option,i);
    if (expansionButtons) {
      option->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
      option->setFixedHeight(24);
      expansionButtons->addWidget(option,1);
    } else expansion->addWidget(option);
  }
  const int expansionMode = app_settings().value("imageServices/selectionExpansion", 0).toInt();
  expansion_group_->button(std::clamp(expansionMode, 0, 2))->setChecked(true);
  connect(expansion_group_, &QButtonGroup::idClicked, this, [](int index) {
    app_settings().setValue("imageServices/selectionExpansion", index);
  });
  expansion_hint_ = new QLabel(selection_row_);
  expansion->addWidget(expansion_hint_);
  auto* growth=new QWidget(this);
  auto* fold=new QToolButton(this);
  if (docked_) {
    selection_preview_->setProperty("fitPreview", true);
    expansion->setContentsMargins(0,0,0,0);
    growth->setLayout(expansion);
    expansion->setContentsMargins(0,0,0,0);
    growth->hide();
    fold->setAutoRaise(true);
    set_themed_style(*fold,QStringLiteral("QToolButton, QToolButton:checked {color:@text_primary; padding:0px; border:0; background:transparent;} QToolButton:hover {color:@accent;}"));
    fold->setText(tr("Selection expansion"));
    fold->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    fold->setArrowType(Qt::RightArrow);
    fold->setCheckable(true);
    connect(fold,&QToolButton::toggled,this,[fold,growth](bool expanded){
      app_settings().setValue("studio/rangeOpen",expanded);
      growth->setVisible(expanded);
      fold->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
    });
  } else {
    preview_row->addLayout(expansion);
    growth->hide();
    fold->hide();
  }
  selection_row_->hide();
  content->addWidget(references_box_);
  if (docked_) {
    content->removeWidget(selection_caption_);
    content->insertWidget(1,selection_caption_);
    content->insertWidget(2,selection_row_);
    content->insertLayout(3,serviceRow);
    content->insertWidget(4,service_strip);
    auto* summary=new QHBoxLayout;
    summary->setSpacing(3);
    summary->addWidget(fold);
    content->addLayout(summary);
    content->addWidget(growth);
  } else content->addWidget(selection_row_);

  // Shared by every operation.
  auto* shared_options = new QFormLayout();
  model_combo_ = new QComboBox(this);
  model_combo_->setObjectName(QStringLiteral("openAiImagesModelCombo"));
  const auto model_label = [](const QString& id) {
    if (id == QLatin1String(kModelIds[0])) return tr("%1 (higher quality)").arg(id);
    if (id == QLatin1String(kModelIds[1])) return tr("%1 (faster)").arg(id);
    return id;
  };
  for (const auto& id : openai::image_model_choices()) model_combo_->addItem(model_label(id),id);
  use_scrolling_list_popup(*model_combo_);
  fit_combo_popup_to_entries(*model_combo_);
  bindText([=, this] { model_combo_->setToolTip(tr("Check Key greys out a model your key cannot use")); });
  // Model and Quality share a row, to keep the dialog short.
  auto* model_row = new QWidget(this);
  model_row->setObjectName("apiAccountModelFields");
  auto* model_row_layout = new QHBoxLayout(model_row);
  model_row_layout->setContentsMargins(0, 0, 0, 0);
  model_row_layout->addWidget(model_combo_, 3);
  quality_combo_ = new QComboBox(this);
  quality_combo_->setObjectName(QStringLiteral("openAiImagesQualityCombo"));
  quality_combo_->addItem(tr("Automatic"), QStringLiteral("auto"));
  quality_combo_->addItem(tr("Low"), QStringLiteral("low"));
  quality_combo_->addItem(tr("Medium"), QStringLiteral("medium"));
  quality_combo_->addItem(tr("High"), QStringLiteral("high"));
  quality_combo_->addItem(tr("Very high"), QStringLiteral("xhigh"));
  quality_combo_->addItem(tr("Maximum"), QStringLiteral("max"));
  connect(model_combo_, &QComboBox::currentIndexChanged, this, [this] {
    const bool extended = openai::supports_extended_image_quality(model_combo_->currentData().toString());
    auto* items = qobject_cast<QStandardItemModel*>(quality_combo_->model());
    for (const auto* id : {"xhigh", "max"}) items->item(quality_combo_->findData(id))->setEnabled(extended);
    if (!extended && !items->item(quality_combo_->currentIndex())->isEnabled())
      quality_combo_->setCurrentIndex(quality_combo_->findData("high"));
  });
  auto* quality_label = new QLabel(tr("Quality:"), model_row);
  quality_label->setBuddy(quality_combo_);
  model_row_layout->addSpacing(8);
  model_row_layout->addWidget(quality_label);
  model_row_layout->addWidget(quality_combo_, 2);
  auto* config_options = new QFormLayout();
  config_options->addRow(tr("Model:"), model_row);
  config_layout->addLayout(config_options);
  config_layout->addLayout(compatible_model_form);
  auto* purposes = new QWidget(editor);
  purposes->setObjectName("apiAccountPurposes");
  auto* purpose_row = new QHBoxLayout(purposes);
  purpose_row->setContentsMargins(0,0,0,0);
  auto* studio_use = new QCheckBox(purposes);
  bindText([studio_use] { studio_use->setText(panel_text("Image generation","生图")); });
  auto* dealer_use = new QCheckBox(purposes);
  bindText([dealer_use] { dealer_use->setText(panel_text("Poker Dealer","AI发牌手")); });
  auto* assistant_use = new QCheckBox(purposes);
  bindText([assistant_use] { assistant_use->setText(panel_text("Assistant image tasks","助手")); });
  bindText([assistant_use] { assistant_use->setToolTip(panel_text("Default image account for tasks prepared by the assistant.",
                                       "设为 AI 助手准备图像任务时的默认生图账户。")); });
  for (auto* choice : {studio_use,dealer_use,assistant_use}) purpose_row->addWidget(choice);
  purpose_row->addStretch();
  config_layout->addWidget(purposes);
  purposes->hide();
  auto* pricing = new QLabel(config_page);
  pricing->setObjectName("imageServicePricing");
  pricing->setWordWrap(true);
  pricing->setTextFormat(Qt::RichText);
  pricing->setOpenExternalLinks(true);
  const auto refresh_pricing = [this, pricing] {
    const auto service = client_->provider();
    const auto model = service_model_->text().trimmed();
    QString rates, url;
    if (service == openai::Provider::OpenAI) {
      if (!openai::supports_extended_image_quality(model_combo_->currentData().toString())) {
        pricing->setText(tr("See your provider for this model’s rates."));
        return;
      }
      rates = tr("Standard API, USD per million tokens. Text input %1, image input %2, image output %3.")
                  .arg(QStringLiteral("$5"), QStringLiteral("$8"), QStringLiteral("$30"));
      url = QStringLiteral("https://developers.openai.com/api/docs/models/") + model_combo_->currentData().toString();
    } else if (service == openai::Provider::Seedream &&
               (model == QString::fromLatin1(openai::kSeedreamModel) || model == QStringLiteral("doubao-seedream-5-5"))) {
      rates = tr("Input %1 per image. Output per image by total pixels: up to 2.61 MP %2, up to 4.63 MP %3, up to 8.30 MP %4.")
                  .arg("¥0.05", "¥0.13", "¥0.23", "¥0.52");
      rates += QLatin1Char('\n') + tr("One output up to 2.61 MP: text only %1, editing one input image %2.")
                                      .arg("¥0.13", "¥0.18");
      url = QStringLiteral("https://docs.volcengine.com/docs/ark/model-pricing?lang=zh");
    } else {
      pricing->setText(tr("See your provider for this model’s rates."));
      return;
    }
    pricing->setText(rates.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>")) + QStringLiteral("<br><a href=\"%1\">%2</a> · %3")
        .arg(url.toHtmlEscaped(), tr("Official pricing").toHtmlEscaped(), QStringLiteral("2026-12-02")));
  };
  auto* pricing_toggle = new SectionDisclosure(config_page);
  pricing_toggle->setObjectName("aiPricingToggle");
  pricing_toggle->setText(panel_text("Reference prices", "参考价格"));
  pricing_toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  pricing_toggle->setCheckable(true);
  pricing_toggle->setChecked(!docked_);
  auto* disclosureRow = new QHBoxLayout;
  disclosureRow->setSpacing(4);
  disclosureRow->addWidget(pricing_toggle);
  config_layout->addLayout(disclosureRow);
  pricing->setContentsMargins(8, 2, 4, 4);
  config_layout->addWidget(pricing);
  pricing->setVisible(!docked_);
  connect(pricing_toggle, &QToolButton::toggled, pricing, [this, pricing](bool expanded) {
    pricing->setVisible(expanded);
    fit_tabs_to_current_page();
    fit_height_to_current_tab();
  });
  connect(model_combo_, &QComboBox::currentIndexChanged, pricing, refresh_pricing);
  connect(service_model_, &QLineEdit::textChanged, pricing, refresh_pricing);
  refresh_pricing();
  add_hint(config_page, config_layout,
           [] {return tr("The model and quality apply to every image tab. Describe always uses %1.")
               .arg(QString::fromLatin1(openai::kDescribeModel));},
           "openAiImagesConfigHint");
  auto* resultToggle = new SectionDisclosure(config_page);
  resultToggle->setText(panel_text("Result layer settings", "返图图层设置"));
  resultToggle->setCheckable(true);
  resultToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  disclosureRow->addWidget(resultToggle);
  disclosureRow->addStretch();
  auto* treatments = new QWidget(config_page);
  auto* treatmentForm = new QFormLayout(treatments);
  treatmentForm->setContentsMargins(0,0,0,0);
  const auto stored = result_treatment();
  const auto option = [&](const std::function<QString()>& text, const char* key, bool value) {
    auto* box = new QCheckBox(treatments);
    bindText([box,text] {box->setText(text());});
    box->setChecked(value);
    connect(box, &QCheckBox::toggled, this, [key](bool on) { app_settings().setValue(key,on); });
    treatmentForm->addRow(box);
    return box;
  };
  auto* smart = option([] {return panel_text("Create Smart Object","创建为智能对象");}, "aiResults/smart", stored.smart);
  auto* expanded = option([] {return panel_text("Expand Smart Filter details","展开智能滤镜明细");}, "aiResults/expanded",
                          app_settings().value("aiResults/expanded",false).toBool());
  expanded->setEnabled(smart->isChecked());
  connect(smart,&QCheckBox::toggled,expanded,&QWidget::setEnabled);
  auto* blur = option([] {return panel_text("Gaussian Blur","高斯模糊");}, "aiResults/blur", stored.blur);
  const auto radius = [&](QCheckBox* enabled, const char* key, double value) {
    auto* spin = new QDoubleSpinBox(treatments);
    spin->setRange(0.1, 1000);
    spin->setSingleStep(0.1);
    spin->setValue(value);
    spin->setSuffix(QStringLiteral(" px"));
    spin->setEnabled(enabled->isChecked());
    connect(enabled,&QCheckBox::toggled,spin,&QWidget::setEnabled);
    connect(spin,&QDoubleSpinBox::valueChanged,this,[key](double v){ app_settings().setValue(key,v); });
    auto* label=new QLabel;
    bindText([label] {label->setText(panel_text("Radius","半径"));});
    treatmentForm->addRow(label, spin);
  };
  radius(blur, "aiResults/blurRadius", stored.blur_radius);
  auto* usm = option([] {return panel_text("Unsharp Mask","USM 锐化");}, "aiResults/usm", stored.sharpen);
  radius(usm, "aiResults/usmRadius", stored.sharpen_radius);
  const auto integer = [&](const std::function<QString()>& name, const char* key, int value, int min, int max, const QString& suffix) {
    auto* spin = new QSpinBox(treatments);
    spin->setRange(min,max);
    spin->setValue(value);
    spin->setSuffix(suffix);
    spin->setEnabled(usm->isChecked());
    connect(usm,&QCheckBox::toggled,spin,&QWidget::setEnabled);
    connect(spin,&QSpinBox::valueChanged,this,[key](int v){ app_settings().setValue(key,v); });
    auto* label=new QLabel;
    bindText([label,name] {label->setText(name());});
    treatmentForm->addRow(label,spin);
  };
  integer([] {return panel_text("Amount","数量");},"aiResults/amount",stored.amount,1,500,"%");
  integer([] {return panel_text("Threshold","阈值");},"aiResults/threshold",stored.threshold,0,255,{});
  const auto syncSmart = [smart,blur,usm] {
    const bool required = blur->isChecked() || usm->isChecked();
    const QSignalBlocker block(smart);
    smart->setChecked(required || app_settings().value("aiResults/smart",false).toBool());
    smart->setEnabled(!required);
  };
  connect(blur,&QCheckBox::toggled,smart,syncSmart);
  connect(usm,&QCheckBox::toggled,smart,syncSmart);
  syncSmart();
  config_layout->addWidget(treatments);
  treatments->hide();
  connect(resultToggle,&QToolButton::toggled,treatments,[=](bool open){
    treatments->setVisible(open);
  });
  config_layout->addStretch(1);
  mode_tabs_->addTab(config_page, tr("Config"));
  // Variations: one button per count, each image its own layer.
  auto* count_row = new QHBoxLayout();
  count_row->setSpacing(2);
  count_group_ = new QButtonGroup(this);
  count_group_->setExclusive(true);
  for (int count = 1; count <= openai::kMaxImagesPerRequest; ++count) {
    auto* button = new QToolButton(this);
    button->setObjectName(QStringLiteral("openAiImagesCount%1").arg(count));
    button->setText(QString::number(count));
    button->setCheckable(true);
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    button->setFixedHeight(22);
    set_themed_style(*button, QStringLiteral(
        "QToolButton {padding: 0 3px; font-size: 11px;}"
        "QToolButton:checked:enabled { color: @text_on_accent; }"));
    if (docked_) button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    bindText([=] { button->setToolTip(tr("Each generated result is billed separately")); });
    count_group_->addButton(button, count);
    count_row->addWidget(button);
  }
  count_group_->button(1)->setChecked(true);
  auto* count_label = new QLabel(tr("Variations:"), this);
  count_label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  count_label->setFixedHeight(22);
  count_label->setContentsMargins(0, 3, 0, 0);
  count_row->setContentsMargins(0, 0, 0, 0);
  count_row->insertWidget(0, count_label);
  count_row->setContentsMargins(0, 0, 0, 6);
  shared_options->addRow(count_row);
  connect(count_group_, &QButtonGroup::idClicked, this, [this](int count) {
    if (mode_tabs_->currentIndex() != RemoveTab) {
      app_settings().setValue(mode_tabs_->currentIndex() == EditTab ? "imageServices/editCount" : kCountKey, count);
    }
  });
  // Results: one thumbnail per variation that came back; clicking one shows it in the result
  // layer. The Variations buttons above keep choosing how many the next request asks for.
  results_row_ = new QWidget(this);
  results_row_->setObjectName(QStringLiteral("openAiImagesResultsRow"));
  auto* results_layout = new QHBoxLayout(results_row_);
  results_layout->setContentsMargins(0, 0, 0, 0);
  results_layout->setSpacing(4);
  results_group_ = new QButtonGroup(this);
  results_group_->setExclusive(true);
  for (int index = 0; index < openai::kMaxImagesPerRequest; ++index) {
    auto* button = new QToolButton(results_row_);
    button->setObjectName(QStringLiteral("openAiImagesResult%1").arg(index + 1));
    button->setCheckable(true);
    button->setIconSize(QSize(44, 44));
    button->setFixedSize(docked_ ? 40 : 52, docked_ ? 40 : 52);
    bindText([=] { button->setToolTip(tr("Show variation %1").arg(index + 1)); });
    results_group_->addButton(button, index);
    results_layout->addWidget(button);
  }
  results_layout->addStretch(1);
  connect(results_group_, &QButtonGroup::idClicked, this, [this](int index) { (void)show_variation(index); });
  results_label_ = new QLabel(tr("Results:"), this);
  shared_options->addRow(results_label_, results_row_);
  // Edit and Remove: a new layer masked to the selection, or straight into the active layer.
  target_combo_ = new QComboBox(this);
  target_combo_->setObjectName(QStringLiteral("openAiImagesTargetCombo"));
  target_combo_->addItem(tr("New layer"), QStringLiteral("new"));
  target_combo_->addItem(tr("Active layer"), QStringLiteral("active"));
  bindText([=, this] { target_combo_->setToolTip(tr("Active layer writes the result into the active pixel layer, inside the selection")); });
  target_label_ = new QLabel(tr("Target:"), this);
  // The target and both blend sliders share the Edit and Remove options row.
  auto* masked_row = new QWidget(this);
  auto* masked_row_layout = new QHBoxLayout(masked_row);
  masked_row_layout->setContentsMargins(0, 0, 0, 0);
  masked_row_layout->addWidget(target_combo_, 2);
  auto* blend_row = new QWidget(masked_row);
  auto* blend_layout = new QGridLayout(blend_row);
  blend_layout->setContentsMargins(0, 0, 0, 0);
  blend_layout->setVerticalSpacing(2);
  blend_layout->setColumnStretch(1, 1);
  edge_slider_ = make_blend_slider(blend_row);
  edge_slider_->setObjectName(QStringLiteral("openAiImagesEdgeBlendSlider"));
  edge_slider_->setRange(0, 100);
  edge_slider_->setValue(kEdgeBlendDefault);
  deep_blend_slider_ = make_blend_slider(blend_row);
  deep_blend_slider_->setObjectName(QStringLiteral("openAiImagesDeepBlendSlider"));
  deep_blend_slider_->setRange(0, 100);
  deep_blend_slider_->setValue(0);
  auto* edge_label = new QLabel(tr("Edge blend:"), blend_row);
  auto* deep_blend_label = new QLabel(tr("Deep blend:"), blend_row);
  edge_value_label_ = new QLabel(blend_row);
  auto* deep_blend_value = new QLabel(blend_row);
  edge_timer_ = new QTimer(this);
  edge_timer_->setSingleShot(true);
  edge_timer_->setInterval(40);
  connect(edge_timer_, &QTimer::timeout, this, &OpenAiImagesDialog::apply_edge_blend);
  const auto add_blend_row = [this, blend_layout](int row, QLabel* label, QSlider* slider, QLabel* value) {
    label->setBuddy(slider);
    value->setMinimumWidth(40);
    value->setText(tr("%1%").arg(slider->value()));
    blend_layout->addWidget(label, row, 0);
    blend_layout->addWidget(slider, row, 1);
    blend_layout->addWidget(value, row, 2);
    connect(slider, &QSlider::valueChanged, this, [this, value](int amount) {
      value->setText(tr("%1%").arg(amount));
      edge_timer_->start();
    });
  };
  add_blend_row(0, edge_label, edge_slider_, edge_value_label_);
  add_blend_row(1, deep_blend_label, deep_blend_slider_, deep_blend_value);
  deep_blend_slider_->setToolTip(tr("Softly fades about 8–50% of the result from the outside inward. 0% turns it off."));
  deep_blend_value->setToolTip(deep_blend_slider_->toolTip());
  if (!docked_) {
    masked_row_layout->addSpacing(8);
    masked_row_layout->addWidget(blend_row, 3);
  }
  masked_row->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  blend_row->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  masked_row_layout->setAlignment(Qt::AlignTop);
  shared_options->addRow(target_label_, masked_row);
  if (docked_) shared_options->addRow(blend_row);
  include_surroundings_ = new QCheckBox(tr("Include surrounding pixels"), this);
  include_surroundings_->setObjectName("aiIncludeSurroundings");
  bindText([=, this] { include_surroundings_->setToolTip(tr("Leave off for small text. Enable when the model needs the nearby background.")); });
  bindText([=, this] { edge_slider_->setToolTip(tr("Start at 0% for text. Increase to 10–30% if the join is visible.")); });
  bindText([=, this] { edge_value_label_->setToolTip(edge_slider_->toolTip()); });
  auto* scope = new QWidget(this);
  scope->setObjectName("removeReferenceScope");
  auto* scopeRow = new QHBoxLayout(scope);
  scopeRow->setSpacing(3);
  scopeRow->addWidget(include_surroundings_, 0, Qt::AlignVCenter);
  scopeRow->setContentsMargins(0,0,0,0);
  reference_ranges_ = new QButtonGroup(scope);
  reference_ranges_->setObjectName("aiReferenceRanges");
  auto* ranges = reference_ranges_;
  for (const auto& label : {panel_text("Small area","小范围"), tr("Large area"), tr("Full")}) {
    auto* button = new QPushButton(label, scope);
    if (docked_) {
      button->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
      set_themed_style(*button, QStringLiteral("QPushButton { min-width: 0; padding: 2px 4px; }"));
    }
    button->setCheckable(true);
    const int index = ranges->buttons().size();
    ranges->addButton(button,index);
    button->setChecked(index == std::clamp(app_settings().value("imageServices/removeScope",0).toInt(),0,2));
    scopeRow->addWidget(button);
  }
  scopeRow->addStretch(1);
  bindText([this] {
    include_surroundings_->setText(docked_ ? panel_text("Surroundings","参考周围像素") : tr("Include surrounding pixels"));
    include_surroundings_->setAccessibleName(tr("Include surrounding pixels"));
    const QStringList labels{docked_ ? panel_text("Small","小范围") : panel_text("Small area","小范围"),
                             docked_ ? panel_text("Large","大范围") : tr("Large area"), tr("Full")};
    for (int i=0; i<labels.size(); ++i) {
      auto* button = reference_ranges_->button(i);
      button->setText(labels[i]);
      if (docked_) button->setFixedWidth(button->fontMetrics().horizontalAdvance(labels[i])+10);
    }
  });
  bindText([scope] { scope->setToolTip(tr("Larger areas include more background but may leave fewer output pixels for the selection.")); });
  shared_options->insertRow(0, scope);
  auto* rangeHint=new QLabel(this);
  rangeHint->setWordWrap(true);
  shared_options->insertRow(1, rangeHint);
  auto* quick=new QWidget(this);
  auto* quickRow=new QHBoxLayout(quick);
  quickRow->setContentsMargins(0,0,0,0);
  quickRow->setSpacing(3);
  // Use a separate menu so the checkmark and text don't share the compact button width.
  auto makePick = [quick](const char* name, int size, std::function<void(int)> select) {
    auto* button = new QToolButton(quick);
    button->setObjectName(name);
    style_panel_control(button);
    button->setMinimumWidth(30);
    auto* menu = new QMenu(button);
    for (int i = 0; i < size; ++i) {
      auto* option = menu->addAction(QString());
      option->setCheckable(true);
      connect(option, &QAction::triggered, button, [select,i]{ select(i); });
    }
    connect(button, &QToolButton::clicked, menu, [button,menu]{
      menu->popup(button->mapToGlobal(QPoint(0,button->height())));
    });
    return button;
  };
  auto* growPick = makePick("quickExpansion",3,[this](int i){ expansion_group_->button(i)->click(); });
  auto* scopePick = makePick("quickSurroundings",4,[this,ranges](int i){
    if (i == 0) include_surroundings_->setChecked(false);
    else ranges->button(i-1)->click();
  });
  auto* scopeLabel = new QLabel(quick);
  quickRow->addWidget(growPick);
  quickRow->addSpacing(4);
  quickRow->addWidget(scopeLabel);
  quickRow->addWidget(scopePick);
  if (docked_) {
    auto* line = qobject_cast<QHBoxLayout*>(content->itemAt(content->indexOf(growth)-1)->layout());
    if (line) { line->addWidget(quick); line->addStretch(1); }
    fold->setChecked(app_settings().value("studio/rangeOpen",true).toBool());
    bindText([this]{
      const QStringList labels{panel_text("None","无"),panel_text("Small","小"),panel_text("Large","大")};
      for (int i=0;i<labels.size();++i) expansion_group_->button(i)->setText(labels[i]);
    });
  } else quick->hide();
  auto syncPicks = [this,fold,growPick,scopePick,scopeLabel,ranges] {
    const QStringList labels{panel_text("None","无"),panel_text("Small","小"),panel_text("Large","大"),tr("Full")};
    fold->setText(panel_text("Expand","选区扩展"));
    scopeLabel->setText(panel_text("Context","参考周围像素"));
    for (auto* button : {growPick,scopePick}) {
      auto* menu = button->findChild<QMenu*>();
      const int current = button == growPick ? expansion_group_->checkedId() :
                          include_surroundings_->isChecked() ? ranges->checkedId()+1 : 0;
      button->setText(labels.value(current,labels.first()));
      button->setFixedWidth(std::max(30,button->fontMetrics().horizontalAdvance(button->text())+16));
      button->setAccessibleName((button == growPick ? fold->text() : scopeLabel->text()) + " " + button->text());
      const auto actions = menu->actions();
      int widest = 0;
      for (int i=0; i<actions.size(); ++i) {
        actions[i]->setText(labels[i]);
        actions[i]->setChecked(i == current);
        widest = std::max(widest,menu->fontMetrics().horizontalAdvance(labels[i]));
      }
      menu->setMinimumWidth(widest + 64);
    }
  };
  bindText(syncPicks);
  connect(expansion_group_,&QButtonGroup::idClicked,this,syncPicks);
  auto updateScope = [this, scope, shared_options, rangeHint,ranges,fold,growth,quick,syncPicks] {
    syncPicks();
    const int tab = mode_tabs_->currentIndex();
    const bool visible=tab==RemoveTab || tab==EditTab;
    quick->setVisible(docked_ && visible);
    fold->setVisible(docked_ && visible);
    growth->setVisible(docked_ && visible && fold->isChecked());
    const bool showScope=visible && (!docked_ || fold->isChecked());
    shared_options->setRowVisible(scope,showScope);
    const auto id=ranges->checkedId();
    rangeHint->setText(id==2 ? tr("Whole image") : tr("Adds about %1% of the selection bounds as surrounding area.").arg(id==0 ? 50 : 100));
    shared_options->setRowVisible(rangeHint,showScope && include_surroundings_->isChecked());
  };
  connect(ranges,&QButtonGroup::idClicked,this,[this](int index){
    app_settings().setValue("imageServices/removeScope",index);
    include_surroundings_->setChecked(true);
  });
  include_surroundings_->setChecked(app_settings().value("imageServices/removeIncludeScope", false).toBool());
  connect(include_surroundings_, &QCheckBox::toggled, this, [](bool enabled) {
    app_settings().setValue("imageServices/removeIncludeScope", enabled);
  });
  connect(ranges,&QButtonGroup::idClicked,this,updateScope);
  connect(fold,&QToolButton::toggled,this,updateScope);
  connect(include_surroundings_,&QCheckBox::toggled,this,updateScope);
  connect(mode_tabs_, &QTabWidget::currentChanged, this, updateScope);
  updateScope();
  content->addLayout(shared_options);
  if (docked_) {
    for (auto* form : {create_options, shared_options, config_options, describe_options}) {
      form->setRowWrapPolicy(QFormLayout::WrapAllRows);
      form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    }
    for (auto* row : {create_row_layout, model_row_layout, masked_row_layout}) row->setDirection(QBoxLayout::TopToBottom);
    references_label->setToolTip(references_label->text());
    references_label->setText(tr("References"));
    references_layout->setContentsMargins(0, 0, 0, 0);
    references_layout->setSpacing(2);
    shared_options->setRowWrapPolicy(QFormLayout::WrapLongRows);
    shared_options->setVerticalSpacing(3);
    set_themed_style(*add_button, QStringLiteral("QPushButton { min-height: 18px; padding: 1px 5px; }"));
    if (auto* hint = remove_page->findChild<QLabel*>("openAiImagesRemoveHint")) {
      removal->setToolTip(hint->text());
      hint->hide();
    }
    if (auto* hint = edit_page->findChild<QLabel*>("openAiImagesEditHint")) {
      edit_prompt_edit_->setToolTip(hint->text());
      hint->hide();
    }
    for (auto* page : {create_layout, edit_layout, remove_layout, animate_layout, config_layout, describe_layout}) {
      page->setContentsMargins(0, 2, 0, 0);
      page->setSpacing(3);
    }
    config_layout->setSpacing(6);
    service_form->setVerticalSpacing(4);
    for (auto* combo : findChildren<QComboBox*>()) {
      combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
      combo->setMinimumContentsLength(4);
      combo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }
    expand_blend_slider_->setMinimumWidth(60);
  }
  const auto sync_tab = [this, shared_options, count_row, masked_row, blend_row] {
    const bool masked = mode_tabs_->currentIndex() == EditTab || mode_tabs_->currentIndex() == RemoveTab;
    shared_options->setRowVisible(masked_row, masked);
    if (docked_) shared_options->setRowVisible(blend_row, masked);
    // Variations apply to the image tabs; Describe uses a text model, Config sends nothing.
    const bool images = mode_tabs_->currentIndex() != DescribeTab && mode_tabs_->currentIndex() != ConfigTab;
    shared_options->setRowVisible(count_row, images);
    const int tab = mode_tabs_->currentIndex();
    const auto settings = app_settings();
    const int previous = settings.value(kCountKey, 1).toInt();
    const int count = tab == RemoveTab ? 1 : tab == EditTab ? settings.value("imageServices/editCount", previous).toInt() : previous;
    count_group_->button(std::clamp(count, 1, openai::kMaxImagesPerRequest))->setChecked(true);
    fit_tabs_to_current_page();
    references_box_->setVisible(tab == CreateTab || tab == EditTab || tab == AnimateTab);
    number_references();
    // After the shown and hidden widgets settle, so the minimum is the new tab's.
    QTimer::singleShot(0, this, &OpenAiImagesDialog::fit_height_to_current_tab);
    update_action_button();
  };
  connect(mode_tabs_, &QTabWidget::currentChanged, this, sync_tab);
  // Both option groups share one label column, so their fields start at the same x.
  int label_width = 0;
  std::vector<QWidget*> option_labels;
  for (auto* form : {create_options, shared_options}) {
    for (int row = 0; row < form->rowCount(); ++row) {
      if (auto* item = form->itemAt(row, QFormLayout::LabelRole); item != nullptr && item->widget() != nullptr) {
        option_labels.push_back(item->widget());
        label_width = std::max(label_width, item->widget()->sizeHint().width());
      }
    }
  }
  if (!docked_) for (auto* label : option_labels) {
    label->setMinimumWidth(label_width);
  }

  status_label_ = new QLabel(this);
  status_label_->setObjectName(QStringLiteral("openAiImagesStatusLabel"));
  status_label_->setWordWrap(true);
  status_label_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  status_label_->setTextFormat(Qt::RichText);
  status_label_->setTextInteractionFlags(Qt::TextBrowserInteraction);
  status_label_->setOpenExternalLinks(true);
  set_themed_style(*status_label_, QStringLiteral(R"(
    QLabel[error="true"] { color: @status_error_text; }
  )"));
  content->addWidget(status_label_);
  if (docked_) status_label_->hide();
  last_task_label_ = new QLabel(this);
  last_task_label_->setObjectName("aiLastTaskSummary");
  last_task_label_->setTextFormat(Qt::PlainText);
  last_task_label_->setWordWrap(true);
  last_task_label_->setTextInteractionFlags(Qt::TextSelectableByMouse);
  set_themed_style(*last_task_label_, QStringLiteral("QLabel { background: @field_bg_large; color: @text_primary; border: none; border-left: 3px solid @accent; border-radius: 3px; padding: 7px; }"));
  content->addWidget(last_task_label_);
  dispatch_status_=new QLabel(this);
  dispatch_status_->setTextFormat(Qt::PlainText); dispatch_status_->setWordWrap(true);
  dispatch_status_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  dispatch_status_->setTextInteractionFlags(Qt::TextSelectableByMouse);
  content->addWidget(dispatch_status_); dispatch_status_->hide();

  // The action button fills the row and is named after the operation.
  auto* buttons = new QHBoxLayout();
  stop_button_ = new QPushButton(tr("Stop"), this);
  stop_button_->setObjectName(QStringLiteral("openAiImagesStopButton"));
  stop_button_->setEnabled(false);
  connect(stop_button_, &QPushButton::clicked, this, &OpenAiImagesDialog::cancel_request);
  generate_button_ = new QPushButton(tr("Create"), this);
  generate_button_->setObjectName(QStringLiteral("openAiImagesGenerateButton"));
  generate_button_->setDefault(true);
  generate_button_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  generate_button_->setMinimumHeight(30);
  auto* pending = new QTimer(this);
  pending->setSingleShot(true);
  pending->setInterval(2000);
  auto* cancelPending = new QPushButton(panel_text("× Cancel", "× 取消"), this);
  cancelPending->setAutoDefault(false);
  cancelPending->hide();
  buttons->addWidget(cancelPending);
  const auto endPending = [=, this] {
    pending->stop();
    cancelPending->hide();
    generate_button_->setEnabled(true);
  };
  connect(cancelPending, &QPushButton::clicked, this, endPending);
  connect(mode_tabs_, &QTabWidget::currentChanged, this, [=](int) { if (pending->isActive()) endPending(); });
  connect(generate_button_, &QPushButton::clicked, this, [=, this] {
    if (!docked_ || busy()) { generate(); return; }
    generate_button_->setEnabled(false);
    cancelPending->show();
    pending->start();
  });
  connect(pending, &QTimer::timeout, this, [=, this] {
    endPending();
    if (isVisible()) generate();
  });
  auto* close_button = new QPushButton(tr("Close"), this);
  close_button->setObjectName(QStringLiteral("openAiImagesCloseButton"));
  connect(close_button, &QPushButton::clicked, this, &QDialog::reject);
  buttons->addWidget(stop_button_);
  buttons->addWidget(generate_button_, 1);
  if (docked_) close_button->hide();
  else buttons->addWidget(close_button);
  if (docked_ && window_) {
    auto* footer=new QWidget(this);
    footer->setObjectName("imageSubmitBar");
    buttons->setContentsMargins(6,3,6,5);
    footer->setLayout(buttons);
    content->addWidget(footer);
  } else content->addLayout(buttons);
  wait_bar_ = new QWidget(this);
  wait_bar_->setObjectName("imageWaitBar");
  auto* waitLayout = new QHBoxLayout(wait_bar_);
  waitLayout->setContentsMargins(5, 2, 5, 2);
  wait_label_ = new QLabel(wait_bar_);
  wait_label_->setObjectName("stationWaitText");
  wait_label_->setTextFormat(Qt::PlainText);
  wait_label_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  wait_label_->setFixedHeight(28);
  waitLayout->addWidget(wait_label_, 1);
  auto* stopLatest = new QPushButton(panel_text("Stop", "停止"), wait_bar_);
  waitLayout->addWidget(stopLatest);
  connect(stopLatest, &QPushButton::clicked, this, &OpenAiImagesDialog::stop_latest_selection);
  wait_bar_->hide();
  content->addWidget(wait_bar_);
  selection_history_ = new QPushButton(tr("Selection tasks"), this);
  selection_history_->setObjectName("selectionHistory");
  selection_history_->setCheckable(true);
  selection_history_->hide();
  content->addWidget(selection_history_);
  auto* cards = new QListWidget(this);
  cards->setObjectName("selectionTaskCards");
  cards->setIconSize({48,36});
  cards->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  cards->setUniformItemSizes(true);
  cards->setTextElideMode(Qt::ElideRight);
  cards->hide();
  content->addWidget(cards);
  connect(cards,&QListWidget::itemClicked,this,[this](QListWidgetItem* item){
    const int id = item->data(Qt::UserRole).toInt();
    for (const auto& g : selections_) if (g->id==id && g->session==window_->openai_target_session_id()) {
      window_->recall_openai_selection(g->session,g->snapshot);
      recalled_group_=id;
      show_operation(g->remove ? RemoveTab : EditTab);
      expansion_group_->button(g->expansion)->setChecked(true);
      set_selection_preview(g->original_preview, g->snapshot.selection.boundingRect().size());
      break;
    }
    open_selection_history();
    if (history_dialog_) {
      auto* groups=history_dialog_->findChild<QComboBox*>("selectionGroups");
      groups->setCurrentIndex(groups->findData(item->data(Qt::UserRole)));
    }
  });
  cards->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(cards,&QWidget::customContextMenuRequested,this,[this,cards](QPoint pos){
    auto* item=cards->itemAt(pos);
    if (!item || !window_->openai_can_place_selection()) return;
    const int id=item->data(Qt::UserRole).toInt();
    QMenu menu(cards);
    auto* remove=menu.addAction(tr("Delete task and output layers"));
    if (menu.exec(cards->viewport()->mapToGlobal(pos))==remove) remove_selection_group(id);
  });
  connect(selection_history_, &QPushButton::toggled, this, [this](bool expanded) {
    if (!expanded && history_dialog_) history_dialog_->hide();
    refresh_selection_tasks();
  });
  connect(cards, &QListWidget::itemDoubleClicked, this, [this] { open_selection_history(); });
  auto* history_timer = new QTimer(this);
  connect(history_timer, &QTimer::timeout, this, &OpenAiImagesDialog::refresh_selection_tasks);
  history_timer->setInterval(120);
  connect(this,&OpenAiImagesDialog::selection_history_changed,history_timer,[history_timer]{history_timer->start();});
  connect(history_timer,&QTimer::timeout,this,[this,history_timer]{if(selections_.empty()) history_timer->stop();});
  if (docked_) {
    mode_tabs_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    references_box_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    selection_preview_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    selection_caption_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    content->setAlignment(Qt::AlignTop);
  }

  spinner_timer_ = new QTimer(this);
  spinner_timer_->setInterval(70);
  connect(spinner_timer_, &QTimer::timeout, this, &OpenAiImagesDialog::advance_spinner);
  busy_timer_ = new QTimer(this);
  busy_timer_->setInterval(1000);
  connect(busy_timer_, &QTimer::timeout, this, [this] {
    show_status(submission_status(*client_,tr("%1 (%2 s)").arg(busy_message_).arg(elapsed_.elapsed() / 1000)));
  });
  update_reference_buttons();
  clear_results();
  sync_tab();
  // The dialog is as tall as the current tab needs, which keeps it shorter than the main
  // window's smallest height (about 690 px), so it never covers more than the window it
  // belongs to (Seth, 2026-11-06). QTabWidget's preferred size counts every page, so the
  // height comes from the minimum size, where hidden pages ask for nothing.
  fit_tabs_to_current_page();
  connect(key_edit_, &QLineEdit::textEdited,this,[this,confirmKey] {
    key_edit_->setProperty("entered",true);
    confirmKey->setProperty("draft",QVariant());
    confirmKey->hide();
  });
  connect(endpoint_edit_, &QLineEdit::textChanged, this, [this,confirmKey](const QString& url) {
    if (client_->provider() != openai::Provider::Compatible) return;
    if (key_edit_->property("entered").toBool() && !key_edit_->text().isEmpty()) {
      confirmKey->setProperty("draft",key_edit_->text());
      confirmKey->show();
    }
    key_edit_->clear();
    service_keys_[active_account_].clear();
    client_->set_api_key({});
    if (active_account_>=3) {
      auto settings=app_settings();
      settings.setValue(account_path(active_account_)+"url",url.trimmed());
    } else app_settings().setValue("imageServices/customUrl", url.trimmed());
    app_settings().remove(account_path(active_account_)+"keyEndpoint");
  });
  connect(service_model_, &QLineEdit::textEdited, this, [this](const QString& model) {
    if (model!=service_model_->text()) return;
    app_settings().setValue(active_account_>=3 ? account_path(active_account_)+"model" : client_->provider()==openai::Provider::Seedream ? "imageServices/arkModel" : "imageServices/customModel", model.trimmed());
  });
  connect(provider_combo_, &QComboBox::currentIndexChanged, this, [=,this](int index) {
    if (busy()) {
      QSignalBlocker guard(provider_combo_);
      provider_combo_->setCurrentIndex(active_account_);
      return;
    }
    if (key_edit_->isModified()) save_remembered_key();
    if (active_account_ == 0) remember_openai_ = remember_check_->isChecked();
    cache_account_key(active_account_, key_edit_->text(), QUrl(endpoint_edit_->text().trimmed(), QUrl::StrictMode));
    active_account_=index;
    account_name->setText(provider_combo_->itemText(index));
    if (!selecting_from_strip_) {
      for (auto* check:account_checks_->buttons()) check->setChecked(account_checks_->id(check)==index);
    }
    refresh_key_state();
    const auto provider = account_provider(index);
    client_->set_api_key({});
    client_->set_provider(provider);
    const bool original = provider == openai::Provider::OpenAI;
    const bool ark = provider == openai::Provider::Seedream;
    auto settings = app_settings();
    if (!original) service_model_->setText(ark ? settings.value("imageServices/arkModel", openai::kSeedreamModel).toString()
                                               : settings.value("imageServices/customModel").toString());
    {
      QSignalBlocker guard(endpoint_edit_);
      endpoint_edit_->setText(ark ? openai::ark_base(settings.value(account_path(index)+"url").toString()) : settings.value("imageServices/customUrl").toString());
    }
    if (index>=3) {
      if (!original) service_model_->setText(settings.value(account_path(index)+"model",ark ? QString::fromLatin1(openai::kSeedreamModel) : QString()).toString());
      if (!original && !ark) {
        QSignalBlocker guard(endpoint_edit_);
        endpoint_edit_->setText(settings.value(account_path(index)+"url").toString());
      }
    }
    if (!original) service_model_->setText(openai::image_model(endpoint_edit_->text(),service_model_->text()));
    presetButton->setVisible(account_workbench_visible_ && provider==openai::Provider::Compatible);
    selectionHint->setVisible(!presetButton->isHidden());
    confirmKey->hide();
    confirmKey->setProperty("draft",QVariant());
    key_edit_->setProperty("entered",false);
    client_->set_base_url(original ? openai_url_ : QUrl(endpoint_edit_->text()));
    if (original) {
      const auto setting = index==0 ? QString::fromLatin1(kModelKey) : account_path(index)+"model";
      const auto saved = settings.value(setting,openai::default_model()).toString();
      if (model_combo_->findData(saved)<0) model_combo_->addItem(saved,saved);
      select_data(*model_combo_,saved);
      auto* model_items = qobject_cast<QStandardItemModel*>(model_combo_->model());
      for (int row=0; row<model_combo_->count(); ++row) model_items->item(row)->setEnabled(true);
    }
    const auto key = cached_account_key(index, QUrl(endpoint_edit_->text().trimmed(), QUrl::StrictMode));
    key_edit_->setText(index==1 && endpoint_edit_->text()==openai::kArkBaseUrl && key.isEmpty() ? qEnvironmentVariable("ARK_API_KEY") : key);
    key_edit_->setPlaceholderText(original ? QStringLiteral("sk-...") : tr("API key for this service"));
    if (original && account_workbench_visible_) {
      const QSignalBlocker guard(endpoint_edit_);
      endpoint_edit_->setText(client_->base_url().toString());
    }
    service_form->setRowVisible(endpoint_edit_, account_workbench_visible_ || !original);
    endpoint_edit_->setReadOnly(ark || original);
    compatible_model_form->setRowVisible(service_model_, !original);
    extraModels->setVisible(!original);
    if (!original) populateModels(index);
    config_options->setRowVisible(model_row, original);
    if (auto* hint=findChild<QLabel*>("openAiImagesConfigHint")) hint->setVisible(original && !account_workbench_visible_);
    for (auto* field : {static_cast<QWidget*>(remember_check_), static_cast<QWidget*>(storage_info),
                        static_cast<QWidget*>(key_link), static_cast<QWidget*>(check_button_)}) field->setVisible(original);
    if (ark && ark_store_) { remember_check_->show(); storage_info->show(); }
    if (account_workbench_visible_) {
      check_button_->show();
      key_link->hide();
    }
    {
      QSignalBlocker guard(remember_check_);
      remember_check_->setChecked(original ? remember_openai_ : ark && ark_store_ && settings.value("imageServices/rememberArk",true).toBool());
    }
    if (index>=2) {
      const bool available=bool(account_stores_.value(index));
      QSignalBlocker guard(remember_check_);
      remember_check_->setChecked(available && settings.value(account_path(index)+"remember",false).toBool());
      remember_check_->setVisible(available);
      storage_info->hide();
    }
    refresh_key_state();
    auto* alt_note = config_page->findChild<QLabel*>("imageServiceKeyNote");
    if (!alt_note) {
      alt_note = new QLabel(tr("This service key is kept for this session."), config_page);
      alt_note->setObjectName("imageServiceKeyNote");
      alt_note->setWordWrap(true);
      config_layout->insertWidget(config_layout->indexOf(account_name)+1,alt_note);
    }
    alt_note->setVisible(index>=2 ? !account_stores_.value(index) : !original && !(ark && ark_store_));
    for (int tab : {AnimateTab, DescribeTab}) {
      mode_tabs_->setTabEnabled(tab, original);
      if (auto* button=findChild<QToolButton*>(QStringLiteral("openAiOperation%1").arg(tab))) button->setEnabled(original);
    }
    if (!original && (mode_tabs_->currentIndex()==AnimateTab || mode_tabs_->currentIndex()==DescribeTab)) mode_tabs_->setCurrentIndex(RemoveTab);
    refresh_pricing();
    show_status({});
    settings.setValue("imageServices/provider", index);
  });
  auto* list = new QListWidget(accounts);
  list->setObjectName("apiAccountList");
  list->setIconSize({34,34});
  list->setWordWrap(true);
  list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* left = new QVBoxLayout(accounts);
  left->setContentsMargins(14,14,14,14);
  auto* servicesHeading=new QLabel(accounts);
  bindText([servicesHeading] { servicesHeading->setText(panel_text("Services and accounts","服务与账户")); });
  left->addWidget(servicesHeading);
  left->addWidget(list);
  auto* new_account = new QToolButton(accounts);
  bindText([new_account] { new_account->setText(panel_text("+ Add account","＋ 添加账户")); });
  new_account->setPopupMode(QToolButton::InstantPopup);
  new_account->setMenu(account_menu);
  new_account->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
  left->addWidget(new_account);
  auto* right = new QVBoxLayout(resources);
  right->setContentsMargins(14,14,14,14);
  auto* linksHeading=new QLabel(resources);
  bindText([linksHeading] { linksHeading->setText(panel_text("Official links","官方链接")); });
  right->addWidget(linksHeading);
  auto* links = new QLabel(resources);
  links->setObjectName("apiOfficialLinks");
  links->setWordWrap(true);
  links->setTextFormat(Qt::RichText);
  links->setTextInteractionFlags(Qt::TextBrowserInteraction);
  links->setOpenExternalLinks(true);
  right->addWidget(links);
  auto* reference_price = new QLabel(resources);
  reference_price->setTextFormat(Qt::RichText);
  reference_price->setWordWrap(true);
  right->addWidget(reference_price);
  right->addStretch();

  auto* save = new QPushButton(editor);
  bindText([save] { save->setText(panel_text("Save configuration","保存配置")); });
  save->setObjectName("apiAccountSave");
  save->hide();
  auto* actions = new QHBoxLayout;
  actions->addWidget(check_button_);
  auto* readModels = new QPushButton(editor);
  readModels->setObjectName("apiReadModels");
  bindText([readModels] { readModels->setText(panel_text("Read models","读取模型列表")); });
  actions->addWidget(readModels);
  connect(readModels, &QPushButton::clicked, this, [this] {
    if (busy()) return;
    const auto base = openai::image_base(client_->provider()==openai::Provider::OpenAI
        ? client_->base_url().toString() : endpoint_edit_->text());
    if (base==openai::kQwenPlan || base==openai::kArkPlan) {
      show_status(panel_text("Use the plan presets.","套餐接口请使用内置备选模型。"));
      return;
    }
    if (base=="https://api.bfl.ai/v1") client_->set_base_url(QUrl(base));
    else if (take_api_key(true).isEmpty()) return;
    set_busy(true,panel_text("Reading models…","正在读取模型列表…"));
    client_->list_models([this,account=active_account_](const QStringList& ids) {
      set_busy(false);
      if (ids.isEmpty()) {
        show_status(panel_text("No image models returned. Existing choices kept.","未获取到图像模型，保留已配置的模型。"),true);
        return;
      }
      app_settings().setValue(account_path(account)+"imageModelChoices",ids);
      if (account==active_account_ && client_->provider()!=openai::Provider::OpenAI) {
        auto* menu = new QMenu(service_model_);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        for (const auto& id : ids) {
          auto* action = menu->addAction(id);
          connect(action,&QAction::triggered,this,[this,id,account] {
            if (account==active_account_) service_model_->setText(id);
          });
        }
        menu->popup(service_model_->mapToGlobal(service_model_->rect().bottomLeft()));
      }
      emit account_catalog_changed();
      show_status(panel_text("Found %1 models. Access not verified.","发现 %1 个模型，尚未验证生图权限。").arg(ids.size()));
    },[this](const QString& error) { set_busy(false); show_error(error,client_->last_error_help()); });
  });
  actions->addWidget(key_state_,1);
  actions->addWidget(save);
  config_layout->addStretch();
  config_layout->addLayout(actions);
  set_themed_style(*config_page, QStringLiteral(R"(
    QFrame#apiAccountSidebar, QFrame#apiAccountResources, QFrame#apiAccountEditor[workbench="true"] {
      background:@field_bg_large; border:1px solid @field_border; border-radius:12px;
    }
    QLabel#apiAccountTitle {font-size:23px; font-weight:bold; padding-bottom:6px;}
    QFrame#apiAccountEditor[workbench="true"] QWidget#apiAccountKeyActions,
    QFrame#apiAccountEditor[workbench="true"] QWidget#apiAccountModelFields,
    QFrame#apiAccountEditor[workbench="true"] QWidget#apiAccountPurposes,
    QFrame#apiAccountEditor[workbench="true"] QLabel,
    QFrame#apiAccountEditor[workbench="true"] QCheckBox {background:transparent;}

    QListWidget#apiAccountList {background:transparent; border:0; outline:0;}
    QListWidget#apiAccountList::item {
      background:@panel_inset_bg; border:1px solid @field_border; border-radius:8px;
      padding:7px; margin:2px 7px 2px 0; min-height:42px;
    }
    QListWidget#apiAccountList::item:hover {border-color:@accent;}
    QListWidget#apiAccountList::item:selected {background:@tab_selected_bg; color:@text_primary; border-color:@icon_success;}
    QFrame#apiAccountEditor[workbench="true"] QLineEdit,
    QFrame#apiAccountEditor[workbench="true"] QComboBox {padding:5px 7px; border-radius:0;}
    QPushButton#apiAccountSave:enabled {color:@text_primary; border:1px solid @icon_success; padding:6px 14px; border-radius:7px;}
  )"));

  const auto update_roles = [=,this] {
    const auto settings = app_settings();
    const auto path = account_path(active_account_);
    const QSignalBlocker studio_block(studio_use), dealer_block(dealer_use), assistant_block(assistant_use);
    studio_use->setChecked(settings.value(path+"studioEnabled",true).toBool());
    dealer_use->setChecked(settings.value(path+"dealerDefault",true).toBool());
    assistant_use->setChecked(settings.value("imageServices/assistantImageAccount").toString()==path);
  };
  connect(studio_use,&QCheckBox::toggled,this,[this](bool on) {
    app_settings().setValue(account_path(active_account_)+"studioEnabled",on);
  });
  connect(dealer_use,&QCheckBox::toggled,this,[this](bool on) {
    app_settings().setValue(account_path(active_account_)+"dealerDefault",on);
  });
  connect(assistant_use,&QCheckBox::toggled,this,[this](bool on) {
    auto settings = app_settings();
    if (on) settings.setValue("imageServices/assistantImageAccount",account_path(active_account_));
    else settings.remove("imageServices/assistantImageAccount");
  });
  connect(save,&QPushButton::clicked,this,[this] {
    if (busy()) return;
    if (!key_edit_->text().trimmed().isEmpty() && take_api_key().isEmpty()) return;
    if (remember_check_->isChecked() && key_edit_->isModified() && !key_edit_->text().trimmed().isEmpty()) return;
    cache_account_key(active_account_, key_edit_->text().trimmed(), QUrl(endpoint_edit_->text().trimmed(), QUrl::StrictMode));
    if (active_account_==0) save_settings();
    else if (client_->provider()==openai::Provider::OpenAI)
      app_settings().setValue(account_path(active_account_)+"model",model_combo_->currentData());
    app_settings().sync();
    show_status(panel_text("Configuration saved","配置已保存"));
    emit account_configuration_saved();
    emit account_catalog_changed();
  });

  const auto refresh_accounts = [=,this] {
    if (!account_workbench_visible_) return;
    const QSignalBlocker blocked(list);
    list->clear();
    const auto available = generation_accounts();
    int selection = -1;
    const auto add_account_row = [&](int index) {
      const auto& account = available[index];
      const auto state = verified_accounts_.contains(index) ? panel_text("Verified","已验证") :
          account.key.isEmpty() ? panel_text("Not configured","未配置") : panel_text("Ready to check","待验证");
      auto* item = new QListWidgetItem(model_portrait(account.artwork_identity()),account.name+'\n'+state,list);
      item->setData(Qt::UserRole,index);
      item->setToolTip(account.name);
      if (index==active_account_) selection = list->count()-1;
    };
    add_account_row(0);
    add_account_row(1);
    const struct { QString marker; QString caption; int preset; } featured[] = {
      {QStringLiteral("qwen-image"),panel_text("Alibaba Cloud Model Studio","阿里云百炼"),3},
      {QStringLiteral("hy-image"),panel_text("Tencent Hunyuan","腾讯混元"),7}
    };
    QSet<int> pinned;
    for (const auto& item : featured) {
      int existing = -1;
      for (int i=2; i<available.size(); ++i) {
        if (available[i].model.contains(item.marker,Qt::CaseInsensitive)) { existing=i; break; }
      }
      if (existing>=0) {
        pinned.insert(existing);
        add_account_row(existing);
      } else {
        const auto featuredId=QUuid::createUuidV5(dealerAccountNamespace,
            QByteArray(item.preset==7 ? "hunyuan" : "qwen")).toString(QUuid::WithoutBraces);
        if (app_settings().value("imageAccounts/suppressed/"+featuredId).toBool()) continue;
        auto* row = new QListWidgetItem(model_portrait(item.preset==7 ? QStringLiteral("appicon-hunyuan") : QStringLiteral("appicon-qwen")),item.caption+'\n'+panel_text("Not configured","未配置"),list);
        row->setData(Qt::UserRole,-1);
        row->setData(Qt::UserRole+1,item.preset);
      }
    }
    for (int i=2; i<available.size(); ++i)
      if (!pinned.contains(i)) add_account_row(i);
    list->setCurrentRow(selection);
    account_title->setText(provider_combo_->currentText());
    if (active_account_>=0 && active_account_<available.size())
      portraitButton->setIcon(model_portrait(available[active_account_].artwork_identity()));
  };
  list->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(list,&QWidget::customContextMenuRequested,this,[=,this](QPoint pos) {
    const auto* row = list->itemAt(pos);
    if (!row || row->data(Qt::UserRole).toInt()<0) return;
    const int index=row->data(Qt::UserRole).toInt();
    const auto path=account_path(index);
    const auto id=provider_combo_->itemData(index).toString();
    const auto name=provider_combo_->itemText(index);
    const auto key=path+"portraitOverride";
    QMenu menu(list);
    QAction* remove=nullptr;
    if (index>=3 && !QUuid(id).isNull()) {
      remove=menu.addAction(panel_text("Delete account…","删除账户…"));
      remove->setObjectName("deleteImageAccount");
      remove->setEnabled(!busy());
      menu.addSeparator();
    }
    auto* library = new PortraitLibraryMenu(&menu, [this, refresh_accounts]{ refresh_accounts(); emit account_catalog_changed(); });
    library->setTitle(panel_text("App icons and uploads","应用图标与已上传头像"));
    fillPortraitLibrary(library);
    auto* upload = menu.addAction(panel_text("Upload portrait…","上传头像…"));
    addPortraitDeletion(&menu,key);
    auto* reset = menu.addAction(panel_text("Restore default portrait","恢复默认头像"));
    for (const auto* id : {"openai","seed","grok","relay","qwen","deepseek","claude","kimi","glm","gemini","hunyuan","baidu","mimo","minimax","flux"}) {
      auto* choice = menu.addAction(model_portrait(id),QString::fromLatin1(id));
      choice->setIconVisibleInMenu(true);
      choice->setData(QString::fromLatin1(id));
    }
    if (const auto* choice = menu.exec(list->viewport()->mapToGlobal(pos))) {
      if (choice == remove) {
        QMessageBox confirm(QMessageBox::Warning,panel_text("Delete account","删除账户"),
            panel_text("Delete “%1” from Patchy Station?","从 Patchy Station 删除账户「%1」？").arg(name),
            QMessageBox::Cancel,list);
        confirm.setTextFormat(Qt::PlainText);
        confirm.setInformativeText(panel_text(
            "This removes the local configuration and saved API key. Your provider account is unaffected.",
            "将移除本机配置和已保存的 API 密钥。服务商那边的账户不受影响。"));
        auto* accept=confirm.addButton(panel_text("Delete","删除"),QMessageBox::DestructiveRole);
        confirm.setDefaultButton(QMessageBox::Cancel);
        confirm.exec();
        if (confirm.clickedButton()!=accept || busy()) return;
        const int target=provider_combo_->findData(id);
        if (target<3) return;
        auto settings=app_settings();
        auto ids=settings.value("imageAccounts/list").toStringList();
        if (!ids.removeAll(id)) return;
        if (auto store=account_stores_.value(target); store && !store->clear()) {
          QMessageBox::warning(list,confirm.windowTitle(),panel_text(
              "Could not remove the saved key. The account was kept.","未能移除已保存的密钥，账户已保留。"));
          return;
        }
        forgetProfile(target);
        settings.setValue("imageAccounts/list",ids);
        settings.setValue("imageAccounts/suppressed/"+id,true);
        settings.remove(path.chopped(1));
        settings.remove("imageServices/dealerChecking/"+path.chopped(1));
        settings.remove("imageServices/dealerVersion/"+path.chopped(1));
        settings.setValue("imageServices/provider",active_account_);
        for (const QString op : {"imageServices/edit/","imageServices/remove/"}) {
          auto enabled=settings.value(op+"enabled").toStringList();
          if (enabled.removeAll(path)) settings.setValue(op+"enabled",enabled);
          if (settings.value(op+"active").toString()==path)
            settings.setValue(op+"active",enabled.isEmpty()?account_path(0):enabled.first());
        }
        for (const QString setting : {"imageServices/dealerCheckedSeats","imageServices/dealerSeatOrder"}) {
          auto seats=settings.value(setting).toStringList();
          if (seats.removeIf([&](const QString& seat){return seat.startsWith(path);}))
            settings.setValue(setting,seats);
        }
        settings.sync();
        emit account_catalog_changed();
        profilesRemoved->trigger();
        return;
      }
      if (choice->property("deletePortrait").isValid()) {
        if (deleteUploadedPortrait(this,choice->property("deletePortrait").toString())) {
          refresh_accounts();
          emit account_catalog_changed();
        }
        return;
      }
      if (choice == upload) {
        const auto portrait=chooseAccountPortrait(list);
        if (portrait.isEmpty()) return;
        app_settings().setValue(key,portrait);
      } else if (choice == reset) app_settings().remove(key);
      else app_settings().setValue(key,choice->data());
      refresh_accounts();
    }
  });
  const auto refresh_resources = [=,this] {
    if (!account_workbench_visible_) return;
    const auto provider = client_->provider();
    const auto host = client_->base_url().host();
    QString keys, docs, price;
    const auto base=openai::image_base(client_->base_url().toString());
    if (base==openai::kArkPlan) {
      keys="https://ark.volcengine.com/region:cn-beijing/subscription/agent-plan";
      docs="https://docs.volcengine.com/docs/ark/agent-plan-personal-visual-models?lang=zh";
      price="https://docs.volcengine.com/docs/ark/agent-plan-personal-plan-overview?lang=zh";
    } else if (base==openai::kQwenPlan) {
      keys="https://bailian.console.aliyun.com/cn-beijing/subscription/token-plan/personal";
      docs="https://help.aliyun.com/zh/model-studio/token-plan-image-generation";
      price="https://help.aliyun.com/zh/model-studio/token-plan-faq";
    } else if (provider==openai::Provider::OpenAI) {
      keys = "https://platform.openai.com/api-keys";
      docs = "https://developers.openai.com/api/docs/";
      price = "https://openai.com/api/pricing/";
    } else if (provider==openai::Provider::Seedream) {
      keys = "https://ark.volcengine.com/region:cn-beijing/apiKey";
      docs = "https://docs.volcengine.com/docs/ark/seedream-5-5?lang=zh";
      price = "https://docs.volcengine.com/docs/ark/model-pricing?lang=zh";
    } else if (host=="generativelanguage.googleapis.com") {
      keys="https://aistudio.google.com/api-keys";
      docs="https://ai.google.dev/gemini-api/docs/image-generation";
      price="https://ai.google.dev/gemini-api/docs/pricing";
    } else if (host=="api.bfl.ai") {
      keys="https://dashboard.bfl.ai/";
      docs="https://docs.bfl.ai/quick_start/get_started";
      price="https://docs.bfl.ai/quick_start/pricing";
    } else if (host=="tokenhub.tencentmaas.com") {
      keys="https://console.cloud.tencent.com/tokenhub/apikey?regionId=1";
      docs="https://cloud.tencent.com/document/product/1823/130090";
      price="https://cloud.tencent.com/product/hunyuan";
    } else if (host=="api.x.ai" || host=="api.grok.com") {
      keys = "https://console.x.ai/";
      docs = "https://docs.grok.com/developers/model-capabilities/images/generation";
      price = "https://docs.grok.com/developers/models";
    } else if (host=="api.minimax.cn") {
      keys="https://platform.minimaxi.com/";
      docs="https://platform.minimaxi.com/docs/api-reference/image-generation-t2i";
      price="https://platform.minimaxi.com/";
    } else if (host=="api.minimax.io") {
      keys = "https://platform.minimax.io/user-center/basic-information/interface-key";
      docs = "https://platform.minimax.io/docs";
      price = "https://platform.minimax.io/docs/pricing/overview";
    } else if (host=="openrouter.ai") {
      keys = "https://openrouter.ai/settings/keys";
      docs = "https://openrouter.ai/docs";
      price = "https://openrouter.ai/models";
    } else if (host=="dashscope.aliyuncs.com" || host.endsWith(".dashscope.aliyuncs.com")) {
      keys = "https://help.aliyun.com/zh/model-studio/get-api-key";
      docs = "https://help.aliyun.com/zh/model-studio/";
      price = "https://help.aliyun.com/zh/model-studio/model-pricing";
    }
    const auto anchor = [](const QString& url, const QString& caption) {
      return QStringLiteral("<p><a style='color:@icon_success' href='%1'>%2 ↗</a></p>").arg(url,caption.toHtmlEscaped());
    };
    set_themed_label_text(*links,keys.isEmpty() ?
        panel_text("Use the links supplied by your gateway.","请使用该网关提供的官网与定价链接。").toHtmlEscaped() :
        anchor(keys,panel_text("Get an API key","获取 API 密钥")) +
        anchor(docs,panel_text("Website and developer docs","网站与开发文档")) +
        anchor(price,panel_text("View official pricing","查看官方定价")));
    auto model = provider==openai::Provider::OpenAI ? model_combo_->currentData().toString() : service_model_->text();
    auto details = tr("See your provider for this model’s rates.").toHtmlEscaped();
    const auto aliases = openai::image_model_choices();
    if (provider==openai::Provider::OpenAI && aliases.contains(model) && openai::supports_extended_image_quality(model)) {
      // Official image-generation calculator, 1024 x 1024 standard output.
      const bool latest=model.startsWith("gpt-image-2.6-");
      const QHash<QString,int> tokens{{"low",latest?824:196},{"medium",latest?1449:439},{"high",1756},{"xhigh",3122},{"max",7024}};
      const auto quality=quality_combo_->currentData().toString();
      const auto usd=[](int tokens) { return QString::number(tokens*30./1000000.,'f',5); };
      const auto estimate=tokens.contains(quality) ? "$"+usd(tokens.value(quality)) :
          "$"+usd(tokens.value("low"))+" – $"+usd(tokens.value("max"));
      const auto perImage = panel_text("Estimated output per image: %1 · 1024 × 1024 · %2. Prompt and reference image input cost extra.","预计每张输出 %1 美元 · 1024 × 1024 · %2。提示词和参考图的输入费另计。").arg(estimate,quality_combo_->currentText());
      details = "<p><b>"+perImage+"</b></p>"+QStringLiteral(
          "<p>%1</p><table width='100%' cellspacing='6'>"
          "<tr><td>%2</td><td align='right'>$5</td></tr>"
          "<tr><td>%3</td><td align='right'>$8</td></tr>"
          "<tr><td>%4</td><td align='right'>$30</td></tr></table>")
          .arg(panel_text("Reference prices · USD per million tokens","参考价 · 美元 / 百万 token"),
               panel_text("Text input","文字输入"),panel_text("Image input","图像输入"),
               panel_text("Image output","图像输出"));
    } else if (provider==openai::Provider::Seedream && (model==openai::kSeedreamModel || model=="doubao-seedream-5-5")) {
      details = panel_text("Input per image","每张参考图") + QStringLiteral("　¥0.05<br><br>") +
        panel_text("Output per image","每张输出图") + QStringLiteral("<br>≤ 2.61 MP　¥0.13<br>2.61–4.63 MP　¥0.23<br>4.63–8.30 MP　¥0.52");
    }
    if ((host=="api.hiapi.sh" || host=="api.hiapi.ai") && model=="grok-imagine-image-2.0/image-to-image") {
      details = panel_text("Reference: US$0.065 per successful image. Check the current rate with HiAPI.","每张成功出图参考价 0.065 美元。以 HiAPI 当前报价为准。");
      details += "<p>"+anchor("https://hiapi.ai/en/blog/grok-imagine-image-2-image-to-image-api-guide",panel_text("HiAPI model example","HiAPI 模型填写示例"))+"</p>";
    }
    if (base==openai::kArkPlan || base==openai::kQwenPlan)
      details=panel_text("Use a dedicated Plan key and a supported model. No automatic fallback to metered API.","请使用套餐专属密钥和套餐模型。不会自动切换到按量接口。");
    details += QStringLiteral("<hr><p><b>%1</b></p>").arg(panel_text("Setup guide","填写指引"));
    if (key_edit_->text().trimmed().isEmpty()) {
      QString guide;
      if (base==openai::kArkPlan) guide=panel_text("① Activate Agent Plan in Volcengine Ark and copy its dedicated key.\n② Select Agent Plan and a supported Seedream model. Avoid pay-as-you-go keys.","① 在火山方舟开通 Agent Plan，从套餐页面复制专属密钥。\n② 选择火山引擎 Agent Plan 和套餐支持的 Seedream 模型，勿混用按量密钥。");
      else if (base==openai::kQwenPlan) guide=panel_text("① Activate Token Plan in Alibaba Cloud Model Studio and create a dedicated plan key.\n② Select Token Plan and a supported image model. Avoid pay-as-you-go keys.","① 在阿里云百炼开通 Token Plan，在套餐页创建并复制专属密钥。\n② 选择阿里云百炼 Token Plan，核对套餐支持的图像模型，勿混用按量密钥。");
      else if (host=="api.openai.com") guide=panel_text("① Select a project in OpenAI Platform and create a secret key under API Keys.\n② Check API billing and image access. Keep the preset URL.","① 登录 OpenAI Platform，选择项目，在 API Keys 创建并复制密钥。\n② 确认项目已开通 API 计费及图像模型权限，保留默认地址。");
      else if (host=="ark.cn-beijing.volces.com") guide=panel_text("① Create an API key in your Beijing project in Volcengine Ark.\n② Enable Seedream, select pay-as-you-go and use the model or endpoint ID.","① 登录火山方舟，选择北京地域和项目，在 API Key 管理创建密钥。\n② 确认已开通 Seedream，选按量付费，使用模型 ID 或接入点 ID。");
      else if (host=="dashscope.aliyuncs.com") guide=panel_text("① Create a Model Studio API key in the Beijing region and workspace.\n② Check Qwen Image access and keep the Beijing pay-as-you-go URL.","① 登录阿里云百炼，选择华北 2（北京）及业务空间，在 API Key 页面创建密钥。\n② 确认有千问图像权限，选按量付费，保持北京接口地址。");
      else if (host=="api.x.ai" || host=="api.grok.com") guide=panel_text("① Select a team in xAI Console and create a key under API Keys.\n② Check team credits and permissions, then choose a Grok image model.","① 登录 xAI Console，选择团队，在 API Keys 创建并复制密钥。\n② 确认团队有可用额度和图像权限，选择 Grok 图像模型。");
      else if (host=="generativelanguage.googleapis.com") guide=panel_text("① In Google AI Studio, select a project under API Keys and copy or create a key.\n② Create or import a project if needed. Check billing for the chosen image model.","① 登录 Google AI Studio，在 API Keys 选择项目并复制或创建密钥。\n② 没有项目时先创建或导入，再确认项目已启用所选图像模型所需的计费。");
      else if (host=="api.bfl.ai") guide=panel_text("① Verify your email and create a key in the Black Forest Labs dashboard.\n② Check credits and select an available FLUX model. Keep the preset URL.","① 注册 Black Forest Labs，验证邮箱后登录 Dashboard，在 API Keys 创建密钥。\n② 确认账户有可用点数，选择可用的 FLUX 模型并保留默认地址。");
      else if (host=="tokenhub.tencentmaas.com") guide=panel_text("① Create a key under API Key Management in Tencent Cloud TokenHub.\n② Grant access to the Hunyuan image model. Use the TokenHub key, not a cloud SecretId.","① 登录腾讯云 TokenHub，在 API Key 管理中新建密钥。\n② 允许访问所选混元图像模型，使用 TokenHub 密钥，勿填云账号 SecretId。");
      else guide=panel_text("① Get a key, base URL and model ID from your provider.\n② Match the protocol and enter the URL. Only send keys to trusted hosts.","① 在服务商控制台创建密钥，复制其提供的接口地址和模型 ID。\n② 选择匹配的协议并填写地址。只向可信地址提交对应密钥。");
      details += "<p>"+guide.toHtmlEscaped().replace("\n","<br>")+"</p>";
    }
    details += panel_text("1. Base URL — copy the HTTPS API base including its version.","1. 接口地址　从服务商示例复制 HTTPS 基础地址，保留版本路径。");
    if (!client_->base_url().isEmpty()) details += "<br>" + client_->base_url().toDisplayString(QUrl::RemoveUserInfo | QUrl::RemoveQuery | QUrl::RemoveFragment).toHtmlEscaped();
    details += "<p>"+panel_text("2. API key — copy the complete key from the provider console.","2. API 密钥　在服务商控制台点复制，粘贴完整密钥。401 时优先重新复制。")+"</p>";
    details += panel_text("3. Model ID — copy the exact ID from the model’s API example.","3. 模型 ID　复制模型 API 示例中的完整标识，保留斜线和后缀。");
    if (!model.isEmpty()) details += "<br>"+model.toHtmlEscaped();
    reference_price->setText(QStringLiteral("<hr><p><b>%1</b></p>%2").arg(model.toHtmlEscaped(),details));
  };
  auto* library = new PortraitLibraryMenu(portraits, [this, refresh_accounts]{ refresh_accounts(); emit account_catalog_changed(); });
  bindText([library]{library->setTitle(panel_text("App icons and uploads","应用图标与已上传头像"));});
  connect(library,&QMenu::aboutToShow,library,[library]{fillPortraitLibrary(library);});
  auto* uploadPortrait=portraits->addAction(QString());
  bindText([uploadPortrait]{uploadPortrait->setText(panel_text("Upload portrait…","上传头像…"));});
  portraits->setStyleSheet("QMenu::icon {left:9px;width:26px;height:26px;} QMenu::item {min-height:30px;}");
  auto* deleteCurrent=portraits->addAction(QString());
  connect(portraits,&QMenu::aboutToShow,this,[=,this] {
    const auto value=app_settings().value(account_path(active_account_)+"portraitOverride").toString();
    deleteCurrent->setVisible(value.startsWith("portrait-png:"));
    deleteCurrent->setText(panel_text("Delete current avatar…","删除当前头像…"));
    deleteCurrent->setProperty("deletePortrait",value);
  });
  auto* resetPortrait=portraits->addAction(QString());
  bindText([resetPortrait]{resetPortrait->setText(panel_text("Restore default portrait","恢复默认头像"));resetPortrait->setToolTip(resetPortrait->text());});
  for (const auto* id:{"openai","seed","grok","relay","qwen","deepseek","claude","kimi","glm","gemini","hunyuan","baidu","mimo","minimax","flux"}) {
    const auto label=QString::fromLatin1(id);
    auto* option=portraits->addAction(model_portrait(label),label);
    option->setIconVisibleInMenu(true);
    option->setData(label);
    bindText([option,label]{option->setText(label=="seed"?panel_text("Doubao","豆包"):label=="relay"?panel_text("Custom","自定义"):label);option->setToolTip(option->text());});
  }
  connect(portraits,&QMenu::triggered,this,[=,this](QAction* action) {
    const auto key=account_path(active_account_)+"portraitOverride";
    if (action->property("deletePortrait").isValid()) {
      if (!deleteUploadedPortrait(this,action->property("deletePortrait").toString())) return;
    } else if (action==uploadPortrait) {
      const auto portrait=chooseAccountPortrait(this);
      if (portrait.isEmpty()) return;
      app_settings().setValue(key,portrait);
    } else if (action->data().isValid()) app_settings().setValue(key,action->data());
    else app_settings().remove(key);
    refresh_accounts();
    emit account_catalog_changed();
  });
  connect(presetMenu,&QMenu::aboutToShow,this,[=,this] {
    presetMenu->clear();
    if (client_->provider()!=openai::Provider::Compatible) return;
    const auto endpoint=QUrl(endpoint_edit_->text().trimmed());
    auto* modes=presetMenu->addMenu(panel_text("Protocol","接口协议"));
    for (const auto& mode : QStringList{"auto","openai","tasks"}) {
      auto* action=modes->addAction(mode=="auto" ? panel_text("Automatic","智能兼容") :
          mode=="tasks" ? panel_text("Async tasks","异步任务") : QStringLiteral("OpenAI Images"));
      action->setCheckable(true);
      action->setChecked(openai::gateway_mode(endpoint)==mode);
      connect(action,&QAction::triggered,this,[endpoint,mode]{openai::set_gateway_mode(endpoint,mode);});
    }
    auto* remove=presetMenu->addAction(panel_text("Remove current model","移除当前模型"));
    connect(remove,&QAction::triggered,this,[this]{
      if (busy()) return;
      auto settings=app_settings();
      const auto path=account_path(active_account_);
      const auto id=service_model_->text().trimmed();
      for (const auto* suffix: {"imageModelChoices","extraModels"}) {
        auto ids=settings.value(path+suffix).toStringList();
        ids.removeAll(id);
        settings.setValue(path+suffix,ids);
      }
      service_model_->clear();
      settings.setValue(active_account_>=3 ? path+"model" : QStringLiteral("imageServices/customModel"),QString());
      refresh_key_state();
    });
    const auto add=[&](const QString& label,const QString& base,const QString& model) {
      auto* item=presetMenu->addAction(label+" · "+model);
      item->setCheckable(true);
      item->setChecked(openai::image_base(endpoint_edit_->text())==base && service_model_->text()==model);
      item->setData(QStringList{base,model});
    };
    add("HiAPI","https://api.hiapi.sh/v1","grok-imagine-image-2.0/image-to-image");
    add(panel_text("Doubao API","豆包 API"),openai::kArkBaseUrl,openai::kSeedreamModel);
    for (const auto& id:openai::ark_plan_models()) add(panel_text("Volcengine Agent Plan","火山引擎 Agent Plan"),openai::kArkPlan,id);
    if (client_->provider()!=openai::Provider::Compatible) return;
    presetMenu->addSeparator();
    for (const auto& id : openai::qwen_models(openai::kQwenNative))
      add(panel_text("Qwen API","千问 API"),openai::kQwenNative,id);
    for (const auto& id : openai::qwen_models(openai::kQwenPlan))
      add(id.startsWith("qwen-image-2.0") ? panel_text("Alibaba Cloud Token Plan Team","阿里云百炼 Token Plan 团队版")
                                          : panel_text("Alibaba Cloud Token Plan","阿里云百炼 Token Plan"),openai::kQwenPlan,id);
    presetMenu->addSeparator();
    add(panel_text("MiniMax China API","MiniMax 国内 API"),"https://api.minimax.cn/v1","image-01");
    add(panel_text("MiniMax International API","MiniMax 国际 API"),"https://api.minimax.io/v1","image-01");
    add("Grok","https://api.x.ai/v1","grok-imagine-image-2.0");
    add("Google","https://generativelanguage.googleapis.com/v1beta","gemini-3.1-flash-image");
    for (const auto& id:routedModels) add("OpenRouter","https://openrouter.ai/api/v1",id);
    for (const auto& id:openai::image_model_choices()) add("OpenAI","https://api.openai.com/v1",id);
  });
  connect(presetMenu,&QMenu::triggered,this,[=,this](QAction* item) {
    if (busy()) return;
    const auto values=item->data().toStringList();
    if (values.size()!=2) return;
    const auto base=values.first();
    auto settings=app_settings();
    const auto path=account_path(active_account_);
    if (openai::image_base(endpoint_edit_->text())!=base) {
      client_->set_api_key({});
      verified_accounts_.remove(active_account_);
      service_keys_.remove(active_account_);
      settings.remove(path+"imageModelChoices");
      endpoint_edit_->setText(base);
      client_->set_base_url(QUrl(base));
      if (client_->provider()==openai::Provider::Seedream) settings.setValue(path+"url",base);
      settings.sync();
    }
    service_model_->setText(values.last());
    settings.setValue(active_account_>=3?path+"model":active_account_==1?QStringLiteral("imageServices/arkModel"):QStringLiteral("imageServices/customModel"),values.last());
    settings.sync();
    refresh_accounts();
    refresh_resources();
    refresh_key_state();
    emit account_catalog_changed();
  });
  connect(list,&QListWidget::currentRowChanged,this,[=,this](int row) {
    if (row<0) return;
    if (busy()) { refresh_accounts(); return; }
    const auto* choice = list->item(row);
    const int index = choice->data(Qt::UserRole).toInt();
    const int preset_id = choice->data(Qt::UserRole+1).toInt();
    QScopedValueRollback guard(selecting_from_strip_,true);
    if (index>=0) provider_combo_->setCurrentIndex(index);
    else if (auto* preset=account_menu->findChild<QAction*>(QStringLiteral("imageAccountPreset%1").arg(preset_id)))
      preset->trigger();
  });
  connect(provider_combo_,&QComboBox::currentIndexChanged,this,[=] {
    reveal_key->setChecked(false);
    update_roles();
    refresh_accounts();
    refresh_resources();
  });
  connect(provider_combo_->model(),&QAbstractItemModel::dataChanged,list,refresh_accounts);
  connect(this,&OpenAiImagesDialog::account_catalog_changed,list,refresh_accounts);
  connect(key_edit_,&QLineEdit::textChanged,resources,refresh_resources);
  connect(quality_combo_,&QComboBox::currentIndexChanged,resources,refresh_resources);
  connect(model_combo_,&QComboBox::currentIndexChanged,resources,refresh_resources);
  connect(service_model_,&QLineEdit::textChanged,resources,refresh_resources);
  connect(key_edit_,&QLineEdit::textEdited,this,[=,this] {
    verified_accounts_.remove(active_account_);
    refresh_accounts();
  });
  connect(endpoint_edit_,&QLineEdit::textEdited,this,[=,this](const QString& draft) {
    verified_accounts_.remove(active_account_);
    if (client_->provider()==openai::Provider::Compatible) client_->set_base_url(QUrl(draft.trimmed()));
    refresh_accounts();
    refresh_resources();
  });
  connect(this,&OpenAiImagesDialog::account_verification_changed,list,refresh_accounts);
  account_workbench_ = [=,this](bool on) {
    for (auto* field : QList<QWidget*>{accounts,resources,account_title,name_label,key_buttons,purposes,save})
      field->setVisible(on);
    portraitButton->setVisible(on);
    presetButton->setVisible(on && client_->provider()==openai::Provider::Compatible);
    selectionHint->setVisible(!presetButton->isHidden());
    legacy_selector->setVisible(!on);
    content->setAlignment(!on && docked_ ? Qt::AlignTop : Qt::Alignment{});
    content->setStretchFactor(mode_tabs_,on || !docked_ ? 1 : 0);
    mode_tabs_->setSizePolicy(docked_ ? QSizePolicy::Ignored : QSizePolicy::Preferred,
                              on ? QSizePolicy::Expanding : docked_ ? QSizePolicy::Fixed : QSizePolicy::Preferred);
    editor->setProperty("workbench",on);
    editor->style()->unpolish(editor);
    editor->style()->polish(editor);
    config_layout->setContentsMargins(on?14:0,on?14:0,on?14:0,on?14:0);
    service_strip->setVisible(!on);
    add_account->setMenu(on ? nullptr : account_menu);
    if (on) new_account->setMenu(account_menu);
    const bool original = client_->provider()==openai::Provider::OpenAI;
    if (original && on) {
      const QSignalBlocker guard(endpoint_edit_);
      endpoint_edit_->setText(client_->base_url().toString());
    }
    service_form->setRowVisible(endpoint_edit_,on || !original);
    endpoint_edit_->setReadOnly(original || client_->provider()==openai::Provider::Seedream);
    key_link->setVisible(!on && original);
    check_button_->setText(on ? panel_text("Test connection","测试连接") : tr("Check Key"));
    remember_check_->setText(remember_label());
    check_button_->setVisible(on || original);
    pricing_toggle->setVisible(!on);
    pricing->setVisible(!on && pricing_toggle->isChecked());
    if (auto* hint=findChild<QLabel*>("openAiImagesConfigHint")) hint->setVisible(!on && original);
    last_task_label_->setVisible(!on && !last_task_label_->text().isEmpty());
    reveal_key->setChecked(false);
    update_roles();
    refresh_accounts();
    refresh_resources();
    fit_tabs_to_current_page();
  };
  retranslate_panel_ = [=, this] {
    chooseLayers->setText(panel_text("Choose layers", "从图层选择"));
    chooseLayers->setToolTip(chooseLayers->text());
    cancelPending->setText(panel_text("× Cancel", "× 取消"));
    for (const auto& update : languageBindings) update();
    mask_key(reveal_key->isChecked());
    if (app_settings().value(account_path(2)+"name").toString().trimmed().isEmpty()) {
      const auto name=tr("Custom · OpenAI Images API");
      provider_combo_->setItemText(2,name);
      if (auto* toggle=account_checks_->button(2)) toggle->setText(name);
    }
    if (docked_) {
      if (auto* hint=edit_page->findChild<QLabel*>("openAiImagesEditHint"))
        edit_prompt_edit_->setToolTip(hint->text());
    }
    if (app_settings().value(account_path(1)+"name").toString().trimmed().isEmpty()) {
      const auto name=panel_text("Volcengine · Seedream 5.5","火山引擎 · 豆包 Seedream 5.5");
      provider_combo_->setItemText(1,name);
      if (auto* toggle=account_checks_->button(1)) toggle->setText(panel_text("Doubao","豆包"));
    }
    for (auto* check : account_checks_->buttons()) {
      auto* arrow = check->parentWidget()->findChild<QToolButton*>("imageModelSwitch");
      if (!arrow) continue;
      const auto label = panel_text("Switch model","切换模型");
      const auto model = arrow->property("selectedModel").toString();
      arrow->setToolTip(model.isEmpty() ? label : label + " · " + model);
      arrow->setAccessibleName(label + " · " + check->text());
    }
    const QStringList tabs{tr("Remove"), tr("Edit"), tr("Create"), tr("Expand"),
                           tr("Animate"), tr("Describe"), tr("Config")};
    for (int index = 0; index < tabs.size(); ++index) {
      mode_tabs_->setTabText(index, tabs[index]);
      if (auto* button = findChild<QToolButton*>(QStringLiteral("openAiOperation%1").arg(index))) {
        button->setText(index == ConfigTab ? panel_text("API settings","API 配置") : tabs[index]);
      }
    }
    stop_button_->setText(tr("Stop"));
    close_button->setText(tr("Close"));
    selection_history_->setText(tr("Selection tasks"));
    prompt_edit_->setPlaceholderText(tr("Describe the image to create. With reference images, refer to them by their numbers, for example: the cat "
         "from image 1 wearing the hat from image 2"));
    edit_prompt_edit_->setPlaceholderText(
        tr("Describe your edit. With a selection, leave this blank to remove its contents and fill in the background."));
    remove_prompt_edit_->setPlaceholderText(tr("Prompt"));
    remove_prompt_edit_->setAccessibleName(tr("Prompt"));
    if (auto* hint = mode_tabs_->widget(RemoveTab)->findChild<QLabel*>("openAiImagesRemoveHint"))
      remove_prompt_edit_->setToolTip(hint->text());
    expand_prompt_edit_->setPlaceholderText(tr("Optional: describe what the new area shows"));
    animate_prompt_edit_->setPlaceholderText(tr("Describe the motion, for example: the flag waves in the wind"));
    describe_text_edit_->setPlaceholderText(tr("The description appears here"));
    selection_caption_->setText(tr("Current selection"));
    selection_preview_->setAccessibleName(tr("Current selection"));
    selection_preview_->setToolTip(tr("Current selection"));
    expansion_label->setText(tr("Selection expansion"));
    const QStringList expansions = docked_ ? QStringList{panel_text("None","无"),panel_text("Small","小"),panel_text("Large","大")}
                                           : QStringList{tr("No expansion"),tr("Small expansion"),tr("Large expansion")};
    for (int index = 0; index < expansions.size(); ++index)
      expansion_group_->button(index)->setText(expansions[index]);
    expansion_hint_->setText(expansion_label_text(selection_preview_bounds_, selection_expansion()));
    const auto reference_title = tr("References (up to %1; the prompt names them by number):")
                                     .arg(openai::kMaxReferenceImages);
    references_label->setText(docked_ ? tr("References") : reference_title);
    if (docked_) references_label->setToolTip(reference_title);
    add_button->setText(tr("Add") + QStringLiteral(" ▾"));
    add_layer_button_->setText(tr("Add Layer"));
    add_visible_button_->setText(tr("Add Visible"));
    add_file_button_->setText(tr("Add File..."));
    for (auto* action : {add_layer_button_, add_visible_button_, add_file_button_})
      action->setToolTip(action->text());
    paste_reference_button_->setText(tr("Paste"));
    remove_reference_button_->setText(tr("Remove"));
    count_label->setText(tr("Variations:"));
    results_label_->setText(tr("Results:"));
    target_label_->setText(tr("Target:"));
    target_combo_->setItemText(0, tr("New layer"));
    target_combo_->setItemText(1, tr("Active layer"));
    edge_label->setText(tr("Edge blend:"));
    deep_blend_label->setText(tr("Deep blend:"));
    deep_blend_value->setText(tr("%1%").arg(deep_blend_slider_->value()));
    deep_blend_slider_->setToolTip(tr("Softly fades about 8–50% of the result from the outside inward. 0% turns it off."));
    deep_blend_value->setToolTip(deep_blend_slider_->toolTip());

    updateScope();
    key_label->setText(tr("API key:"));
    check_button_->setText(account_workbench_visible_ ? panel_text("Test connection","测试连接") : tr("Check Key"));
    remember_check_->setText(remember_label());
    add_account->setText(panel_text("+ Account", "+ 账户"));
    account_name->setPlaceholderText(panel_text("Account name", "账户名称"));
    storage_info->setToolTip(tr("Where the key is saved"));
    storage_info->setAccessibleName(storage_info->toolTip());
    set_themed_label_text(*key_link,
        QStringLiteral("<a style=\"color:@accent\" href=\"https://platform.openai.com/api-keys\">%1</a>")
          .arg(tr("Create an API key").toHtmlEscaped()));
    if (auto* note = config_page->findChild<QLabel*>("imageServiceKeyNote")) {
      note->setText(tr("This service key is kept for this session."));
    }
    for (auto* form_field : {static_cast<QWidget*>(service_model_), model_row}) {
      auto* form = form_field == model_row ? config_options : compatible_model_form;
      if (auto* label = qobject_cast<QLabel*>(form->labelForField(form_field))) label->setText(tr("Model:"));
    }
    if (auto* label = qobject_cast<QLabel*>(service_form->labelForField(endpoint_edit_))) label->setText(tr("Base URL"));
    for (int row = 0; row < model_combo_->count(); ++row)
      model_combo_->setItemText(row, model_label(model_combo_->itemData(row).toString()));
    quality_label->setText(tr("Quality:"));
    const QStringList qualities{tr("Automatic"), tr("Low"), tr("Medium"), tr("High"), tr("Very high"), tr("Maximum")};
    for (int index = 0; index < qualities.size(); ++index) quality_combo_->setItemText(index, qualities[index]);
    pricing_toggle->setText(panel_text("Reference prices", "参考价格"));
    resultToggle->setText(panel_text("Result layer settings", "返图图层设置"));
    refresh_pricing();
    refresh_key_state();
    if (key_storage_failed_) {
      set_themed_label_text(*status_label_,
          tr("The key could not be saved on this computer; it is used for this session only.").toHtmlEscaped());
    }
    refresh_last_task();
    update_action_button();
    fit_tabs_to_current_page();
  };
  if (!docked_) resize(760, std::max(minimumSizeHint().height(), kDialogFloorHeight));
}

void OpenAiImagesDialog::changeEvent(QEvent* event) {
  QDialog::changeEvent(event);
  if (event->type() == QEvent::LanguageChange && retranslate_panel_) {
    QTimer::singleShot(0, this, [this] { retranslate_panel_(); });
  }
}

void OpenAiImagesDialog::selected_result_changed(std::int64_t session_id, std::uint64_t layer_id, int index,
                                                  std::uint64_t revision) {
  if (!results_ || !results_->embedded || results_->session_id != session_id || results_->layer_id != layer_id) return;
  results_->shown = index;
  results_->revision = revision;
  results_group_->button(index)->setChecked(true);
}

int OpenAiImagesDialog::reference_scope() const {
  return include_surroundings_->isChecked() ? reference_ranges_->checkedId() : -1;
}

int OpenAiImagesDialog::operation() const {
  return mode_tabs_->currentIndex();
}

void OpenAiImagesDialog::set_account_page_only(bool enabled) {
  account_workbench_visible_ = enabled;
  if (enabled) mode_tabs_->setCurrentIndex(ConfigTab);
  if (account_workbench_) account_workbench_(enabled);
  mode_tabs_->tabBar()->setVisible(!docked_ && !enabled);
  for (int index = RemoveTab; index <= ConfigTab; ++index)
    if (auto* button = findChild<QToolButton*>(QStringLiteral("openAiOperation%1").arg(index)))
      button->setVisible(!enabled);
}

void OpenAiImagesDialog::show_operation(Tab tab, bool focus_prompt) {
  if (busy() || (!focus_prompt && dispatch_results_ && dispatch_results_->property("dealerConfiguring").toBool())) return;
  mode_tabs_->setCurrentIndex(tab);
  if(tab==ExpandTab && window_){
    const auto box=window_->property("stationCropFrame").toRect();
    if(!box.isEmpty()){
      std::int64_t session=-1;QSize canvas;QImage visible;QString error;
      if(window_->openai_expand_source(&session,&canvas,&visible,&error)){
        expand_left_->setValue(-box.x());expand_top_->setValue(-box.y());
        expand_right_->setValue(box.right()+1-canvas.width());expand_bottom_->setValue(box.bottom()+1-canvas.height());
        update_expand_readout();
      }
    }
  }
  if (tab == RemoveTab) count_group_->button(1)->setChecked(true);
  if (tab == RemoveTab && focus_prompt) remove_prompt_edit_->setFocus(Qt::OtherFocusReason);
  if (tab == EditTab && focus_prompt) edit_prompt_edit_->setFocus(Qt::OtherFocusReason);
}

bool OpenAiImagesDialog::stage_assistant_request(Tab tab, const QString& prompt,
                                                       const QList<QImage>& references, bool dealer) {
  if (busy() || (dispatch_results_ && (dispatch_results_->isVisible() ||
      dispatch_results_->property("dealerConfiguring").toBool()))) return false;
  show_operation(tab, false);
  const auto account = app_settings().value("imageServices/assistantImageAccount").toString();
  for (int index=0; !account.isEmpty() && index<provider_combo_->count(); ++index) {
    if (account_path(index) == account) {
      QScopedValueRollback guard(selecting_from_strip_,true);
      provider_combo_->setCurrentIndex(index);
      break;
    }
  }
  auto* field = tab == CreateTab ? prompt_edit_ : tab == RemoveTab ? remove_prompt_edit_ : edit_prompt_edit_;
  field->setPlainText(prompt);
  while (reference_count()) remove_reference(reference_count()-1);
  const auto limit = openai::kMaxReferenceImages - (tab != CreateTab);
  for (int i=0; i<references.size() && i<limit; ++i)
    add_reference(references.at(i), panel_text("Reference image","参考图"));
  if (dealer) {
    if (dispatch_results_) dispatch_results_->setProperty("dealerRefresh", true);
    dispatch_models();
  } else field->setFocus(Qt::OtherFocusReason);
  return true;
}

void OpenAiImagesDialog::load_settings() {
  auto settings = app_settings();
  const auto savedModel = settings.value(QString::fromLatin1(kModelKey), openai::default_model()).toString();
  if (model_combo_->findData(savedModel) < 0 &&
      (savedModel.startsWith("gpt-image-2") || savedModel.startsWith("chatgpt-image")))
    model_combo_->addItem(savedModel,savedModel);
  select_data(*model_combo_, savedModel);
  select_data(*size_combo_, settings.value(QString::fromLatin1(kSizeKey), QString::fromLatin1(kSizeCanvas)).toString());
  const auto savedQuality = settings.value(QString::fromLatin1(kQualityKey), QStringLiteral("auto")).toString();
  select_data(*quality_combo_, !openai::supports_extended_image_quality(model_combo_->currentData().toString()) &&
      (savedQuality == "xhigh" || savedQuality == "max") ? QStringLiteral("high") : savedQuality);
  select_data(*background_combo_,
              settings.value(QString::fromLatin1(kBackgroundKey), QStringLiteral("transparent")).toString());


  select_data(*target_combo_, settings.value(QString::fromLatin1(kTargetKey), QStringLiteral("new")).toString());
  select_data(*animate_colors_combo_, settings.value(QString::fromLatin1(kAnimateColorsKey), QStringLiteral("gif")).toString());
  {
    const QSignalBlocker block_edge(edge_slider_);
    edge_slider_->setValue(std::clamp(settings.value(QString::fromLatin1(kEdgeBlendKey), kEdgeBlendDefault).toInt(), 0, 100));
    edge_value_label_->setText(tr("%1%").arg(edge_slider_->value()));
    const QSignalBlocker block_expand(expand_blend_slider_);
    expand_blend_slider_->setValue(
        std::clamp(settings.value(QString::fromLatin1(kExpandBlendKey), kExpandBlendDefault).toInt(), 0, 100));
    expand_blend_label_->setText(tr("%1%").arg(expand_blend_slider_->value()));
  }

  if (ark_store_ && settings.value("imageServices/rememberArk",true).toBool())
    cache_account_key(1,ark_store_->load(),QUrl(openai::ark_base(settings.value(account_path(1)+"keyEndpoint").toString())));
  connect(key_edit_, &QLineEdit::editingFinished, this, [this] {
    if (key_edit_->isModified()) save_remembered_key();
  });
  // Pasting a replacement followed immediately by quitting still reaches the vault.
  auto* persist = new QTimer(key_edit_);
  persist->setSingleShot(true);
  connect(key_edit_, &QLineEdit::textEdited, persist, [persist] { persist->start(500); });
  connect(persist, &QTimer::timeout, this, [this] {
    if (key_edit_->isModified()) save_remembered_key();
  });
  stored_key_ = key_store_->available() ? key_store_->load() : QString();
  const QSignalBlocker block(remember_check_);
  remember_openai_ = settings.value("imageServices/rememberOpenAI", !stored_key_.isEmpty()).toBool();
  remember_check_->setChecked(remember_openai_);
  if (!key_store_->last_read_error().isEmpty()) {
    show_status(panel_text("Could not read the login keychain: %1","未能读取登录钥匙串：%1").arg(key_store_->last_read_error()),true);
  }
  if (!stored_key_.isEmpty()) {
    key_edit_->setText(stored_key_);
    remember_check_->setChecked(true);
  } else if (const auto environment_key = openai::environment_api_key(); !environment_key.isEmpty()) {
    key_edit_->setText(environment_key);
    show_status(tr("Using the key from the OPENAI_API_KEY environment variable."));
  }
  QScopedValueRollback guard(selecting_from_strip_,true);
  const int selected=std::clamp(settings.value("imageServices/provider", 0).toInt(), 0,provider_combo_->count()-1);
  provider_combo_->setCurrentIndex(selected);
  bool anyStored=false;
  for (auto* b:account_checks_->buttons()) anyStored |= settings.contains(account_path(account_checks_->id(b))+"enabled");
  if (!anyStored) for (auto* b:account_checks_->buttons()) b->setChecked(account_checks_->id(b)==selected);
  const auto restoreOperation=[this](int tab){
    if(tab!=RemoveTab && tab!=EditTab)return;
    const QString prefix=tab==RemoveTab?"imageServices/remove/":"imageServices/edit/";
    auto settings=app_settings();
    if(!settings.contains(prefix+"active")){
      settings.setValue(prefix+"active",account_path(active_account_));
      QStringList enabled;
      for(auto* b:account_checks_->buttons())if(b->isChecked())enabled<<account_path(account_checks_->id(b));
      settings.setValue(prefix+"enabled",enabled);
    }
    const QString active=settings.value(prefix+"active").toString();
    const auto enabled=settings.value(prefix+"enabled").toStringList();
    QScopedValueRollback guard(selecting_from_strip_,true);
    for(auto* b:account_checks_->buttons()){
      const int i=account_checks_->id(b);
      if(account_path(i)==active)provider_combo_->setCurrentIndex(i);
      b->setChecked(enabled.contains(account_path(i)));
    }
  };
  // Initialize both from the legacy selection before the user customizes either tool.
  for(int tab:{int(RemoveTab),int(EditTab)}){
    const QString prefix=tab==RemoveTab?"imageServices/remove/":"imageServices/edit/";
    if(!settings.contains(prefix+"active")){
      QStringList enabled;
      for(auto* b:account_checks_->buttons())if(b->isChecked())enabled<<account_path(account_checks_->id(b));
      app_settings().setValue(prefix+"active",account_path(active_account_));
      app_settings().setValue(prefix+"enabled",enabled);
    }
  }
  restoreOperation(mode_tabs_->currentIndex());
  connect(mode_tabs_,&QTabWidget::currentChanged,this,restoreOperation);
  connect(account_checks_,&QButtonGroup::idClicked,this,[this](int){
    const auto tab=mode_tabs_->currentIndex();if(tab!=RemoveTab && tab!=EditTab)return;
    const QString prefix=tab==RemoveTab?"imageServices/remove/":"imageServices/edit/";
    QStringList enabled;
    for(auto* b:account_checks_->buttons())if(b->isChecked())enabled<<account_path(account_checks_->id(b));
    app_settings().setValue(prefix+"active",account_path(active_account_));
    app_settings().setValue(prefix+"enabled",enabled);
  });
}

void OpenAiImagesDialog::sync_saved_accounts_from(const OpenAiImagesDialog& source) {
  if (&source == this) return;
  const bool pending = pending_accounts_.has_value();
  pending_accounts_ = SavedAccounts{source.generation_accounts(), source.stored_key_, source.account_path(source.active_account_)};
  if (!pending || !busy()) apply_saved_accounts();
}

void OpenAiImagesDialog::apply_saved_accounts() {
  if (!pending_accounts_) return;
  if (busy()) {
    QTimer::singleShot(500, this, &OpenAiImagesDialog::apply_saved_accounts);
    return;
  }
  const auto saved = std::exchange(pending_accounts_, std::nullopt);
  if (stored_key_.isEmpty() || saved->active_account_id == account_path(0)) stored_key_ = saved->openai_key;
  const auto settings = app_settings();
  for (const auto& account : saved->accounts) {
    const auto id = account.id.section('/', 1, 1);
    const int family = static_cast<int>(account.provider);
    int index = id == "0" ? 0 : id == "1" ? 1 : id == "2" ? 2 : -1;
    bool same_family = true;
    if (index < 0) {
      if (QUuid(id).isNull() || family < 0 || family > 2 || !settings.value("imageAccounts/list").toStringList().contains(id)) continue;
      index = provider_combo_->findData(id);
      if (index < 0) index = add_account_profile(id, family, account.name);
      else {
        same_family = account_provider(index) == account.provider;
        set_account_profile(index, family, account.name);
        if (!same_family) cache_account_key(index, {}, {});
      }
    } else if (provider_combo_->itemText(index) != account.name) {
      provider_combo_->setItemText(index, account.name);
      account_checks_->button(index)->setText(account.name);
      if (index == active_account_)
        if (auto* editor = findChild<QLineEdit*>("imageAccountName")) editor->setText(account.name);
    }
    // A queued save can be superseded by an endpoint edit. Never apply a key
    // captured for another compatible endpoint, even if the profile ID matches.
    if (account.provider==openai::Provider::Seedream && account.endpoint.toString()!=openai::ark_base(settings.value(account.id+"url").toString())) continue;
    if (account.provider == openai::Provider::Compatible && account.endpoint !=
        QUrl(settings.value(index == 2 ? QStringLiteral("imageServices/customUrl") : account.id + "url").toString(), QUrl::StrictMode)) continue;
    QString key = account.key;
    if (same_family && account.id != saved->active_account_id) {
      const bool same_endpoint = account.provider == openai::Provider::OpenAI ||
          QUrl(endpoint_edit_->text().trimmed(), QUrl::StrictMode) == account.endpoint;
      const auto local = index == active_account_ && same_endpoint && client_->provider() == account.provider
          ? key_edit_->text().trimmed() : cached_account_key(index, account.endpoint);
      if (!local.isEmpty()) key = local;
    }
    cache_account_key(index, key, account.endpoint);
    if (index != active_account_) continue;
    const QSignalBlocker urlGuard(endpoint_edit_);
    key_edit_->setText(key);
    key_edit_->setModified(false);
    endpoint_edit_->setText(account.endpoint.toString());
    client_->set_provider(account.provider);
    client_->set_base_url(account.endpoint);
    client_->set_api_key({});
    if (account.provider != openai::Provider::OpenAI) {
      service_model_->setText(account.model);
    } else if (account.id == saved->active_account_id && !account.model.isEmpty()) {
      if (model_combo_->findData(account.model) < 0) model_combo_->addItem(account.model, account.model);
      select_data(*model_combo_, account.model);
    }
  }
  refresh_key_state();
  emit account_catalog_changed();
}

bool OpenAiImagesDialog::GenerationAccount::custom_gateway() const {
  if (provider != openai::Provider::Compatible) return false;
  const auto saved = app_settings().value(id+"customGateway");
  if (saved.isValid()) return saved.toBool();
  if (id == "imageAccounts/2/") return true;
  const auto host = endpoint.host();
  return QUuid(id.section('/',1,1)).version()==QUuid::Random &&
      host!="openrouter.ai" && host!="api.x.ai" && host!="api.minimax.io" &&
      host!="dashscope.aliyuncs.com" && host!="generativelanguage.googleapis.com";
}

QString OpenAiImagesDialog::GenerationAccount::artwork_identity() const {
  const auto selected = app_settings().value(id+"portraitOverride").toString();
  if (!selected.isEmpty()) return selected;
  const auto host = endpoint.host().toLower();
  if (host == "ark.cn-beijing.volces.com") return QStringLiteral("appicon-seed");
  if (host == "dashscope.aliyuncs.com" || host == "token-plan.cn-beijing.maas.aliyuncs.com")
    return QStringLiteral("appicon-qwen");
  const auto brand = model_brand(model + ' ' + name);
  return brand.id ? QStringLiteral("appicon-") + QString::fromLatin1(brand.id) : QStringLiteral("relay");
}

QList<OpenAiImagesDialog::GenerationAccount> OpenAiImagesDialog::generation_accounts() const {
  QList<GenerationAccount> accounts;
  const auto settings = app_settings();
  for (int i = 0; i < provider_combo_->count(); ++i) {
    const auto provider = account_provider(i);
    const auto path = account_path(i);
    QUrl endpoint;
    QString model;
    if (provider==openai::Provider::OpenAI) {
      endpoint = active_account_==i ? client_->base_url() : openai_url_;
      const auto setting = i==0 ? QString::fromLatin1(kModelKey) : path+"model";
      model = active_account_==i ? model_combo_->currentData().toString() :
                                   settings.value(setting,openai::default_model()).toString();
    } else if (provider==openai::Provider::Seedream) {
      endpoint = QUrl(openai::ark_base(settings.value(path+"url").toString()));
      model = settings.value(i==1 ? QStringLiteral("imageServices/arkModel") : path+"model",
                             QString::fromLatin1(openai::kSeedreamModel)).toString();
    } else {
      endpoint = QUrl(i == provider_combo_->currentIndex() ? endpoint_edit_->text().trimmed()
                         : settings.value(i >= 3 ? path + "url" : QStringLiteral("imageServices/customUrl")).toString(),
                      QUrl::StrictMode);
      model = i == provider_combo_->currentIndex() ? service_model_->text().trimmed()
                      : settings.value(i >= 3 ? path + "model" : QStringLiteral("imageServices/customModel")).toString();
    }
    model=openai::image_model(endpoint.toString(),model);
    if (openai::image_base(endpoint.toString())==openai::kArkBaseUrl && openai::ark_plan_models().contains(model))
      model=openai::kSeedreamModel;
    QString key = i == active_account_ ? key_edit_->text().trimmed() : cached_account_key(i, endpoint);
    if (key.isEmpty() && i == 0)
      key = stored_key_.isEmpty() ? openai::environment_api_key() : stored_key_;
    if (key.isEmpty() && i == 1 && endpoint.toString()==openai::kArkBaseUrl) key = qEnvironmentVariable("ARK_API_KEY").trimmed();
    const bool loopback = endpoint.scheme() == "http" &&
                         (endpoint.host() == "localhost" || endpoint.host() == "127.0.0.1" || endpoint.host() == "::1");
    if ((!loopback && endpoint.scheme() != "https") || endpoint.host().isEmpty() ||
        !endpoint.isValid() || !endpoint.userInfo().isEmpty() || endpoint.hasQuery() || endpoint.hasFragment())
      key.clear();
    accounts.append({path, provider_combo_->itemText(i), model, key, endpoint, provider});
  }
  return accounts;
}

void OpenAiImagesDialog::save_remembered_key() {
  if (!remember_check_->isChecked()) return;
  const auto provider = client_->provider();
  auto* store = active_account_>=2 ? account_stores_.value(active_account_).get() : provider == openai::Provider::OpenAI ? key_store_.get()
              : provider == openai::Provider::Seedream ? ark_store_.get() : nullptr;
  const QString key = key_edit_->text().trimmed();
  if (!store || !store->available() || key.isEmpty()) return;
  if (provider == openai::Provider::Compatible) {
    const QUrl endpoint(endpoint_edit_->text().trimmed(), QUrl::StrictMode);
    if (!endpoint.isValid() || endpoint.host().isEmpty() || !endpoint.userInfo().isEmpty()) return;
  }
  if (provider == openai::Provider::OpenAI && client_->base_url().host() == QStringLiteral("api.openai.com") &&
      (key.contains(QLatin1Char('*')) || key.contains(QChar(0x2022)) || key.contains(QChar(0x2026)) ||
       (active_account_==0 && key.size() < 24 && !stored_key_.isEmpty() && stored_key_.size() > key.size()))) {
    show_status(panel_text("Paste the complete key to replace the saved one.", "请粘贴完整密钥，已保存的密钥仍然保留。"),true);
    return;
  }
  if (!store->save(key)) {
    report_key_storage_failure();
    return;
  }
  if (active_account_==0) stored_key_ = key;
  if (provider!=openai::Provider::OpenAI)
    app_settings().setValue(account_path(active_account_)+"keyEndpoint",endpoint_edit_->text().trimmed());
  cache_account_key(active_account_, key, QUrl(endpoint_edit_->text().trimmed(), QUrl::StrictMode));
  key_edit_->setModified(false);
}

void OpenAiImagesDialog::save_settings() const {
  auto settings = app_settings();
  if (client_->provider()==openai::Provider::OpenAI) {
    const auto model_setting = active_account_==0 ? QString::fromLatin1(kModelKey) : account_path(active_account_)+"model";
    settings.setValue(model_setting,model_combo_->currentData().toString());
  }
  settings.setValue(QString::fromLatin1(kSizeKey), size_combo_->currentData().toString());
  settings.setValue(QString::fromLatin1(kQualityKey), quality_combo_->currentData().toString());
  settings.setValue(QString::fromLatin1(kBackgroundKey), background_combo_->currentData().toString());

  settings.setValue(QString::fromLatin1(kTargetKey), target_combo_->currentData().toString());
  settings.setValue(QString::fromLatin1(kAnimateColorsKey), animate_colors_combo_->currentData().toString());
  settings.setValue(QString::fromLatin1(kEdgeBlendKey), edge_slider_->value());
}

QString OpenAiImagesDialog::take_api_key(bool listing) {
  const bool alternate = client_->provider() != openai::Provider::OpenAI;
  if (alternate) {
    const auto url = QUrl(endpoint_edit_->text().trimmed(), QUrl::StrictMode);
    const bool local = url.scheme()=="http" && (url.host()=="localhost" || url.host()=="127.0.0.1" || url.host()=="::1");
    if (!url.isValid() || url.host().isEmpty() || (!local && url.scheme()!="https") ||
        !url.userInfo().isEmpty() || url.hasQuery() || url.hasFragment() || (!listing && service_model_->text().trimmed().isEmpty())) {
      mode_tabs_->setCurrentIndex(ConfigTab);
      show_status(tr("Enter a valid HTTPS base URL and model ID."), true);
      return {};
    }
    client_->set_base_url(url);
  }
  const auto key = key_edit_->text().trimmed();
  if (key.isEmpty()) {
    mode_tabs_->setCurrentIndex(ConfigTab);  // the key lives on the Config tab
    show_status(alternate ? tr("API key for this service") : tr("Enter your OpenAI API key first."), true);
    key_edit_->setFocus();
    return {};
  }
  if (key_edit_->isModified()) save_remembered_key();
  client_->set_api_key(key);
  return key;
}

void OpenAiImagesDialog::refresh_key_state() {
  if (account_checks_ && provider_combo_ && key_edit_) {
    auto* grid = static_cast<QGridLayout*>(account_strip_layout_);
    int slot = 0;
    for (int index = 0; index < provider_combo_->count(); ++index) {
      auto* check = account_checks_->button(index);
      if (!check) continue;
      const auto full = provider_combo_->itemText(index);
      auto label = full;
      if (index == 1 && (full.contains("Seedream", Qt::CaseInsensitive) || full.contains("火山") || full == "豆包"))
        label = panel_text("Doubao", "豆包");
      else if (full == "千问 Image" || full == "Qwen Image")
        label = panel_text("Qwen", "千问");
      check->setText(check->fontMetrics().elidedText(label, Qt::ElideRight, 66));
      check->setToolTip(full);
      if (auto* arrow = check->parentWidget()->findChild<QToolButton*>("imageModelSwitch"))
        arrow->setAccessibleName(panel_text("Switch model","切换模型")+" · "+label);
      const auto key=index==active_account_ ? key_edit_->text().trimmed() : service_keys_[index].trimmed();
      const bool configured=!key.isEmpty() || (index==0 && !openai::environment_api_key().trimmed().isEmpty()) ||
          (index==1 && openai::ark_base(app_settings().value(account_path(1)+"url").toString())==openai::kArkBaseUrl && !qEnvironmentVariable("ARK_API_KEY").trimmed().isEmpty());
      check->setVisible(configured);
      auto* cell = check->parentWidget();
      check->setProperty("configured",configured);
      const bool showCell=configured;
      cell->setVisible(showCell);
      if (showCell) {
        if (cell->property("stripSlot").toInt() != slot + 1) {
          grid->removeWidget(cell);
          grid->addWidget(cell, slot / 2, slot % 2);
          cell->setProperty("stripSlot", ++slot);
        } else ++slot;
      }
    }
  }
  if (key_edit_->text().trimmed().isEmpty())
    key_state_->setText(panel_text("Enter an API key", "等待填写密钥"));
  else if (client_->provider() == openai::Provider::OpenAI)
    key_state_->setText(panel_text("Key entered · ready to check", "已填写密钥 · 可点击「检查密钥」验证"));
  else
    key_state_->setText(panel_text("Key entered · verified on first request", "已填写密钥 · 首次请求时验证"));
}

void OpenAiImagesDialog::check_key() {
  if (busy() || take_api_key().isEmpty()) {
    return;
  }
  if (service_model_->text()=="image-01" && (client_->base_url().host()=="api.minimax.cn" || client_->base_url().host()=="api.minimax.io")) {
    show_status(panel_text("MiniMax: access is checked on first generation.","MiniMax 将在首次生图时验证权限。"));return;
  }
  if (openai::image_base(client_->base_url().toString())==openai::kQwenPlan) {
    show_status(panel_text("Token Plan: verify access on first image request.","Token Plan 将在首次生图时验证权限。")); return;
  }
  set_busy(true, tr("Checking the key..."), tr("Checking..."));
  const auto provider = client_->provider();
  const auto host = client_->base_url().host();
  const bool key_endpoint = provider==openai::Provider::Compatible && host=="openrouter.ai";
  const bool authenticated = key_endpoint || provider!=openai::Provider::Compatible || openai::image_base(client_->base_url().toString())==openai::kArkPlan;
  client_->list_models(
      [this,authenticated,account=active_account_](QStringList models) {
        if (!models.isEmpty()) app_settings().setValue(account_path(account)+"imageModelChoices",models);
        set_busy(false);
        if (authenticated) verified_accounts_.insert(active_account_);
        emit account_verification_changed();
        key_state_->setText(authenticated ? panel_text("Key verified", "密钥已验证") :
                           panel_text("Endpoint replied · key check depends on provider","接口已连通 · 密钥验证取决于服务商"));
        if (client_->provider() == openai::Provider::OpenAI) select_available_models(models);
        if (models.isEmpty() && client_->provider() == openai::Provider::OpenAI) {
          show_status(panel_text("The key works, but returned no image models.",
                                 "密钥有效，但该账户未返回图像模型。"), true);
          return;
        }
        if (client_->provider() == openai::Provider::OpenAI &&
            !models.contains(QStringLiteral("gpt-image-2.6-sunburst")) &&
            !models.contains(QStringLiteral("gpt-image-2.6-flare"))) {
          show_status(tr("The key works, but it cannot use the GPT Image 2.6 models."));
          return;
        }
        if (openai::image_base(client_->base_url().toString())==openai::kArkPlan) {
          show_status(panel_text("Agent Plan connected. No image generated. Model quota not checked.","Agent Plan 已连通，未生成图片，未验证模型额度。")); return;
        }
        show_status(authenticated ? tr("The key works.") : key_state_->text());
      },
      [this](const QString& error) {
        set_busy(false);
        verified_accounts_.remove(active_account_);
        emit account_verification_changed();
        key_state_->setText(panel_text("Check failed · see details below", "验证未完成 · 请查看下方原因"));
        show_error(error, client_->last_error_help());
      }, key_endpoint);
}

openai::GenerateRequest OpenAiImagesDialog::build_request(bool* fit_to_canvas) const {
  openai::GenerateRequest request;
  request.model = client_->provider() == openai::Provider::OpenAI ? model_combo_->currentData().toString() : service_model_->text().trimmed();
  request.compatible_fields = client_->provider() == openai::Provider::Compatible;
  request.prompt = prompt_edit_->toPlainText().trimmed();
  request.quality = quality_combo_->currentData().toString();
  request.background = background_combo_->currentData().toString();
  request.count = image_count();
  const auto size_token = size_combo_->currentData().toString();
  const bool economy = size_token == QLatin1String("canvasEconomy");
  *fit_to_canvas = economy || size_token == QLatin1String(kSizeCanvas);
  if (*fit_to_canvas) {
    const auto canvas = window_ != nullptr ? window_->openai_canvas_size() : QSize();
    request.size = economy ? openai::fit_request_size(canvas, openai::kMatchCanvasMinPixels, openai::kEconomyMaxPixels)
                           : openai::fit_request_size(canvas);
  } else if (size_token != QLatin1String(kSizeAuto)) {
    const auto parts = size_token.split(QLatin1Char('x'));
    if (parts.size() == 2) {
      request.size = QSize(parts[0].toInt(), parts[1].toInt());
    }
  }
  for (int row = 0; row < references_list_->count(); ++row) {
    request.references.push_back(references_list_->item(row)->data(Qt::UserRole).value<QImage>());
  }
  return request;
}

void OpenAiImagesDialog::update_action_button() {
  if (dispatching_ || (client_ != nullptr && client_->busy())) {
    return;  // the button shows the request's progress until it ends
  }
  // Config has nothing to send: no action button there.
  generate_button_->setVisible(mode_tabs_->currentIndex() != ConfigTab);
  stop_button_->setVisible(mode_tabs_->currentIndex() != ConfigTab);
  switch (mode_tabs_->currentIndex()) {
    case EditTab:
      generate_button_->setText(docked_ ? panel_text("Submit edit","提交编辑") : tr("Edit"));
      break;
    case RemoveTab:
      generate_button_->setText(tr("Remove"));
      break;
    case ExpandTab:
      generate_button_->setText(tr("Expand"));
      // A fresh thumbnail each time the tab opens: the document may have changed.
      if (window_ != nullptr && expand_view_ != nullptr) {
        QString ignored;
        const auto visible = window_->openai_reference_from_visible_image(&ignored);
        expand_view_->set_image(visible.isNull() ? QImage()
                                                 : visible.scaled(400, 400, Qt::KeepAspectRatio, Qt::SmoothTransformation),
                                window_->openai_canvas_size());
      }
      update_expand_readout();
      break;
    case AnimateTab:
      generate_button_->setText(tr("Animate"));
      break;
    case DescribeTab:
      generate_button_->setText(tr("Describe Image"));
      refresh_describe_preview();  // the document may have changed since
      break;
    default:
      generate_button_->setText(tr("Create"));
      break;
  }
}

void OpenAiImagesDialog::update_expand_readout() {
  if (expand_readout_ == nullptr) {
    return;
  }
  const auto canvas = window_ != nullptr ? window_->openai_canvas_size() : QSize();
  if (expand_view_ != nullptr) {
    expand_view_->set_margins(
        QMargins(expand_left_->value(), expand_top_->value(), expand_right_->value(), expand_bottom_->value()));
  }
  if (canvas.isEmpty()) {
    expand_readout_->setText(tr("Open a document first."));
    if (expand_view_ != nullptr) {
      expand_view_->set_image({}, {});
    }
    return;
  }
  expand_readout_->setText(tr("New canvas: %1 x %2 px")
                               .arg(canvas.width() + expand_left_->value() + expand_right_->value())
                               .arg(canvas.height() + expand_top_->value() + expand_bottom_->value()));
}

void OpenAiImagesDialog::generate_expand() {
  const QMargins margins(expand_left_->value(), expand_top_->value(), expand_right_->value(), expand_bottom_->value());
  if (margins.isNull()) {
    show_status(tr("Add pixels to at least one side."), true);
    return;
  }
  QString error;
  std::int64_t session_id = -1;
  QSize canvas;
  QImage visible;
  if (window_ == nullptr || !window_->openai_expand_source(&session_id, &canvas, &visible, &error)) {
    show_status(error.isEmpty() ? tr("Open a document first.") : error, true);
    return;
  }
  constexpr int kMaxCanvasEdge = 30000;
  if (canvas.width() + margins.left() + margins.right() > kMaxCanvasEdge ||
      canvas.height() + margins.top() + margins.bottom() > kMaxCanvasEdge) {
    show_status(tr("The new canvas would be larger than %1 px on a side.").arg(kMaxCanvasEdge), true);
    return;
  }
  if (take_api_key().isEmpty()) {
    return;
  }
  save_settings();
  const auto frame = openai::expand_frame(visible, margins, high_detail());
  const auto sent = openai::masked_edit_images(frame.context, frame.coverage, 0, high_detail());
  openai::GenerateRequest request;
  request.model = client_->provider() == openai::Provider::OpenAI ? model_combo_->currentData().toString() : service_model_->text().trimmed();
  request.compatible_fields = client_->provider() == openai::Provider::Compatible;
  request.quality = quality_combo_->currentData().toString();
  request.count = image_count();
  request.background = QStringLiteral("opaque");
  request.size = sent.image.size();
  request.complexity = QString::fromLatin1(openai::kMaskedEditComplexity);
  // The frame alone, its new area transparent, and no mask (docs/openai-images-tabs.md#expand).
  request.edit_image = sent.image;
  const auto typed = expand_prompt_edit_->toPlainText().trimmed();
  request.prompt = typed.isEmpty() ? QString::fromLatin1(openai::kExpandPromptWhenEmpty)
                                   : typed + QStringLiteral("\n\n") + QString::fromLatin1(openai::kExpandKeepInstructions);
  const auto name = result_layer_name(request.model, typed, tr("Expand"));
  set_busy(true, tr("Expanding..."), tr("Expanding..."));
  remember_request(request);
  client_->generate(
      request,
      [this, session_id, canvas, margins, sent, name, visible, treatment=result_treatment()](openai::GenerateResult result) {
        remember_image_cost(result);
        if (!result.images.empty()) task_returned_ = result.images.front().size();
        set_busy(false);
        if (window_ == nullptr || result.images.empty()) {
          show_status(tr("The images arrived, but could not be added to a document."), true);
          return;
        }
        ResultSet set;
        set.treatment = treatment;
        for (const auto& image : result.images) {
          set.images.push_back(openai::result_for_region(image, sent));
        }
        // Blend is read when the pixels are prepared: at arrival, a variation swap, or a move
        // of the slider (apply_expand_blend).
        set.prepare = [this, visible, margins](const QImage& image) {
          return openai::expand_layer_image(image, visible, margins, expand_blend_amount());
        };
        set.expand_adjustable = true;
        LayerId layer_id = 0;
        const auto added = window_->add_openai_expanded_layers(session_id, {set.prepare(set.images.front())}, canvas,
                                                               margins, name, &layer_id);
        if (added < 0) {
          show_status(tr("The images arrived, but that document is closed or its canvas changed meanwhile."), true);
          return;
        }
        if (added == 0) {
          show_status(tr("The images arrived, but could not be added to a document."), true);
          return;
        }
        set.session_id = session_id;
        set.layer_id = layer_id;
        // The expansion is applied: clear the side fields, so the frame shows the grown canvas
        // alone instead of the same margins again as a next, unfilled area (Seth, 2026-11-06).
        for (auto* spin : {expand_left_, expand_top_, expand_right_, expand_bottom_}) {
          spin->setValue(0);
        }
        update_action_button();  // a fresh thumbnail of the grown canvas
        present_results(std::move(set));
        report_added(added, result.total_tokens, result.partial_error, static_cast<int>(result.images.size()));
      },
      [this](const QString& message) {
        set_busy(false);
        show_error(message, client_->last_error_help());
      });
}

QImage OpenAiImagesDialog::describe_source_image(QString* error) const {
  if (window_ == nullptr) {
    return {};
  }
  QString label;
  return describe_source_combo_->currentData().toString() == QLatin1String("layer")
             ? window_->openai_reference_from_active_layer(&label, error)
             : window_->openai_reference_from_visible_image(error);
}

void OpenAiImagesDialog::refresh_describe_preview() {
  if (describe_preview_ == nullptr) {
    return;
  }
  QString error;
  const auto image = describe_source_image(&error);
  if (image.isNull()) {
    describe_preview_->setPixmap(QPixmap());
    describe_preview_->setText(error.isEmpty() ? tr("Open a document first.") : error);
    return;
  }
  describe_preview_->setText(QString());
  // Before the tab is laid out the label has no width yet: fit the dialog's content width.
  const int width = docked_ ? std::clamp(describe_preview_->width(), 64, 192)
                            : describe_preview_->width() > 50 ? describe_preview_->width() : 560;
  describe_preview_->setPixmap(QPixmap::fromImage(
      image.scaled(QSize(width, describe_preview_->height()), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
}

void OpenAiImagesDialog::generate_description() {
  QString error;
  const auto image = describe_source_image(&error);
  if (image.isNull()) {
    show_status(error.isEmpty() ? tr("Open a document first.") : error, true);
    return;
  }
  refresh_describe_preview();
  if (take_api_key().isEmpty()) {
    return;
  }
  save_settings();
  set_busy(true, tr("Describing the image..."), tr("Describing..."));
  client_->describe(
      image,
      [this](openai::DescribeResult result) {
        task_model_ = openai::kDescribeModel;
        if (result.total_tokens > 0) {
          QString cost = tr("See provider bill for cost.");
          if (result.input >= 0 && result.output >= 0 && result.input + result.output == result.total_tokens) {
            const double charge = (result.input > 272000 ? 4.0 : 2.0) * result.input +
                                  (result.input > 272000 ? 15.0 : 10.0) * result.output;
            cost = openai::estimated_cost_summary(charge, charge);
          }
          task_cost_ = QLocale().toString(qlonglong(result.total_tokens)) + QStringLiteral(" token · ") + cost;
        }
        set_busy(false);
        describe_text_edit_->setPlainText(result.text);
        finish_task(TaskOutcome::Completed, 1);
        auto message = tr("Described the image.");
        if (result.total_tokens > 0) {
          message += QLatin1Char(' ') +
                     tr("%1 tokens used.").arg(QLocale().toString(static_cast<qlonglong>(result.total_tokens)));
        }
        show_status(message);
      },
      [this](const QString& message) {
        set_busy(false);
        show_error(message, client_->last_error_help());
      });
}

void OpenAiImagesDialog::generate_animation() {
  const auto prompt = animate_prompt_edit_->toPlainText().trimmed();
  if (prompt.isEmpty()) {
    show_status(tr("Type a prompt first."), true);
    animate_prompt_edit_->setFocus();
    return;
  }
  openai::GenerateRequest request;
  const auto source = animate_source_combo_->currentData().toString();
  if (source != QLatin1String("prompt")) {
    QString error;
    QString label;
    const auto image = window_ == nullptr ? QImage()
                       : source == QLatin1String("layer")
                           ? window_->openai_reference_from_active_layer(&label, &error)
                           : window_->openai_reference_from_visible_image(&error);
    if (image.isNull()) {
      show_status(error.isEmpty() ? tr("Open a document first.") : error, true);
      return;
    }
    // The starting image goes first in a GIF edit, with no mask.
    request.references.push_back(openai::prepare_reference_image(image));
  }
  const bool from_image = !request.references.empty();
  const auto extra = reference_images(openai::kMaxReferenceImages - static_cast<int>(request.references.size()));
  request.references.insert(request.references.end(), extra.begin(), extra.end());
  if (take_api_key().isEmpty()) {
    return;
  }
  save_settings();
  request.model = client_->provider() == openai::Provider::OpenAI ? model_combo_->currentData().toString() : service_model_->text().trimmed();
  request.compatible_fields = client_->provider() == openai::Provider::Compatible;
  request.quality = quality_combo_->currentData().toString();
  request.count = image_count();
  request.background = animate_background_combo_->currentData().toString();
  const int edge = animate_size_combo_->currentData().toInt();
  const bool sheet = animate_colors_combo_->currentData().toString() == QLatin1String("sheet");
  const auto layout = openai::sheet_layout(animate_frames_spin_->value());
  const int delay_ms = animate_delay_spin_->value();
  if (sheet) {
    // Full color: an ordinary PNG request for the frames on one sheet, cut into frames on
    // arrival (docs/openai-images-tabs.md#animate).
    request.prompt = openai::sheet_animation_prompt(prompt, layout, from_image, static_cast<int>(extra.size()));
    request.size = openai::sheet_request_size(layout, edge);
  } else {
    request.prompt = openai::animation_prompt(prompt, animate_frames_spin_->value(), from_image,
                                             static_cast<int>(extra.size()));
    request.size = QSize(edge, edge);
    request.animated_gif = true;
    request.frame_count = animate_frames_spin_->value();
    request.frame_duration_ms = delay_ms;
  }
  set_busy(true, tr("Building the animation..."), tr("Building animation..."));
  remember_request(request);
  client_->generate(
      request,
      [this, sheet, layout, delay_ms, edge](openai::GenerateResult result) {
        remember_image_cost(result);
        if (!result.images.empty()) task_returned_ = result.images.front().size();
        set_busy(false);
        if (window_ == nullptr) {
          finish_task(TaskOutcome::Failed);
          return;
        }
        int added = 0;
        if (sheet) {
          std::vector<std::vector<openai::GifFrame>> animations;
          for (const auto& image : result.images) {
            animations.push_back(openai::sheet_frames(image, layout, delay_ms, QSize(edge, edge)));
          }
          added = window_->add_openai_animation_frame_documents(std::move(animations));
        } else {
          added = window_->add_openai_animation_documents(result.encoded);
        }
        if (added <= 0) {
          show_status(tr("OpenAI's reply held no animation."), true);
          return;
        }
        finish_task(added == task_requested_ ? TaskOutcome::Completed : TaskOutcome::Partial, added);
        auto message = tr("Opened %n animation(s).", nullptr, added);
        if (sheet && layout.frames() != animate_frames_spin_->value()) {
          message += QLatin1Char(' ') + tr("Full color drew %1 frames, to fill a %2 x %3 sheet.")
                                            .arg(layout.frames())
                                            .arg(layout.columns)
                                            .arg(layout.rows);
        }
        if (result.total_tokens > 0) {
          message += QLatin1Char(' ') +
                     tr("%1 tokens used.").arg(QLocale().toString(static_cast<qlonglong>(result.total_tokens)));
        }
        show_status(message);
      },
      [this](const QString& message) {
        set_busy(false);
        show_error(message, client_->last_error_help());
      });
}

void OpenAiImagesDialog::generate_masked(bool remove, DispatchLane* lane) {
  auto* outgoing = lane ? &lane->client : client_.get();
  // A typed dealer request is an edit even when launched from Remove.
  // A full-crop removal mask would ask OpenAI to replace every input pixel.
  auto* field = remove ? remove_prompt_edit_ : edit_prompt_edit_;
  const auto instruction = field->toPlainText().trimmed();
  if (lane && !instruction.isEmpty() && outgoing->provider() == openai::Provider::OpenAI) remove = false;
  QString error;
  std::int64_t session_id = -1;
  QRect region;
  QImage context;
  QImage coverage;
  const int scope = lane ? lane->scope : reference_scope();
  const bool selection_only = scope < 0;
  if (window_ == nullptr ||
      !window_->openai_masked_source(&session_id, &region, &context, &coverage, &error, /*whole_when_none=*/!remove, !selection_only, scope, lane ? lane->expansion : selection_expansion())) {
    show_status(error.isEmpty() ? tr("Open a document first.") : error, true);
    return;
  }
  // The whole picture (no selection, or all of it selected): no outline to draw, so the
  // picture and the prompt alone, and the result covers it all with no mask or edge blend.
  const bool whole = !remove && region.size() == window_->openai_canvas_size() && openai::coverage_is_full(coverage);
  if (whole && instruction.isEmpty()) {
    show_status(tr("Describe the change first; with nothing selected, the whole picture is edited."), true);
    field->setFocus();
    return;
  }
  // Seams (docs/openai-images.md#seams): the model may change a band past the selection, the
  // result shows as much of it as Edge blend asks for, and its tone is matched to the original
  // on a ring just outside. The result layer keeps only the part Edge blend can show: three
  // bands past the selection (`keep`, in region coordinates).
  const int band = openai::seam_band(openai::coverage_bounds(coverage).size());
  const auto request_cover = openai::dilate_coverage(coverage, 3 * band);
  const auto ring = openai::tone_ring(coverage, band);
  const auto keep = openai::coverage_bounds(request_cover);
  const auto layer_region = keep.translated(region.topLeft());
  // Into the active layer: its pixels over the kept area are captured now, so every variation
  // composes over the same original.
  bool into_active = !lane && target_combo_->currentData().toString() == QLatin1String("active");
  std::int64_t active_session = -1;
  LayerId active_layer = 0;
  std::uint64_t active_revision = 0;
  QImage original;
  bool composite_target = false;
  if (into_active && !window_->openai_active_layer_region(layer_region, &active_session, &active_layer,
                                                          &active_revision, &original, &error, &composite_target)) {
    if (!composite_target) {
      show_status(error, true);
      return;
    }
    into_active = false;
  }
  if (!lane && take_api_key().isEmpty()) {
    return;
  }
  if (!lane) save_settings();
  // Edit marks the selection with a red outline (markup) and says what to change; Remove sends
  // a mask, since the whole area is to be redrawn (docs/openai-images.md#edit-and-remove).
  const bool direct_crop = !whole && !remove && selection_only && !instruction.isEmpty() &&
                           outgoing->provider() == openai::Provider::OpenAI && openai::coverage_is_full(coverage);
  const bool needs_outline = !whole && !direct_crop && (selection_only || !remove || (lane && reference_count() > 0) || outgoing->provider() == openai::Provider::Seedream);
  const int padding = needs_outline ? openai::markup_edge_pad(context.size()) : 0;
  const auto sent = openai::masked_edit_images(context, remove && !selection_only ? request_cover : coverage, padding, outgoing->provider() == openai::Provider::OpenAI && (quality_combo_->currentData()=="high" || quality_combo_->currentData()=="xhigh" || quality_combo_->currentData()=="max"), selection_only && !whole);
  openai::GenerateRequest request;
  request.model = lane ? lane->model : outgoing->provider() == openai::Provider::OpenAI ? model_combo_->currentData().toString() : service_model_->text().trimmed();
  request.compatible_fields = outgoing->provider() == openai::Provider::Compatible;
  request.quality = quality_combo_->currentData().toString();
  request.count = lane ? lane->count : image_count();
  // Opaque: a selection-masked request never asks for a transparent background
  // (docs/legal-constraints.md, "Prompt-driven image generation").
  request.background = QStringLiteral("opaque");
  request.size = sent.image.size();
  request.complexity = QString::fromLatin1(openai::kMaskedEditComplexity);
  request.edit_image = sent.image;
  // Reference-guided removal uses the same outlined input as Edit. Never combine a mask
  // and reference images in an OpenAI request.
  const bool hiapiEdit = outgoing->provider() == openai::Provider::Compatible &&
      openai::uses_tasks(outgoing->base_url()) && request.model.endsWith("/image-to-image");
  const bool reference_removal = remove && (hiapiEdit || (lane && reference_count() > 0));
  if (remove && !reference_removal) {
    request.edit_mask = sent.mask;
  } else {
    if (!whole && !direct_crop) {
      request.edit_markup = openai::markup_overlay(coverage, sent);
    }
    // References follow the picture (image 1) as image 2 onward (Seth's decision, 2026-11-06).
    request.references = reference_images(openai::kMaxReferenceImages - 1);
  }
  const auto& typed = instruction;
  request.prompt = remove ? QString::fromLatin1(openai::kRemovePrompt)
                   : direct_crop ? typed + QStringLiteral("\n\nEdit the first image in place. It is the exact selected crop. "
                       "Preserve its layout, scale and all details unless explicitly asked to change them. "
                       "Do not generate a different scene or template.")
                   : whole ? typed + QStringLiteral("\n\n") + QString::fromLatin1(openai::kEditWholeInstructions)
                   : typed.isEmpty()
                       ? QString::fromLatin1(openai::kEditPromptWhenEmpty)
                       : typed + QStringLiteral("\n\n") + QString::fromLatin1(openai::kEditOutlineInstructions);
  if (outgoing->provider() != openai::Provider::OpenAI && !whole &&
      (!remove || reference_removal || outgoing->provider() == openai::Provider::Seedream)) {
    // These APIs do not accept OpenAI's separate markup part. Send a marked
    // reference and keep the output clipped by the original selection in Patchy.
    QPainter painter(&request.edit_image);
    painter.drawImage(0, 0, openai::markup_overlay(coverage, sent));
    painter.end();
    request.edit_markup = {};
    request.edit_mask = {};
    if (remove) request.prompt = QStringLiteral("Remove the object inside the red outline. Reconstruct the surrounding background naturally, remove the outline and preserve everything outside it.");
  }
  if (reference_removal && outgoing->provider() == openai::Provider::OpenAI)
    request.prompt = QStringLiteral("Remove the content inside the red outline and reconstruct the background. Preserve everything outside the outline.");
  if (remove && (lane || !docked_) && !typed.isEmpty()) request.prompt += QStringLiteral("\n\n") + typed;
  if (!request.references.empty()) {
    request.prompt += QStringLiteral("\n\n") + QString::fromLatin1(openai::kEditReferencesNote);
  }
  const auto words = typed.simplified();
  const bool independent = docked_ && !lane;
  const auto model = request.model;
  const auto provider = outgoing->provider();
  const double submitted_blend = edge_amount();
  const int submitted_deep_blend = deep_blend_slider_->value();
  auto group = independent ? std::make_unique<SelectionGroup>() : nullptr;
  auto apply = [this, owner=group.get(), session_id, context, coverage, ring, band, keep, layer_region, sent, into_active, whole,
                active_session, active_layer, active_revision, original, selection_only, remove, model,
                independent, lane, submitted_blend, submitted_deep_blend,
                treatment=lane ? openai::ResultTreatment{} : result_treatment()](openai::GenerateResult result,
                const QString& words, bool retry) {
        const auto name = result_layer_name(model, words, remove ? tr("Remove") : tr("Edit"));
        remember_image_cost(result);
        if (!result.images.empty()) task_returned_ = result.images.front().size();
        if (!independent) set_busy(false);
        if (!window_ || result.images.empty()) {
          show_status(tr("The images arrived, but could not be added to a document."), true);
          return;
        }
        ResultSet set;
        set.treatment = treatment;
        for (const auto& image : result.images) {
          auto placed = whole ? openai::result_for_region(image, sent) : openai::aligned_edit_result(image, sent, context);
          set.images.push_back(openai::match_tone(placed, context, ring).copy(keep));
        }
        const auto selection = coverage.copy(keep);
        set.selection = selection;
        set.band = band;
        set.selection_only = selection_only;
        set.edge_adjustable = true;
        set.whole_image = whole;
        const double applied_edge = independent ? submitted_blend : edge_amount();
        const int applied_deep = independent ? submitted_deep_blend : deep_blend_slider_->value();
        if (into_active && !retry && (!independent ||
            window_->openai_layer_revision(active_session, active_layer) == active_revision)) {
          auto compose = [original, selection, band, whole, selection_only](const QImage& image, double edge, int deep) {
            const auto mask = result_mask(selection, band, edge, deep, selection_only, whole);
            const auto weight = mask.coverage.isNull() ? selection
                              : mask.feather == 0.0 ? mask.coverage
                              : openai::feather_coverage(mask.coverage, mask.feather);
            return openai::blend_with_weight(original, image, weight);
          };
          set.prepare = [this, compose](const QImage& image) {
            return compose(image, edge_amount(), deep_blend_slider_->value());
          };
          std::uint64_t revision = 0;
          if (!window_->openai_write_into_layer(active_session, active_layer, active_revision, layer_region,
                                                compose(set.images.front(), applied_edge, applied_deep), true, &revision,
                                                (set.images.size() > 1 || treatment.needs_object()) ? &set.active_base : nullptr, &set.patch_offset)) {
            show_status(tr("The images arrived, but the active layer changed or closed meanwhile."), true);
            return;
          }
          set.session_id = active_session;
          set.layer_id = active_layer;
        if (lane) { lane->result_session = set.session_id; lane->result_layer = set.layer_id; }
          set.revision = revision;
          set.into_active_layer = true;
          set.region = layer_region;
          present_results(std::move(set));
          report_added(0, result.total_tokens, result.partial_error, static_cast<int>(result.images.size()));
          return;
        }
        // Variations share one mask; the blend sliders can update it without replacing the pixels.
        set.prepare = [](const QImage& image) { return image; };
        set.region = layer_region;
        LayerId layer_id = 0;
        const auto mask = result_mask(selection, band, applied_edge, applied_deep, selection_only, whole);
        const auto added = window_->add_openai_masked_layers(
            session_id, {set.images.front()}, layer_region, mask.coverage, name, mask.feather, &layer_id, independent);
        if (added <= 0) {
          show_status(tr("The images arrived, but the document they were made for is closed."), true);
          return;
        }
        set.session_id = session_id;
        set.layer_id = layer_id;
        if (owner) owner->output_layers.push_back(layer_id);
        if (lane) { lane->result_session = set.session_id; lane->result_layer = set.layer_id; }
        present_results(std::move(set));
        report_added(added, result.total_tokens, result.partial_error, static_cast<int>(result.images.size()));
      };
  if (independent) {
    group->expansion = selection_expansion();
    group->snapshot = window_->openai_selection_snapshot(&group->original_preview, group->expansion);

    group->id = next_selection_++;
    group->session = session_id;
    for (const auto& previous : selections_)
      if (previous->session == session_id) group->number = std::max(group->number, previous->number + 1);
    group->bounds = openai::coverage_bounds(coverage).translated(region.topLeft());
    if (group->original_preview.isNull())
      group->original_preview=context.scaled(192,92,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    group->thumbnail=QIcon(QPixmap::fromImage(group->original_preview));
    group->provider = provider;
    group->providerLabel = provider_combo_->currentText();
    group->endpoint = outgoing->base_url();
    group->key = key_edit_->text().trimmed();
    group->remove = remove;
    group->whole = whole;
    group->request = std::move(request);
    group->apply = std::move(apply);
    selections_.push_back(std::move(group));
    send_selection(*selections_.back(), typed);
    return;
  }
  set_busy(true, remove ? tr("Removing...") : tr("Editing..."), remove ? tr("Removing...") : tr("Editing..."));
  if (!lane) remember_request(request);
  send_image_request(lane, request, [apply = std::move(apply), words](openai::GenerateResult r) {
    apply(std::move(r), words, false);
  }, [this](const QString& message) {
    set_busy(false);
    show_error(message, client_->last_error_help());
  });
}

QString OpenAiImagesDialog::submission_status(const openai::Client& client, const QString& fallback) {
  const int seconds = client.countdown_seconds();
  if (seconds) return tr("Sending in %1 s…").arg(seconds);
  if (!client.submitted_at().isValid()) return fallback;
  return fallback + QLatin1Char('\n') + tr("Submitted %1").arg(
      client.submitted_at().toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
}

void OpenAiImagesDialog::cancel_lane(DispatchLane& lane) {
  if (lane.finished) return;
  const bool queued = lane.client.countdown_seconds() > 0;
  lane.finished = true;
  lane.client.cancel();
  lane.status = queued ? tr("Cancelled before sending") : tr("Stopped");
  lane.finished_ms=lane.elapsed.isValid() ? lane.elapsed.elapsed() : 0;
  lane.status+=QStringLiteral("\n%1 s · %2").arg(lane.finished_ms/1000.,0,'f',1)
      .arg(queued ? panel_text("No request sent","未提交") : panel_text("Cost unknown","费用未知"));
}

void OpenAiImagesDialog::update_dispatch() {
  bool waiting=false;
  for(const auto& lane:lanes_) {
    if (lane->progress) {
      const auto full = submission_status(lane->client,lane->status);
      lane->progress->setToolTip(full);
      if (lane->finished && lane->previews && lane->previews->count()) {
        const auto cost = lane->cost_low < 0 ? panel_text("Cost unknown","费用未知")
            : panel_text("Cost","费用") + QStringLiteral(" ≈ ") +
              format_charge(lane->currency, lane->cost_low, lane->cost_high);
        // Show time and estimated cost together on the card status row so the cost is
        // visible without hovering for the tooltip.
        lane->progress->setText(tr("✓ Returned · %1 s").arg(lane->finished_ms/1000.,0,'f',1)
                                + QStringLiteral(" · ") + cost);
        lane->progress->setToolTip(full + QLatin1Char('\n') + cost + QLatin1Char('\n')
            + tr("Submitted %1").arg(lane->client.submitted_at().toLocalTime().toString("HH:mm:ss")));
      } else lane->progress->setText(full);
    }
    if (lane->previews && lane->finished) {
      auto* card=lane->previews->parentWidget();
      card->findChild<QWidget*>("dealerResultActions")->setVisible(lane->previews->count() > 0);
      if (auto* pending=card->findChild<QLabel*>("dealerPreviewSpace")) {
        pending->setProperty("submitted",false);
        if (!lane->previews->count()) pending->setText(lane->status.section('\n',0,0));
      }
    }
    if (lane->cancel_button) lane->cancel_button->setVisible(!lane->finished);
    if (lane->preview_cancel) lane->preview_cancel->setVisible(!lane->finished);
    waiting |= !lane->finished;
  }
  if (dispatch_results_) {
    if (auto* cancel=dispatch_results_->findChild<QPushButton*>("dealerCancelAll")) cancel->setVisible(waiting);
  }
  if (!waiting) {
    if (dispatch_results_) {
      if (auto* deal=dispatch_results_->findChild<QPushButton*>("dealerSubmit")) {
        deal->setText(tr("Deal")); deal->setEnabled(true);
      }
      for (auto* field:dispatch_results_->findChildren<QWidget*>())
        if (field->property("dealerLock").toBool()) field->setEnabled(true);
      auto* receipt=dispatch_results_->findChild<QLabel*>("dealerGroupReceipt");
      if (!receipt && dispatch_results_->layout()) {
        receipt=new QLabel(dispatch_results_);
        receipt->setObjectName("dealerGroupReceipt");
        receipt->setWordWrap(true);
        dispatch_results_->layout()->addWidget(receipt);
      }
      if (receipt) {
        QMap<Currency, QPair<double, double>> totals;
        int known=0;
        bool estimated=false;
        qint64 ms=0;
        for (const auto& lane : lanes_) {
          ms=std::max(ms,lane->finished_ms);
          if (lane->cost_low<0) continue;
          ++known;
          auto& total = totals[lane->currency];
          total.first += lane->cost_low;
          total.second += lane->cost_high;
          estimated |= lane->estimated;
        }
        QString cost=panel_text("Cost unknown","费用未知");
        if (known) {
          QStringList amounts;
          for (auto it = totals.cbegin(); it != totals.cend(); ++it)
            amounts << format_charge(it.key(), it.value().first, it.value().second);
          cost=(known<int(lanes_.size()) ? panel_text("Known subtotal","已知费用小计")
                                         : panel_text("Total cost","费用合计"))+
               (estimated ? panel_text(" (estimated)","（预估）") : QString())+
               QLatin1Char(' ') + amounts.join(QStringLiteral(" + "));
        }
        receipt->setText(panel_text("Total time %1 s · %2","总耗时 %1 秒 · %2").arg(ms/1000.,0,'f',1).arg(cost));
        receipt->show();
      }
      fit_dealer_board(dispatch_results_);
    }
    dispatching_=false;
    set_busy(false);
    show_status({});
  }
}
void OpenAiImagesDialog::send_image_request(DispatchLane* lane,const openai::GenerateRequest& request,
      std::function<void(openai::GenerateResult)> done,std::function<void(QString)> failed) {
  if (!lane) { client_->generate(request,std::move(done),std::move(failed)); return; }
  lane->elapsed.start();
  lane->request_size=request.edit_image.isNull() ? request.size : request.edit_image.size();
  const int inputs=static_cast<int>(request.references.size())+!request.edit_image.isNull();
  lane->client.generate(request,[this,lane,inputs,done=std::move(done)](openai::GenerateResult result) {
    task_provider_=lane->client.provider(); task_model_=lane->model; task_requested_=lane->count;
    task_input_images_=inputs;
    const auto count=result.images.size();
    const auto previewsBefore = lane->previews ? lane->previews->count() : 0;
    for (const auto& image : result.images) {
      if (image.isNull() || !lane->previews) continue;
      const auto preview = QPixmap::fromImage(image.scaled(QSize(1024,1024), Qt::KeepAspectRatio, Qt::SmoothTransformation));
      auto* item = new QListWidgetItem(QIcon(preview), tr("Result %1").arg(lane->previews->count()+1), lane->previews);
      item->setData(Qt::UserRole, preview);
      item->setData(Qt::UserRole + 1, image);
    }
    if (lane->previews && lane->previews->count() > previewsBefore) {
      auto* card = lane->previews->parentWidget();
      auto* mainPreview = card->findChild<QPushButton*>("dealerMainPreview");
      lane->previews->setCurrentRow(0, QItemSelectionModel::NoUpdate);
      if (!previewsBefore) {
        if (dispatch_results_ && dispatch_results_->property("dealerNextRank").toInt() > 0) {
          const int rank = dispatch_results_->property("dealerNextRank").toInt();
          dispatch_results_->setProperty("dealerNextRank", rank + 1);
          auto* badge = card->findChild<QLabel*>("dealerResultRank");
          badge->setText(tr("Rank %1").arg(rank));
          badge->show();
        }
        animate_dealer_return(mainPreview);
      }
    }
    const auto dimensions=count ? result.images.front().size() : QSize();
    const double seconds=lane->elapsed.elapsed()/1000.;
    latest_status_.clear(); task_cost_.clear();
    task_cost_low_=task_cost_high_=-1;task_estimated_=false;
    const auto partialError = result.partial_error;
    done(std::move(result));
    lane->status = panel_text("Returned   %1 / %2","已返图　%1 / %2").arg(count).arg(lane->count);
    lane->finished_ms=lane->elapsed.elapsed();
    lane->currency=task_currency_;lane->cost_low=task_cost_low_;lane->cost_high=task_cost_high_;lane->estimated=task_estimated_;
    lane->status+=QStringLiteral("\n")+(task_cost_.isEmpty() ? panel_text("Cost unknown","费用未知") : task_cost_);
    if (!lane->result_layer && !latest_status_.isEmpty()) lane->status += QStringLiteral("\n") + latest_status_;
    if (lane->result_layer && !partialError.isEmpty()) lane->status += QStringLiteral("\n") + partialError;
    lane->status += QStringLiteral("\n%2 × %3 px    ·    %1 s").arg(seconds,0,'f',1).arg(dimensions.width()).arg(dimensions.height());
    lane->finished=true; update_dispatch();
  },[this,lane](const QString& error) {
    lane->status=tr("Crashed")+QStringLiteral(" · ")+error;
    lane->finished_ms=lane->elapsed.elapsed();
    lane->status+=QStringLiteral("\n%1 s · %2").arg(lane->finished_ms/1000.,0,'f',1)
        .arg(panel_text("Cost unknown","费用未知"));
    lane->finished=true; update_dispatch();
  });
}
void OpenAiImagesDialog::open_dealer() {
  if (!busy()) dispatch_models();
}

void OpenAiImagesDialog::dispatch_models() {
  if (!window_) return;
  const auto sourceSession = window_->openai_target_session_id();
  if (sourceSession < 0) {
    show_status(tr("Open a document first."), true);
    return;
  }
  const int operation = mode_tabs_->currentIndex()==ConfigTab ? EditTab : mode_tabs_->currentIndex();
  const bool sameDocument = dispatch_results_ && dispatch_results_->property("dealerSession").toLongLong() == sourceSession;
  const bool reopen = sameDocument && !dispatch_results_->property("dealerRefresh").toBool() &&
      dispatch_results_->property("dealerOperation").toInt() == operation;
  if (busy() && !reopen) return;
  if (sameDocument && dispatch_results_->property("dealerConfiguring").toBool()) {
    // Keep the board's shared settings unless the user changes them in the tools panel.
    auto* board = dispatch_results_;
    if (board->property("panelExpansion").toInt() != selection_expansion())
      board->findChild<QButtonGroup*>("dealerSelectionExpansion")->button(selection_expansion())->setChecked(true);
    if (board->property("panelScope").toInt() != reference_scope())
      board->findChild<QButtonGroup*>("dealerReferenceScope")->button(reference_scope()+1)->setChecked(true);
    if (key_edit_->isModified()) save_remembered_key();
    dispatch_results_->setProperty("dealerConfiguring",false);
    emit account_catalog_changed();
    dispatch_results_->show();dispatch_results_->raise();dispatch_results_->activateWindow();
    return;
  }
  if (reopen) {
    emit account_catalog_changed();
    dispatch_results_->show();
    dispatch_results_->raise();
    dispatch_results_->activateWindow();
    return;
  }
  if (dispatch_results_) delete dispatch_results_;
  lanes_.clear();
  auto* board = new QDialog(this, Qt::Window);
  dispatch_results_ = board;
  auto& dialog = *board;
  board->setProperty("dealerSession",qlonglong(sourceSession));
  board->setProperty("dealerOperation",operation);
  dialog.setWindowFlags(Qt::Dialog | Qt::WindowTitleHint | Qt::WindowCloseButtonHint | Qt::CustomizeWindowHint);
  dialog.setWindowModality(Qt::NonModal);
#ifdef Q_OS_MACOS
  dialog.setAttribute(Qt::WA_MacAlwaysShowToolWindow);
#endif
  dialog.setObjectName("studioDealer");
  set_themed_style(dialog, QStringLiteral("QDialog#studioDealer > QLabel, QFrame#dealerSourceFrame QLabel, QFrame#dealerReferenceFrame QLabel {color:@text_primary;}"));
  const auto applyBoardPalette = [board] {
    const bool light = active_color_scheme() == ColorScheme::Light;
    auto palette = QApplication::palette();
    const QColor ink(light ? "#202020" : "#efefef");
    palette.setColor(QPalette::Window, QColor(light ? "#efefef" : "#343434"));
    palette.setColor(QPalette::Base, QColor(light ? "#ffffff" : "#292929"));
    for (auto role : {QPalette::WindowText, QPalette::Text}) {
      palette.setColor(role, ink);
      palette.setColor(QPalette::Disabled, role, QColor(light ? "#747474" : "#ababab"));
    }
    palette.setColor(QPalette::PlaceholderText, QColor(light ? "#656565" : "#bcbcbc"));
    board->setPalette(palette);
  };
  applyBoardPalette();
  connect(&ThemeManager::instance(), &ThemeManager::color_scheme_changed, board, applyBoardPalette);
  dialog.setWindowTitle(tr("Poker Dealer"));
  dialog.setMinimumWidth(350);
  studio_dialog_title(&dialog);
  auto* layout = new QVBoxLayout(&dialog);
  layout->setContentsMargins(16, 14, 16, 12);
  layout->setSpacing(7);
  auto* heading = new QLabel(dialog.windowTitle());
  heading->setObjectName("dealerHeading");
  set_themed_style(*heading, QStringLiteral("QLabel#dealerHeading {font-size:22px;font-weight:bold;color:@text_primary;}"));
  heading->setAlignment(Qt::AlignCenter);
  heading->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  auto* titleRow = new QHBoxLayout;
  titleRow->setSpacing(9);
  auto* dealerMark = new QLabel(&dialog);
  dealerMark->setPixmap(QIcon(QStringLiteral(":/patchy/studio/poker-dealer.png")).pixmap(QSize(29,29),dialog.devicePixelRatioF()));
  titleRow->addWidget(dealerMark);
  titleRow->addWidget(heading);
  auto* addModel = new QPushButton(QStringLiteral("＋ ") + tr("Add model"), board);
  addModel->setObjectName("dealerAddModelHeader");
  addModel->setAutoDefault(false);
  auto* config = new QPushButton(panel_text("API settings", "API 配置"), board);
  config->setObjectName("dealerApiSettings");
  config->setAutoDefault(false);
  config->setProperty("dealerLock", true);
  auto* seatCount = new QComboBox(board);
  seatCount->setObjectName("dealerSeatCount");
  seatCount->setAccessibleName(panel_text("Seats", "席位数"));
  seatCount->setProperty("dealerLock", true);
  for (int count = 1; count <= 8; ++count)
    seatCount->addItem(panel_text("Seats · %1", "席位 · %1").arg(count), count);
  // Adding/removing individual models can also produce non-preset counts.
  seatCount->hide();
  seatCount->setCurrentIndex(std::clamp(app_settings().value("imageServices/dealerSeatCount", 8).toInt(), 1, 8) - 1);
  auto* presets = new QHBoxLayout;
  presets->setSpacing(3);
  for (int count : {4, 6, 8}) {
    auto* button = new QPushButton(panel_text("%1 seats", "%1 席").arg(count), board);
    button->setObjectName(QStringLiteral("dealerSeats%1").arg(count));
    button->setAutoDefault(false);
    button->setProperty("dealerLock", true);
    button->setCheckable(true);
    const auto syncPreset = [=] { button->setChecked(seatCount->currentData().toInt() == count); };
    connect(seatCount, &QComboBox::currentIndexChanged, button, syncPreset);
    connect(button, &QPushButton::clicked, board, [=] {
      seatCount->setCurrentIndex(count - 1);
      syncPreset();
    });
    syncPreset();
    presets->addWidget(button);
  }
  titleRow->addLayout(presets);
  auto* cardThemes = new QPushButton(dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Card themes…"), "卡牌主题…"), board);
  cardThemes->setObjectName("dealerCardThemes");
  cardThemes->setAutoDefault(false);
  cardThemes->setProperty("dealerLock", true);
  auto* themeSources = new QMenu(cardThemes);
  auto* folderTheme = themeSources->addAction(dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Import local folder…"), "导入本地文件夹…"));
  folderTheme->setObjectName("dealerImportCardThemeFolder");
  connect(folderTheme, &QAction::triggered, board, [board] { import_dealer_library(board, true); });
  auto* zipTheme = themeSources->addAction(dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Import local ZIP…"), "导入本地 ZIP…"));
  zipTheme->setObjectName("dealerImportCardThemeZip");
  connect(zipTheme, &QAction::triggered, board, [board] { import_dealer_library(board, false); });
  set_themed_style(*cardThemes, QStringLiteral(
      "QPushButton#dealerCardThemes {padding:4px 23px 4px 8px;}"
      "QPushButton#dealerCardThemes::menu-indicator {subcontrol-origin:padding;subcontrol-position:center right;right:6px;}"));
  cardThemes->setMenu(themeSources);
  titleRow->addWidget(cardThemes);
  titleRow->addWidget(addModel);
  titleRow->addWidget(config);
  auto* titleArea = new QWidget(board);
  titleRow->setContentsMargins(0,0,0,0);
  titleArea->setLayout(titleRow);
  layout->addWidget(titleArea);
  bind_window_drag_area(dialog,*titleArea);
  bind_window_drag_area(dialog,*heading);
  bind_window_drag_area(dialog,*dealerMark);
#ifndef Q_OS_MACOS
  dialog.setAccessibleName(dialog.windowTitle());
  dialog.setWindowTitle({});
#endif
  auto* hint = new QLabel(
      tr("Each selected model receives the same prompt and input images and returns its own result layer."));
  hint->setWordWrap(true);
  hint->setObjectName("dealerHeadingHint");
  hint->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  hint->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  set_themed_style(*hint, QStringLiteral("QLabel {color:@text_secondary;}"));
  titleRow->insertWidget(2, hint, 1);
  bind_window_drag_area(dialog,*hint);
  const auto room = board->screen()->availableGeometry();
  const int availableWidth = room.width() - 24;
  const int availableHeight = room.height() - 46;
  auto* deck = new QGridLayout;
  constexpr int maxModels = 8;
  constexpr int cardGap = 16;
  constexpr int sourceWidth = 166;
  const int horizontalBudget = availableWidth - sourceWidth - 4 * cardGap - 52;
  const int verticalBudget = availableHeight - 258 - cardGap;
  const int defaultCardWidth = std::clamp(std::min(horizontalBudget / 4, verticalBudget * 5 / 14), 220, 280);
  const int cardHeight = defaultCardWidth * 7 / 5;
  const auto columns = [seatCount] {
    const int count = seatCount->currentData().toInt();
    return count <= 4 ? count : (count + 1) / 2;
  };
  const bool narrowScreen = defaultCardWidth < 240;
  deck->setContentsMargins(0, 2, 0, 2);
  deck->setSpacing(cardGap);
  deck->setVerticalSpacing(0);
  deck->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  auto* scroll = new DealerDeckScroll(board);
  auto* surface = new QWidget(scroll);
  surface->setLayout(deck);
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  scroll->setWidget(surface);
  layout->addWidget(scroll,1);
  layout->setAlignment(Qt::AlignTop);
  auto* source = new ClickLabel;
  source->setAlignment(Qt::AlignCenter);
  auto selection = std::make_shared<QRegion>(window_->openai_selection_snapshot().selection);
  const auto boardSession = [board] { return board->property("dealerSession").toLongLong(); };
  auto frame = std::make_shared<QImage>(window_->dealer_canvas_frame());
  if (frame->isNull()) *frame = window_->openai_reference_from_visible_image(nullptr);
  // The same crop at full canvas resolution, for the click-to-zoom view: the panel preview
  // above is scaled down to a 166 px column and would look soft when enlarged.
  auto zoomImage = std::make_shared<QImage>();
  auto* sampleFrame = new QFrame(surface);
  sampleFrame->setObjectName("dealerSourceFrame");
  set_themed_style(*sampleFrame, QStringLiteral(
      "QWidget#dealerScopeControls, QWidget#dealerExpandControls {background:transparent;} QFrame#dealerSourceFrame {background:@field_bg; border:1px solid @field_inset_border; border-radius:7px;}"));
  auto* sample = new QVBoxLayout(sampleFrame);
  sample->setSizeConstraint(QLayout::SetMinimumSize);
  sample->setContentsMargins(9, 8, 9, 8);
  sample->setSpacing(5);
  auto* selectionHeader = new QHBoxLayout;
  selectionHeader->setContentsMargins(0, 0, 0, 0);
  selectionHeader->setSpacing(3);
  auto* selectionTitle = new QLabel(tr("Current selection"), sampleFrame);
  selectionTitle->setObjectName("dealerSelectionTitle");
  selectionHeader->addWidget(selectionTitle, 1);
  auto* refreshSelection = new QToolButton(sampleFrame);
  refreshSelection->setObjectName("dealerRefreshSelection");
  refreshSelection->setText(panel_text("Refresh", "刷新选区"));
  refreshSelection->setToolTip(panel_text("Refresh selection from the active document", "重新读取当前文档的画面和选区，保留提示词"));
  refreshSelection->setProperty("dealerLock", true);
  refreshSelection->setCursor(Qt::PointingHandCursor);
  selectionHeader->addWidget(refreshSelection, 0, Qt::AlignRight);
  sample->addLayout(selectionHeader);
  auto* historyRow = new QWidget(sampleFrame);
  auto* historyLayout = new QHBoxLayout(historyRow);
  historyLayout->setContentsMargins(0,0,0,0);
  auto* previousMask = new QToolButton(historyRow);
  auto* nextMask = new QToolButton(historyRow);
  previousMask->setArrowType(Qt::LeftArrow);
  nextMask->setArrowType(Qt::RightArrow);
  previousMask->setToolTip(panel_text("Previous selection","上一个选区"));
  nextMask->setToolTip(panel_text("Next selection","下一个选区"));
  auto* position = new QLabel(historyRow);
  position->setAlignment(Qt::AlignCenter);
  historyLayout->addWidget(previousMask);
  historyLayout->addWidget(position,1);
  historyLayout->addWidget(nextMask);
  sample->addWidget(historyRow);
  historyRow->setVisible(operation!=CreateTab);
  sampleFrame->setFixedWidth(sourceWidth);
  source->setFixedSize(sourceWidth - 18, 128);
  source->setObjectName("dealerRangePreview");
  source->setCursor(Qt::PointingHandCursor);
  source->setToolTip(tr("Click to view the selection at full size"));
  const auto legendText = operation == CreateTab ? QString{} : tr("Solid · selection\nDotted · edit bounds\nDashed · reference");
  source->on_click = [board, zoomImage, legendText] {
    if (zoomImage->isNull()) return;
    SelectionZoomDialog zoom(*zoomImage, board, legendText);
    zoom.exec();
  };
  sample->addWidget(source);
  auto* dimensions = new QLabel(board);
  dimensions->setWordWrap(true);
  sample->addWidget(dimensions);
  auto* scopeControls = new QWidget(sampleFrame);
  scopeControls->setProperty("dealerLock", true);
  scopeControls->setObjectName("dealerScopeControls");
  auto* scopeLayout = new QVBoxLayout(scopeControls);
  scopeLayout->setContentsMargins(0, 0, 0, 0);
  scopeLayout->setSpacing(3);
  scopeLayout->setSizeConstraint(QLayout::SetMinimumSize);
  auto* scopeTitle = new QLabel(tr("Shared reference area"), scopeControls);
  scopeTitle->setWordWrap(true);
  scopeTitle->setToolTip(tr("All dealers share this reference area."));
  scopeLayout->addWidget(scopeTitle);
  auto* scopes = new QHBoxLayout;
  scopes->setSpacing(2);
  auto* scope = new QButtonGroup(scopeControls);
  scope->setObjectName("dealerReferenceScope");
  const QStringList scopeLabels{tr("None"), tr("Small"), tr("Large"), tr("Full")};
  for (int i = 0; i < scopeLabels.size(); ++i) {
    auto* option = new QToolButton(scopeControls);
    option->setText(scopeLabels[i]);
    option->setCheckable(true);
    option->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    scope->addButton(option, i);
    option->setChecked(i == std::clamp(app_settings().value("imageServices/dealerScope", reference_scope()+1).toInt(), 0, 3));
    scopes->addWidget(option);
  }
  scopeLayout->addLayout(scopes);
  auto* scopeHint = new QLabel(scopeControls);
  scopeHint->setWordWrap(true);
  scopeLayout->addWidget(scopeHint);
  scopeControls->setVisible(operation == EditTab || operation == RemoveTab);
  auto* expand = new QButtonGroup(board);
  expand->setObjectName("dealerSelectionExpansion");
  auto* expandControls = new QWidget(sampleFrame);
  expandControls->setObjectName("dealerExpandControls");
  auto* expandLayout = new QVBoxLayout(expandControls);
  expandLayout->setContentsMargins(0,0,0,0);
  expandLayout->setSpacing(3);
  expandLayout->addWidget(new QLabel(tr("Selection expansion")));
  const QStringList expandModes{tr("No expansion"), tr("Small expansion"), tr("Large expansion")};
  const QStringList shortModes{tr("None"), tr("Small"), tr("Large")};
  auto* expandRow = new QHBoxLayout;
  expandRow->setSpacing(2);
  expandLayout->addLayout(expandRow);
  for (int i = 0; i < expandModes.size(); ++i) {
    auto* choice = new QPushButton(shortModes[i], expandControls);
    choice->setToolTip(expandModes[i]);
    choice->setAccessibleName(expandModes[i]);
    choice->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    choice->setCheckable(true);
    choice->setAutoDefault(false);
    choice->setObjectName(QStringLiteral("dealerExpansion%1").arg(i));
    expand->addButton(choice,i);
    expandRow->addWidget(choice, 1);
    choice->setChecked(i == std::clamp(app_settings().value("imageServices/dealerExpansion", selection_expansion()).toInt(), 0, 2));
  }
  expandControls->setVisible(operation != CreateTab && !selection->isEmpty());
  expandControls->setProperty("dealerLock",true);
  auto* growHint = new QLabel(expandControls);
  expandLayout->addWidget(growHint);
  sample->addWidget(expandControls);
  sample->addWidget(scopeControls);
  connect(expand, &QButtonGroup::idClicked, board, [](int index) {
    app_settings().setValue("imageServices/dealerExpansion", index);
  });
  connect(scope, &QButtonGroup::idClicked, board, [](int index) {
    app_settings().setValue("imageServices/dealerScope", index);
  });
  if (operation != CreateTab) {
    const auto addBlend=[&](const QString& title,QSlider* source) {
      auto* label=new QLabel;
      auto* slider=new QSlider(Qt::Horizontal);
      set_panel_slider_style(*slider);
      slider->setRange(0,100);
      slider->setValue(source->value());
      const auto update=[label,title](int v){label->setText(title+" · "+QString::number(v)+"%");};
      update(slider->value());
      connect(slider,&QSlider::valueChanged,label,update);
      connect(slider,&QSlider::valueChanged,source,&QSlider::setValue);
      connect(source,&QSlider::valueChanged,slider,&QSlider::setValue);
      sample->addWidget(label);
      sample->addWidget(slider);
    };
    addBlend(panel_text("Edge blend","边缘融合"),edge_slider_);
    addBlend(panel_text("Deep blend","深度融合"),deep_blend_slider_);
  }
  const auto editArea = [=] {
    const auto canvasRect = frame->rect();
    const auto originalBounds = selection->boundingRect();
    if (originalBounds.isEmpty() || operation == CreateTab) return canvasRect;
    const auto grow = openai::selection_expansion_pixels(originalBounds.size(), expand->checkedId());
    return originalBounds.adjusted(-grow.width(),-grow.height(),grow.width(),grow.height()).intersected(canvasRect);
  };
  sample->addStretch();
  deck->addWidget(sampleFrame, 0, 0, 2, 1);
  auto* referenceBox = new QFrame(board);
  referenceBox->setObjectName("dealerReferenceFrame");
  set_themed_style(*referenceBox, QStringLiteral(
      "QFrame#dealerReferenceFrame QLabel,QFrame#dealerReferenceFrame QPushButton {font-size:15px;} QFrame#dealerReferenceFrame {border:1px solid @field_border; border-radius:7px; background:@field_bg_large;}"));
  referenceBox->setProperty("dealerLock", true);
  auto* referenceLayout = new QVBoxLayout(referenceBox);
  referenceLayout->setContentsMargins(9, 6, 9, 6);
  referenceLayout->setSpacing(5);
  auto* referenceHeader = new QHBoxLayout;
  referenceHeader->addWidget(new QLabel(panel_text("Reference images", "参考图"), referenceBox));
  auto* addReference = new QPushButton(tr("Add File..."), referenceBox);
  auto* pasteReference = new QPushButton(tr("Paste"), referenceBox);
  addReference->setObjectName("dealerAddReference");
  pasteReference->setObjectName("dealerPasteReference");
  referenceHeader->addWidget(addReference);
  auto* fromLayers = new QPushButton(panel_text("Choose layers", "从图层选择"), referenceBox);

  connect(fromLayers, &QPushButton::clicked, board, [=,this] {
    if (!window_) return;
    const auto layers = window_->choose_reference_layers(board, openai::kMaxReferenceImages - (operation != CreateTab) - reference_count());
    for (const auto& entry : layers) add_reference(entry.second, entry.first);
  });
  referenceHeader->addWidget(pasteReference);
  referenceHeader->addWidget(fromLayers);
  referenceHeader->addStretch();
  referenceLayout->addLayout(referenceHeader);
  auto* refs = new QListView(referenceBox);
  refs->setFrameShape(QFrame::NoFrame);
  refs->setStyleSheet(QStringLiteral("QListView#dealerReferences {border:0; background:transparent;}"));
  refs->setObjectName("dealerReferences");
  refs->setViewMode(QListView::IconMode);
  refs->setMovement(QListView::Static);
  refs->setWrapping(false);
  refs->setIconSize({92,52});
  refs->setGridSize({104,54 + 2 * refs->fontMetrics().height()});
  refs->setUniformItemSizes(true);
  refs->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
  refs->setModel(references_list_->model());
  refs->setItemDelegate(new ReferenceDelegate(refs, [this](int row) {
    const QPersistentModelIndex index(references_list_->model()->index(row,0));
    QTimer::singleShot(0,this,[this,index] { if (index.isValid()) remove_reference(index.row()); });
  }));
  connect(refs, &QListView::clicked, this, [this, refs, board](const QModelIndex& index) {
    if (!index.isValid() || ReferenceDelegate::close_rect(refs->visualRect(index)).contains(refs->viewport()->mapFromGlobal(QCursor::pos()))) return;
    show_reference_preview(index.row(),board);
  });
  const auto addDropped = [this](const QMimeData* mime) { add_references_from_mime(mime); };
  new ImageReferenceDrop(*referenceBox, addDropped);
  new ImageReferenceDrop(*refs->viewport(), addDropped);
  referenceLayout->addWidget(refs);
  referenceLayout->addStretch();
  const auto fitReferences = [=, this] {
    refs->setVisible(reference_count() > 0);
    refs->setFixedHeight(refs->gridSize().height() + refs->style()->pixelMetric(QStyle::PM_ScrollBarExtent));
    const bool room = reference_count() < openai::kMaxReferenceImages - (operation != CreateTab);
    addReference->setEnabled(room);
    pasteReference->setEnabled(room && clipboard_offers_reference());
    fit_dealer_board(board);
  };
  connect(refs->model(), &QAbstractItemModel::rowsInserted, board, fitReferences);
  connect(refs->model(), &QAbstractItemModel::rowsRemoved, board, fitReferences);
  connect(QApplication::clipboard(), &QClipboard::dataChanged, board, fitReferences);
  // Patchy writes copied images with QSignalBlocker on the clipboard, so no
  // dataChanged fires when the user copies a canvas image. Refresh the Paste
  // button whenever the board is shown or regains focus, so it is not stuck
  // grey after switching back from the editor with an image ready to paste.
  class BoardPasteRefresh final : public QObject {
   public:
    BoardPasteRefresh(QObject* parent, std::function<void()> refresh)
        : QObject(parent), refresh_(std::move(refresh)) {}
   protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
      if (watched == parent() && (event->type() == QEvent::Show ||
          event->type() == QEvent::WindowActivate || event->type() == QEvent::FocusIn)) {
        refresh_();
      }
      return QObject::eventFilter(watched, event);
    }
   private:
    std::function<void()> refresh_;
  };
  board->installEventFilter(new BoardPasteRefresh(board, fitReferences));
  connect(addReference, &QPushButton::clicked, this, &OpenAiImagesDialog::add_reference_from_file);
  connect(pasteReference, &QPushButton::clicked, this, &OpenAiImagesDialog::paste_or_report);
  fitReferences();
  auto* sharedPrompt=new PromptEdit(board,false,[this]{ paste_or_report(); });
  sharedPrompt->setObjectName("dealerPrompt");
  constexpr int composerHeight = 96;
  sharedPrompt->setMinimumHeight(composerHeight);

  sharedPrompt->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
  set_themed_style(*sharedPrompt,QStringLiteral("QPlainTextEdit {font-size:15px;color:@text_primary; placeholder-text-color:@text_secondary; background:@field_bg_large; border:1px solid @field_border; border-radius:7px; padding:8px;} QPlainTextEdit:focus {border-color:@accent;}"));
  auto* composer=operation==RemoveTab ? remove_prompt_edit_ : operation==EditTab ? edit_prompt_edit_ : prompt_edit_;
  sharedPrompt->setPlainText(composer->toPlainText());
  sharedPrompt->setPlaceholderText(tr("Prompt"));
  sharedPrompt->setAccessibleName(tr("Prompt"));
  sharedPrompt->setProperty("dealerLock",true);
  auto* composerRow = new QHBoxLayout;
  auto* promptColumn = new QVBoxLayout;
  promptColumn->setSpacing(5);

  promptColumn->addWidget(sharedPrompt);
  composerRow->addWidget(referenceBox, 1);
  composerRow->addLayout(promptColumn, 3);
  layout->addLayout(composerRow);
  struct Row {
    int provider;
    QString model;
    QCheckBox* check;
    QButtonGroup* count;
    QWidget* countRow;
    QString setting;
    QListWidget* tiles;
    std::function<void()> resetResults;
    QLabel* status;
    QPushButton* cancel;
    DealerModelCard* card;
  };
  // An open board owns its cards, including results. Refresh the selectable
  // catalog by account/model ID without recreating the cards already in use.
  const auto rows = std::make_shared<std::vector<Row>>();
  themeSources->addSeparator();
  auto* clearTheme = themeSources->addAction(panel_text("Clear downloads and imports…","清空已下载/已导入的…"));
  clearTheme->setObjectName("dealerClearCardThemes");
  connect(clearTheme, &QAction::triggered, board, [board,rows] {
    QMessageBox box(QMessageBox::Warning, dealer_card_title(),
      panel_text("Remove the installed pack and all custom backs, and disconnect the imported folder? Original files will be kept.",
                 "清空本机素材包和所有自定义卡背，解除导入文件夹关联，恢复默认幼年卡牌？外部原文件会保留。"),
      QMessageBox::Cancel, board);
    auto* clear = box.addButton(panel_text("Clear","清空"), QMessageBox::DestructiveRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton()!=clear) return;
    const bool ok = dealer_card::clear_imports(dealer_app_data());
    app_settings().remove(dealer_theme_folder_key);
    app_settings().remove("imageServices/juniorOverrides");
    for (auto& row : *rows) row.card->refreshArtwork();
    if (!ok) QMessageBox::warning(board, dealer_card_title(),
      panel_text("Some local files could not be removed.", "部分本机素材未能清除，请检查文件权限。"));
  });
  const auto catalog = std::make_shared<QSet<QString>>();
  const auto settings = app_settings();
  const auto endpoint = [this](int index) {
    if (index < 0) return QUrl{};
    if (account_provider(index)==openai::Provider::OpenAI) return active_account_==index ? client_->base_url() : openai_url_;
    if (account_provider(index)==openai::Provider::Seedream) return QUrl(openai::ark_base(app_settings().value(account_path(index)+"url").toString()));
    return QUrl(index == active_account_ ? endpoint_edit_->text().trimmed()
        : app_settings().value(index>=3 ? account_path(index)+"url" : QStringLiteral("imageServices/customUrl")).toString(), QUrl::StrictMode);
  };
  const auto providerKey = [this,endpoint](int index) {
    if (index < 0) return QString{};
    QString key = index == active_account_ ? key_edit_->text().trimmed() : cached_account_key(index, endpoint(index)).trimmed();
    if (key.isEmpty() && index == 0) key = stored_key_.isEmpty() ? openai::environment_api_key() : stored_key_;
    if (key.isEmpty() && index == 1 && endpoint(index).toString()==openai::kArkBaseUrl) key = qEnvironmentVariable("ARK_API_KEY").trimmed();
    return key;
  };
  const auto canSubmit = [=](int index) {
    const auto url = endpoint(index);
    const bool local = url.scheme() == "http" &&
        (url.host() == "localhost" || url.host() == "127.0.0.1" || url.host() == "::1");
    return !providerKey(index).isEmpty() && url.isValid() && !url.host().isEmpty() && url.userInfo().isEmpty() &&
           !url.hasQuery() && !url.hasFragment() && (url.scheme() == "https" || local);
  };
  const auto add = [=,this](int index, const QString& model, const GenerationAccount* account) {
    const auto settings = app_settings();
    const auto url = endpoint(index);
    const bool valid = canSubmit(index);
    auto* card = new DealerModelCard(surface);
    card->setObjectName("dealerModel");
    card->setFixedSize(defaultCardWidth,cardHeight);
    const auto providerName = index < 0 ? model : provider_combo_->itemText(index);

    const auto portraitIdentity = account ? account->artwork_identity() : model + ' ' + providerName;
    // Account avatar overrides do not change the model's dealer default or front ornament.
    const auto artworkIdentity = model_brand(model).id ? model
        : account && account->custom_gateway() ? QStringLiteral("relay") : providerName;
    const auto juniorBrand = model_brand(model);
    const auto fallbackBrand = model_brand(artworkIdentity);
    card->setProperty("juniorBrand", QString::fromLatin1(juniorBrand.id ? juniorBrand.id : fallbackBrand.id ? fallbackBrand.id : "relay"));
    const auto tone = dealerTone(card->property("juniorBrand").toString());
    const auto color = tone.jewel;
    card->setProperty("dealerBrandAccent",color);
    card->setProperty("brandIdentity", artworkIdentity);
    auto* face = card->createFace();
    auto* content = new QWidget(card);
    content->setObjectName("dealerFaceContent");
    const auto highlight = [face, content, tone](bool selected) {
      const bool light = active_color_scheme()==ColorScheme::Light;
      const QColor ink = light ? tone.night : tone.paper;
      const QColor fill = light ? tone.paper : tone.night;
      const auto stroke = selected ? (light ? tone.night : tone.jewel).name() : QStringLiteral("@field_inset_border");
      set_themed_style(*content,QStringLiteral(
          "QWidget#dealerFaceContent,.QWidget,QLabel,QCheckBox {background:transparent;color:%1;}"
          "QToolButton,QPushButton {background:transparent;border:0;color:%1;}"
          "QToolButton:checked,QPushButton:checked {background:%1;color:%2;border-radius:3px;}"
          "QPushButton#dealerResubmit, QPushButton#dealerCompactSettings {font-size:12px;font-weight:600;padding:2px 2px;border-radius:5px;}"
          "QPushButton#dealerResubmit {background:%1;color:%2;border:1px solid %1;}"
          "QPushButton#dealerResubmit:hover {background:%4;border-color:%4;}"
          "QPushButton#dealerCompactSettings {background:%5;color:%1;border:1px solid %5;}"
          "QPushButton#dealerCompactSettings:hover, QPushButton#dealerCompactSettings:focus {border-color:%1;}"
          "QPushButton#dealerResubmit:focus {border-color:%2;}"
          "QPushButton#dealerResubmit:disabled {background:%5;color:%1;border-color:%5;}"
          "QLabel#dealerResultRank {background:%5;color:%1;border-radius:3px;padding:2px 4px;}"
          "QLabel#dealerPreviewSpace {background:%3;border-radius:4px;color:%1;}")
          .arg(ink.name(), fill.name(), light ? QStringLiteral("white") : fill.darker(120).name(),
               light ? ink.lighter(120).name() : ink.darker(108).name(),
               light ? fill.darker(108).name() : fill.lighter(135).name()));
      set_themed_style(*face, QStringLiteral("QFrame#dealerFace {border:1px solid %1;border-radius:7px;background:%2;}").arg(stroke,fill.name()));
    };
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->addWidget(content);
    auto* column = new QVBoxLayout(content);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(narrowScreen ? 2 : 3);
    auto* modelRow = new DealerModelRow(content);
    auto* check = modelRow->check;
    check->accent=color;
    check->setAccessibleName(model);
    card->choice = check;
    auto* countRow=new QWidget(card);
    auto* counts=new QHBoxLayout(countRow);
    counts->setContentsMargins(0,0,0,0);
    counts->setSpacing(3);
    auto* count=new QButtonGroup(countRow);
    auto* detail =
        new QLabel(provider_combo_->itemText(index) + " · " +
                   url.toDisplayString(QUrl::RemoveUserInfo | QUrl::RemoveQuery | QUrl::RemoveFragment));
    detail->setToolTip(detail->text());
    detail->setText(index >= 0 && account_provider(index) == openai::Provider::Seedream && model == QString::fromLatin1(openai::kSeedreamModel)
                        ? panel_text("Volcengine · Seedream 5.5", "豆包") : providerName);
    detail->setTextFormat(Qt::PlainText);
    detail->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    detail->setStyleSheet(QStringLiteral("QLabel {border-left:3px solid %1; padding-left:6px; font-weight:bold;}").arg(color.name()));
    auto providerFont=detail->font(); providerFont.setBold(true); detail->setFont(providerFont);

    const auto setting = QStringLiteral("imageServices/dispatchCounts/%1/%2/%3")
                             .arg(index)
                             .arg(operation)
                             .arg(model);
    const int initialCount=std::clamp(settings.value(setting,operation==RemoveTab ? 1 : image_count()).toInt(),1,openai::kMaxImagesPerRequest);
    for (int n=1;n<=openai::kMaxImagesPerRequest;++n) {
      auto* b=new QPushButton(QString::number(n),countRow);
      b->setObjectName(QStringLiteral("dealerCount%1").arg(n));
      b->setCheckable(true); b->setAutoDefault(false);
      b->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
      count->addButton(b,n); counts->addWidget(b); b->setChecked(n==initialCount);
    }
    check->setEnabled(valid);
    const auto cardId = account_path(index) + model;
    card->setProperty("dealerSeatId", cardId);
    detail->setObjectName("dealerDisplayName");
    if (detail->text() == QStringLiteral("自定义中转站") || detail->text() == QStringLiteral("自定义中转") ||
        detail->text().compare(QStringLiteral("relay"),Qt::CaseInsensitive) == 0)
      detail->setText(dealerJuniorLabel(QStringLiteral("relay")));
    detail->setProperty("originalTitle", detail->text());
    const auto aliasKey = QStringLiteral("imageServices/cardTitles/") + QString::fromLatin1(cardId.toUtf8().toHex());
    detail->setProperty("aliasKey", aliasKey);
    const auto alias = settings.value(aliasKey).toString().trimmed();
    if (!alias.isEmpty()) detail->setText(alias);
    const auto checkedSetting = QStringLiteral("imageServices/dealerChecking/") + cardId;
    const bool accountDefault = settings.value(account_path(index) + QStringLiteral("dealerDefault"), true).toBool();
    const bool preferredModel = index != 0 || model == model_combo_->currentData().toString();
    // Restore the user's whole checked-seat combination on reopen. A snapshot written by
    // a previous session covers every seat, so it wins over the fixed per-card default;
    // boards that predate the snapshot fall back to the legacy per-card value.
    const auto selectionKey = QStringLiteral("imageServices/dealerCheckedSeats");
    const bool hasSavedSelection = settings.contains(selectionKey);
    const auto savedSelection = settings.value(selectionKey).toStringList();
    const bool shouldCheck = hasSavedSelection ? savedSelection.contains(cardId)
        : settings.value(checkedSetting, accountDefault && preferredModel).toBool();
    check->setChecked(valid && shouldCheck);
    connect(check, &QCheckBox::clicked, card, [rows, checkedSetting, cardId](bool selected) {
      app_settings().setValue(checkedSetting, selected);
      // Persist the entire combination, not just the seat that was clicked, so a custom
      // set of models survives close/reopen instead of collapsing back to defaults.
      QStringList checked;
      for (const auto& row : *rows)
        if (row.check && row.check->isChecked())
          checked.append(row.card->property("dealerSeatId").toString());
      app_settings().setValue(QStringLiteral("imageServices/dealerCheckedSeats"), checked);
    });
    countRow->setEnabled(check->isChecked());
    highlight(check->isChecked());
    connect(check, &QCheckBox::toggled, card, highlight);
    connect(&ThemeManager::instance(), &ThemeManager::color_scheme_changed,card,[=]{highlight(check->isChecked());});
    if (!valid) check->setToolTip(index < 0 ? panel_text("Display only","仅展示") : tr("Configure the service and API key first."));
    connect(check, &QCheckBox::toggled, countRow, &QWidget::setEnabled);
    auto* identity = new QHBoxLayout;
    identity->addWidget(detail,1);
    auto* avatar = new QLabel(card);
    avatar->setObjectName("dealerModelPortrait");
    avatar->setAttribute(Qt::WA_TransparentForMouseEvents);
    avatar->setPixmap(model_portrait(portraitIdentity).pixmap(QSize(defaultCardWidth,defaultCardWidth)*.15,card->devicePixelRatioF()));
    identity->addWidget(avatar,0,Qt::AlignTop | Qt::AlignRight);
    column->addLayout(identity);
    auto* versions = modelRow->version;
    versions->setAutoDefault(false);
    versions->setEnabled(index >= 0);
    versions->setCursor(Qt::PointingHandCursor);
    const auto applyTone = [check,versions,tone] {
      const QColor accent = active_color_scheme()==ColorScheme::Light ? tone.night : tone.jewel;
      check->accent=accent;
      versions->accent=accent;
      check->update();
      versions->update();
    };
    applyTone();
    connect(&ThemeManager::instance(), &ThemeManager::color_scheme_changed,card,applyTone);
    versions->setObjectName("dealerVersion");
    versions->setProperty("dealerLock",true);
    const auto versionKey="imageServices/dealerVersion/"+cardId;
    QStringList choices=settings.value(account_path(index)+"imageModelChoices").toStringList();
    const auto route = openai::image_base(url.toString());
    choices = openai::qwen_models(route) + choices;
    choices.append(settings.value(account_path(index)+"extraModels").toStringList());
    choices.removeAll(QString());
    choices.removeDuplicates();
    if (route==openai::kArkPlan) choices=openai::ark_plan_models();
    if (route==openai::kArkBaseUrl)
      choices.removeIf([](const QString& id){return openai::ark_plan_models().contains(id);});
    if (index >= 0 && choices.isEmpty() && account_provider(index)==openai::Provider::OpenAI) choices=openai::image_model_choices();
    if (!choices.contains(model)) choices.prepend(model);
    if (index >= 0 && account_provider(index) == openai::Provider::Compatible) {
      const auto host = QUrl(endpoint(index)).host();
      const QString multi = QStringLiteral("grok-imagine/image-to-image");
      if ((host == "api.hiapi.sh" || host == "api.hiapi.ai") && !choices.contains(multi)) choices.append(multi);
    }
    const auto saved=openai::image_model(route,settings.value(versionKey,model).toString());
    versions->setText(choices.contains(saved)?saved:model);
    check->setAccessibleName(versions->text());
    versions->setToolTip(versions->text());
    versions->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    connect(versions,&QPushButton::clicked,card,[=]{
      QMenu menu(versions);
      for(const auto& candidate:choices) {
        auto* item=menu.addAction(candidate);
        item->setCheckable(true); item->setChecked(candidate==versions->text());
      }
      if (const auto* picked=menu.exec(versions->mapToGlobal(versions->rect().bottomLeft()))) {
        versions->setText(picked->text()); check->setAccessibleName(picked->text());
        versions->setToolTip(picked->text());versions->updateGeometry();
        app_settings().setValue(versionKey,picked->text());
      }
    });
    column->addWidget(modelRow);
    auto* placeholder=new QLabel(card);
    const auto idleText = [=] {
      if (placeholder->property("submitted").toBool()) return;
      placeholder->setText(sharedPrompt->toPlainText().trimmed().isEmpty()
          ? panel_text("Waiting for prompt","等待提示词")
          : check->isChecked() ? panel_text("Waiting to deal","等待发牌") : panel_text("Not selected","未选中"));
    };
    connect(sharedPrompt,&QPlainTextEdit::textChanged,placeholder,idleText);
    connect(check,&QCheckBox::toggled,placeholder,idleText);
    idleText();
    placeholder->setObjectName("dealerPreviewSpace");
    placeholder->setAlignment(Qt::AlignCenter);
    placeholder->setMinimumHeight(narrowScreen ? 18 : 26);
    placeholder->setMaximumHeight(qRound(cardHeight * .15));
    placeholder->setWordWrap(true);
    placeholder->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    column->addWidget(placeholder);
    auto* settingsPane = new QWidget(card);
    settingsPane->setObjectName("dealerModelSettings");
    auto* settingsColumn = new QVBoxLayout(settingsPane);
    settingsColumn->setContentsMargins(0,0,0,0);
    settingsColumn->setSpacing(3);
    column->addWidget(settingsPane);
    settingsColumn->addWidget(new QLabel(tr("Variations:"),card));
    settingsColumn->addWidget(countRow);
    auto* mainPreview = new DealerMainPreview(card);
    mainPreview->setObjectName("dealerMainPreview");
    mainPreview->setAccessibleName(tr("Preview result"));
    mainPreview->setCursor(Qt::PointingHandCursor);
    mainPreview->setAutoDefault(false);
    mainPreview->setMinimumHeight(45);
    mainPreview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    mainPreview->hide();

    auto* resultCaption = new QLabel(card);
    resultCaption->hide();
    auto* resultPosition = new QLabel(card);
    resultPosition->setObjectName("dealerResultPosition");
    resultPosition->hide();

    auto* tiles = new DealerResultList(card);
    tiles->setObjectName("dealerModelPreviews");
    tiles->setItemDelegate(new DealerPreviewDelegate(tiles));
    tiles->setViewMode(QListView::IconMode);
    tiles->setMovement(QListView::Static);
    tiles->setFlow(QListView::LeftToRight);
    tiles->setWrapping(false);
    tiles->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tiles->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tiles->setResizeMode(QListView::Adjust);
    tiles->setFrameShape(QFrame::NoFrame);
    tiles->setStyleSheet("QListWidget#dealerModelPreviews, QListWidget#dealerModelPreviews QWidget#qt_scrollarea_viewport {background:transparent;border:0;padding:0;margin:0;}");
    tiles->viewport()->setAutoFillBackground(false);
    const int thumbnailHeight = narrowScreen ? 32 : 37;
    tiles->setFixedHeight(thumbnailHeight);
    tiles->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    tiles->setSelectionMode(QAbstractItemView::ExtendedSelection);
    tiles->hide();
    auto* emptyStrip = new QWidget(card);
    emptyStrip->setFixedHeight(thumbnailHeight);
    emptyStrip->hide();

    auto* change = new QPushButton(tr("Back to model settings"), card);
    change->setObjectName("dealerCompactSettings");
    change->setCursor(Qt::PointingHandCursor);
    change->setAutoDefault(false);

    auto* spacer = new QWidget(card);
    const int actionWidth = (defaultCardWidth * 36 / 100) * 2;
    const auto setActionTitle = [actionWidth](QPushButton* button, const QString& label) {
      const int available = (actionWidth - 6) / 2 - 6;
      auto font = button->font();
      font.setPixelSize(12);
      font.setWeight(QFont::DemiBold);
      button->setText(QFontMetrics(font).elidedText(label, Qt::ElideRight, available));
      button->setAccessibleName(label);
      button->setToolTip(label);
    };
    setActionTitle(change, tr("Back to model settings"));
    const auto showResults = [=](bool show) {
      settingsPane->setVisible(!show);
      spacer->setVisible(!show);
      mainPreview->setVisible(show);
      resultCaption->setVisible(show);
      resultPosition->setVisible(show);
      tiles->setVisible(show && tiles->count() > 1);
      emptyStrip->setVisible(show && tiles->count() == 1);
      setActionTitle(change, show ? tr("Back to model settings") : tr("Show results"));
    };
    connect(change, &QPushButton::clicked, card, [=] { showResults(mainPreview->isHidden()); });
    connect(tiles, &QListWidget::currentItemChanged, mainPreview, [=](QListWidgetItem* item) {
      if (!item) return;
      mainPreview->setPreview(item->data(Qt::UserRole).value<QPixmap>());
      resultCaption->setText(tr("%1 returned").arg(tiles->count()));
      resultPosition->setText(QStringLiteral("%1 / %2").arg(tiles->row(item) + 1).arg(tiles->count()));
      tiles->viewport()->update();
    });
    connect(tiles->model(), &QAbstractItemModel::rowsInserted, card, [=] {
      placeholder->hide();
      showResults(true);
      tiles->fitResultColumns();
    });
    const auto previewResult = [=,this](QListWidgetItem* item) {
      if (!item) return;
      const auto image = item->data(Qt::UserRole + 1).value<QImage>();
      if (image.isNull()) return;
      QWidget* preview_parent = window_ ? static_cast<QWidget*>(window_.data()) : static_cast<QWidget*>(board);
      auto* popup = make_preview_popup(preview_parent, QStringLiteral("dealerResultPreview"));
      popup->setWindowTitle(item->text());
      auto* layout = new QVBoxLayout(popup);
      auto* view = new ZoomableImagePreview(popup);
      view->setObjectName("dealerResultImage");
      view->set_image(image);
      layout->addWidget(view, 1);
      auto* insert = new QPushButton(tr("Insert as layer"), popup);
      insert->setObjectName("dealerInsertPreview");
      insert->setAutoDefault(false);
      layout->addWidget(insert, 0, Qt::AlignHCenter);
      const int index = tiles->row(item);
      connect(insert, &QPushButton::clicked, popup, [this, tiles, index, popup] {
        for (const auto& lane : lanes_) {
          if (lane->previews != tiles || !lane->result_layer) continue;
          if (window_->display_dealer_result(lane->result_session, lane->result_layer, index, tiles->count(), {}, true))
            popup->accept();
          break;
        }
      });
      popup->resize(board->screen()->availableGeometry().size() * .75);
      popup->open();
      popup->activateWindow();
      view->setFocus(Qt::OtherFocusReason);
    };
    connect(tiles, &QListWidget::itemDoubleClicked, tiles, previewResult);
    connect(mainPreview, &QPushButton::clicked, card, [=] { previewResult(tiles->currentItem()); });
    auto* spacePreview = new QShortcut(QKeySequence(Qt::Key_Space), tiles);
    spacePreview->setContext(Qt::WidgetWithChildrenShortcut);
    connect(spacePreview, &QShortcut::activated, tiles, [=] {
      previewResult(tiles->currentItem());
    });
    auto* status=new QLabel(card);
    status->setObjectName("dealerResultStatus");
    status->setWordWrap(true); status->setTextFormat(Qt::PlainText);
    status->setText(index < 0 ? panel_text("Display only","仅展示") : valid ? tr("Ready") : tr("Configure the service and API key first."));
    auto* statusRow = new QHBoxLayout;
    statusRow->setSpacing(3);
    statusRow->addWidget(status, 1);
    auto* rank = new QLabel(card);
    rank->setObjectName("dealerResultRank");
    rank->setText(tr("Rank %1").arg(8));
    rank->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
    auto badgePolicy = rank->sizePolicy();
    badgePolicy.setRetainSizeWhenHidden(true);
    rank->setSizePolicy(badgePolicy);
    rank->hide();
    statusRow->addWidget(rank);
    column->addLayout(statusRow);
    auto* resultHeader = new QHBoxLayout;
    resultHeader->addWidget(resultCaption);
    resultHeader->addStretch();
    resultHeader->addWidget(resultPosition);
    column->addLayout(resultHeader);
    column->addWidget(mainPreview, 1);
    column->addWidget(tiles);
    column->addWidget(emptyStrip);
    auto* cancel = new QPushButton(tr("Cancel task"),card);
    cancel->setObjectName("dealerCancelTask");
    cancel->setAutoDefault(false);
    cancel->setCursor(Qt::PointingHandCursor);
    column->addWidget(cancel,0,Qt::AlignHCenter);
    auto* stopPreview = new QPushButton(QStringLiteral("×"), placeholder);
    stopPreview->setObjectName("dealerPreviewCancel");
    stopPreview->setAccessibleName(cancel->text());
    stopPreview->setToolTip(cancel->text());
    stopPreview->setFlat(true);
    stopPreview->setAutoDefault(false);
    stopPreview->setFixedSize(24,24);
    stopPreview->setCursor(Qt::PointingHandCursor);
    auto* previewActions = new QHBoxLayout(placeholder);
    previewActions->setContentsMargins(0,0,3,0);
    previewActions->addWidget(stopPreview,0,Qt::AlignRight | Qt::AlignVCenter);
    stopPreview->hide();
    connect(stopPreview,&QPushButton::clicked,cancel,&QPushButton::click);
    auto* retry = new QPushButton(tr("Submit again"),card);
    retry->setObjectName("dealerResubmit");
    setActionTitle(retry, tr("Submit again"));
    retry->setAutoDefault(false);
    retry->setProperty("dealerLock", true);
    retry->setCursor(Qt::PointingHandCursor);
    auto* actions = new QWidget(card);
    actions->setObjectName("dealerResultActions");
    auto* actionRow = new QHBoxLayout(actions);
    actionRow->setContentsMargins(0, 0, 0, 0);
    actionRow->setSpacing(6);
    actions->setFixedWidth(actionWidth);
    for (auto* button : {retry, change}) {
      button->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
      button->setFixedHeight(25);
      actionRow->addWidget(button, 1);
    }
    actions->hide();
    column->addWidget(spacer, 1);
    column->addWidget(actions, 0, Qt::AlignHCenter);
    const auto resetResults = [=] {
      tiles->clear();
      actions->hide();
      showResults(false);
    };
    cancel->hide();
    connect(cancel,&QPushButton::clicked,board,[this,cancel] {
      for (auto& lane : lanes_) if (lane->cancel_button==cancel) {
        cancel_lane(*lane);
        update_dispatch();
        break;
      }
    });

    card->watchCardSurface();
    card->setProperty("dealerConfigured",valid);
    card->setProperty("dealerArk",url.host()=="ark.cn-beijing.volces.com");
    card->setProperty("dealerLogo",model_portrait(portraitIdentity).pixmap(128,128));
    card->setProperty("dealerLabel",providerName);
    card->setArtwork(artworkIdentity);
    highlight(check->isChecked());
    rows->push_back({index,model,check,count,countRow,setting,tiles,resetResults,status,cancel,card});
  };
  const auto refreshCatalog = [=,this] {
    const auto settings = app_settings();
    const auto accounts = generation_accounts();
    QSet<QString> known;
    for (const auto& row : *rows) known.insert(row.card->property("dealerSeatId").toString());
    catalog->clear();
    const auto include = [&](int index, const QString& model) {
      if (model.trimmed().isEmpty()) return;
      const auto route = openai::image_base(accounts[index].endpoint.toString());
      if ((route==openai::kArkBaseUrl && openai::ark_plan_models().contains(model)) ||
          (route==openai::kArkPlan && !openai::ark_plan_models().contains(model))) return;
      static const QRegularExpression textOnly("(deepseek|claude|kimi|glm|mimo)", QRegularExpression::CaseInsensitiveOption);
      if (textOnly.match(model).hasMatch()) return;
      const auto id = account_path(index) + model;
      if (catalog->contains(id)) return;
      catalog->insert(id);
      if (!known.contains(id)) add(index, model, index < 0 ? nullptr : &accounts[index]);
    };
    for (int index=0; index<accounts.size(); ++index) {
      include(index, accounts[index].model);
      for (const auto& id : openai::qwen_models(accounts[index].endpoint.toString())) include(index,id);
      for (const auto& id : settings.value(accounts[index].id+"imageModelChoices").toStringList()) include(index,id);
      if (index == 0) for (const auto* model : kModelIds) include(index, QString::fromLatin1(model));
      if (index >= 3) for (const auto& extra : settings.value(accounts[index].id+"extraModels").toStringList()) include(index, extra);
    }

  };
  refreshCatalog();
  const auto refreshPreview = [=] {
    const auto originalBounds = selection->boundingRect();
    QPainterPath selectionPath;
    selectionPath.addRegion(*selection);
    selectionPath = selectionPath.simplified();
    expandControls->setVisible(operation != CreateTab && !selection->isEmpty());
    const auto canvasRect = frame->rect();
    const auto canvasSize = canvasRect.size();
    const auto edit = editArea();
    growHint->setText(expansion_label_text(originalBounds.size(), expand->checkedId()));
    const auto reference = operation == CreateTab ? edit : openai::surrounding_region(edit, canvasSize, scope->checkedId()-1);
    scopeHint->setText(tr("Reference: %1 × %2 px").arg(reference.width()).arg(reference.height()));
    QRect shown = edit.united(reference);
    const int margin = std::max(4, std::max(shown.width(),shown.height())/12);
    shown = shown.adjusted(-margin,-margin,margin,margin).intersected(canvasRect);
    if (shown.isEmpty() || frame->isNull()) return;
    const auto size = shown.size().scaled(source->size(), Qt::KeepAspectRatio).expandedTo({1,1});
    const auto dpr = source->devicePixelRatioF();
    QPixmap photo(size*dpr);
    photo.setDevicePixelRatio(dpr);
    photo.fill(theme().field_bg);
    QPainter painter(&photo);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRectF dest(QPointF(),size);
    painter.drawImage(dest,*frame,shown);
    const auto mapped = [&](QRect area) {
      return QRectF((area.x()-shown.x())*double(size.width())/shown.width(),
                    (area.y()-shown.y())*double(size.height())/shown.height(),
                    area.width()*double(size.width())/shown.width(),
                    area.height()*double(size.height())/shown.height()).intersected(dest.adjusted(1,1,-1,-1));
    };
    if (!selection->isEmpty() && operation != CreateTab) {
      painter.setPen(QPen(Qt::white,1));  // color-literal-ok: selection outline over reference artwork
      QTransform transform;
      transform.scale(double(size.width())/shown.width(), double(size.height())/shown.height());
      transform.translate(-shown.x(),-shown.y());
      painter.drawPath(transform.map(selectionPath));

      if (expand->checkedId() != 0) {
        painter.setPen(QPen(Qt::white,1.5,Qt::DotLine));  // color-literal-ok: expansion boundary over reference artwork
        painter.drawRect(mapped(edit));
      }
      if (reference != edit) {
        painter.setPen(QPen(theme().accent, 2, Qt::DashLine));
        painter.drawRect(mapped(reference));
      }
    }
    painter.end();
    source->setPixmap(photo);
    dimensions->setText(QStringLiteral("%1 × %2 px   ·   %3 MP").arg(edit.width()).arg(edit.height())
        .arg(double(edit.width())*edit.height()/1e6,0,'f',2));
    // Compose the zoom crop from the unscaled frame with the same boundaries, so the enlarged
    // view shows real pixels instead of the downscaled panel preview.
    *zoomImage = frame->copy(shown);
    if (!zoomImage->isNull()) {
      QPainter zoom(zoomImage.get());
      zoom.setRenderHint(QPainter::Antialiasing);
      const auto to_zoom = [shown](const QRect& area) {
        return QRect(area.x() - shown.x(), area.y() - shown.y(), area.width(), area.height());
      };
      const qreal line = std::max<qreal>(2.0, shown.width() / 320.0);
      if (!selection->isEmpty() && operation != CreateTab) {
        zoom.setPen(QPen(Qt::white, line));  // color-literal-ok: selection outline over reference artwork
        QTransform transform;
        transform.translate(-shown.x(), -shown.y());
        zoom.drawPath(transform.map(selectionPath));
        if (expand->checkedId() != 0) {
          zoom.setPen(QPen(Qt::white, line, Qt::DotLine));  // color-literal-ok: expansion boundary over reference artwork
          zoom.drawRect(to_zoom(edit));
        }
        if (reference != edit) {
          zoom.setPen(QPen(theme().accent, line, Qt::DashLine));
          zoom.drawRect(to_zoom(reference));
        }
      }
      zoom.end();
    }
  };
  connect(&ThemeManager::instance(), &ThemeManager::color_scheme_changed, source, refreshPreview);
  connect(scope,&QButtonGroup::idToggled,source,[refreshPreview](int,bool checked){if(checked)refreshPreview();});
  connect(expand,&QButtonGroup::idToggled,source,[refreshPreview](int,bool checked){if(checked)refreshPreview();});
  // The board outlives document switches. Rebind only after obtaining a usable frame.
  connect(refreshSelection, &QToolButton::clicked, board, [=, this] {
    if (busy()) return;
    const auto session = window_->openai_target_session_id();
    if (session < 0) {
      QMessageBox::information(board, board->windowTitle(), tr("Open a document first."));
      return;
    }
    auto nextFrame = window_->dealer_canvas_frame();
    QString error;
    if (nextFrame.isNull()) nextFrame = window_->openai_reference_from_visible_image(&error);
    if (nextFrame.isNull()) {
      QMessageBox::warning(board, board->windowTitle(), error.isEmpty()
          ? panel_text("Unable to read the current image.", "无法读取当前画面。") : error);
      return;
    }
    *selection = window_->openai_selection_snapshot().selection;
    *frame = std::move(nextFrame);
    board->setProperty("dealerSession", qlonglong(session));
    refreshPreview();
  });
  auto syncMasks = [=,this](int step) {
    if (operation==CreateTab || busy() || !window_->openai_can_place_selection()) return;
    dealer_history_.removeIf([this](auto it){return !window_->openai_session_exists(it.key());});
    const auto owner=window_->openai_target_session_id();
    if (owner<0) {historyRow->setEnabled(false);position->clear();return;}
    const auto size=window_->openai_canvas_size();
    auto& h=dealer_history_[owner];
    if (h.size!=size) {h=DealerHistory{};h.size=size;}
    auto mask=window_->openai_selection_snapshot();
    if (!mask.selection.isEmpty()) {
      auto found=std::find_if(h.masks.cbegin(),h.masks.cend(),[&](const SelectionSnapshot& other){
        return other.selection==mask.selection && other.mask_bounds==mask.mask_bounds && other.mask_alpha==mask.mask_alpha;
      });
      if (found==h.masks.cend()) {
        if(h.masks.size()==12) h.masks.removeFirst();
        h.masks.append(mask);
        h.index=int(h.masks.size())-1;
      } else h.index=int(found-h.masks.cbegin());
    }
    const int count=int(h.masks.size());
    if (step && count) {
      h.index=(h.index+step+count)%count;
      window_->recall_openai_selection(owner,h.masks.at(h.index));
      refreshSelection->click();
    }
    historyRow->setEnabled(count>1 || (count && mask.selection.isEmpty()));
    position->setText(QStringLiteral("%1 / %2").arg(h.index+1).arg(count));
  };
  connect(previousMask,&QToolButton::clicked,board,[syncMasks]{syncMasks(-1);});
  connect(nextMask,&QToolButton::clicked,board,[syncMasks]{syncMasks(1);});
  syncMasks(0);
  auto* selectionTimer = new QTimer(board);
  connect(selectionTimer, &QTimer::timeout, board, [=,this] {
    if (!board->isVisible() || operation == CreateTab || !window_->openai_can_place_selection()) return;
    syncMasks(0);
    const auto owner=window_->openai_target_session_id();
    if(owner<0) return;
    auto next = window_->openai_selection_snapshot().selection;
    if (owner == boardSession() && next == *selection) return;
    if(owner!=boardSession()){refreshSelection->click();return;}
    auto nextFrame = window_->dealer_canvas_frame();
    if (nextFrame.isNull()) return;  // Retry after the canvas finishes repainting.
    *selection = std::move(next);
    *frame = std::move(nextFrame);
    refreshPreview();
  });
  selectionTimer->start(100);
  refreshPreview();
  auto* more=new QPushButton(surface);
  auto seats = std::make_shared<QList<DealerModelCard*>>();
  const auto enroll = [seats](DealerModelCard* card) {
    if (seats->size() < maxModels && !seats->contains(card)) seats->append(card);
  };
  // Restore a stale seat only through the current model of the same account.
  const auto primaryCard = [=,this](const QString& id) -> DealerModelCard* {
    for (const auto& account : generation_accounts()) {
      if (!id.startsWith(account.id)) continue;
      const auto canonical = account.id + account.model;
      for (const auto& row : *rows)
        if (row.card->property("dealerSeatId").toString()==canonical && catalog->contains(canonical)) return row.card;
    }
    return nullptr;
  };
  const auto savedSeats = settings.value("imageServices/dealerSeatOrder").toStringList();
  for (const auto& id : savedSeats) {
    const auto it = std::ranges::find_if(*rows, [&](const Row& row) { return row.card->property("dealerSeatId").toString() == id; });
    if (it != rows->end()) enroll(it->card);
    else if (auto* replacement = primaryCard(id)) enroll(replacement);
  }
  for (const auto* brandId : {"openai", "seed", "gemini", "grok", "qwen", "minimax", "hunyuan", "flux"}) {
    const auto it = std::ranges::find_if(*rows, [&](const Row& row) {
      const auto brand = model_brand(row.model + QLatin1Char(' ') + provider_combo_->itemText(row.provider));
      return brand.id && QLatin1String(brand.id) == QLatin1String(brandId);
    });
    if (it != rows->end()) enroll(it->card);
  }
  const auto saveSeats = [seats] {
    QStringList ids;
    for (const auto* card : *seats) ids.append(card->property("dealerSeatId").toString());
    app_settings().setValue("imageServices/dealerSeatOrder", ids);
  };
  const auto arrangeDeck = [=] {
    const int limit = seatCount->currentData().toInt();
    const int modelsPerRow = columns();
    const Qt::Alignment seatAlignment = limit == 4 ? Qt::AlignVCenter : limit < 4 ? Qt::AlignTop : Qt::Alignment{};
    deck->removeWidget(sampleFrame);
    deck->addWidget(sampleFrame, 0, 0, limit > 4 ? 2 : 1, 1);
    for (const auto& row : *rows) {
      deck->removeWidget(row.card);
      const auto position = seats->indexOf(row.card);
      if (position < 0 || position >= limit) row.card->hide();
    }
    int index = 0;
    for (auto* card : *seats) {
      if (index >= limit) break;
      deck->addWidget(card, index / modelsPerRow, 1 + index % modelsPerRow, seatAlignment);
      // Show after seating: reparenting a widget during layout insertion hides it.
      card->show();
      ++index;
    }
    deck->removeWidget(more);
    const bool canAdd = index < limit && std::ranges::any_of(*rows, [&](const Row& row) {
      return !seats->contains(row.card) && catalog->contains(row.card->property("dealerSeatId").toString());
    });
    more->setVisible(canAdd);
    addModel->setEnabled(canAdd);
    if (canAdd) deck->addWidget(more, index / modelsPerRow, 1 + index % modelsPerRow, seatAlignment);
  };

  more->setObjectName("dealerAddModel");
  more->setAccessibleName(tr("Add model"));
  more->setCursor(Qt::PointingHandCursor);
  more->setAutoDefault(false);
  more->setFixedSize(defaultCardWidth,cardHeight);
  auto* addLayout=new QVBoxLayout(more);
  addLayout->setContentsMargins(3,6,3,6);
  addLayout->addStretch();
  auto* plus=new QLabel(more);
  QPixmap plusMark(72,72);
  plusMark.setDevicePixelRatio(2);
  plusMark.fill(Qt::transparent);
  {
    QPainter painter(&plusMark);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(theme().text_primary,2.6,Qt::SolidLine,Qt::RoundCap));
    painter.drawLine(QPointF(5,18),QPointF(31,18));
    painter.drawLine(QPointF(18,5),QPointF(18,31));
  }
  plus->setPixmap(plusMark);
  auto* addCaption=new QLabel(tr("Add model"),more);
  addCaption->setWordWrap(true);
  for (auto* label:{plus,addCaption}) {
    label->setAlignment(Qt::AlignCenter);
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
    addLayout->addWidget(label);
  }
  addLayout->addStretch();
  set_themed_style(*more,QStringLiteral("QPushButton {border:1px dashed @field_border; border-radius:8px; background:@field_bg_large;} QPushButton:hover {border-color:@accent;background:@button_hover_bg;} QLabel {background:transparent;border:0;}"));
  const auto chooseModel = [=, this](DealerModelCard* previous, const QPoint& at) {
    if (busy()) return;
    emit account_catalog_changed();
    QMenu menu(board);
    QMenu* replacements=&menu;
    if (previous) {
      replacements=menu.addMenu(panel_text("Replace model…","替换模型…"));
      replacements->setObjectName("dealerReplaceModel");
      auto* artwork = menu.addMenu(dealer_card_text(QT_TRANSLATE_NOOP("DealerCards", "Replace card face"), "替换卡面"));
      artwork->setObjectName("dealerReplaceCardFace");
      artwork->setToolTipsVisible(true);
      // Read installed packs only if this submenu is opened, not on every right-click.
      artwork->addAction(dealer_card_title())->setEnabled(false);
      connect(artwork, &QMenu::aboutToShow, artwork, [previous, artwork] {
        artwork->clear();
        previous->populateCardFaceMenu(*artwork);
      });
      auto* rename = menu.addAction(panel_text("Rename card…", "重命名…"));
      rename->setObjectName("dealerRenameCard");
      connect(rename, &QAction::triggered, previous, [previous] {
        auto* label = previous->findChild<QLabel*>("dealerDisplayName");
        if (!label) return;
        QInputDialog editor(previous);
        editor.setWindowTitle(panel_text("Rename card", "重命名卡牌"));
        editor.setLabelText(panel_text("Display name (clear to reset)", "显示名称（留空恢复默认）"));
        editor.setTextValue(label->text());
        if (auto* field = editor.findChild<QLineEdit*>()) field->setMaxLength(32);
        if (editor.exec() != QDialog::Accepted) return;
        const auto value = editor.textValue().trimmed();
        const auto key = label->property("aliasKey").toString();
        if (value.isEmpty()) app_settings().remove(key);
        else app_settings().setValue(key, value);
        label->setText(value.isEmpty() ? label->property("originalTitle").toString() : value);
      });
      menu.addSeparator();
      auto* remove = menu.addAction(panel_text("Remove card", "移除卡牌"));
      remove->setEnabled(seatCount->currentIndex() > 0);
      connect(remove, &QAction::triggered, board, [=] {
        if (!seats->removeOne(previous)) return;
        previous->choice->setChecked(false);
        seats->append(previous);
        saveSeats();
        seatCount->setCurrentIndex(seatCount->currentIndex() - 1);
      });
    }
    const int limit = seatCount->currentData().toInt();
    for (const auto& row : *rows) {
      if (row.card == previous || !catalog->contains(row.card->property("dealerSeatId").toString())) continue;
      const int position = seats->indexOf(row.card);
      if (!previous && position >= 0) continue;
      auto caption = row.check->accessibleName();
      if (row.provider >= 0)
        caption = provider_combo_->itemText(row.provider) + QStringLiteral(" · ") + caption;
      if (position >= 0 && position < limit)
        caption += panel_text(" (swap seat %1)", "（交换第 %1 席）").arg(position + 1);
      auto* action = replacements->addAction(caption);
      action->setData(row.card->property("dealerSeatId"));
      auto* card = row.card;
      connect(action, &QAction::triggered, board, [=,this] {
        if (previous) {
          const auto index = seats->indexOf(previous);
          if (index < 0) return;
          // The saved order includes seats hidden by a smaller layout.
          const auto other = seats->indexOf(card);
          if (other < 0 || other >= seatCount->currentData().toInt())
            previous->choice->setChecked(false);
          if (other >= 0) seats->swapItemsAt(index, other);
          else (*seats)[index] = card;
        } else {
          enroll(card);
        }
        saveSeats();
        emit account_catalog_changed();
      });
    }
    if (!menu.actions().isEmpty()) menu.exec(at);
  };
  const auto connectCard = [=,this](DealerModelCard* card) {
    card->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(card, &QWidget::customContextMenuRequested, board, [=](QPoint at) {
      chooseModel(card, card->mapToGlobal(at));
    });
    card->moveSeat = [=, this](DealerModelCard* sourceCard) {
      if (busy()) return;
      const auto sourceIndex = seats->indexOf(sourceCard);
      const auto targetIndex = seats->indexOf(card);
      if (sourceIndex < 0 || targetIndex < 0) return;
      seats->move(sourceIndex, targetIndex);
      arrangeDeck();
      saveSeats();
    };
  };
  connect(more, &QPushButton::clicked, board, [=] {
    chooseModel(nullptr, more->mapToGlobal(more->rect().center()));
  });
  connect(addModel, &QPushButton::clicked, board, [=] {
    chooseModel(nullptr, addModel->mapToGlobal(addModel->rect().bottomLeft()));
  });
  arrangeDeck();
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Close);
  auto* footer=new QHBoxLayout;
  buttons->setStyleSheet("QPushButton {font-size:15px;}");
  buttons->setCenterButtons(true);
  footer->addWidget(buttons);layout->addLayout(footer);
  auto* cancelAll = buttons->addButton(tr("Cancel all"),QDialogButtonBox::ActionRole);
  cancelAll->setObjectName("dealerCancelAll");
  cancelAll->setAutoDefault(false);
  cancelAll->setCursor(Qt::PointingHandCursor);
  cancelAll->hide();
  connect(cancelAll,&QPushButton::clicked,board,[this] { if (dispatching_) cancel_request(); });
  auto* submit=buttons->button(QDialogButtonBox::Ok);
  submit->setObjectName("dealerSubmit");
  submit->setMinimumWidth(std::max(106,submit->fontMetrics().height()*6));
  auto* insert = buttons->addButton(panel_text("Insert selected as layers","将所选结果插入图层"),QDialogButtonBox::ActionRole);
  insert->setObjectName("dealerInsertResults");
  insert->setVisible(false);
  const auto resultLists = std::make_shared<QList<QPointer<QListWidget>>>();
  const auto updateInsert = [resultLists,insert] {
    int count = 0;
    for (const auto& list : *resultLists) if (list) count += list->selectedItems().size();
    insert->setVisible(count > 0);
    insert->setText(panel_text("Insert %1 as layers","插入 %1 个结果为图层").arg(count));
  };
  connect(insert,&QPushButton::clicked,board,[this] {
    for (const auto& lane : lanes_) {
      if (!lane->result_layer) continue;
      for (int i=0;i<lane->previews->count();++i) {
        auto* tile = lane->previews->item(i);
        if (tile->isSelected() && window_->display_dealer_result(lane->result_session,lane->result_layer,i,lane->previews->count(),{},true))
          tile->setSelected(false);
      }
    }
  });
  connect(config,&QPushButton::clicked,board,[this, board] {
    if (!busy() && window_) window_->open_image_generation_accounts(board);
  });
  scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  scroll->setSizeAdjustPolicy(QAbstractScrollArea::AdjustIgnored);
  scroll->setMinimumHeight(std::min(170, cardHeight));

  const int frameWidth = layout->contentsMargins().left() + layout->contentsMargins().right() +
      scroll->style()->pixelMetric(QStyle::PM_ScrollBarExtent);
  const int minSourceWidth = std::max(sourceWidth, selectionHeader->sizeHint().width() +
      sample->contentsMargins().left() + sample->contentsMargins().right() + 2 * sampleFrame->frameWidth());
  const auto seatGap = [=] { return seatCount->currentData().toInt() == 4 ? 4 : cardGap; };
  scroll->widthChanged = [=](int viewportWidth) {
    const int width = std::clamp(viewportWidth - columns() * (defaultCardWidth + seatGap()),
                                 minSourceWidth, std::max(360, minSourceWidth));
    if (sampleFrame->width() == width) return;
    sampleFrame->setFixedWidth(width);
    source->setFixedSize(width - 18, std::clamp((width - 18) * 4 / 5, 88, 200));
    QTimer::singleShot(0, board, refreshPreview);
  };
  const auto fitWidth = [=] {
    deck->setHorizontalSpacing(seatGap());
    board->setMinimumWidth(std::min(availableWidth, minSourceWidth + columns() * (defaultCardWidth + seatGap()) + frameWidth));
    board->resize(std::min(availableWidth, minSourceWidth + columns() * (defaultCardWidth + seatGap()) + frameWidth), board->height());
  };
  fitWidth();
  buttons->button(QDialogButtonBox::Ok)->setText(tr("Deal"));
  buttons->button(QDialogButtonBox::Ok)->setDefault(true);
  const auto ready = [=,this] {
    if (busy()) return;
    submit->setEnabled(std::ranges::any_of(*rows, [](const Row& row) {
      return !row.card->isHidden() && row.check->isEnabled() && row.check->isChecked();
    }));
  };
  const auto rememberPosition = [board] { app_settings().setValue("studio/dealerPosition", board->pos()); };
  connect(board,&QDialog::finished,board,rememberPosition);
  connect(buttons,&QDialogButtonBox::rejected,board,[board,rememberPosition] { rememberPosition(); board->hide(); });
  const auto deal = [=,this](QWidget* only){
    if (busy()) return;
    if (boardSession() != window_->openai_target_session_id()) {
      QMessageBox::information(board, board->windowTitle(), panel_text(
          "The active document changed. Refresh the selection before dealing.",
          "当前文档已切换，请先点击「刷新选区」再发牌。"));
      return;
    }
    if (operation != CreateTab && window_->openai_selection_snapshot().selection != *selection) {
      refreshSelection->click();
      hint->setText(panel_text("Selection changed. Review the preview and deal again.",
                               "选区已变化，请核对预览后重新发牌。"));
      return;
    }
    if (operation!=mode_tabs_->currentIndex()) {
      board->close();
      return;
    }
    if (operation != CreateTab && reference_count() >= openai::kMaxReferenceImages) {
      hint->setText(tr("OpenAI takes at most %1 reference images.").arg(openai::kMaxReferenceImages - 1));
      return;
    }
    composer->setPlainText(sharedPrompt->toPlainText());
    QList<QWidget*> recipients;
    bool uncertain = false;
    for (const auto& r : *rows) {
      if ((only && r.card!=only) || r.card->isHidden() || (!only && !r.check->isChecked()) || !canSubmit(r.provider)) continue;
      if (std::any_of(lanes_.begin(), lanes_.end(), [&](const auto& lane) {
            return lane->previews == r.tiles && lane->client.payment_uncertain();
          })) {
        uncertain = true;
      }
      recipients.append(r.card);
    }
    if (uncertain) {
      if (only) {
        QMessageBox::information(board, board->windowTitle(), panel_text(
            "This edit may already be billed. Check usage before starting a new generation.",
            "这次编辑可能已计费，已阻止快速重试。请先核对用量，再决定是否重新发牌。"));
        return;
      }
      if (QMessageBox::warning(board, board->windowTitle(), panel_text(
              "The previous OpenAI edit may already be billed. Submit a new paid request?",
              "上次 OpenAI 请求可能已计费。确认重新付费发牌吗？"),
              QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) return;
    }
    for (const auto& r : *rows) {
      if (!recipients.contains(r.card)) continue;
      std::erase_if(lanes_,[&](const auto& lane){return lane->previews==r.tiles;});
      r.resetResults();
    }
    if (recipients.isEmpty()) return;
    board->setProperty("dealerNextRank", !only && recipients.size() > 1 ? 1 : 0);
    for (const auto& r : *rows) {
      if (!only || recipients.contains(r.card)) r.card->findChild<QLabel*>("dealerResultRank")->hide();
      if (!providerKey(r.provider).isEmpty()) r.check->setProperty("dealerLock", r.check->isEnabled());
      if (!recipients.contains(r.card)) continue;
      auto lane=std::make_unique<DispatchLane>();
      lane->client.set_provider(account_provider(r.provider));
      lane->client.set_base_url(endpoint(r.provider)); lane->client.set_api_key(providerKey(r.provider));
      lane->expansion = expand->checkedId();
      lane->model=openai::image_model(endpoint(r.provider).toString(),r.check->accessibleName()); lane->count=r.count->checkedId(); lane->scope=scope->checkedId()-1;
      lane->previews=r.tiles; lane->progress=r.status; lane->cancel_button=r.cancel;
      lane->preview_cancel=r.card->findChild<QPushButton*>("dealerPreviewCancel");
      lane->status=tr("Preparing the request...");
      r.countRow->setProperty("dealerLock",true);
      auto* pending = r.card->findChild<QLabel*>("dealerPreviewSpace");
      pending->setProperty("submitted",true); pending->setText(tr("Waiting for results…")); pending->show();

      app_settings().setValue(r.setting,lane->count);
      lanes_.push_back(std::move(lane));
    }
    if (lanes_.empty()) return;
    for (auto* field:board->findChildren<QWidget*>()) if(field->property("dealerLock").toBool()) field->setEnabled(false);
    board->setObjectName("dealerResults");
    submit->setText(tr("Waiting for results…"));submit->setEnabled(false);
    surface->updateGeometry();
    fit_dealer_board(board);
    task_timer_.invalidate(); task_sent_=false;
    set_busy(true,tr("Poker Dealer")); dispatching_=true;
    animate_deal(board, submit, recipients);
    for (auto& lane:lanes_) {
      if (lane->finished) continue;
      latest_status_.clear(); start_request(lane.get());
      if (!lane->client.busy() && !lane->finished) { lane->status=latest_status_;lane->finished=true; }
    }
    update_dispatch();
  };
  connect(submit,&QPushButton::clicked,board,[deal]{deal(nullptr);});
  const auto connectRow = [=](const Row& row) {
    auto* card = row.card;
    connectCard(card);
    connect(row.check, &QCheckBox::toggled, board, ready);
    resultLists->append(QPointer<QListWidget>(row.tiles));
    connect(row.tiles, &QListWidget::itemSelectionChanged, insert, updateInsert);
    connect(card->findChild<QPushButton*>("dealerResubmit"), &QPushButton::clicked, board, [deal,card] { deal(card); });
  };
  for (const auto& row : *rows) connectRow(row);
  ready();
  const auto refreshRows = [=,this] {
    if (busy()) return;
    const auto oldCount = rows->size();
    refreshCatalog();
    for (auto i=oldCount; i<rows->size(); ++i) connectRow((*rows)[i]);
    for (auto& seat : *seats) {
      const auto id = seat->property("dealerSeatId").toString();
      if (catalog->contains(id)) continue;
      auto* replacement = primaryCard(id);
      if (replacement && !seats->contains(replacement)) {
        seat->choice->setChecked(false);
        seat = replacement;
      }
    }
    seats->removeIf([&](auto* seat){return !catalog->contains(seat->property("dealerSeatId").toString());});
    for (const auto& row : *rows) {
      const bool available = canSubmit(row.provider);
      if(row.card->property("dealerConfigured").toBool()!=available){
        row.card->setProperty("dealerConfigured",available);
        row.card->refreshArtwork();
      }
      const auto unavailable = row.provider < 0 ? panel_text("Display only","仅展示") : tr("Configure the service and API key first.");
      row.check->setEnabled(available);
      row.check->setToolTip(available ? QString{} : unavailable);
      if (!row.card->findChild<QLabel*>("dealerPreviewSpace")->property("submitted").toBool())
        row.status->setText(available ? tr("Ready") : unavailable);
    }
    arrangeDeck();
    ready();
  };
  connect(this, &OpenAiImagesDialog::account_catalog_changed, board, refreshRows);
  connect(mode_tabs_, &QTabWidget::currentChanged, board, [=](int tab) {
    if (tab == operation) refreshRows();
  });
  auto* timer=new QTimer(board);
  connect(timer,&QTimer::timeout,board,[this]{
    if (!dispatching_) return;
    for (auto& lane:lanes_) if (!lane->finished && lane->elapsed.isValid()) {
      const auto size=lane->request_size;
      lane->progress->setText(submission_status(lane->client,tr("Waiting for results…")+QStringLiteral("  %1 s\n%2")
          .arg(lane->elapsed.elapsed()/1000).arg(openai::size_parameter(size))));
    }
  });
  timer->start(500);
  fit_dealer_board(board);
  // Keep the deck stable. Only the composer can consume spare screen height.
  auto* promptFit = new QTimer(board);
  promptFit->setSingleShot(true);
  const auto fitPrompt = [=] {
    const int base = board->property("dealerBaseHeight").toInt();
    const int normal = board->property("dealerPromptHeight").toInt();
    const int line = sharedPrompt->fontMetrics().lineSpacing();
    const int lines = std::clamp(qCeil(sharedPrompt->document()->documentLayout()->documentSize().height()), 1, 50);
    const int padding = 2 * sharedPrompt->frameWidth() + qCeil(2 * sharedPrompt->document()->documentMargin()) + 3;
    const int extra = std::clamp(lines * line + padding - normal, 0, std::min(4 * line, availableHeight - base));
    sharedPrompt->setMinimumHeight(normal + extra);
    board->setFixedHeight(base + extra);
    if (board->isVisible() && board->y() + board->height() > room.bottom() - 10)
      board->move(board->x(), std::max(room.top()+24, room.bottom()-board->height()-10));
  };
  connect(promptFit, &QTimer::timeout, board, fitPrompt);
  connect(sharedPrompt->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged,
          board, [promptFit] { promptFit->start(0); });
  const auto fitHeight = [=] {
    if (board->isVisible()) scroll->widthChanged(scroll->stableDeckWidth());
    deck->activate();
    const int normal = std::max(composerHeight, referenceBox->minimumSizeHint().height());
    sharedPrompt->setMinimumHeight(normal);
    const int horizontalBar = deck->minimumSize().width() > scroll->stableDeckWidth()
        ? scroll->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, scroll) : 0;
    const int preferredDeck = std::max({deck->sizeHint().height(), deck->minimumSize().height(),
                                        sample->totalHeightForWidth(sampleFrame->width())}) + 4 + horizontalBar;
    scroll->setFixedHeight(preferredDeck);
    // Flush cached child sizes when the tray or a long prompt shrinks.
    layout->invalidate();
    layout->activate();
    int height = layout->minimumSize().height();
    if (auto* receipt = board->findChild<QLabel*>("dealerGroupReceipt"); receipt && !receipt->isHidden()) {
      const int width = board->width() - layout->contentsMargins().left() - layout->contentsMargins().right();
      height += std::max(0, receipt->heightForWidth(width) - receipt->minimumSizeHint().height());
    }
    scroll->setFixedHeight(std::max(1, preferredDeck - std::max(0, height - availableHeight)));
    board->setProperty("dealerBaseHeight", std::min(availableHeight, height));
    board->setProperty("dealerPromptHeight", normal);
    fitPrompt();
    if (board->isVisible())
      board->move(std::clamp(board->x(), room.left(), std::max(room.left(), room.right()-board->width()+1)), board->y());
  };
  const auto fitSeats = [=] {
    fitWidth();
    fitHeight();
  };
  fitSeats();
  connect(seatCount, &QComboBox::currentIndexChanged, board, [=] {
    app_settings().setValue("imageServices/dealerSeatCount", seatCount->currentData());
    arrangeDeck();
    fitSeats();
    ready();
    refreshPreview();
  });
  connect(this, &OpenAiImagesDialog::dealer_panel_selection_requested, board, [=,this] {
    if (busy() || board != dispatch_results_ || !board->isVisible()) return;
    const auto accounts = generation_accounts();
    QList<DealerModelCard*> requested;
    for (auto* button : account_checks_->buttons()) {
      if (button->isHidden() || !button->isChecked()) continue;
      const int index = account_checks_->id(button);
      if (index < 0 || index >= accounts.size()) continue;
      for (const auto& row : *rows) {
        if (row.provider == index && row.model == accounts[index].model) {
          requested.append(row.card);
          break;
        }
      }
    }
    if (requested.isEmpty()) return;
    const int limit = std::max(seatCount->currentData().toInt(), int(requested.size()));
    // Keep existing seats in place, swapping in missing models from the far end.
    for (auto* card : requested) {
      int pos = seats->indexOf(card);
      if (pos >= 0 && pos < limit) continue;
      if (seats->size() < limit) seats->append(card);
      else {
        int slot = limit - 1;
        while (slot >= 0 && requested.contains(seats->at(slot))) --slot;
        if (slot < 0) break;
        if (pos >= 0) seats->swapItemsAt(slot, pos);
        else (*seats)[slot] = card;
      }
    }
    seatCount->setCurrentIndex(seatCount->findData(limit));
    arrangeDeck();
    for (const auto& row : *rows) {
      const bool selected = requested.contains(row.card);
      if (selected) {
        auto* version = row.card->findChild<QPushButton*>("dealerVersion");
        version->setText(row.model);
        version->setToolTip(row.model);
        row.check->setAccessibleName(row.model);
      }
      row.check->setChecked(selected && row.check->isEnabled());
      if (!row.card->isHidden()) row.card->applyPanelFace(selected);
    }
    scroll->ensureWidgetVisible(requested.first(), 0, 0);
    ready();
  });
  auto* refit = new QTimer(board);
  refit->setObjectName("dealerHeightRefit");
  refit->setSingleShot(true);
  connect(refit, &QTimer::timeout, board, fitHeight);
  connect(&ThemeManager::instance(), &ThemeManager::color_scheme_changed, board, [refit] { refit->start(0); });
  const auto placement = settings.value("studio/popupPosition","remember").toString();
  QPoint pos = window_->frameGeometry().center() - QPoint(board->width()/2, board->height()/2);
  if (placement == QStringLiteral("center")) {
    pos = room.center() - QPoint(board->width()/2, board->height()/2);
  } else if (placement == QStringLiteral("anchor")) {
    if (auto* anchor = window_->findChild<QWidget*>("studioPokerDealer")) {
      pos = anchor->mapToGlobal(QPoint(anchor->width() - board->width(), anchor->height() + 4));
    }
  } else if (settings.contains("studio/dealerPosition")) {
    pos = settings.value("studio/dealerPosition").toPoint();
  }
  board->move(std::clamp(pos.x(),room.left(),std::max(room.left(),room.right()-board->width())),
              std::clamp(pos.y(),room.top()+24,std::max(room.top()+24,room.bottom()-board->height()-24)));
  board->show();
  QTimer::singleShot(0, board, fitSeats);
  for (const auto& row : *rows)
    if (seats->contains(row.card)) row.card->demonstrateFace(row.check->isChecked());
}

void OpenAiImagesDialog::generate() {
  if (busy()) return;
  int checked=0;
  for (auto* button:account_checks_->buttons()) checked+=!button->isHidden() && button->isChecked();
  if (!checked) { show_status(panel_text("Choose an account first.","请先勾选一个账户。"),true); return; }
  if (checked>1) {
    if (mode_tabs_->currentIndex()==CreateTab || mode_tabs_->currentIndex()==EditTab || mode_tabs_->currentIndex()==RemoveTab) {
      if (checked > 8) {
        show_status(panel_text("Choose up to 8 accounts.", "最多可勾选 8 个账户。"), true);
        return;
      }
      dispatch_models();
      if (mode_tabs_->currentIndex() == EditTab) emit dealer_panel_selection_requested();
    }
    else show_status(panel_text("Choose one account for this operation.","这项操作请勾选一个账户。"),true);
    return;
  }
  for (auto* button : account_checks_->buttons()) {
    if (!button->isHidden() && button->isChecked() && account_checks_->id(button) != active_account_) {
      QScopedValueRollback guard(selecting_from_strip_,true);
      provider_combo_->setCurrentIndex(account_checks_->id(button));
    }
  }
  dispatch_status_->hide();
  task_returned_ = {};
  task_model_.clear();
  task_cost_.clear();
  task_cost_low_=task_cost_high_=-1;task_estimated_=false;
  task_provider_ = client_->provider();
  task_quality_.clear();
  task_dimensions_.clear();
  task_operation_ = mode_tabs_->currentIndex();
  task_requested_ = task_operation_ == DescribeTab ? 1 : image_count();
  task_timer_.start();
  // Release the previous request's live blend state. Embedded results belong to the document.
  clear_results();
  // Feedback at the click, painted now: capturing the document and preparing the images take a
  // moment before the request goes out (Seth, 2026-11-07).
  generate_button_->setText(busy_button_text());
  spinner_angle_ = 0;
  advance_spinner();
  show_status(tr("Preparing the request..."));
  generate_button_->repaint();
  status_label_->repaint();
  start_request();
  if (client_->countdown_seconds()) show_status(submission_status(*client_,{}));
  if (!client_->busy()) {
    task_timer_.invalidate();
    set_busy(false);  // stopped before sending (no selection, no key): the button as it was
  }
}

QString OpenAiImagesDialog::busy_button_text() const {
  switch (mode_tabs_->currentIndex()) {
    case EditTab:
      return tr("Editing...");
    case RemoveTab:
      return tr("Removing...");
    case ExpandTab:
      return tr("Expanding...");
    case AnimateTab:
      return tr("Building animation...");
    case DescribeTab:
      return tr("Describing...");
    default:
      return tr("Creating...");
  }
}

void OpenAiImagesDialog::start_request(DispatchLane* lane) {
  if (mode_tabs_->currentIndex() == ExpandTab) {
    generate_expand();
    return;
  }
  if (mode_tabs_->currentIndex() == AnimateTab) {
    generate_animation();
    return;
  }
  if (mode_tabs_->currentIndex() == DescribeTab) {
    generate_description();
    return;
  }
  if (mode_tabs_->currentIndex() == EditTab || mode_tabs_->currentIndex() == RemoveTab) {
    generate_masked(mode_tabs_->currentIndex() == RemoveTab,lane);
    return;
  }
  if (prompt_edit_->toPlainText().trimmed().isEmpty()) {
    show_status(tr("Type a prompt first."), true);
    prompt_edit_->setFocus();
    return;
  }
  if (!lane && take_api_key().isEmpty()) {
    return;
  }
  if (!lane) save_settings();
  bool fit_to_canvas = false;
  auto request = build_request(&fit_to_canvas);
  if(lane) { request.model=lane->model; request.count=lane->count; request.compatible_fields=lane->client.provider()==openai::Provider::Compatible; }
  target_session_id_ = window_ != nullptr ? window_->openai_target_session_id() : -1;
  set_busy(true, tr("Generating %n image(s)...", nullptr, request.count), tr("Creating..."));
  if (!lane) remember_request(request);
  send_image_request(lane,
      request,
      [this, lane, session_id=target_session_id_, prompt = request.prompt, model = request.model, fit_to_canvas, treatment=lane ? openai::ResultTreatment{} : result_treatment()](openai::GenerateResult result) {
        remember_image_cost(result);
        if (!result.images.empty()) task_returned_ = result.images.front().size();
        set_busy(false);
        if (window_ == nullptr || result.images.empty()) {
          show_status(tr("The images arrived, but could not be added to a document."), true);
          return;
        }
        LayerId layer_id = 0;
        const auto added =
            window_->add_openai_generated_layers(session_id, {result.images.front()}, prompt, fit_to_canvas, &layer_id,
                                                  model);
        if (added <= 0) {
          show_status(tr("The images arrived, but could not be added to a document."), true);
          return;
        }
        // The layer's document is the active one now (a new one when the target had closed).
        ResultSet set;
        set.treatment = treatment;
        set.session_id = window_->openai_target_session_id();
        set.layer_id = layer_id;
        if (lane) { lane->result_session = set.session_id; lane->result_layer = set.layer_id; }
        set.images = result.images;
        const auto canvas = window_->openai_canvas_size();
        set.prepare = [canvas, fit_to_canvas](const QImage& image) {
          QPoint origin;
          return openai::placed_image(image, canvas, fit_to_canvas, &origin);
        };
        present_results(std::move(set));
        report_added(added, result.total_tokens, result.partial_error, static_cast<int>(result.images.size()));
      },
      [this](const QString& error) {
        set_busy(false);
        show_error(error, client_->last_error_help());
      });
}

void OpenAiImagesDialog::cancel_request() {
  if (dispatching_) {
    for (auto& lane : lanes_) cancel_lane(*lane);
    update_dispatch(); return;
  }
  if (!client_->busy()) {
    return;
  }
  const bool queued = client_->countdown_seconds() > 0;
  finish_task(TaskOutcome::Stopped);
  client_->cancel();
  set_busy(false);
  show_status(queued ? tr("Cancelled before sending") : tr("Stopped. OpenAI may still bill a request it had already started."));
}

void OpenAiImagesDialog::set_busy(bool busy, const QString& message, const QString& button_text) {
  if (dispatching_) return;
  key_edit_->setEnabled(!busy);
  provider_combo_->setEnabled(!busy);
  endpoint_edit_->setEnabled(!busy);
  service_model_->setEnabled(!busy);
  generate_button_->setProperty("busy", busy);
  check_button_->setEnabled(!busy);
  if (auto* read=findChild<QPushButton*>("apiReadModels")) read->setEnabled(!busy);
  stop_button_->setEnabled(busy);
  stop_button_->setVisible(busy || mode_tabs_->currentIndex() != ConfigTab);
  if (busy) {
    task_sent_ = task_timer_.isValid();
    busy_message_ = message;
    elapsed_.start();
    show_status(message);
    busy_timer_->start();
    // The action button says what is happening and spins until the result arrives; Stop or
    // Close cancels. A click on it meanwhile does nothing (generate() returns while busy).
    generate_button_->setText(button_text.isEmpty() ? message : button_text);
    spinner_angle_ = 0;
    spinner_timer_->start();
    advance_spinner();
  } else {
    busy_timer_->stop();
    spinner_timer_->stop();
    generate_button_->setIcon(QIcon());
    update_action_button();
  }
}

void OpenAiImagesDialog::remember_request(const openai::GenerateRequest& request) {
  task_model_ = request.model;
  task_input_images_ = static_cast<int>(request.references.size()) + !request.edit_image.isNull();
  if (client_->provider() == openai::Provider::OpenAI) {
    task_quality_ = request.quality;
    task_dimensions_ = openai::size_parameter(request.size);
  }
}

QString OpenAiImagesDialog::format_charge(Currency currency, double low, double high) {
  const auto unit = currency == Currency::Usd ? QStringLiteral("US$") :
                    currency == Currency::Cny ? QStringLiteral("¥") : QStringLiteral("€");
  return unit + cost_range(low, high, low < 0.01 ? 6 : currency == Currency::Usd ? 5 : 4);
}

void OpenAiImagesDialog::remember_image_cost(const openai::GenerateResult& r) {
  QString cost = panel_text("Cost unknown","费用未知");
  task_cost_low_=task_cost_high_=-1;task_estimated_=false;
  if (r.billed_cost>=0 && (r.billed_currency=="CNY" || r.billed_currency=="USD" || r.billed_currency=="EUR")) {
    task_currency_ = r.billed_currency == "USD" ? Currency::Usd :
                     r.billed_currency == "CNY" ? Currency::Cny : Currency::Eur;
    task_cost_low_ = task_cost_high_ = r.billed_cost;
    cost = format_charge(task_currency_, r.billed_cost, r.billed_cost);
  } else if (task_provider_ == openai::Provider::Seedream &&
      (task_model_ == openai::kSeedreamModel || task_model_ == "doubao-seedream-5-5")) {
    int cents = 0;
    for (const auto& image : r.images) {
      const qint64 pixels = qint64(image.width()) * image.height();
      if (pixels <= 0 || pixels > 8300000) { cents = 0; break; }
      cents += 5 * task_input_images_ + (pixels <= 2610000 ? 13 : pixels <= 4630000 ? 23 : 52);
    }
    if (cents > 0) {
      task_currency_ = Currency::Cny;
      cost = tr("Estimated ¥%1").arg(QString::number(cents / 100.0, 'f', 2));
      task_cost_low_=task_cost_high_=cents/100.;task_estimated_=true;
    }
  } else if (task_provider_ == openai::Provider::OpenAI && r.total_tokens > 0 &&
             (task_model_ == kModelIds[0] || task_model_ == kModelIds[1])) {
    double low = 5.0 * r.total_tokens, high = 30.0 * r.total_tokens;
    if (r.input_tokens + r.output_tokens == r.total_tokens) {
      low = 5.0 * r.input_tokens + 30.0 * r.output_tokens;
      high = 8.0 * r.input_tokens + 30.0 * r.output_tokens;
      if (r.text_input >= 0 && r.image_input >= 0 && r.text_input + r.image_input == r.input_tokens)
        low = high = 5.0 * r.text_input + 8.0 * r.image_input + 30.0 * r.output_tokens;
    }
    cost = openai::estimated_cost_summary(low, high);
    task_currency_ = Currency::Usd;
    task_cost_low_=low/1e6;task_cost_high_=high/1e6;task_estimated_=true;
  }
  task_cost_ = (r.total_tokens > 0 ? QLocale().toString(qlonglong(r.total_tokens)) + QStringLiteral(" token")
                                   : tr("Usage not reported.")) + QStringLiteral(" · ") + cost;
}

void OpenAiImagesDialog::finish_task(TaskOutcome outcome, int completed) {
  if (!task_sent_ || !task_timer_.isValid()) return;
  if ((outcome == TaskOutcome::Completed || outcome == TaskOutcome::Partial) && completed > 0)
    key_state_->setText(panel_text("Key verified", "密钥已验证"));
  const auto milliseconds = task_timer_.elapsed();
  const auto submitted = selection_submitted_at_.isValid() ? selection_submitted_at_ : client_->submitted_at();
  task_sent_ = false;
  task_timer_.invalidate();
  const QVariantMap record{{"operation", task_operation_}, {"outcome", static_cast<int>(outcome)},
                           {"requested", task_requested_}, {"completed", completed}, {"ms", milliseconds}, {"submittedAt", submitted},
                           {"model", task_model_}, {"quality", task_quality_}, {"size", task_dimensions_},
                           {"returned", task_returned_}, {"costSummary", task_cost_}};
  app_settings().setValue("imageServices/lastTask", record);
  refresh_last_task();
}

void OpenAiImagesDialog::refresh_last_task() {
  const auto record = app_settings().value("imageServices/lastTask").toMap();
  const int operation = record.value("operation", -1).toInt();
  if (operation < RemoveTab || operation > DescribeTab) {
    last_task_label_->hide();
    return;
  }
  QString state;
  switch (static_cast<TaskOutcome>(record.value("outcome").toInt())) {
    case TaskOutcome::Completed: state = tr("Completed"); break;
    case TaskOutcome::Partial: state = tr("Partially completed"); break;
    case TaskOutcome::Failed: state = tr("Failed"); break;
    case TaskOutcome::Stopped: state = tr("Stopped"); break;
  }
  const double seconds = record.value("ms").toLongLong() / 1000.0;
  auto summary = tr("Last task: %1 · %2 · %3/%4 · %5 s")
      .arg(mode_tabs_->tabText(operation), state, record.value("completed").toString(),
           record.value("requested").toString(), QLocale().toString(seconds, 'f', 1));
  const auto submitted = record.value("submittedAt").toDateTime();
  if (submitted.isValid()) summary += QLatin1Char('\n') + tr("Submitted %1").arg(submitted.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
  const QString model = record.value("model").toString();
  if (!model.isEmpty()) {
    summary += QStringLiteral("\n") + model;
    const auto quality = record.value("quality").toString();
    if (!quality.isEmpty()) summary += QStringLiteral(" · ") + quality;
    const auto requested = record.value("size").toString();
    if (!requested.isEmpty()) summary += QStringLiteral("\n") + tr("Requested %1").arg(requested);
    const auto returned = record.value("returned").toSize();
    if (!returned.isEmpty()) summary += QStringLiteral(" · ") + tr("Returned %1").arg(openai::size_parameter(returned));
  }
  auto cost = record.value("costSummary").toString();
  // Receipts from earlier versions store the localized estimate inline.
  for (const auto& prefix : {QStringLiteral("参考费用约 "), QStringLiteral("參考費用約 "), QStringLiteral("Estimated ")}) {
    for (const auto& currency : {QStringLiteral("US$"), QStringLiteral("¥")}) {
      if (cost.contains(prefix + currency))
        cost.replace(prefix + currency, panel_text("Estimated ", "参考费用约 ") + currency);
    }
  }
  // Older releases stored the translated conversion and dated exchange rate inline.
  const auto conversion = cost.indexOf(QStringLiteral(" ≈ CN¥"));
  if (conversion >= 0) cost.truncate(conversion);
  summary += QLatin1Char('\n') + (cost.isEmpty() ? panel_text("Cost unknown","费用未知") : cost);
  last_task_label_->setText(summary);
  last_task_label_->show();
}

bool OpenAiImagesDialog::high_detail() const {
  if (client_->provider() != openai::Provider::OpenAI) return false;
  const auto quality = quality_combo_->currentData().toString();
  return quality == "high" || quality == "xhigh" || quality == "max";
}

bool OpenAiImagesDialog::wants_selection_preview() const {
  const auto tab = mode_tabs_->currentIndex();
  return isVisible() && (tab == EditTab || tab == RemoveTab);
}

int OpenAiImagesDialog::selection_expansion() const {
  return expansion_group_->checkedId();
}

void OpenAiImagesDialog::set_selection_preview(const QImage& image, QSize bounds) {
  selection_preview_bounds_ = bounds;
  selection_zoom_image_ = image;
  selection_row_->setVisible(!image.isNull());
  expansion_hint_->setText(expansion_label_text(bounds, selection_expansion()));
  if (recalled_group_ && window_ && reference_scope() < 0) {
    const auto snapshot=window_->openai_selection_snapshot();
    for (const auto& g : selections_) if (g->id==recalled_group_ && g->session==window_->openai_target_session_id() &&
        snapshot.selection==g->snapshot.selection && snapshot.mask_bounds==g->snapshot.mask_bounds &&
        snapshot.mask_alpha==g->snapshot.mask_alpha && selection_expansion()==g->expansion && !image.isNull()) {
      selection_preview_->setPixmap(QPixmap::fromImage(g->original_preview));
      static_cast<SelectionThumbnailLabel*>(selection_preview_)->fitPreview();
      selection_preview_->show(); selection_caption_->show();
      return;
    }
    recalled_group_=0;
  }
  selection_preview_->setPixmap(QPixmap::fromImage(image));
  static_cast<SelectionThumbnailLabel*>(selection_preview_)->fitPreview();
  selection_preview_->setVisible(!image.isNull());
  selection_caption_->setVisible(!image.isNull());
}

void OpenAiImagesDialog::advance_spinner() {
  // A rotating arc in the button's text role, drawn per frame at the screen's scale.
  const qreal scale = devicePixelRatioF();
  constexpr int kSize = 16;
  QPixmap pixmap(static_cast<int>(kSize * scale), static_cast<int>(kSize * scale));
  pixmap.setDevicePixelRatio(scale);
  pixmap.fill(Qt::transparent);
  {
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto& palette = theme();
    auto track = palette.text_primary;
    track.setAlpha(60);
    painter.setPen(QPen(track, 2.0));
    painter.drawEllipse(QRectF(2, 2, kSize - 4, kSize - 4));
    QPen arc(palette.text_primary, 2.0);
    arc.setCapStyle(Qt::RoundCap);
    painter.setPen(arc);
    painter.drawArc(QRectF(2, 2, kSize - 4, kSize - 4), -spinner_angle_ * 16, 100 * 16);
  }
  generate_button_->setIcon(QIcon(pixmap));
  generate_button_->setIconSize(QSize(kSize, kSize));
  spinner_angle_ = (spinner_angle_ + 30) % 360;
}

// Rich text otherwise treats a request ID as the dock's minimum width.
static QString wrapped_status_html(const QString& message) {
  QString text;
  int run = 0;
  for (const auto ch : message) {
    if (ch.unicode() <= 126 && !ch.isSpace()) {
      if (++run > 16) {
        text += QChar(0x200b);
        run = 1;
      }
    } else run = 0;
    text += ch;
  }
  return text.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
}

void OpenAiImagesDialog::show_error(const QString& message, const openai::ErrorHelp& help) {
  show_status(message, true);
  if (!help.url.isEmpty()) {
    // A link to the OpenAI page that fixes it, after the message.
    set_themed_label_text(*status_label_, wrapped_status_html(message) +
                                              QStringLiteral(" <a style=\"color:@accent\" href=\"%1\">%2</a>")
                                                  .arg(help.url.toHtmlEscaped(), help.text.toHtmlEscaped()));
  }
}

void OpenAiImagesDialog::report_key_storage_failure() {
  show_status(tr("The key could not be saved on this computer; it is used for this session only."), true);
  key_storage_failed_ = true;
}

void OpenAiImagesDialog::show_status(const QString& message, bool error) {
  key_storage_failed_ = false;
  latest_status_ = message;
  if (error && task_sent_ && !generate_button_->property("busy").toBool()) finish_task(TaskOutcome::Failed);
  if (docked_) status_label_->setVisible(!message.isEmpty());
  set_themed_label_text(*status_label_, wrapped_status_html(message));
  if (status_label_->property("error").toBool() != error) {
    status_label_->setProperty("error", error);
    status_label_->style()->unpolish(status_label_);
    status_label_->style()->polish(status_label_);
  }
}

int OpenAiImagesDialog::reference_count() const { return references_list_->count(); }

double OpenAiImagesDialog::edge_amount() const { return edge_slider_->value() / 100.0; }

void OpenAiImagesDialog::apply_edge_blend() {
  if (!window_) return;
  const auto owner = window_->openai_target_session_id();
  const auto layer = window_->selected_ai_layer();
  if (auto blend = window_->selected_ai_blend()) {
    const auto mask = result_mask(blend->selection, blend->band, edge_amount(),
                                  deep_blend_slider_->value(), blend->selection_only, blend->whole_image);
    if (window_->openai_set_layer_mask(owner, layer, blend->revision, blend->region,
                                      mask.coverage, mask.feather, &blend->revision)) {
      if (results_ && results_->session_id == owner && results_->layer_id == layer) results_->revision = blend->revision;
      app_settings().setValue(QString::fromLatin1(kEdgeBlendKey), edge_slider_->value());
    } else {
      show_status(tr("The images arrived, but the active layer changed or closed meanwhile."), true);
    }
    return;
  }
  if (!results_ || owner != results_->session_id || layer != results_->layer_id) return;
  if (!results_.has_value() || !results_->edge_adjustable || window_ == nullptr) {
    return;
  }
  std::uint64_t revision = 0;
  if (results_->embedded && results_->into_active_layer) {
    if (window_->openai_layer_revision(results_->session_id, results_->layer_id) == results_->revision && embed_results(*results_))
      results_->revision = window_->openai_layer_revision(results_->session_id, results_->layer_id).value_or(0);
    return;
  }
  bool written;
  if (results_->into_active_layer) {
    const auto& image = results_->images[static_cast<std::size_t>(results_->shown)];
    written = window_->openai_write_into_layer(results_->session_id, results_->layer_id, results_->revision,
                                              results_->region, results_->prepare(image), false, &revision);
  } else {
    const auto mask = result_mask(results_->selection, results_->band, edge_amount(),
                                  deep_blend_slider_->value(), results_->selection_only, results_->whole_image);
    written = window_->openai_set_layer_mask(results_->session_id, results_->layer_id, results_->revision,
                                            results_->region, mask.coverage, mask.feather, &revision);
  }
  if (!written) {
    clear_results();
    show_status(tr("The result layer changed since, so its other variations were cleared."), true);
    return;
  }
  results_->revision = revision;
  QSettings settings = app_settings();
  settings.setValue(QString::fromLatin1(kEdgeBlendKey), edge_slider_->value());
}

double OpenAiImagesDialog::expand_blend_amount() const { return expand_blend_slider_->value() / 100.0; }

void OpenAiImagesDialog::apply_expand_blend() {
  QSettings settings = app_settings();
  settings.setValue(QString::fromLatin1(kExpandBlendKey), expand_blend_slider_->value());
  if (!results_.has_value() || !results_->expand_adjustable || window_ == nullptr) {
    return;
  }
  std::uint64_t revision = 0;
  if (results_->embedded) {
    if (window_->openai_layer_revision(results_->session_id, results_->layer_id) != results_->revision) return;
    if (embed_results(*results_))
      results_->revision = window_->openai_layer_revision(results_->session_id, results_->layer_id).value_or(0);
    return;
  }
  if (!window_->openai_replace_layer_pixels(
          results_->session_id, results_->layer_id, results_->revision,
          results_->prepare(results_->images[static_cast<std::size_t>(results_->shown)]), &revision)) {
    clear_results();
    show_status(tr("The result layer changed since, so its other variations were cleared."), true);
    return;
  }
  results_->revision = revision;
}

int OpenAiImagesDialog::result_count() const { return results_.has_value() ? static_cast<int>(results_->images.size()) : 0; }

int OpenAiImagesDialog::shown_variation() const { return results_.has_value() ? results_->shown : -1; }

void OpenAiImagesDialog::report_added(int added, std::int64_t tokens, const QString& partialError, int count) {
  finish_task(partialError.isEmpty() && count == task_requested_ ? TaskOutcome::Completed : TaskOutcome::Partial, count);
  if (docked_) {
    show_status(partialError, !partialError.isEmpty());
    return;
  }
  auto message = added > 0 ? tr("Added %n layer(s).", nullptr, added) : tr("Wrote the result into the active layer.");
  if (result_count() > 1) {
    message += QLatin1Char(' ') + tr("Click a result to see another variation.");
  }
  if (tokens > 0) {
    message += QLatin1Char(' ') + tr("%1 tokens used.").arg(QLocale().toString(static_cast<qlonglong>(tokens)));
  }
  if (!partialError.isEmpty()) message += QStringLiteral("\n") + partialError;
  show_status(message, !partialError.isEmpty());
}

bool OpenAiImagesDialog::embed_results(const ResultSet& results) {
  std::vector<QImage> choices;
  for (const auto& raw : results.images) {
    auto image = results.prepare(raw);
    if (!results.active_base.isNull()) {
      auto whole = results.active_base.copy();
      QPainter painter(&whole);
      painter.setCompositionMode(QPainter::CompositionMode_Source);
      painter.drawImage(results.patch_offset, image);
      painter.end();
      image = std::move(whole);
    }
    choices.push_back(std::move(image));
  }
  return window_->store_openai_variations(results.session_id, results.layer_id, choices, results.shown);
}

void OpenAiImagesDialog::present_results(ResultSet results) {
  if (window_ != nullptr && !results.into_active_layer) {
    results.revision = window_->openai_layer_revision(results.session_id, results.layer_id).value_or(0);
  }
  results.shown = 0;
  if (window_ && (results.images.size() > 1 || results.treatment.needs_object()) &&
      (!results.into_active_layer || !results.active_base.isNull())) {
    results.embedded = embed_results(results);
    if (results.embedded && (results.treatment.blur || results.treatment.sharpen) &&
        !window_->apply_openai_result_filters(results.session_id, results.layer_id, results.treatment))
      show_status(panel_text("Could not apply the result filters.", "未能应用返图滤镜。"), true);
    results.revision = window_->openai_layer_revision(results.session_id, results.layer_id).value_or(0);
  }
  if (window_ && results.edge_adjustable && !results.into_active_layer)
    window_->remember_ai_blend(results.session_id, results.layer_id,
      {results.selection, results.region, results.band, results.selection_only, results.whole_image, results.revision, {}, {}, {}});
  if (placing_attempt_) placing_attempt_->placed = results;
  results_ = std::move(results);
  const int count = static_cast<int>(results_->images.size());
  for (int index = 0; index < openai::kMaxImagesPerRequest; ++index) {
    auto* button = results_group_->button(index);
    button->setVisible(index < count);
    if (index < count) {
      button->setIcon(QIcon(QPixmap::fromImage(results_->images[static_cast<std::size_t>(index)].scaled(
          44, 44, Qt::KeepAspectRatio, Qt::SmoothTransformation))));
    }
  }
  results_group_->button(0)->setChecked(true);
  // A single result needs no picker.
  const bool inline_picker = count > 1 && (!docked_ || !results_->embedded);
  results_row_->setVisible(inline_picker);
  results_label_->setVisible(inline_picker);
}

void OpenAiImagesDialog::clear_results() {
  results_.reset();
  if (results_row_ != nullptr) {
    results_row_->setVisible(false);
    results_label_->setVisible(false);
  }
}

bool OpenAiImagesDialog::show_variation(int index) {
  if (!results_.has_value() || window_ == nullptr || index < 0 ||
      index >= static_cast<int>(results_->images.size())) {
    return false;
  }
  if (results_->embedded && !window_->openai_layer_revision(results_->session_id, results_->layer_id)) {
    clear_results();
    return false;
  }
  if (index == results_->shown) {
    return true;
  }
  if (results_->embedded) {
    if (window_->openai_target_session_id() != results_->session_id ||
        !window_->select_openai_variation(index, results_->layer_id)) return false;
    results_->shown = index;
    results_->revision = window_->openai_layer_revision(results_->session_id, results_->layer_id).value_or(0);
    results_group_->button(index)->setChecked(true);
    return true;
  }
  const auto pixels = results_->prepare(results_->images[static_cast<std::size_t>(index)]);
  std::uint64_t revision = 0;
  const bool written =
      results_->into_active_layer
          ? window_->openai_write_into_layer(results_->session_id, results_->layer_id, results_->revision,
                                             results_->region, pixels, false, &revision)
          : window_->openai_replace_layer_pixels(results_->session_id, results_->layer_id, results_->revision, pixels,
                                                 &revision);
  if (!written) {
    // The layer was edited, undone or closed: the variations no longer apply to it.
    clear_results();
    show_status(tr("The result layer changed since, so its other variations were cleared."), true);
    return false;
  }
  results_->revision = revision;
  results_->shown = index;
  results_group_->button(index)->setChecked(true);
  show_status(tr("Showing variation %1.").arg(index + 1));
  return true;
}

int OpenAiImagesDialog::image_count() const { return std::max(1, count_group_->checkedId()); }

bool OpenAiImagesDialog::busy() const { return dispatching_ || client_->busy(); }

void OpenAiImagesDialog::add_reference_for_testing(const QImage& image, const QString& label) {
  add_reference(image, label);
}

void OpenAiImagesDialog::add_reference(const QImage& image, const QString& label) {
  if (image.isNull()) {
    return;
  }
  const int maxReferences = openai::kMaxReferenceImages - (first_reference_number() - 1);
  if (references_list_->count() >= maxReferences) {
    show_status(tr("OpenAI takes at most %1 reference images.").arg(maxReferences), true);
    return;
  }
  const auto prepared = openai::prepare_reference_image(image);
  auto* item = new QListWidgetItem(
      QIcon(QPixmap::fromImage(prepared.scaled(kReferenceIconSize, kReferenceIconSize, Qt::KeepAspectRatio,
                                               Qt::SmoothTransformation))),
      label, references_list_);
  item->setData(Qt::UserRole, QVariant::fromValue(prepared));
  item->setData(kReferenceLabelRole, label);
  number_references();
  update_reference_buttons();
}

void OpenAiImagesDialog::fit_tabs_to_current_page() {
  // A tab widget is as tall as its tallest page; hidden pages are made to ask for no height,
  // so each tab needs only its own (the dialog stays below the main window's minimum height).
  for (int index = 0; index < mode_tabs_->count(); ++index) {
    mode_tabs_->widget(index)->setSizePolicy(
        (docked_ && index != mode_tabs_->currentIndex()) ? QSizePolicy::Ignored : QSizePolicy::Preferred, index == mode_tabs_->currentIndex() ? QSizePolicy::Preferred : QSizePolicy::Ignored);
  }
  mode_tabs_->updateGeometry();
}

void OpenAiImagesDialog::fit_height_to_current_tab() {
  if (docked_ || account_workbench_visible_) return;
  // Each tab gets the height it needs: no empty band where a shorter tab would leave slack.
  if (layout() != nullptr) {
    layout()->activate();
  }
  // A floor keeps the short tabs (Remove, Config) from making the dialog jump in height. The
  // layout's height for the width counts too: dialogs at a text size other than 100% grow to
  // it after each layout change, and the two must agree or they fight.
  int needed = std::max(minimumSizeHint().height(), kDialogFloorHeight);
  if (layout() != nullptr && layout()->hasHeightForWidth()) {
    needed = std::max(needed, layout()->totalHeightForWidth(width()));
  }
  const int available = screen() != nullptr ? screen()->availableGeometry().height() - 40 : needed;
  if (mode_tabs_ && mode_tabs_->currentIndex()==ConfigTab) needed=available;
  resize(width(), std::max(minimumSizeHint().height(), std::min(needed, available)));
}

int OpenAiImagesDialog::first_reference_number() const {
  if (mode_tabs_ == nullptr) {
    return 1;
  }
  if (mode_tabs_->currentIndex() == EditTab || mode_tabs_->currentIndex() == RemoveTab) {
    return 2;
  }
  if (mode_tabs_->currentIndex() == AnimateTab && animate_source_combo_ != nullptr &&
      animate_source_combo_->currentData().toString() != QLatin1String("prompt")) {
    return 2;
  }
  return 1;
}

void OpenAiImagesDialog::number_references() {
  if (references_list_ == nullptr) {
    return;
  }
  // The prompt refers to references by these numbers: the request sends them in this order,
  // after the picture being edited or the starting image where there is one.
  const int first = first_reference_number();
  for (int row = 0; row < references_list_->count(); ++row) {
    auto* item = references_list_->item(row);
    const auto label = item->data(kReferenceLabelRole).toString();
    const auto image = item->data(Qt::UserRole).value<QImage>();
    item->setText(tr("%1. %2").arg(row + first).arg(label));
    item->setToolTip(
        tr("Image %1: %2 (%3 x %4 px)").arg(row + first).arg(label).arg(image.width()).arg(image.height()));
  }
}

std::vector<QImage> OpenAiImagesDialog::reference_images(int max) const {
  std::vector<QImage> images;
  for (int row = 0; row < references_list_->count() && static_cast<int>(images.size()) < max; ++row) {
    images.push_back(references_list_->item(row)->data(Qt::UserRole).value<QImage>());
  }
  return images;
}

void OpenAiImagesDialog::remove_reference(int row) {
  if (row < 0 || row >= references_list_->count()) {
    return;
  }
  delete references_list_->takeItem(row);
  number_references();
  update_reference_buttons();
}

QDialog* OpenAiImagesDialog::make_preview_popup(QWidget* popup_parent, const QString& object_name) {
  // The preview is a QDialog parented to the neutral main window, never to
  // this dealer dialog (which reimplements done() to hide its dock). Track it
  // so a stray Esc while it is open is routed to the preview instead of
  // rejecting the dealer and dropping the user back to the editor.
  auto* popup = new QDialog(popup_parent);
  popup->setObjectName(object_name);
  popup->setAttribute(Qt::WA_DeleteOnClose);
  preview_dialog_ = popup;  // QPointer clears itself when the popup is destroyed.
  // The dealer board is a separate floating window parented to this dialog;
  // after a preview (parented to the main window) closes, macOS can leave the
  // board underneath the main window. Bring it back to the front on close so
  // returning from a preview shows the board the user came from.
  QObject::connect(popup, &QDialog::finished, this, [this](int) {
    if (!docked_ || !dispatch_results_) return;
    QPointer<QDialog> board = dispatch_results_;
    // Defer until the popup has fully closed, then lift the dealer board
    // above the main window so the user lands back on the board they left.
    QTimer::singleShot(0, this, [board] {
      if (!board || !board->isVisible()) return;
      board->show();
      board->raise();
      board->activateWindow();
    });
  });
  return popup;
}

void OpenAiImagesDialog::show_reference_preview(int row, QWidget* owner) {
  if (row < 0 || row >= references_list_->count()) return;
  auto* item = references_list_->item(row);
  const auto image = item->data(Qt::UserRole).value<QImage>();
  if (image.isNull()) return;
  if (preview_dialog_ && preview_dialog_->isVisible() &&
      preview_dialog_->property("referenceRow").toInt() == row) {
    preview_dialog_->raise();
    preview_dialog_->activateWindow();
    return;
  }
  // Keep the preview in front of the active dealer on macOS.
  QWidget* preview_parent = owner ? owner : (window_ ? static_cast<QWidget*>(window_.data()) : static_cast<QWidget*>(this));
  auto* popup = make_preview_popup(preview_parent, QStringLiteral("referencePreview"));
  popup->setProperty("referenceRow", row);
  popup->setWindowTitle(item->data(kReferenceLabelRole).toString());
  auto* layout = new QVBoxLayout(popup);
  auto* view = new ZoomableImagePreview(popup);
  view->setObjectName(QStringLiteral("referencePreviewImage"));
  view->set_image(image);
  layout->addWidget(view, 1);
  for (auto key : {Qt::Key_Space,Qt::Key_Escape}) {
    auto* close = new QShortcut(QKeySequence(key), popup);
    close->setAutoRepeat(false);
    close->setContext(Qt::WindowShortcut);
    QObject::connect(close, &QShortcut::activated, popup, &QDialog::close);
  }
  const QRect available = screen()->availableGeometry();
  popup->resize(std::min(900, qRound(available.width() * .7)), qRound(available.height() * .7));
  popup->open();
  QTimer::singleShot(0,view,[view]{ view->zoom_to_fit(); });
  // Give the popup keyboard focus so Esc/Space go to it, not to the dealer
  // dialog behind it. Without this, key events can land on the dealer and
  // QDialog's default Esc->reject() hides the whole dock.
  popup->activateWindow();
  view->setFocus(Qt::OtherFocusReason);
}

void OpenAiImagesDialog::add_reference_from_layer() {
  if (window_ == nullptr) {
    return;
  }
  QString label;
  QString error;
  const auto image = window_->openai_reference_from_active_layer(&label, &error);
  if (image.isNull()) {
    show_status(error, true);
    return;
  }
  add_reference(image, label);
}

void OpenAiImagesDialog::add_reference_from_visible() {
  if (window_ == nullptr) {
    return;
  }
  QString error;
  const auto image = window_->openai_reference_from_visible_image(&error);
  if (image.isNull()) {
    show_status(error, true);
    return;
  }
  add_reference(image, tr("Visible"));
}

void OpenAiImagesDialog::add_reference_from_file() {
  constexpr auto directoryKey = "imageServices/referenceImageDirectory";
  auto directory = app_settings().value(directoryKey).toString();
  if (directory.isEmpty() || !QDir(directory).exists())
    directory = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
  const auto paths = get_open_file_names(
      dispatch_results_ && dispatch_results_->isVisible() ? static_cast<QWidget*>(dispatch_results_) : this, tr("Add Reference Images"), directory,
      tr("Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tif *.tiff)"), nullptr,
      QStringLiteral("openAiImagesReferenceFileDialog"));
  for (const auto& path : paths) {
    QString error;
    const auto image = openai::load_reference_image_file(path, &error);
    if (image.isNull()) {
      show_status(error, true);
      continue;
    }
    app_settings().setValue(directoryKey, QFileInfo(path).absolutePath());
    add_reference(image, QFileInfo(path).completeBaseName());
  }
}

void OpenAiImagesDialog::paste_or_report() {
  if (!paste_references_from_clipboard()) {
    show_status(tr("The clipboard holds no image."), true);
  }
}

bool OpenAiImagesDialog::eventFilter(QObject* watched, QEvent* event) {
  // Clicking the "Current selection" thumbnail opens a zoomable full-size view.
  if (watched == selection_preview_ && event->type() == QEvent::MouseButtonPress) {
    auto* mouse = static_cast<QMouseEvent*>(event);
    if (mouse->button() == Qt::LeftButton && !selection_zoom_image_.isNull()) {
      SelectionZoomDialog zoom(selection_zoom_image_, this,
          tr("Solid · selection\nDotted · edit bounds\nDashed · reference"));
      zoom.exec();
      return true;
    }
  }
  if ((event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) && isActiveWindow()) {
    auto* widget = qobject_cast<QWidget*>(watched);
    auto* key_event = static_cast<QKeyEvent*>(event);
    // Patchy's hotkeys are application-wide: without this, Ctrl+A and Ctrl+C in a text field
    // here (the read-only Describe box above all) select and copy the canvas instead. Claiming
    // the override sends the key on to the field, which handles it as text.
    if (event->type() == QEvent::ShortcutOverride && widget != nullptr && (widget == this || isAncestorOf(widget)) &&
        (qobject_cast<QLineEdit*>(widget) != nullptr || qobject_cast<QPlainTextEdit*>(widget) != nullptr)) {
      for (const auto standard : {QKeySequence::SelectAll, QKeySequence::Copy, QKeySequence::Cut, QKeySequence::Paste,
                                  QKeySequence::Undo, QKeySequence::Redo}) {
        if (key_event->matches(standard)) {
          key_event->accept();
          return true;
        }
      }
    }
    if (widget != nullptr && (widget == this || isAncestorOf(widget)) && key_event->matches(QKeySequence::Paste) &&
        qobject_cast<QLineEdit*>(widget) == nullptr && qobject_cast<QPlainTextEdit*>(widget) == nullptr) {
      // Claim the key from the hotkeys first, then paste on the press itself.
      key_event->accept();
      if (event->type() == QEvent::KeyPress) {
        paste_or_report();
      }
      return true;
    }
  }
  return QDialog::eventFilter(watched, event);
}

bool OpenAiImagesDialog::paste_references_from_clipboard() {
  const auto* clipboard = QApplication::clipboard();
  return add_references_from_mime(clipboard != nullptr ? clipboard->mimeData() : nullptr);
}

bool OpenAiImagesDialog::dealer_board_open() const {
  return dispatch_results_ != nullptr && dispatch_results_->isVisible();
}

bool OpenAiImagesDialog::paste_into_open_dealer_board() {
  if (!dealer_board_open()) return false;
  const auto* clipboard = QApplication::clipboard();
  if (clipboard == nullptr || !mime_offers_reference(clipboard->mimeData())) return false;
  return paste_references_from_clipboard();
}

bool OpenAiImagesDialog::add_references_from_mime(const QMimeData* mime) {
  if (mime == nullptr) {
    return false;
  }
  if (const auto files = clipboard_image_files(mime); !files.isEmpty()) {
    for (const auto& path : files) {
      QString error;
      const auto image = openai::load_reference_image_file(path, &error);
      if (image.isNull()) {
        show_status(error, true);
        continue;
      }
      add_reference(image, QFileInfo(path).completeBaseName());
    }
    return true;
  }
  if (!mime->hasImage()) {
    return false;
  }
  const auto image = qvariant_cast<QImage>(mime->imageData());
  if (image.isNull()) {
    return false;
  }
  add_reference(image, tr("Clipboard"));
  return true;
}

QString OpenAiImagesDialog::key_storage_note() {
  const auto common = tr("The key is never written to Patchy's settings file, and Patchy sends it only to OpenAI.");
#if defined(Q_OS_WIN)
  return tr("Patchy saves the key in Windows Credential Manager, under Windows Credentials, as the generic "
            "credential \"com.rtsoft.patchy.openai\". Only your Windows account can read it. Untick "
            "\"Remember the key on this computer\" to delete it.") +
         QStringLiteral("\n\n") + common;
#elif defined(Q_OS_MACOS)
  return tr("Patchy saves the key in your login keychain as the password item \"com.rtsoft.patchy.openai\" "
            "(account \"api-key\"), which the Keychain Access app shows. Only your macOS account can read it. "
            "Untick \"Remember the key on this computer\" to delete it.") +
         QStringLiteral("\n\n") + common;
#else
  return tr("Patchy saves the key in the file %1. The file is not encrypted: only your user account can open it, "
            "but any program running as you can read it. Untick \"Remember the key on this computer\" to delete "
            "the file. You can instead set the OPENAI_API_KEY environment variable, which the dialog reads when "
            "it opens.")
             .arg(QDir::toNativeSeparators(openai::key_file_path())) +
         QStringLiteral("\n\n") + common;
#endif
}

void OpenAiImagesDialog::select_available_models(const QStringList& available) {
  auto* items = qobject_cast<QStandardItemModel*>(model_combo_->model());
  if (items == nullptr) {
    return;
  }
  for (const auto& id : available)
    if (model_combo_->findData(id) < 0) model_combo_->addItem(id,id);
  for (int row = 0; row < model_combo_->count(); ++row) {
    if (auto* item = items->item(row); item != nullptr) {
      item->setEnabled(available.contains(model_combo_->itemData(row).toString()));
    }
  }
  const auto* current = items->item(model_combo_->currentIndex());
  if (current != nullptr && !current->isEnabled()) {
    for (int row = 0; row < model_combo_->count(); ++row) {
      if (items->item(row)->isEnabled()) {
        model_combo_->setCurrentIndex(row);
        break;
      }
    }
  }
}

void OpenAiImagesDialog::update_reference_buttons() {
  // Documents open and close while this non-modal dialog stays up, so the layer and visible
  // buttons stay enabled and report a missing document when used.
  static_cast<ReferenceList*>(references_list_)->fit_row();
  const bool room = references_list_->count() < openai::kMaxReferenceImages;
  add_layer_button_->setEnabled(window_ != nullptr && room);
  add_visible_button_->setEnabled(window_ != nullptr && room);
  add_file_button_->setEnabled(room);
  paste_reference_button_->setEnabled(room && clipboard_offers_reference());
  remove_reference_button_->setEnabled(!references_list_->selectedItems().isEmpty());
  if (docked_) remove_reference_button_->setVisible(!references_list_->selectedItems().isEmpty());
}

void OpenAiImagesDialog::keyPressEvent(QKeyEvent* event) {
  // While a zoom preview is open, keys belong to the preview (it is a
  // WindowModal dialog). If focus ever lands back on the dealer, Esc would
  // hit QDialog::reject() -> done() and hide the dock. Route it to the popup
  // instead so closing a preview can never close the dealer board.
  if (preview_dialog_ && preview_dialog_->isVisible() && (event->key()==Qt::Key_Escape || event->key()==Qt::Key_Space)) {
    preview_dialog_->reject();
    event->accept();
    return;
  }
  QDialog::keyPressEvent(event);
}

void OpenAiImagesDialog::done(int result) {
  if (docked_) {
    // A preview close must not take the dealer panel with it. If a preview is
    // still alive when done() is reached, ignore it (the popup is closing and
    // its WA_DeleteOnClose will clear preview_dialog_ momentarily).
    if (preview_dialog_) return;
    for (auto* host = parentWidget(); host; host = host->parentWidget()) {
      if (auto* dock = qobject_cast<QDockWidget*>(host)) { dock->hide(); break; }
    }
    return;
  }
  if(dispatching_) cancel_request();
  // A standalone dialog cancels an outstanding request on close.
  finish_task(TaskOutcome::Stopped);
  client_->cancel();
  clear_results();
  set_busy(false);
  QDialog::done(result);
}

}  // namespace patchy::ui
