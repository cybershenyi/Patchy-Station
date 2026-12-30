#include "ui/icon_theme.hpp"
#include "ui/studio_controls.hpp"
#include "ui/project_ledger.hpp"
#include "ui/theme_manager.hpp"
#include <QGroupBox>
#include <QSlider>
#include <QMouseEvent>
#include <QDate>
#include <QFileSystemWatcher>
#include <QStandardPaths>
#include <QGridLayout>
#include "ui/start_panel.hpp"
#include "ui/update_available_dialog.hpp"
#include "ui/update_checker.hpp"
#include <QFileDialog>
#include <QSignalBlocker>
#include <QAbstractButton>
#include <QStyleOptionFocusRect>
#include "ui/scratch_location.hpp"
#include <QProgressBar>
#include <QTimer>

#include "ui/app_settings.hpp"
#include "ui/build_info.hpp"
#include "ui/desktop_only_feature.hpp"
#include "ui/dialog_utils.hpp"
#include "ui/theme_backdrop.hpp"
#include "ui/theme_palette.hpp"
#include "ui/theme_qss.hpp"
#include "ui/splash_artwork.hpp"
#include "ui/main_window_shared.hpp"
#include "ui/recent_file_list.hpp"
#include "ui/recent_thumbnails.hpp"
#include "ui/ui_text_size.hpp"

#include <QAbstractTextDocumentLayout>
#include <QAction>
#include <QActionGroup>
#include <QEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QStyle>
#include <QStyleOption>

#include <QDir>
#include <QClipboard>
#include <QFile>
#include <QHash>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QDropEvent>
#include <QScopeGuard>
#include <QFileSystemModel>
#include <QListView>
#include "ui/localization.hpp"
#include <QDesktopServices>
#include <QFileInfo>
#include <QFont>
#include <QApplication>
#include <QButtonGroup>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QLayoutItem>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QResizeEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QShowEvent>
#include <QStyledItemDelegate>
#include <QStyleOptionViewItem>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>
#include <QToolButton>
#include <QVBoxLayout>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <utility>
#include <vector>

#include "patchy_version.hpp"

#if defined(Q_OS_MACOS)
#include <CoreFoundation/CoreFoundation.h>
#include <sys/xattr.h>
#include <cerrno>
#endif

namespace patchy::ui {

namespace {
#ifndef Q_OS_WASM
// Leave the gutter in the layout even while the thumb is hidden. Reflowing
// thumbnails when a scrollbar appears can make Home oscillate at the boundary.
class HomePageScrollBar final : public QScrollBar {
 public:
  explicit HomePageScrollBar(QWidget* parent) : QScrollBar(Qt::Vertical, parent) {
    idle_.setSingleShot(true);
    connect(&idle_, &QTimer::timeout, this, [this] { update(); });
    connect(this, &QScrollBar::valueChanged, this, [this] {
      if (isVisible()) idle_.start(850);
      update();
    });
  }

 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    painter.fillRect(rect(), theme().window_bg);
    const bool interacting = underMouse() || isSliderDown();
    if (maximum() <= minimum() || (!interacting && !idle_.isActive())) return;

    QStyleOptionSlider option;
    initStyleOption(&option);
    const auto thumb = style()->subControlRect(QStyle::CC_ScrollBar, &option,
                                               QStyle::SC_ScrollBarSlider, this);
    const int inset = width() / 4;
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(interacting ? theme().scrollbar_handle_hover_bg : theme().scrollbar_handle_bg);
    painter.drawRoundedRect(thumb.adjusted(inset, 0, -inset, 0), inset, inset);
  }

  void enterEvent(QEnterEvent* event) override {
    QScrollBar::enterEvent(event);
    update();
  }
  void leaveEvent(QEvent* event) override {
    QScrollBar::leaveEvent(event);
    update();
  }

 private:
  QTimer idle_;
};
#endif

void bind_return_arrow(QAbstractButton& button) {
  const auto refresh = [&button] {
    QPixmap pixels(48, 48);
    pixels.fill(Qt::transparent);
    QPainter painter(&pixels);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(theme().text_primary, 4.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPolyline(QPolygonF({{26, 11}, {13, 24}, {26, 37}}));
    painter.drawLine(QPointF(14, 24), QPointF(37, 24));
    painter.end();
    pixels.setDevicePixelRatio(2);
    button.setIcon(QIcon(pixels));
  };
  button.setIconSize(QSize(24, 24));
  refresh();
  QObject::connect(&ThemeManager::instance(), &ThemeManager::color_scheme_changed, &button, refresh);
}


// The real bound is kMaxRecentFiles in main_window_files.cpp (500), which is what trims
// the persisted list; this only keeps a hand-edited settings file from building
// thousands of rows. The Recent Files box asks for the height of ALL its entries and
// the panel's layout gives it what is free down to the bottom margin: a tall window shows
// more of them before the box scrolls, and a box with few entries is only as tall as
// they need (GitHub issue 750 follow-up; it was a fixed 8 rows, or 3 rows of cells).
constexpr int kMaxRecentEntries = 500;

#ifndef Q_OS_WASM
// Apple's native Finder label numbers, also used for the local tags on other platforms.
QColor folder_tag_color(int label) {
  static constexpr QRgb colors[]{0, 0xff8c9199, 0xff34c65a, 0xffa86ce4, 0xff368be6, 0xffedbb2b, 0xffe3514b, 0xffed8841};
  return label > 0 && label < static_cast<int>(std::size(colors)) ? QColor::fromRgb(colors[label]) : QColor();
}

#if defined(Q_OS_MACOS)
// Finder tags are a binary property list of names, with an optional color suffix.
constexpr char kFinderUserTags[] = "com.apple.metadata:_kMDItemUserTags";
constexpr const char* kFinderColorNames[]{"", "Gray", "Green", "Purple", "Blue", "Yellow", "Red", "Orange"};

std::optional<QStringList> finder_tags(const QByteArray& path) {
  const auto length = getxattr(path.constData(), kFinderUserTags, nullptr, 0, 0, XATTR_NOFOLLOW);
  if (length < 0) return errno == ENOATTR ? std::optional<QStringList>{QStringList()} : std::nullopt;
  if (length > 1024 * 1024) return std::nullopt;
  QByteArray bytes(length, Qt::Uninitialized);
  if (getxattr(path.constData(), kFinderUserTags, bytes.data(), bytes.size(), 0, XATTR_NOFOLLOW) != length)
    return std::nullopt;
  const auto data = CFDataCreate(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(bytes.constData()), bytes.size());
  if (data == nullptr) return std::nullopt;
  const auto release_data = qScopeGuard([data] { CFRelease(data); });
  const auto plist = CFPropertyListCreateWithData(kCFAllocatorDefault, data, kCFPropertyListImmutable, nullptr, nullptr);
  if (plist == nullptr) return std::nullopt;
  const auto release_plist = qScopeGuard([plist] { CFRelease(plist); });
  if (CFGetTypeID(plist) != CFArrayGetTypeID()) return std::nullopt;
  const auto list = static_cast<CFArrayRef>(plist);
  QStringList names;
  for (CFIndex i = 0; i < CFArrayGetCount(list); ++i) {
    const auto value = CFArrayGetValueAtIndex(list, i);
    if (CFGetTypeID(value) != CFStringGetTypeID()) return std::nullopt;
    const auto str = static_cast<CFStringRef>(value);
    const auto size = CFStringGetMaximumSizeForEncoding(CFStringGetLength(str), kCFStringEncodingUTF8);
    QByteArray encoded(size + 1, Qt::Uninitialized);
    if (!CFStringGetCString(str, encoded.data(), encoded.size(), kCFStringEncodingUTF8)) return std::nullopt;
    names << QString::fromUtf8(encoded.constData());
  }
  return names;
}

int finder_tag_color(const QString& tag) {
  if (tag.size() < 2 || tag[tag.size() - 2] != QLatin1Char('\n')) return 0;
  return std::clamp(tag.back().digitValue(), 0, 7);
}

int folder_file_tag(const QString& path) {
  const auto tags = finder_tags(QFile::encodeName(path));
  if (!tags) return 0;
  for (const auto& tag : *tags)
    if (const int label = finder_tag_color(tag); label > 0) return label;
  return 0;
}

bool set_folder_file_tag(const QString& path, int label) {
  const auto encoded_path = QFile::encodeName(path);
  auto names = finder_tags(encoded_path);
  if (!names) return false;
  names->removeIf([](const QString& tag) {
    const int color = finder_tag_color(tag);
    return color > 0 && tag.chopped(2) == QString::fromLatin1(kFinderColorNames[color]);
  });
  if (label > 0 && label <= 7)
    names->prepend(QStringLiteral("%1\n%2").arg(QString::fromLatin1(kFinderColorNames[label])).arg(label));
  const auto list = CFArrayCreateMutable(kCFAllocatorDefault, names->size(), &kCFTypeArrayCallBacks);
  if (list == nullptr) return false;
  const auto release_list = qScopeGuard([list] { CFRelease(list); });
  for (const auto& name : *names) {
    const auto utf8 = name.toUtf8();
    const auto value = CFStringCreateWithBytes(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(utf8.constData()),
                                               utf8.size(), kCFStringEncodingUTF8, false);
    if (value == nullptr) return false;
    CFArrayAppendValue(list, value);
    CFRelease(value);
  }
  const auto data = CFPropertyListCreateData(kCFAllocatorDefault, list, kCFPropertyListBinaryFormat_v1_0, 0, nullptr);
  if (data == nullptr) return false;
  const auto release_data = qScopeGuard([data] { CFRelease(data); });
  return setxattr(encoded_path.constData(), kFinderUserTags, CFDataGetBytePtr(data), CFDataGetLength(data), 0,
                  XATTR_NOFOLLOW) == 0;
}

#else
QString folder_file_tag_key(const QString& path) {
  return QStringLiteral("studio/folderTags/") + QString::fromLatin1(QDir::cleanPath(path).toUtf8().toHex());
}

int folder_file_tag(const QString& path) {
  return app_settings().value(folder_file_tag_key(path), 0).toInt();
}

bool set_folder_file_tag(const QString& path, int label) {
  auto settings = app_settings();
  if (label == 0) settings.remove(folder_file_tag_key(path));
  else settings.setValue(folder_file_tag_key(path), label);
  return settings.status() == QSettings::NoError;
}
#endif

bool paste_folder_file(const QString& source, const QDir& folder) {
  const QFileInfo original(source);
  if (!original.isFile() || !folder.exists()) return false;
  auto target = folder.filePath(original.fileName());
  const auto suffix = original.suffix().isEmpty() ? QString() : QLatin1Char('.') + original.suffix();
  for (int copy = 2; QFileInfo::exists(target) || QFileInfo(target).isSymLink(); ++copy)
    target = folder.filePath(QStringLiteral("%1 (%2)%3").arg(original.completeBaseName()).arg(copy).arg(suffix));
  if (!QFile::copy(source, target)) return false;
  if (const int label = folder_file_tag(source); label > 0) set_folder_file_tag(target, label);
  return true;
}
#endif


constexpr int kArtworkSize = 112;
constexpr int kHeaderSpacing = 12;
// The cap of the compact block at the top: the header and the three buttons. Its real width
// is what its widest row asks for, which is the header: the logo, the gap and the widest of
// its text rows on one line. In English at the default text size that is the credit line
// (the credit with the website, a gap, the repository), then the tagline (313 px);
// ui_start_panel_tagline_takes_one_line_and_wraps_when_narrow prints the widths. A longer
// translation or a larger text size wraps the tagline and folds the credit line at this cap
// instead of widening the block further.
constexpr int kColumnMaxWidth = 560;

// Between the credit and the repository on the header's credit line, and between its two
// lines when it folds.
constexpr int kCreditLineGap = 14;
constexpr int kCreditLineFoldGap = 2;
#ifndef Q_OS_WASM
// Space between the buttons and the section.
constexpr int kRecentSectionTopGap = 0;
#endif
// Space over the update status line at the bottom of the panel, while it shows.
constexpr int kUpdateStatusTopGap = 10;
// New, Clipboard and Open: a row under the header, or a column beside it (GitHub issue 750
// follow-up). Beside the header the column starts this far right of the header's text and
// its buttons are this far apart; in the row the buttons are kButtonRowSpacing apart and the
// row sits kButtonRowTopGap under the header.
constexpr int kButtonColumnGap = 28;
constexpr int kButtonColumnSpacing = 8;
constexpr int kButtonRowSpacing = 10;
constexpr int kButtonRowTopGap = 8;
// The panel's margins (all four sides).
constexpr int kPanelMargin = 38;
constexpr int kSideMargin = 56;

// A word-wrapped label whose preferred size is its text on ONE line. QLabel's own hint for
// wrapped text is a narrower box of several lines, so a layout never offered the tagline the
// line it fits on (GitHub issue 750). With this hint the text takes one line whenever the
// column has the room and still wraps when a long translation, a large text size or a narrow
// window leaves less: the minimum stays QLabel's, the width of the longest word.
class OneLineFirstLabel : public QLabel {
 public:
  using QLabel::QLabel;

  QSize sizeHint() const override {
    ensurePolished();
    const auto margins = contentsMargins();
    int advance = 0;
    if (textFormat() == Qt::RichText) {
      // What the text needs unwrapped, laid out the way the label lays it out (no margin).
      QTextDocument document;
      document.setDefaultFont(font());
      document.setDocumentMargin(0);
      document.setHtml(text());
      advance = static_cast<int>(std::ceil(document.idealWidth()));
    } else {
      advance = fontMetrics().horizontalAdvance(text());
    }
    // Two pixels of slack: the advance and the wrapped bounding box round differently.
    const int line = advance + margins.left() + margins.right() + 2 * margin() + 2;
    return {line, heightForWidth(line)};
  }
};

// A label holding one link, which is one Tab stop: arriving by Tab or Shift+Tab goes straight
// to the link, which Enter opens. A plain QLabel takes the first press for itself and shows
// nothing, so the keyboard seemed lost for one Tab (GitHub issue 750). Qt marks the link with
// a faint dotted line the label's edges cut off; this one has the accent outline of every
// other focused control.
class LinkLabel final : public OneLineFirstLabel {
 public:
  using OneLineFirstLabel::OneLineFirstLabel;

 protected:
  void focusInEvent(QFocusEvent* event) override {
    OneLineFirstLabel::focusInEvent(event);
    if (event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason) {
      // Qt's own step to the label's next link; with one link it never leaves the label here.
      focusNextPrevChild(event->reason() == Qt::TabFocusReason);
    }
  }

  void paintEvent(QPaintEvent* event) override {
    OneLineFirstLabel::paintEvent(event);
    if (!hasFocus() || !hasSelectedText()) {
      return;
    }
    // Where the link is: the text laid out as the label lays it out (only while focused).
    const QRectF area = contentsRect();
    QTextDocument document;
    document.setDefaultFont(font());
    document.setDocumentMargin(0);
    document.setHtml(text());
    document.setTextWidth(area.width());
    const qreal top = area.top() + (area.height() - document.size().height()) / 2.0;
    const auto block = document.findBlock(selectionStart());
    const auto block_rect = document.documentLayout()->blockBoundingRect(block);
    const int from = selectionStart() - block.position();
    const int to = from + static_cast<int>(selectedText().size());
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(theme().accent_bright);
    for (int index = 0; block.layout() != nullptr && index < block.layout()->lineCount(); ++index) {
      const auto line = block.layout()->lineAt(index);
      const int first = std::max(from, line.textStart());
      const int last = std::min(to, line.textStart() + line.textLength());
      if (first >= last) {
        continue;
      }
      const QRectF link(QPointF(area.left() + block_rect.left() + line.cursorToX(first),
                                top + block_rect.top() + line.y()),
                        QPointF(area.left() + block_rect.left() + line.cursorToX(last),
                                top + block_rect.top() + line.y() + line.height()));
      const QRectF bounds = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
      painter.drawRoundedRect(link.adjusted(-1.5, 0.0, 1.5, 0.0).intersected(bounds), 2.0, 2.0);
    }
  }
};

// The header's credit line: its parts side by side with a gap while the row has room for all
// of them, else one under the other at the same left edge, each wrapping inside the row if it
// is narrower still. It asks for the one line first, like the labels above. (FlowLayout, which
// the Options bar uses, gives every item its full width and so cut a part wider than the row.)
class CreditLineLayout final : public QLayout {
 public:
  using QLayout::QLayout;
  ~CreditLineLayout() override {
    for (auto* item : items_) {
      delete item;
    }
  }

  void addItem(QLayoutItem* item) override { items_.push_back(item); }
  int count() const override { return static_cast<int>(items_.size()); }
  QLayoutItem* itemAt(int index) const override {
    return index >= 0 && index < count() ? items_[static_cast<std::size_t>(index)] : nullptr;
  }
  QLayoutItem* takeAt(int index) override {
    if (index < 0 || index >= count()) {
      return nullptr;
    }
    auto* item = items_[static_cast<std::size_t>(index)];
    items_.erase(items_.begin() + index);
    return item;
  }
  Qt::Orientations expandingDirections() const override { return {}; }
  bool hasHeightForWidth() const override { return true; }
  int heightForWidth(int width) const override { return arrange(QRect(0, 0, width, 0), false); }
  void setGeometry(const QRect& rect) override {
    QLayout::setGeometry(rect);
    arrange(rect, true);
  }
  QSize sizeHint() const override {
    const int line = one_line_width();
    return {line, arrange(QRect(0, 0, line, 0), false)};
  }
  QSize minimumSize() const override {
    QSize size;
    for (const auto* item : items_) {
      size = size.expandedTo(item->minimumSize());
    }
    return size;
  }

 private:
  int one_line_width() const {
    int line = 0;
    for (const auto* item : items_) {
      line += item->sizeHint().width();
    }
    return line + kCreditLineGap * std::max(0, count() - 1);
  }

  // Places the parts in `rect` (when `apply`) and returns the height they take.
  int arrange(const QRect& rect, bool apply) const {
    const bool one_line = one_line_width() <= rect.width();
    int x = rect.x();
    int y = rect.y();
    int line_height = 0;
    for (auto* item : items_) {
      const int width = std::min(item->sizeHint().width(), std::max(rect.width(), 1));
      const int height = item->hasHeightForWidth() ? item->heightForWidth(width) : item->sizeHint().height();
      if (apply) {
        item->setGeometry(QRect(x, y, width, height));
      }
      if (one_line) {
        x += width + kCreditLineGap;
        line_height = std::max(line_height, height);
      } else {
        y += height + kCreditLineFoldGap;
      }
    }
    return one_line ? line_height : std::max(0, y - rect.y() - kCreditLineFoldGap);
  }

  std::vector<QLayoutItem*> items_;
};

QWidget* thumbnail_slider(RecentFileList* list, const QString& key) {
  auto* group = new QWidget(list->parentWidget());
  auto* row = new QHBoxLayout(group);
  row->setContentsMargins(0, 0, 0, 0);
  row->setSpacing(3);
  row->addWidget(new QLabel(QStringLiteral("−"), group));
  auto* zoom = new QSlider(Qt::Horizontal, group);
  zoom->setObjectName("homeThumbnailSize");
  zoom->setRange(64, 256);
  zoom->setSingleStep(8);
  zoom->setPageStep(24);
  zoom->setMinimumWidth(42);
  zoom->setMaximumWidth(132);
  zoom->setValue(app_settings().value(key, 152).toInt());
  bind_translated_tooltip(zoom, QT_TRANSLATE_NOOP("patchy::ui::MainWindow", "Thumbnail Size"), "patchy::ui::MainWindow");
  zoom->setAccessibleName(zoom->toolTip());
  row->addWidget(zoom);
  row->addWidget(new QLabel(QStringLiteral("+"), group));
  list->set_zoom_handler([zoom](int steps) { zoom->setValue(zoom->value() + steps * zoom->singleStep()); });
  list->set_grid_target_width(zoom->value());
  QObject::connect(zoom, &QSlider::valueChanged, list, [list, key](int size) {
    list->set_grid_target_width(size);
    app_settings().setValue(key, size);
  });
  return group;
}

// Cocoa push buttons use a single-line size hint. The capacity card needs
// room for both text lines, the usage bar and the layout margins.
class ScratchCapacityButton final : public QAbstractButton {
 public:
  using QAbstractButton::QAbstractButton;
  QSize sizeHint() const override { return layout()->sizeHint(); }
  QSize minimumSizeHint() const override { return layout()->minimumSize(); }
 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    if (underMouse() || isDown()) {
      painter.setRenderHint(QPainter::Antialiasing);
      painter.setPen(Qt::NoPen);
      painter.setBrush(palette().brush(QPalette::Midlight));
      painter.drawRoundedRect(rect(), 4, 4);
    }
    if (hasFocus()) {
      QStyleOptionFocusRect option;
      option.initFrom(this);
      option.rect = rect().adjusted(1,1,-1,-1);
      style()->drawPrimitive(QStyle::PE_FrameFocusRect, &option, &painter, this);
    }
  }
};
}  // namespace

StartPanel::StartPanel(QWidget* parent) : QWidget(parent) {
  setObjectName(QStringLiteral("startPanel"));
  // A click on the empty panel (or a label on it) takes focus out of the recent
  // filter, so Ctrl+V reaches Edit > Paste and opens a copied file path. Qt gives
  // click focus to the nearest ancestor that accepts it; Tab never stops here.
  setFocusPolicy(Qt::ClickFocus);

  auto* outer = new QVBoxLayout(this);
  outer->setContentsMargins(kSideMargin, kPanelMargin, kSideMargin, kPanelMargin);
  auto* content_layout = outer;
  // Keep the card and browser actions reachable at 100% scale in short windows.
  // The footer stays outside the scrolling content, as on the desktop panel.
  auto* scroll = new QScrollArea(this);
  scroll->setObjectName(QStringLiteral("startPanelWebScroll"));
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
#ifndef Q_OS_WASM
  scroll->setVerticalScrollBar(new HomePageScrollBar(scroll));
  scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
#endif
  auto* scroll_content = new QWidget(scroll);
  scroll_content->setObjectName(QStringLiteral("startPanelWebContent"));
  content_layout = new QVBoxLayout(scroll_content);
  content_layout->setContentsMargins(0, 0, 0, 0);
  scroll->setWidget(scroll_content);
  outer->addWidget(scroll, 1);

  auto* column = new QWidget(this);
  column_ = column;
  column->setObjectName(QStringLiteral("startPanelColumn"));
  column->setMaximumWidth(ui_text_length(kColumnMaxWidth));
  // No minimum width of its own: the panel's layout works out the block's height for the
  // width it really gives it. With the layout's own minimum (the widest row that cannot
  // shrink) a panel narrower than that measured the wrapped title at a width it never got and
  // cut its last line.
  column->setMinimumWidth(1);
  auto* column_layout = new QVBoxLayout(column);
  column_layout_ = column_layout;
  column_layout->setContentsMargins(0, 0, 0, 0);
  column_layout->setSpacing(14);

#ifndef Q_OS_WASM
  // The panel's rows sit flush: the one gap between the block and the section is spelled out
  // below, so the section's box can run down to the bottom margin with nothing under it.
  const int row_gap = content_layout->spacing();
  content_layout->setSpacing(0);
#endif
#ifdef Q_OS_WASM
  content_layout->addStretch(3);
#else
  content_layout->addSpacing(ui_text_length(12));
#endif
#ifdef Q_OS_WASM
  auto* center_row = new QHBoxLayout();
  center_row->addStretch(1);
#endif
#ifdef Q_OS_WASM
  center_row->addWidget(column);
  center_row->addStretch(1);
#endif
#ifndef Q_OS_WASM
  auto* right = new QHBoxLayout;
  right->setSpacing(ui_text_length(14));
  right->addStretch();
  auto* spaceLabel = new QLabel(this);
  spaceLabel->setObjectName("welcomeScratchCapacity");
  auto* usage = new QProgressBar(this);
  usage->setObjectName("welcomeScratchUsage");
  usage->setTextVisible(false);
  usage->setFixedHeight(7);
  usage->setRange(0, 100);
  auto* scratch = new ScratchCapacityButton(this);
  scratch->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  scratch->setMaximumWidth(ui_text_length(160));
  scratch->setFocusPolicy(Qt::StrongFocus);
  scratch->setObjectName("welcomeScratchSettings");
  scratch->setAccessibleName(QCoreApplication::translate("patchy::ui::MainWindow", "Scratch disk"));
  scratch->setCursor(Qt::PointingHandCursor);
  auto* capacity = new QVBoxLayout(scratch);
  capacity->setContentsMargins(6, 2, 6, 8);
  spaceLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
  usage->setAttribute(Qt::WA_TransparentForMouseEvents);
  capacity->addWidget(spaceLabel);
  capacity->addWidget(usage);
  right->addWidget(scratch);

  auto refreshSpace = [spaceLabel, usage] {
    const QString path = scratch_directory();
    const auto volume = scratch_volume(path);
    const auto total = volume.bytesTotal();
    const auto free = volume.bytesAvailable();
    const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
    const auto label = zh ? QStringLiteral("暂存盘") : QStringLiteral("Scratch disk");
    const bool known = volume.isReady() && total > 0 && free >= 0;
    usage->setVisible(known);
    usage->setAccessibleName(label);
    spaceLabel->parentWidget()->setToolTip(path);
    if (!known) { spaceLabel->setText(label); return; }
    const QLocale locale;
    spaceLabel->setText(label + " " + locale.formattedDataSize(free, 1, QLocale::DataSizeSIFormat));
    usage->setValue(qRound(100.0 * (total - free) / total));
  };
  refreshSpace();
  retranslation_callbacks_.push_back(refreshSpace);
  auto* diskTimer = new QTimer(this);
  connect(diskTimer, &QTimer::timeout, this, [this, refreshSpace] { if (isVisible()) refreshSpace(); });
  diskTimer->start(15000);
#endif
#ifdef Q_OS_WASM
  content_layout->addLayout(center_row);
#else
  auto* quick_row = new QHBoxLayout;
  quick_row->addWidget(studio_scale_control(this));
  quick_row->setAlignment(Qt::AlignRight);
  quick_row->setSpacing(ui_text_length(10));
  auto* language_button = new QToolButton(this);
  language_button->setObjectName(QStringLiteral("welcomeQuickLanguage"));
  language_button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  const auto refresh_language_button = [language_button] {
    const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
    language_button->setText(zh ? QStringLiteral("简中") : QStringLiteral("EN"));
    // Draw flags because Windows may display regional indicators as two letters.
    QPixmap flag(60, 40);
    flag.fill(zh ? QColor("#de2910") : QColor("#fff"));  // color-literal-ok: national flag artwork
    QPainter paint(&flag);
    paint.setRenderHint(QPainter::Antialiasing);
    paint.setPen(Qt::NoPen);
    if (zh) {
      paint.setBrush(QColor("#ffde00"));  // color-literal-ok: national flag artwork
      for (const QPoint center : {QPoint(10,10), QPoint(20,4), QPoint(24,8), QPoint(24,14), QPoint(20,18)}) {
        QPolygonF star;
        for (int n = 0; n < 10; ++n) {
          const double radius = (center.x() == 10 ? 6.0 : 2.0) * (n % 2 ? 0.382 : 1.0);
          star << QPointF(center) + QLineF::fromPolar(radius, 90 + n * 36).p2();
        }
        paint.drawPolygon(star);
      }
    } else {
      for (int i = 0; i < 13; i += 2) paint.fillRect(QRectF(0, i*40./13, 60, 40./13), QColor("#b22234"));  // color-literal-ok: national flag artwork
      paint.fillRect(0,0,26,22,QColor("#3c3b6e"));  // color-literal-ok: national flag artwork
      paint.setBrush(Qt::white);  // color-literal-ok: national flag artwork
      for (int y = 0; y < 9; ++y)
        for (int x = y % 2; x < 11; x += 2) paint.drawEllipse(QPointF(2+x*2.2,2+y*2.25),.8,.8);
    }
    paint.end();
    language_button->setIcon(QIcon(flag));
    language_button->setIconSize({21,14});
    language_button->setToolTip(zh ? QStringLiteral("切换语言（当前：简体中文）")
                                   : QStringLiteral("Switch language (current: English)"));
  };
  refresh_language_button();
  connect(language_button, &QToolButton::clicked, language_button, [refresh_language_button] {
    const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
    LocalizationManager::instance().set_language(zh ? QStringLiteral("en") : QStringLiteral("zh_CN"));
    refresh_language_button();
  });
  retranslation_callbacks_.push_back(refresh_language_button);
  quick_row->addWidget(language_button);

  auto* theme_button = new QToolButton(this);
  theme_button->setObjectName(QStringLiteral("welcomeQuickTheme"));
  theme_button->setToolButtonStyle(Qt::ToolButtonIconOnly);
  // macOS-style half-dark / half-light disc; deliberately not theme-recolored.
  const qreal theme_dpr = devicePixelRatioF();
  const int theme_side = qRound(20 * theme_dpr);
  QPixmap theme_pm(theme_side, theme_side);
  theme_pm.setDevicePixelRatio(theme_dpr);
  theme_pm.fill(Qt::transparent);
  {
    QPainter tp(&theme_pm);
    tp.setRenderHint(QPainter::Antialiasing);
    const QRectF disc(1, 1, 18, 18);
    tp.setPen(QPen(QColor(120, 120, 120), 1));  // color-literal-ok: split light and dark disc depicts both themes at once
    tp.setBrush(QColor(245, 245, 245));  // color-literal-ok: split light and dark disc depicts both themes at once
    tp.drawEllipse(disc);
    tp.setPen(Qt::NoPen);
    tp.setBrush(QColor(40, 40, 45));  // color-literal-ok: split light and dark disc depicts both themes at once
    tp.drawPie(disc, 90 * 16, 180 * 16);
  }
  theme_button->setIcon(QIcon(theme_pm));
  const auto refresh_theme_button = [theme_button] {
    using patchy::ui::ColorSchemePreference;
    const auto pref = patchy::ui::ThemeManager::instance().preference();
    const bool dark = pref == ColorSchemePreference::Dark;
    theme_button->setToolTip(dark ? QStringLiteral("切换到浅色主题")
                                  : QStringLiteral("切换到深色主题"));
  };
  refresh_theme_button();
  connect(theme_button, &QToolButton::clicked, theme_button, [refresh_theme_button] {
    using patchy::ui::ColorSchemePreference;
    auto& manager = patchy::ui::ThemeManager::instance();
    const auto next = manager.preference() == ColorSchemePreference::Dark
                          ? ColorSchemePreference::Light
                          : ColorSchemePreference::Dark;
    manager.set_preference(next, true);
    refresh_theme_button();
  });
  QObject::connect(&patchy::ui::ThemeManager::instance(), &patchy::ui::ThemeManager::color_scheme_changed,
                   theme_button, refresh_theme_button);
  quick_row->addWidget(theme_button);
  auto* prefs = new QToolButton(this);
  prefs->setObjectName("welcomePreferences");
  prefs->setIcon(themed_svg_icon("gear"));
  connect(&ThemeManager::instance(), &ThemeManager::color_scheme_changed, prefs, [prefs] {
    prefs->setIcon(themed_svg_icon("gear"));
  });
  retranslation_callbacks_.push_back([prefs] {
    prefs->setToolTip(project_ledger::label("设置", "Settings"));
  });
  quick_row->addWidget(prefs);
  desktop_header_ = new QBoxLayout(QBoxLayout::LeftToRight);
  desktop_header_->setAlignment(Qt::AlignRight);
  desktop_header_->addLayout(right);
  desktop_header_->addLayout(quick_row);
  desktop_header_->setSpacing(ui_text_length(16));
  content_layout->addLayout(desktop_header_);
  content_layout->addSpacing(ui_text_length(24));
  content_layout->addWidget(column);
#endif
#ifndef Q_OS_WASM
  content_layout->addSpacing(std::max(row_gap, 0));
#endif
  // The Recent Files section and the stretch under it follow once they are built (below).

  // About-style header: the logo card beside the title, the version, the tagline and one credit
  // line (GitHub issue 750 moved the credit and the links up from the footer, then onto one
  // line, then the version up under the title).
  auto* header_row = new QHBoxLayout();
  header_row_ = header_row;
  header_row->setSpacing(kHeaderSpacing);
  auto* artwork = new SplashArtwork(column);
  artwork->setObjectName(QStringLiteral("startPanelArtwork"));
  artwork->setFixedSize(kArtworkSize, kArtworkSize);
#ifdef Q_OS_WASM
  header_row->addStretch(1);
#endif
  header_row->addWidget(artwork, 0, Qt::AlignVCenter);
  auto* header_text = new QVBoxLayout();
  header_text_ = header_text;
  header_text->setSpacing(4);
  auto* title = new OneLineFirstLabel(tr("Patchy Image Editor"), column);
  bind_translated_text(title, QT_TR_NOOP("Patchy Image Editor"), "patchy::ui::StartPanel");
  retranslation_callbacks_.push_back([title] {
    title->setText(project_ledger::label("Patchy Station 图像编辑器","Patchy Station Image Editor"));
  });
  title->setObjectName(QStringLiteral("startPanelTitle"));
  title->installEventFilter(this);
  title->setWordWrap(true);
  auto* tagline = new OneLineFirstLabel(tr("Open source photo editing. Free forever, no subscriptions."), column);
  bind_translated_text(tagline, QT_TR_NOOP("Open source photo editing. Free forever, no subscriptions."), "patchy::ui::StartPanel");
  tagline->setObjectName(QStringLiteral("startPanelTagline"));
  tagline->setWordWrap(true);
#ifndef Q_OS_WASM
  retranslation_callbacks_.push_back([tagline] {
    tagline->setText(project_ledger::label("开源照片编辑。永久免费，无需订阅。", "Open source photo editing. Free forever, no subscriptions."));
  });
#endif

  auto* version = new OneLineFirstLabel(column);
  version->setObjectName(QStringLiteral("startPanelVersion"));
  version->setTextFormat(Qt::PlainText);
  version->setWordWrap(true);
  retranslation_callbacks_.push_back([version] {
    if (!LocalizationManager::instance().current_language().startsWith("zh")) {
      version->setText(tr("Version %1 (built %2)").arg(QStringLiteral(PATCHY_VERSION), build_timestamp_text()));
    } else {
      version->setText(QStringLiteral("Patchy Station %1   ·   %2 %3").arg(QStringLiteral(PATCHY_VERSION),
        project_ledger::label("构建时间", "Built"), build_timestamp_text()));
    }
    version->updateGeometry();
  });

  // One line under the tagline (Seth, November 2026):
  //   Created by Seth A. Robinson (rtsoft.com)   GitHub: SethRobinson/Patchy
  // The name is plain text; the website and the repository are the two links, in the themed
  // link color. The existing "Created by %1" and "GitHub: %1" translations are reused: the
  // name with the website in parentheses goes into the credit's %1. The contributor credits
  // live in the About dialog only (Seth, October 2026).
  const auto make_credit_label = [this, column](const char* object_name, const char* source, const QString& argument) {
    auto* label = new LinkLabel(column);
    label->setObjectName(QString::fromLatin1(object_name));
    label->setTextFormat(Qt::RichText);
    label->setWordWrap(true);  // only when the row is narrower than this part alone
    label->setTextInteractionFlags(Qt::TextBrowserInteraction);
    label->setOpenExternalLinks(true);
    retranslation_callbacks_.push_back([label, source, argument] {
      set_themed_label_text(*label, tr(source).arg(argument));
      label->updateGeometry();
    });
    return label;
  };
  const auto website_link = QStringLiteral("<a style=\"color:@link_text; text-decoration:none;\" "
                                           "href=\"https://rtsoft.com\">rtsoft.com</a>");
  const auto github_link = QStringLiteral("<a style=\"color:@link_text; text-decoration:none;\" "
                                          "href=\"https://github.com/SethRobinson/Patchy\">SethRobinson/Patchy</a>");
  // The two parts share the line and fold onto two, between them, when the header is narrower
  // than both (a small window, a larger text size, a long translation).
  auto* home_row = new QWidget(column);
  home_row->setObjectName(QStringLiteral("startPanelHomeRow"));
  auto* home_layout = new CreditLineLayout(home_row);
  home_layout->setContentsMargins(0, 0, 0, 0);
  auto* original = make_credit_label("startPanelCredit", QT_TR_NOOP("Created by %1"), {});
  home_layout->addWidget(original);
  retranslation_callbacks_.push_back([original, website_link, github_link] {
    const auto credit = LocalizationManager::instance().current_language().startsWith("zh")
        ? QStringLiteral("原版由 Seth A. Robinson（%1）制作，仓库：%2").arg(website_link, github_link)
        : QStringLiteral("Original by Seth A. Robinson (%1) · %2").arg(website_link, tr("GitHub: %1").arg(github_link));
    set_themed_label_text(*original, credit);
  });

  auto* titleLine = new QHBoxLayout;
  titleLine->setSpacing(6);
  titleLine->addWidget(title);
  auto* beta = new QLabel(QStringLiteral(STATION_BETA_SUFFIX).trimmed(), column);
  beta->setObjectName("homeBeta");
  beta->setVisible(!beta->text().isEmpty());
  titleLine->addWidget(beta);
  titleLine->addStretch();
  header_text->addLayout(titleLine);
  header_text->addSpacing(2);
  header_text->addWidget(tagline);
  header_text->addSpacing(4);
  header_text->addWidget(home_row);
  const auto fork_link = QStringLiteral("<a style=\"color:@link_text; text-decoration:none;\" "
                                        "href=\"https://github.com/cybershenyi/Patchy-Station\">Patchy Station</a>");
  const auto fork_credit = make_credit_label("startPanelFork", QT_TR_NOOP("Studio fork: %1"),
                                              fork_link);
  retranslation_callbacks_.push_back([fork_credit, fork_link] {
    set_themed_label_text(*fork_credit, tr("Studio fork: %1").arg(fork_link));
  });
  header_text->addWidget(fork_credit);
#ifndef Q_OS_WASM
  home_row->hide();
  fork_credit->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  retranslation_callbacks_.push_back([fork_credit, github_link, fork_link] {
    set_themed_label_text(*fork_credit, project_ledger::label("原版 ", "Original ") +
        QString(github_link).replace(">SethRobinson/Patchy<", ">Seth A. Robinson<") +
        project_ledger::label("　·　定制分支 ", "  ·  Studio fork ") + fork_link);
  });
#endif
  auto* buildLine = new QHBoxLayout;
  buildLine->setSpacing(5);
  buildLine->addWidget(version);
  header_text->addLayout(buildLine);
  header_text->setSpacing(5);
  header_text->addStretch(1);
  header_row->addLayout(header_text);
  header_row->addStretch(1);
  column_layout->addLayout(header_row);

  // The three buttons share one box, which update_buttons_placement turns into a column
  // beside the header or a row under it and moves between the two places. Both are layouts of
  // `column`, so the buttons never change parent (and are never hidden by a move).
  buttons_ = new QWidget(column);
  buttons_->setObjectName(QStringLiteral("startPanelButtons"));
  // Never narrower than the buttons ask for: beside a header at the block's cap (a long
  // translation) the header gives way, not the buttons.
  buttons_->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Preferred);
  buttons_layout_ = new QBoxLayout(QBoxLayout::LeftToRight, buttons_);
  buttons_layout_->setSpacing(kButtonRowSpacing);
  buttons_layout_->setContentsMargins(0, kButtonRowTopGap, 0, 0);
  auto* new_button = new QPushButton(tr("New..."), buttons_);
  bind_translated_text(new_button, QT_TR_NOOP("New..."), "patchy::ui::StartPanel");
  new_button->setObjectName(QStringLiteral("startPanelNewButton"));
  // Primary fills can stay dark even in a light theme. Neutral buttons
  // still use the panel foreground, including the disabled state.
  const auto refresh_new_ink = [new_button] {
    const auto& colors = theme();
    const auto ink = [](const QColor& fill) {
      return qGray(fill.rgb()) < 128 ? QStringLiteral("#ffffff") : QStringLiteral("#161616");
    };
    new_button->setStyleSheet(QStringLiteral(
        "QPushButton:enabled {color:%1;} QPushButton:enabled:hover {color:%2;}")
        .arg(ink(colors.primary_bg), ink(colors.primary_hover_bg)));
  };
  connect(&ThemeManager::instance(), &ThemeManager::color_scheme_changed, new_button, refresh_new_ink);
  refresh_new_ink();
  new_button->setCursor(Qt::PointingHandCursor);
  // Runs File > Open from Clipboard and follows its enabled state (GitHub issue 626);
  // MainWindow wires both through set_clipboard_available and open_clipboard_requested.
  // The browser build hides that command (its clipboard cache can be stale), so the
  // button is hidden there too.
  clipboard_button_ = new QPushButton(tr("Clipboard"), buttons_);
  bind_translated_text(clipboard_button_, QT_TR_NOOP("Clipboard"), "patchy::ui::StartPanel");
  clipboard_button_->setToolTip(tr("New document from the image on the clipboard"));
  bind_translated_tooltip(clipboard_button_, QT_TR_NOOP("New document from the image on the clipboard"),
                          "patchy::ui::StartPanel");
  clipboard_button_->setObjectName(QStringLiteral("startPanelClipboardButton"));
  clipboard_button_->setCursor(Qt::PointingHandCursor);
  clipboard_button_->setEnabled(false);
#ifdef Q_OS_WASM
  clipboard_button_->setVisible(false);
#endif
  auto* open_button = new QPushButton(tr("Open..."), buttons_);
  bind_translated_text(open_button, QT_TR_NOOP("Open..."), "patchy::ui::StartPanel");
  open_button->setObjectName(QStringLiteral("startPanelOpenButton"));
  open_button->setCursor(Qt::PointingHandCursor);
  return_button_ = new QPushButton(this);
  bind_translated_tooltip(return_button_, QT_TR_NOOP("Return to editor"), "patchy::ui::StartPanel");
  return_button_->setObjectName(QStringLiteral("startPanelReturnButton"));
  return_button_->setCursor(Qt::PointingHandCursor);
  return_button_->setStyleSheet("QPushButton { border: 1px solid transparent; background: transparent; border-radius: 4px; } QPushButton:hover { border-color: palette(midlight); }");
  bind_return_arrow(*return_button_);
  return_button_->setAccessibleName(return_button_->toolTip());
  return_button_->setFocusPolicy(Qt::StrongFocus);
  return_button_->hide();
  connect(return_button_, &QPushButton::clicked, this, &StartPanel::return_requested);
  for (auto* button : {new_button, clipboard_button_, open_button}) {
    // Tab reaches them; a click does not take the keyboard from the filter field, so only
    // the control Tab or the panel itself put there shows the focus outline.
    button->setFocusPolicy(Qt::TabFocus);
    buttons_layout_->addWidget(button);
  }
  // Under the header to start with: a row of its own width (no stretches, whose spacing cost
  // 20 px), centered. The first resize decides where it belongs.
#ifdef Q_OS_WASM
  column_layout->addWidget(buttons_, 0, Qt::AlignHCenter);
#else
  column_layout->addWidget(buttons_);
  buttons_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  auto* dropHint = new OneLineFirstLabel(column);
  dropHint->setObjectName("homeDropHint");
  dropHint->setWordWrap(true);
  dropHint->setMinimumWidth(1);
  retranslation_callbacks_.push_back([dropHint] {
    dropHint->setText(project_ledger::label("也可以将照片或 PSD 拖到此处", "Drop photos or PSD files here"));
  });

  buttons_layout_->addWidget(dropHint, 1);
#endif
  auto* shortcuts = new QPushButton(column);
  shortcuts->setObjectName("welcomeHotkeys");
  shortcuts->setCursor(Qt::PointingHandCursor);
#ifdef Q_OS_WASM
  column_layout->addWidget(shortcuts, 0, Qt::AlignHCenter);
#else
  shortcuts->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  right->addWidget(shortcuts);
  auto* updates = new QPushButton(column);
  updates->setObjectName("welcomeToggleNotes");
  retranslation_callbacks_.push_back([updates] {
    updates->setText(project_ledger::label("更新日志", "What's New"));
  });
  connect(updates, &QPushButton::clicked, this, [this] {
    auto settings = app_settings();
    patchy::ui::show_whats_new(*window(), settings, QStringLiteral(PATCHY_VERSION));
  });
  const auto compact = [this, column](const char* cn, const char* en, const char* id) {
    auto* button = new QPushButton(column);
    button->setObjectName(QString::fromLatin1(id));
    button->setProperty("homeCompact", true);
    button->setCursor(Qt::PointingHandCursor);
    retranslation_callbacks_.push_back([button,cn,en] { button->setText(project_ledger::label(cn,en)); });
    return button;
  };
  auto* check = compact("检查更新", "Check for updates", "homeCheckUpdates");
  connect(check, &QPushButton::clicked, this, [this,check] {
    check->setEnabled(false);
    request_update_check(this, QStringLiteral(PATCHY_VERSION), [this,check](UpdateCheckResult result) {
      check->setEnabled(true);
      QMessageBox::information(this, check->text(), update_check_status_text(result));
    });
  });
  updates->setProperty("homeCompact", true);
  updates->setCursor(Qt::PointingHandCursor);
  buildLine->addWidget(check);
  buildLine->addWidget(updates);
  buildLine->addStretch();
  auto* delivery = compact("交付设置", "Delivery settings", "homeDelivery");
  auto* todayButton = compact("今日归档", "Today’s archive", "homeToday");
  auto* actions = new QHBoxLayout;
  actions->setSpacing(5);
  actions->addWidget(delivery);
  actions->addWidget(todayButton);
  actions->addStretch();
  column_layout->addLayout(actions);
  connect(delivery, &QPushButton::clicked, this, [this] {
    if (configure_studio_folders(this)) rebuild_folder_cards_();
  });
  content_layout->addSpacing(ui_text_length(14));
#endif
#ifdef Q_OS_WASM
  constexpr auto drop_hint_text = QT_TR_NOOP("Drop images anywhere on this page to open them.");
  auto* drop_hint = new OneLineFirstLabel(tr(drop_hint_text), column);
  drop_hint->setObjectName(QStringLiteral("startPanelImageDropHint"));
  drop_hint->setTextFormat(Qt::PlainText);
  drop_hint->setWordWrap(true);
  drop_hint->setAlignment(Qt::AlignCenter);
  bind_translated_text(drop_hint, drop_hint_text, "patchy::ui::StartPanel");
  column_layout->addWidget(drop_hint);
  column_layout->addSpacing(6);

  auto* desktop_card = new QWidget(column);
  desktop_card->setObjectName(QStringLiteral("startPanelDesktopCard"));
  desktop_card->setAttribute(Qt::WA_StyledBackground);
  auto* desktop_layout = new QVBoxLayout(desktop_card);
  desktop_layout->setContentsMargins(20, 20, 20, 20);
  desktop_layout->setSpacing(12);
  const auto add_desktop_label = [desktop_card, desktop_layout](const char* source, const char* name) {
    auto* label = new QLabel(tr(source), desktop_card);
    label->setObjectName(QString::fromLatin1(name));
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setAlignment(Qt::AlignCenter);
    bind_translated_text(label, source, "patchy::ui::StartPanel");
    desktop_layout->addWidget(label);
    return label;
  };
  add_desktop_label(QT_TR_NOOP("More power on your desktop"), "startPanelDesktopTitle");
  add_desktop_label(QT_TR_NOOP("More features, nearly 400 G'MIC filters, faster editing, and full access to your "
                               "system fonts."),
                    "startPanelDesktopDescription");

  auto* download_button = new QPushButton(desktop_card);
  download_button->setObjectName(QStringLiteral("startPanelDesktopDownloadButton"));
  download_button->setCursor(Qt::PointingHandCursor);
  download_button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
  // A wrapping label keeps long translations inside the button at narrow widths.
  // The button retains normal keyboard activation and owns the accessible name.
  auto* download_layout = new QVBoxLayout(download_button);
  download_layout->setContentsMargins(16, 10, 16, 10);
  auto* download_label = new QLabel(tr("Download Patchy for Desktop"), download_button);
  download_label->setObjectName(QStringLiteral("startPanelDesktopDownloadLabel"));
  download_label->setTextFormat(Qt::PlainText);
  download_label->setWordWrap(true);
  download_label->setAlignment(Qt::AlignCenter);
  download_label->setAttribute(Qt::WA_TransparentForMouseEvents);
  bind_translated_text(download_label, QT_TR_NOOP("Download Patchy for Desktop"), "patchy::ui::StartPanel");
  download_layout->addWidget(download_label);
  retranslation_callbacks_.push_back([download_button, download_label] {
    download_button->setAccessibleName(download_label->text());
  });
  connect(download_button, &QPushButton::clicked, this, [] { open_desktop_download_page(); });
  desktop_layout->addWidget(download_button);
  add_desktop_label(QT_TR_NOOP("Free · Windows, macOS & Linux"), "startPanelDesktopPlatforms");
  column_layout->addWidget(desktop_card);
#endif

  // The Recent Files section: its header row over the box. On the desktop it is its own row
  // of the panel, under the compact block, and grows with the window in both directions (see
  // the end of this constructor); the browser build, which keeps no recent files, leaves it in
  // the column where it always was.
  recent_section_ = new QWidget(this);
  recent_section_->setObjectName(QStringLiteral("startPanelRecentSection"));
  auto* section_layout = new QVBoxLayout(recent_section_);
  section_layout->setSpacing(14);
#ifdef Q_OS_WASM
  section_layout->setContentsMargins(0, 0, 0, 0);
#else
  section_layout->setContentsMargins(0, kRecentSectionTopGap, 0, 0);
  // Never taller than its entries need (Maximum: the size hint is the ceiling), as wide as
  // the row lets it be up to the cap update_recent_section_width sets.
  recent_section_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
#endif

  // Section header: the label and the Clear button on the left, then the name filter riding
  // the empty space and the List and Grid view buttons, which end at the list's right edge.
  auto* recent_header = new QHBoxLayout();
  recent_header_ = recent_header;
  recent_header->setSpacing(5);
  recent_label_ = new QLabel(tr("Recent Files"), column);
  bind_translated_text(recent_label_, QT_TR_NOOP("Recent Files"), "patchy::ui::StartPanel");
  recent_label_->setObjectName(QStringLiteral("startPanelRecentLabel"));
  recent_header->addWidget(recent_label_);
  // Away from List and Grid, so a click meant for them never clears the list; MainWindow asks
  // first all the same, because the list cannot be brought back.
  recent_clear_button_ = new QToolButton(column);
  recent_clear_button_->setObjectName(QStringLiteral("startPanelRecentClearButton"));
  recent_clear_button_->setText(tr("Clear"));
  bind_translated_text(recent_clear_button_, QT_TR_NOOP("Clear"), "patchy::ui::StartPanel");
  recent_clear_button_->setToolTip(tr("Clear Recent Files"));
  bind_translated_tooltip(recent_clear_button_, QT_TR_NOOP("Clear Recent Files"), "patchy::ui::StartPanel");
  recent_clear_button_->setAutoRaise(true);
  recent_clear_button_->setCursor(Qt::PointingHandCursor);
  recent_clear_button_->setFixedHeight(ui_text_length(24));
  recent_clear_button_->setFocusPolicy(Qt::TabFocus);
  connect(recent_clear_button_, &QToolButton::clicked, this, &StartPanel::clear_recent_files_requested);
  recent_header->addWidget(recent_clear_button_);
  auto* countButton = new QToolButton(this);
  countButton->setObjectName("recentCountButton");
  countButton->setPopupMode(QToolButton::InstantPopup);
  countButton->setMinimumWidth(countButton->fontMetrics().horizontalAdvance("200") + ui_text_length(36));
  countButton->setFixedHeight(ui_text_length(24));
  auto* counts = new QMenu(countButton);
  counts->setMinimumWidth(countButton->fontMetrics().horizontalAdvance("200") + ui_text_length(72));
  countButton->setMenu(counts);
  auto* choices = new QActionGroup(counts);
  const int limit = app_settings().value("studio/recentLimit", 50).toInt();
  for (const int n : {50, 100, 200}) {
    auto* action = counts->addAction(QString::number(n));
    choices->addAction(action);
    action->setCheckable(true);
    action->setChecked(n == limit);
    if (action->isChecked()) countButton->setText(action->text());
    connect(action, &QAction::triggered, this, [this, countButton, n] {
      countButton->setText(QString::number(n));
      app_settings().setValue("studio/recentLimit", n);
      rebuild_recent_rows();
    });
  }
  recent_header->insertWidget(1, countButton);
  recent_header->addStretch(1);
  recent_filter_edit_ = new QLineEdit(column);
  recent_filter_edit_->setObjectName(QStringLiteral("startPanelRecentFilterEdit"));
  recent_filter_edit_->setClearButtonEnabled(true);
  recent_filter_edit_->setPlaceholderText(tr("Filter recent files..."));
  bind_translated_text(recent_filter_edit_, QT_TR_NOOP("Filter recent files..."), "patchy::ui::StartPanel");
  recent_filter_edit_->setFixedHeight(ui_text_length(24));
  recent_filter_edit_->installEventFilter(this);
  recent_filter_edit_->setMinimumWidth(ui_text_length(140));
  recent_filter_edit_->setMaximumWidth(ui_text_length(230));
  recent_header->addWidget(recent_filter_edit_, 1);
  // The Sort menu and its direction button (GitHub issue 793): one key at a time over one flat
  // list (docs/legal-constraints-interface.md, "Home Screen recent files"). They sit between
  // the filter and List and Grid while the header holds them, else on a line of their own under
  // the header (place_recent_sort_controls), so the panel's narrowest width does not grow.
  // A layout, not a widget of its own: the buttons are the section's children like Clear, List
  // and Grid, and get the height the header row gives them. In a wrapper widget they were cut
  // off at the bottom (GitHub issue 793 follow-up): the application's QToolButton rule makes
  // every one of these buttons 28 px tall at the default size, past the fixed height set here,
  // and the wrapper was laid out 26 px tall.
  recent_sort_pair_ = new QHBoxLayout();
  recent_sort_pair_->setContentsMargins(0, 0, 0, 0);
  recent_sort_pair_->setSpacing(2);
  recent_sort_button_ = new QToolButton(column);
  recent_sort_button_->setObjectName(QStringLiteral("startPanelRecentSortButton"));
  recent_sort_button_->setPopupMode(QToolButton::InstantPopup);
  recent_sort_button_->setAutoRaise(true);
  recent_sort_button_->setCursor(Qt::PointingHandCursor);
  recent_sort_button_->setFixedHeight(ui_text_length(24));
  recent_sort_button_->setFocusPolicy(Qt::TabFocus);
  recent_sort_menu_ = new QMenu(recent_sort_button_);
  recent_sort_menu_->setObjectName(QStringLiteral("startPanelRecentSortMenu"));
  auto* sort_keys = new QActionGroup(recent_sort_menu_);
  sort_keys->setExclusive(true);
  for (const auto& [key, name] : std::initializer_list<std::pair<RecentFileSortKey, const char*>>{
           {RecentFileSortKey::Recent, "startPanelRecentSortRecentAction"},
           {RecentFileSortKey::Name, "startPanelRecentSortNameAction"},
           {RecentFileSortKey::Type, "startPanelRecentSortTypeAction"},
           {RecentFileSortKey::FileSize, "startPanelRecentSortSizeAction"}}) {
    auto* action = recent_sort_menu_->addAction(QString());
    action->setObjectName(QString::fromLatin1(name));
    action->setCheckable(true);
    action->setMenuRole(QAction::NoRole);
    action->setData(static_cast<int>(key));
    sort_keys->addAction(action);
    const RecentFileSortKey chosen = key;
    connect(action, &QAction::triggered, this, [this, chosen] {
      // Another key starts in its own order; the same key keeps its direction.
      set_recent_sort(chosen, chosen == recent_sort_key_ ? recent_sort_reversed_ : false);
    });
  }
  recent_sort_button_->setMenu(recent_sort_menu_);
  recent_sort_pair_->addWidget(recent_sort_button_);
  recent_sort_direction_button_ = new QToolButton(column);
  recent_sort_direction_button_->setObjectName(QStringLiteral("startPanelRecentSortDirectionButton"));
  recent_sort_direction_button_->setAutoRaise(true);
  recent_sort_direction_button_->setCursor(Qt::PointingHandCursor);
  recent_sort_direction_button_->setFixedHeight(ui_text_length(24));
  recent_sort_direction_button_->setFocusPolicy(Qt::TabFocus);
  connect(recent_sort_direction_button_, &QToolButton::clicked, this,
          [this] { set_recent_sort(recent_sort_key_, !recent_sort_reversed_); });
  recent_sort_pair_->addWidget(recent_sort_direction_button_);
  recent_header->addLayout(recent_sort_pair_);
#ifndef Q_OS_WASM
  recent_sort_key_ =
      recent_file_sort_key_from_token(stored_start_panel_recent_sort_key()).value_or(RecentFileSortKey::Recent);
  recent_sort_reversed_ = stored_start_panel_recent_sort_reversed();
#endif
  // The view pair every list-or-grid picker in Patchy has (the Shapes picker, Layer Style >
  // Styles): two text buttons, the current view's checked.
  const auto make_view_button = [column](const char* name, const char* text, const char* tooltip) {
    auto* button = new QToolButton(column);
    button->setObjectName(QString::fromLatin1(name));
    button->setText(tr(text));
    bind_translated_text(button, text, "patchy::ui::StartPanel");
    button->setToolTip(tr(tooltip));
    bind_translated_tooltip(button, tooltip, "patchy::ui::StartPanel");
    button->setProperty("homeViewButton", true);
    button->setCheckable(true);
    button->setAutoRaise(true);
    button->setCursor(Qt::PointingHandCursor);
    button->setFixedHeight(ui_text_length(24));
    return button;
  };
  recent_list_view_button_ =
      make_view_button("startPanelRecentListViewButton", QT_TR_NOOP("List"),
                       QT_TR_NOOP("Show the recent files as a list with their folders"));
  recent_grid_view_button_ =
      make_view_button("startPanelRecentGridViewButton", QT_TR_NOOP("Grid"),
                       QT_TR_NOOP("Show the recent files as a grid of thumbnails"));
  auto* view_buttons = new QButtonGroup(this);
  view_buttons->setExclusive(true);
  view_buttons->addButton(recent_list_view_button_);
  view_buttons->addButton(recent_grid_view_button_);
  auto* view_row = new QHBoxLayout();
  view_row->setSpacing(2);
  view_row->addWidget(recent_grid_view_button_);
  view_row->addWidget(recent_list_view_button_);
  recent_header->addLayout(view_row);
  // The header and, in a narrow panel, the Sort pair's own line under it, right-aligned.
  auto* header_block = new QVBoxLayout();
  header_block->setSpacing(6);
  header_block->addLayout(recent_header);
  // A layout of the same widget as the header, so moving the pair between the two never
  // reparents it (which would move it in the Tab order). With only its stretch it is empty
  // and takes no height or spacing.
  recent_sort_line_ = new QHBoxLayout();
  recent_sort_line_->setContentsMargins(0, 0, 0, 0);
  recent_sort_line_->addStretch(1);
  header_block->addLayout(recent_sort_line_);
  section_layout->addLayout(header_block);

  recent_thumbnails_ = new RecentThumbnailCache(this);
  // Preferences > Application: whether recent files on network locations are read for their
  // pictures. MainWindow passes a change on (set_network_thumbnails_enabled).
  recent_thumbnails_->set_network_reads_enabled(stored_start_panel_network_thumbnails());
  recent_list_ = new RecentFileList(recent_section_, kMaxRecentEntries);
  recent_list_->setObjectName(QStringLiteral("startPanelRecentList"));
#ifndef Q_OS_WASM
  recent_list_->setDragDropMode(QAbstractItemView::DragOnly);
  recent_list_->setDefaultDropAction(Qt::CopyAction);
  recent_zoom_ = thumbnail_slider(recent_list_, "studio/home/recent/zoom");
  auto* settingsButton = compact("视图设置", "View settings", "homeViewSettings");
  settingsButton->setCheckable(true);
  recent_header->removeItem(view_row);
  recent_header->insertLayout(3, view_row);
  recent_header->insertWidget(4, settingsButton);
  auto* options = new QWidget(recent_section_);
  options->setObjectName("homeViewOptions");
  auto* optionRow = new QHBoxLayout(options);
  optionRow->setContentsMargins(0,0,0,0);
  recent_header->removeItem(recent_sort_pair_);
  recent_sort_pair_->setParent(nullptr);
  optionRow->addWidget(recent_zoom_);
  optionRow->addWidget(recent_filter_edit_);
  optionRow->addLayout(recent_sort_pair_);
  optionRow->addStretch();
  header_block->addWidget(options);
  options->hide();
  connect(settingsButton, &QPushButton::toggled, options, &QWidget::setVisible);
  retranslation_callbacks_.push_back([this] {
    recent_label_->setText(project_ledger::label("最近项目", "Recent projects"));
  });
#endif
  retranslation_callbacks_.push_back([this] {
    recent_list_->set_remove_handler([this](const QString& path) { emit recent_file_remove_requested(path); },
                                     tr("Remove from Recent Files"));
  });
  // A picture arrived from the worker: its own cell repaints, nothing else.
  connect(recent_thumbnails_, &RecentThumbnailCache::thumbnail_changed, this,
          [this](const QString& path) {
            // The cache names a picture by its cleaned path; a row whose stored text differs
            // (a path with ".." in it) is not found by name and repaints with the viewport.
            if (!recent_list_->update_path(path)) {
              recent_list_->viewport()->update();
            }
          });
  connect(recent_list_view_button_, &QToolButton::clicked, this, [this] { set_recent_grid_view(false); });
  connect(recent_grid_view_button_, &QToolButton::clicked, this, [this] { set_recent_grid_view(true); });
#ifndef Q_OS_WASM
  recent_grid_view_ = stored_start_panel_recent_grid_view();
#endif
  recent_list_->enable_keyboard_rows();
  recent_list_->installEventFilter(this);  // Enter opens the selected file
  section_layout->addWidget(recent_list_);
#ifdef Q_OS_WASM
  column_layout->addWidget(recent_section_);
#endif

#ifdef Q_OS_WASM
  // Browser guidance. The privacy sentence is deliberate:
  // browser apps get assumed to upload, and this one never does.
  auto* wasm_note = new QLabel(column);
  wasm_note->setObjectName(QStringLiteral("startPanelWasmNote"));
  wasm_note->setTextFormat(Qt::RichText);
  wasm_note->setWordWrap(true);
  wasm_note->setAlignment(Qt::AlignHCenter);
  wasm_note->setTextInteractionFlags(Qt::TextBrowserInteraction);
  wasm_note->setOpenExternalLinks(true);
  retranslation_callbacks_.push_back([wasm_note] {
    set_themed_label_text(*wasm_note,
                          tr("Everything runs locally in your browser. Nothing you make is ever sent online.") +
                              QStringLiteral("<br/>") +
                              tr("Drop a font file or a zip of fonts here to use your own fonts."));
  });
  column_layout->addSpacing(2);
  column_layout->addWidget(wasm_note);
#else
  section_layout->setSpacing(5);
  // Older releases persisted a short fixed viewport. Use the remaining page height.
  recent_list_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  auto* ledger=project_ledger::dashboard(this);
  content_layout->addSpacing(ui_text_length(10));
  content_layout->addWidget(ledger);
  ledger->setVisible(app_settings().value("studio/showLedgerOnWelcome",false).toBool());
  retranslation_callbacks_.push_back([ledger]{ledger->retranslate();});
  auto* divider = new QFrame;
  divider->setFrameShape(QFrame::HLine);
  divider->setObjectName("homeDivider");
  content_layout->addWidget(divider);
  content_layout->addSpacing(7);
  auto* browser = new QHBoxLayout;
  browser->setSpacing(8);
  content_layout->addLayout(browser, 1);
  auto* sidebar = new QWidget;
  sidebar->setObjectName("homeSidebar");
  sidebar->setAcceptDrops(true);
  sidebar->installEventFilter(this);
  sidebar->setFixedWidth(ui_text_length(155));
  auto* rail = new QVBoxLayout(sidebar);
  rail->setContentsMargins(0,0,7,0);
  rail->setSpacing(6);
  auto* recent = compact("最近项目", "Recent projects", "homeRecent");
  recent->setCheckable(true);
  rail->addWidget(recent, 0, Qt::AlignLeft);
  auto* exports = compact("交付目录", "Delivery folder", "homeExports");
  exports->setCheckable(true);
  rail->addWidget(exports, 0, Qt::AlignLeft);
  auto* pinned = new QLabel(sidebar);
  retranslation_callbacks_.push_back([pinned] { pinned->setText(project_ledger::label("固定项目", "Pinned projects")); });
  rail->addWidget(pinned);
  auto* pins = new QListWidget(sidebar);
  pins->setObjectName("homePins");
  pins->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  pins->setTextElideMode(Qt::ElideMiddle);
  pins->setContextMenuPolicy(Qt::CustomContextMenu);
  pins->setIconSize(QSize(16,16));
  rail->addWidget(pins);
  auto* pin = compact("＋ 固定", "+ Pin", "homePin");
  rail->addWidget(pin, 0, Qt::AlignLeft);
  rail->addStretch();
  browser->addWidget(sidebar);
  recent_section_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  browser->addWidget(recent_section_, 1);
  auto* library = new QWidget;
  library->setObjectName("homeFolderLibrary");
  browser->addWidget(library, 1);
  auto* cards = new QVBoxLayout(library);
  cards->setContentsMargins(0,0,0,0);
  const auto folder_locations = std::make_shared<QHash<QString, QString>>();
  const auto openFolder = [this](const QString& path) {
    setProperty("homeLocation", path);
    rebuild_folder_cards_();
  };
  connect(recent, &QPushButton::clicked, this, [openFolder] { openFolder({}); });
  connect(exports, &QPushButton::clicked, this, [openFolder] { openFolder(QStringLiteral(":exports")); });
  connect(todayButton, &QPushButton::clicked, this, [openFolder] { openFolder(QStringLiteral(":today")); });
  connect(pins, &QListWidget::itemClicked, this, [this,openFolder](QListWidgetItem* item) {
    const auto path = item->data(Qt::UserRole).toString();
    if (QFileInfo(path).isFile()) emit recent_file_requested(path);
    else QTimer::singleShot(0, this, [openFolder, path] { openFolder(path); });
  });
  connect(pins, &QListWidget::itemActivated, this, [pins](QListWidgetItem* item) {
    if (!QApplication::mouseButtons()) emit pins->itemClicked(item);
  });
  connect(pins, &QWidget::customContextMenuRequested, this, [this,pins,folder_locations](QPoint point) {
    auto* item = pins->itemAt(point);
    if (!item) return;
    const QString path = item->data(Qt::UserRole).toString();
    if (path == ":today") return;
    QMenu menu(pins);
    auto* remove = menu.addAction(QCoreApplication::translate("PatchyStudio", "Unpin"));
    if (menu.exec(pins->viewport()->mapToGlobal(point)) != remove) return;
    auto paths = app_settings().value("studio/pinnedFolders").toStringList();
    paths.removeAll(path);
    app_settings().setValue("studio/pinnedFolders", paths);
    folder_locations->remove(path);
    rebuild_folder_cards_();
  });
  connect(pin, &QPushButton::clicked, this, [this,pin] {
    QMenu menu(pin);
    auto* folder = menu.addAction(QCoreApplication::translate("PatchyStudio", "＋ Add folder"));
    auto* file = menu.addAction(project_ledger::label("固定文件", "Pin file"));
    const auto* selected = menu.exec(pin->mapToGlobal(pin->rect().bottomLeft()));
    if (selected == folder) {
      const auto path = get_existing_directory(this, folder->text(), QString());
      if (!path.isEmpty()) pin_folders({path});
    } else if (selected == file) {
      const auto path = QFileDialog::getOpenFileName(this, file->text());
      if (!path.isEmpty()) pin_paths({path}, false);
    }
  });
  rebuild_folder_cards_ = [this, cards, library, folder_locations, pins, recent, todayButton, exports] {
    while (auto* entry = cards->takeAt(0)) {
      if (auto* widget = entry->widget()) {
        widget->hide();
        widget->deleteLater();
      }
      delete entry;
    }
    const auto output = QDir::cleanPath(studio_export_folder());
    exports->setToolTip(QDir::toNativeSeparators(output));
    const auto today = studio_today_psd_directory();
    QStringList paths{QStringLiteral(":today")};
    for (const auto& stored : app_settings().value("studio/pinnedFolders").toStringList()) {
      const auto path = QDir::cleanPath(stored);
      if (!stored.isEmpty() && path != today && path != output && !paths.contains(path)) paths.append(path);
    }
    auto selected = property("homeLocation").toString();
    const bool daily = selected == QStringLiteral(":today");
    const bool deliveryView = selected == QStringLiteral(":exports");
    exports->setChecked(deliveryView);
    if (!deliveryView && !daily && !paths.contains(selected)) selected.clear();
    setProperty("homeLocation", selected);
    setProperty("homeFolderSelected", !selected.isEmpty());
    folder_card_date_ = QDate::currentDate().toString("yyyy-MM/yyyy.MM.dd");
    recent->setChecked(selected.isEmpty());
    todayButton->setCheckable(true);
    todayButton->setChecked(daily);
    recent_section_->setVisible(selected.isEmpty());
    library->setVisible(!selected.isEmpty());
    const QSignalBlocker block(pins);
    pins->clear();
    const int rowHeight = std::max(ui_text_length(25), pins->fontMetrics().height() + 6);
    for (const auto& entry : paths) {
      const QFileInfo info(entry == ":today" ? today : entry);
      auto* item = new QListWidgetItem(style()->standardIcon(info.isFile() ? QStyle::SP_FileIcon : QStyle::SP_DirIcon),
                                      info.fileName().isEmpty() ? entry : info.fileName(), pins);
      item->setData(Qt::UserRole, entry);
      item->setToolTip(QDir::toNativeSeparators(info.filePath()));
      item->setSizeHint(QSize(1,rowHeight));
      if (entry == selected) pins->setCurrentItem(item);
    }
    pins->setFixedHeight(rowHeight * std::min(12, pins->count()));
    pins->setVisible(pins->count() > 0);
    if (selected.isEmpty()) return;

    const auto path = daily ? today : deliveryView ? output : selected;
    {
      auto* card = new QWidget(library);
      card->setMinimumWidth(0);
      const QString title = path.isEmpty() ? QCoreApplication::translate("PatchyStudio", "Pinned folder")
                                           : QFileInfo(path).fileName();
      card->setToolTip(QDir::toNativeSeparators(path));
      cards->addWidget(card);
      auto* column = new QVBoxLayout(card);
      column->setSpacing(5);
      column->setContentsMargins(0,2,0,0);
      auto* titleRow = new QHBoxLayout;
      auto* name = new QLabel(title, card);
      name->setTextFormat(Qt::PlainText);
      name->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
      name->setObjectName("homeFolderName");
      titleRow->addWidget(name, 1);
      if (daily) {
        auto* caption = new QLabel(QCoreApplication::translate("PatchyStudio", "Today's PSDs"), card);
        caption->setObjectName("homeFolderCaption");
        name->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
        titleRow->addWidget(caption);
        titleRow->addStretch();
      }
      column->addLayout(titleRow);
      if(daily) {
        auto* config = new QToolButton;
        config->setText(QStringLiteral("⚙")); config->setToolTip(QObject::tr("Folders")); bind_translated_tooltip(config,"Folders","QObject");
        titleRow->addWidget(config);
        const auto configure=[this]{if(configure_studio_folders(this)) rebuild_folder_cards_();};
        connect(config,&QToolButton::clicked,card,configure);
        if(!app_settings().contains("studio/archiveDaily") || !app_settings().value("studio/archiveDaily").toBool()) {
          auto* setup=new QPushButton(QObject::tr("Archive PSDs by month and day"));bind_translated_text(setup,"Archive PSDs by month and day","QObject");column->addWidget(setup);
          connect(setup,&QPushButton::clicked,card,configure);
          if(!app_settings().contains("studio/archiveDaily")) {
            auto* skip=new QPushButton(QObject::tr("Skip"));bind_translated_text(skip,"Skip","QObject");column->addWidget(skip,0,Qt::AlignLeft);
            connect(skip,&QPushButton::clicked,card,[this] {app_settings().setValue("studio/archiveDaily",false);rebuild_folder_cards_();});
          }
          if(!QDir(today).exists() || !app_settings().value("studio/archiveDaily",true).toBool()) return;
        }
      }
      if (path.isEmpty()) return;
      auto* bar = titleRow;
      auto* search = new QLineEdit;
      search->setMinimumWidth(0);
      search->setPlaceholderText(QCoreApplication::translate("PatchyStudio", "Filter files…"));
      search->setProperty("homeFileFilter", true);
      bar->addWidget(search, 1);
      const QString key = "studio/folderViews/" +
                          (daily ? QStringLiteral("today") : QString::fromLatin1(path.toUtf8().toHex()));
      auto* list = new RecentFileList(card, 5);
      auto* zoom = thumbnail_slider(list, key + "/zoom");
      bar->insertWidget(bar->indexOf(search), zoom);
      auto* pair = new QButtonGroup(card);
      const auto viewButton = [&](const QString& label, int id) {
        auto* button = new QToolButton(card);
        button->setText(label);
        button->setProperty("homeViewButton", true);
        button->setCheckable(true);
        button->setFixedHeight(ui_text_length(24));
        button->setCursor(Qt::PointingHandCursor);
        button->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
        pair->addButton(button, id);
        bar->addWidget(button);
        return button;
      };
      viewButton(QCoreApplication::translate("PatchyStudio", "List"), 0);
      viewButton(QCoreApplication::translate("PatchyStudio", "Grid"), 1);
      pair->button(app_settings().value(key, true).toBool() ? 1 : 0)->setChecked(true);
      if (!daily && !deliveryView) {
        auto* remove = new QToolButton;
        remove->setText("×");
        remove->setToolTip(QCoreApplication::translate("PatchyStudio", "Unpin"));
        titleRow->addWidget(remove);
        connect(remove, &QToolButton::clicked, card, [this, path, folder_locations] {
          folder_locations->remove(path);
          auto remaining = app_settings().value("studio/pinnedFolders").toStringList();
          remaining.removeAll(path);
          app_settings().setValue("studio/pinnedFolders", remaining);
          rebuild_folder_cards_();
        });
      }
      list->setObjectName("studioPinnedFiles");
      list->setDragDropMode(QAbstractItemView::DragOnly);
      list->setDefaultDropAction(Qt::CopyAction);
      list->setProperty("folderPath", path);
      list->setMinimumWidth(0);
      list->setMinimumHeight(ui_text_length(220));
      column->addWidget(list);
      list->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
      auto* cache = recent_thumbnails_;
      auto* watcher = new QFileSystemWatcher(card);
      const auto current = std::make_shared<QString>(folder_locations->value(path, path));
      auto* up = new QToolButton(card);
      up->setObjectName("homeFolderUp");
      bind_return_arrow(*up);
      up->setCursor(Qt::PointingHandCursor);
      up->setText(tr("Back to parent folder"));
      up->setToolTip(up->text());
      up->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
      up->setAutoRaise(true);
      titleRow->insertWidget(1, up);
      const auto files = std::make_shared<QStringList>();
      const auto filter = [=] {
        fill_recent_file_list(*list, *files, search->text(),
                              QCoreApplication::translate("PatchyStudio", "No matching files"));
        for (int row = 0; row < list->count(); ++row) {
          auto* item = list->item(row);
          const auto entry_path = item->data(kRecentPathRole).toString();
          if (!entry_path.isEmpty())
            item->setData(kRecentColorTagRole, folder_tag_color(folder_file_tag(entry_path)));
        }
        const bool grid = pair->checkedId() == 1;
        list->set_grid_view(grid, cache, 8);
        zoom->setEnabled(grid);
      };
      const auto refresh = [=] {
        while (*current != path && !QDir(*current).exists()) {
          const auto parentPath = QFileInfo(*current).absolutePath();
          if (parentPath == *current) break;
          *current = parentPath;
        }
        const QDir dir(*current);
        up->setEnabled(!current->isEmpty() && !dir.isRoot());
        folder_locations->insert(path, *current);
        list->setProperty("currentFolderPath", *current);
        name->setText(dir.isRoot() ? QDir::toNativeSeparators(dir.absolutePath()) : dir.dirName());
        name->setToolTip(dir.absolutePath());
        for (const auto& watched : watcher->directories())
          if (watched != *current) watcher->removePath(watched);
        files->clear();
        if (dir.exists()) {
          if (!watcher->directories().contains(*current)) watcher->addPath(*current);
          for (const auto& child : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name | QDir::IgnoreCase))
            *files << dir.filePath(child);
          const QStringList filters =
              daily ? QStringList{"*.psd", "*.psb"}
                    : QStringList{"*.psd", "*.psb", "*.png", "*.jpg", "*.jpeg", "*.webp", "*.tif", "*.tiff",
                                  "*.gif", "*.bmp", "*.svg", "*.ora", "*.avif", "*.heic", "*.jxl"};
          for (const auto& name : dir.entryList(deliveryView ? QStringList{} : filters, QDir::Files | QDir::NoSymLinks, QDir::Time))
            *files << dir.filePath(name);
        } else if (daily || deliveryView) {
          QDir parent(QFileInfo(path).absolutePath());
          if (!parent.exists()) parent = QDir(QFileInfo(parent.path()).absolutePath());
          if (parent.exists() && !watcher->directories().contains(parent.path()))
            watcher->addPath(parent.path());
        }
        filter();
      };
      connect(watcher, &QFileSystemWatcher::directoryChanged, card, refresh);
      connect(search, &QLineEdit::textChanged, card, filter);
      connect(pair, &QButtonGroup::idClicked, card, [=](int index) {
        app_settings().setValue(key, index == 1);
        filter();
      });
      connect(cache, &RecentThumbnailCache::thumbnail_changed, list,
              [list](const QString& p) { list->update_path(p); });
      connect(up, &QToolButton::clicked, card, [=] {
        QDir parent(*current);
        if (current->isEmpty() || !parent.cdUp()) return;
        *current = parent.absolutePath();
        search->clear();
        refresh();
      });
      const auto open_entry = [=, this](const QString& entry, bool directory) {
        if (entry.isEmpty()) return;
        if (directory) {
          *current = entry;
          search->clear();
          refresh();
        } else {
          emit recent_file_requested(entry);
        }
      };
      connect(list, &QListWidget::itemClicked, card, [=](QListWidgetItem* item) {
        open_entry(item->data(kRecentPathRole).toString(), item->data(kRecentDirectoryRole).toBool());
      });
      list->setContextMenuPolicy(Qt::CustomContextMenu);
      connect(list, &QWidget::customContextMenuRequested, card, [=, this](QPoint position) {
        const auto* item = list->itemAt(position);
        const auto entry = item ? item->data(kRecentPathRole).toString() : QString();
        const bool directory = item && item->data(kRecentDirectoryRole).toBool();
        const auto paste_here = directory ? entry : *current;
        QMenu menu;
        connect(card, &QObject::destroyed, &menu, &QMenu::close);
        if (!entry.isEmpty()) {
          menu.addAction(tr("Open"), &menu, [=] { open_entry(entry, directory); });
          if (!directory) {
            menu.addAction(tr("Copy file"), &menu, [entry] {
              auto* data = new QMimeData;
              data->setUrls({QUrl::fromLocalFile(entry)});
              QApplication::clipboard()->setMimeData(data);
            });
          }
        }
        const auto* clipboard = QApplication::clipboard()->mimeData();
        QList<QUrl> files_to_paste;
        if (clipboard) {
          for (const auto& url : clipboard->urls()) {
            if (url.isLocalFile() && QFileInfo(url.toLocalFile()).isFile()) files_to_paste.push_back(url);
          }
        }
        auto* paste = menu.addAction(tr("Paste files"), &menu, [=, this] {
          QStringList failed;
          const QDir destination(paste_here);
          for (const auto& url : files_to_paste) {
            if (!paste_folder_file(url.toLocalFile(), destination)) failed << url.fileName();
          }
          refresh();
          if (!failed.isEmpty())
            QMessageBox::warning(this, tr("Paste files"), tr("Could not copy these files:\n%1").arg(failed.join(QLatin1Char('\n'))));
        });
        paste->setEnabled(!files_to_paste.isEmpty() && QFileInfo(paste_here).isWritable());
        menu.addAction(tr("Show in file manager"), &menu, [=] {
          QDesktopServices::openUrl(QUrl::fromLocalFile(entry.isEmpty() || directory ? paste_here : QFileInfo(entry).absolutePath()));
        });
        if (!entry.isEmpty()) {
          menu.addSeparator();
          auto* colors = menu.addMenu(tr("Color tag"));
          const QStringList names{tr("No color"), QObject::tr("Gray"), QObject::tr("Green"), QObject::tr("Purple"),
                                  QObject::tr("Blue"), QObject::tr("Yellow"), QObject::tr("Red"), QObject::tr("Orange")};
          const int selected = folder_file_tag(entry);
          for (int label = 0; label < names.size(); ++label) {
            auto* action = colors->addAction(names[label], &menu, [=, this] {
              if (set_folder_file_tag(entry, label)) refresh();
              else QMessageBox::warning(this, tr("Color tag"), tr("Could not change the file’s color tag."));
            });
            action->setCheckable(true);
            action->setChecked(selected == label);
            if (label > 0) {
              QPixmap chip(10, 10);
              chip.fill(folder_tag_color(label));
              action->setIcon(QIcon(chip));
            }
          }
          if (!directory) {
            menu.addAction(tr("Move to Trash"), &menu, [=, this] {
              if (QFile::moveToTrash(entry)) {
#if !defined(Q_OS_MACOS)
                set_folder_file_tag(entry, 0);
#endif
                refresh();
              } else {
                QMessageBox::warning(this, tr("Move to Trash"), tr("Could not move the file to Trash."));
              }
            });
          }
        }
        menu.exec(list->viewport()->mapToGlobal(position));
      });
      refresh();
    }
  };
  retranslation_callbacks_.push_back(rebuild_folder_cards_);
  auto* rollover = new QTimer(this);
  connect(rollover, &QTimer::timeout, this, [this] {
    if (isVisible() && folder_card_date_ != QDate::currentDate().toString("yyyy-MM/yyyy.MM.dd")) rebuild_folder_cards_();
  });
  rollover->start(30000);
#endif

  // The bottom of the panel holds one thing: the startup update-check status, hidden until the
  // check has something to say. The version sits under the title and the credit and the links
  // in the header (GitHub issue 750; Seth, November 26, 2026). The status stays down here
  // because it appears a moment after the window shows: in the header it would push the
  // tagline, the buttons and the grid down then. Here it only takes a line from the bottom.
  update_status_label_ = new QLabel(this);
  update_status_label_->setObjectName(QStringLiteral("startPanelUpdateStatus"));
  update_status_label_->setTextFormat(Qt::PlainText);
  update_status_label_->setVisible(false);
  auto* status_row = new QHBoxLayout();
  status_row->addStretch(1);
  status_row->addWidget(update_status_label_);
  status_row->addStretch(1);
#ifdef Q_OS_WASM
  content_layout->addStretch(4);
  // Outside the scrolling content, so it stays in view.
  update_status_area_ = new QVBoxLayout();
  update_status_area_->setContentsMargins(0, 0, 0, 0);
  update_status_area_->addLayout(status_row);
  outer->addLayout(update_status_area_);
#else
  // The space under the section, with the status line at its end. While the line is hidden
  // this is the plain stretch it replaces and has no height of its own, so a long list's box
  // reaches the bottom margin. When the line shows, its height comes out of this space alone
  // (or out of the box, once the list fills the panel): the header does not move.
  update_status_area_ = new QVBoxLayout();
  update_status_area_->setContentsMargins(0, 0, 0, 0);
  update_status_area_->setSpacing(0);
  update_status_area_->addStretch(1);
  update_status_area_->addLayout(status_row);
  content_layout->addLayout(update_status_area_);
#endif
  for (const auto& callback : retranslation_callbacks_) callback();

  connect(new_button, &QPushButton::clicked, this, &StartPanel::new_document_requested);
  connect(clipboard_button_, &QPushButton::clicked, this, &StartPanel::open_clipboard_requested);
  connect(open_button, &QPushButton::clicked, this, &StartPanel::open_requested);
  connect(recent_filter_edit_, &QLineEdit::textChanged, this, [this] { rebuild_recent_rows(); });
  // Enter opens the top match, the way the Open Recent menu's filter row does.
  connect(recent_filter_edit_, &QLineEdit::returnPressed, this, [this] { open_first_recent_match(); });
  connect(recent_list_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
    // An empty path is the no-match placeholder row, which opens nothing.
    if (item != nullptr && !item->data(kRecentPathRole).toString().isEmpty()) {
      emit recent_file_requested(item->data(kRecentPathRole).toString());
    }
  });
  // customContextMenuRequested reports viewport coordinates for a scroll area, which
  // is what both itemAt and the viewport's mapToGlobal want.
  connect(recent_list_, &QListWidget::customContextMenuRequested, this, [this](const QPoint& position) {
    auto* item = recent_list_->itemAt(position);
    if (item == nullptr || item->data(kRecentPathRole).toString().isEmpty()) {
      return;
    }
    emit recent_file_context_menu_requested(item->data(kRecentPathRole).toString(),
                                            recent_list_->viewport()->mapToGlobal(position));
  });

  set_themed_style(*this, QStringLiteral(R"(
    QWidget#startPanel {
      background: @window_bg;
    }
    QWidget#startPanelColumn, QWidget#startPanelArtwork, QWidget#startPanelHomeRow,
    QWidget#startPanelButtons, QWidget#startPanelRecentSection {
      background: transparent;
    }
    QScrollArea#startPanelWebScroll, QWidget#startPanelWebContent {
      background: @window_bg;
      border: none;
    }
    QLabel#startPanelTitle {
      background: transparent;
      color: @start_panel_title_text;
      font-size: 26px;
      font-weight: 700;
    }
    QLabel#startPanelTagline {
      background: transparent;
      color: @start_panel_tagline_text;
      font-size: 12px;
    }
    QLabel#startPanelCredit, QLabel#startPanelHome, QLabel#startPanelFork, QLabel#startPanelFeedback {
      background: transparent;
      color: @start_panel_muted_text;
      font-size: 11px;
    }
    QLabel#startPanelVersion {
      background: transparent;
      color: @start_panel_muted_text;
      font-size: 11px;
    }
    QLabel#homeBeta { color: @accent_bright; font-size: 15px; font-weight: 700; }
    QLabel#homeDropHint { color: @start_panel_muted_text; }
    QFrame#homeDivider { background: @field_border; border: none; max-height: 1px; }
    QWidget#homeSidebar { border-right: 1px solid @field_border; }
    QWidget#homeSidebar QLabel { color: @text_primary; }
    QListWidget#homePins { color: @text_primary; border: none; background: transparent; outline: none; }
    QListWidget#homePins::item { border-radius: 4px; padding-left: 4px; }
    QListWidget#homePins::item:hover { background: @neutral_button_hover_bg; }
    QListWidget#homePins::item:selected { background: @primary_bg; color: white; }
    QWidget#startPanel QPushButton[homeCompact="true"] {
      border-radius: 3px; min-height: 20px; min-width: 0; padding: 0 7px;
    }
    QWidget#startPanel QPushButton[homeCompact="true"]:checked {
      background: @primary_bg; color: white; border-color: @primary_bg;
    }
    QWidget#startPanel QWidget#startPanelButtons QPushButton {
      border-radius: 3px; min-width: 90px; min-height: 30px;
    }

    QLabel#startPanelUpdateStatus {
      background: transparent;
      color: @start_panel_status_text;
      font-size: 11px;
    }
    QLabel#homeFolderName, QLabel#startPanelRecentLabel {
      background: transparent;
      color: @start_panel_section_text;
      font-size: 11px;
      font-weight: 700;
      padding-left: 2px;
    }
    QWidget#startPanel QLabel#startPanelRecentLabel { font-size: 13px; color: @text_primary; }
    QLabel#startPanelWasmNote {
      background: transparent;
      color: @start_panel_hint_text;
      font-size: 11px;
    }
    QWidget#startPanel QPushButton {
      background: @button_bg;
      border: 1px solid @field_border;
      border-radius: 14px;
      color: @text_bright;
      min-width: 76px;
      min-height: 28px;
      padding: 0 12px;
    }
    QWidget#startPanel QPushButton:hover {
      background: @neutral_button_hover_bg;
      border-color: @neutral_button_hover_border;
    }
    QWidget#startPanel QPushButton:disabled {
      background: @field_bg_disabled;
      border-color: @field_border_disabled;
      color: @field_text_disabled;
    }
    QWidget#startPanel QPushButton:focus {
      border-color: @accent_bright;
    }
    /* New is the primary button by its fill alone. Its border is the fill's own color, so the
       accent outline only ever means the keyboard focus (GitHub issue 750 follow-up: the
       primary border read as a second focused control beside the filter field). */
    QWidget#startPanel QPushButton#startPanelNewButton {
      background: @primary_bg;
      border: 1px solid @primary_bg;
      font-weight: 700;
    }
    QWidget#startPanel QPushButton#startPanelNewButton:hover {
      background: @primary_hover_bg;
      border-color: @primary_hover_bg;
    }
    QWidget#startPanel QPushButton#startPanelNewButton:focus {
      border-color: @accent_bright;
    }
    QWidget#startPanelDesktopCard {
      background: @list_surface_bg;
      border: 1px solid @list_surface_border;
      border-radius: 12px;
    }
    QWidget#startPanelDesktopCard QLabel {
      background: transparent;
      color: @text_primary;
      font-size: 14px;
    }
    QWidget#startPanelDesktopCard QLabel#startPanelDesktopTitle {
      color: @start_panel_title_text;
      font-size: 20px;
      font-weight: 700;
    }
    QWidget#startPanelDesktopCard QLabel#startPanelDesktopPlatforms {
      color: @start_panel_tagline_text;
      font-size: 12px;
    }
    QWidget#startPanel QPushButton#startPanelDesktopDownloadButton {
      background: @primary_bg;
      border: 2px solid @primary_border;
      border-radius: 10px;
      min-width: 0;
      min-height: 52px;
      padding: 0;
    }
    QWidget#startPanelDesktopCard QLabel#startPanelDesktopDownloadLabel {
      color: @text_bright;
      font-size: 16px;
      font-weight: 700;
    }
    QWidget#startPanel QPushButton#startPanelDesktopDownloadButton:hover,
    QWidget#startPanel QPushButton#startPanelDesktopDownloadButton:pressed {
      background: @primary_hover_bg;
    }
    QWidget#startPanel QPushButton#startPanelDesktopDownloadButton:focus {
      border-color: @accent_bright;
      border-style: dashed;
    }
    QSlider#homeThumbnailSize { min-height: 18px; border: none; background: transparent; }
    QSlider#homeThumbnailSize::groove:horizontal {
      height: 3px; border: none; background: @slider_groove_bg; border-radius: 1px;
    }
    QSlider#homeThumbnailSize::handle:horizontal {
      width: 11px; margin: -4px 0; border: 1px solid @slider_handle_border;
      border-radius: 6px; background: @slider_handle_bg;
    }
    QSlider#homeThumbnailSize::sub-page:horizontal { background: @accent_bright; border-radius: 1px; }
    QLabel#homeFolderCaption { color: @start_panel_muted_text; }
    QLabel#homeFolderName { color: @start_panel_section_text; font-weight: bold; }
    QWidget#startPanel QPushButton#startPanelReturnButton {
      min-width: 0; min-height: 0; padding: 0; border-radius: 4px;
    }
    QListWidget#studioPinnedFiles, QListWidget#startPanelRecentList {
      background: transparent; border: none; padding: 0;
    }
    QLineEdit[homeFileFilter="true"], QLineEdit#startPanelRecentFilterEdit {
      background: @list_surface_bg;
      border: 1px solid @list_surface_border;
      border-radius: 5px;
      color: @text_primary;
      font-size: 11px;
      padding: 0 8px;
    }
    QLineEdit[homeFileFilter="true"]:focus, QLineEdit#startPanelRecentFilterEdit:focus {
      border-color: @accent_bright;
    }
    /* Clear and the view pair look like the panel's other buttons while unchecked (GitHub issue 750
       follow-up: a borderless label did not read as a button), the current view in the
       selection colors, and the focused one with the filter field's focus border. */
    QToolButton#recentCountButton, QToolButton#startPanelRecentClearButton,
    QToolButton[homeViewButton="true"],
    QToolButton#startPanelRecentSortButton,
    QToolButton#startPanelRecentSortDirectionButton,
    QToolButton#startPanelRecentListViewButton, QToolButton#startPanelRecentGridViewButton {
      background: @button_bg;
      border: 1px solid @field_border;
      border-radius: 5px;
      color: @start_panel_section_text;
      font-size: 11px;
      padding: 0 7px;
    }
    QToolButton#startPanelRecentClearButton:hover,
    QToolButton[homeViewButton="true"]:hover,
    QToolButton#startPanelRecentSortButton:hover,
    QToolButton#startPanelRecentSortDirectionButton:hover,
    QToolButton#startPanelRecentListViewButton:hover, QToolButton#startPanelRecentGridViewButton:hover {
      background: @neutral_button_hover_bg;
      border-color: @neutral_button_hover_border;
      color: @text_primary;
    }
    QToolButton#startPanelRecentListViewButton:checked,
    QToolButton#startPanelRecentGridViewButton:checked,
    QToolButton[homeViewButton="true"]:checked {
      background: @primary_bg;
      border-color: @primary_bg;
      color: white;
    }
    QToolButton#startPanelRecentClearButton:focus,
    QToolButton[homeViewButton="true"]:focus,
    QToolButton#startPanelRecentSortButton:focus,
    QToolButton#startPanelRecentSortDirectionButton:focus,
    QToolButton#startPanelRecentListViewButton:focus, QToolButton#startPanelRecentGridViewButton:focus {
      border-color: @accent_bright;
    }
    QToolButton#startPanelRecentSortButton::menu-indicator {
      width: 0;
    }
    /* The direction button holds one arrow: as narrow as the text buttons' padding allows. */
    QToolButton#startPanelRecentSortDirectionButton {
      min-width: 12px;
      padding: 0 6px;
    }
  )"));
  update_recent_sort_controls();
  apply_recent_view();
  rebuild_recent_rows();  // no entries yet: hides the Recent section
  update_buttons_placement();
  // Tab order in reading order (the layouts reparent some controls, which moves them in the
  // focus chain): the header's links, New, Clipboard, Open, Clear, the filter, Sort, its
  // direction, List, Grid, the recent files.
  QWidget* previous = nullptr;
  for (auto* widget : std::initializer_list<QWidget*>{
           findChild<QLabel*>(QStringLiteral("startPanelCredit")), findChild<QLabel*>(QStringLiteral("startPanelHome")),
           findChild<QLabel*>("startPanelFork"), new_button, clipboard_button_, open_button, recent_clear_button_, recent_filter_edit_,
           recent_sort_button_, recent_sort_direction_button_, recent_list_view_button_, recent_grid_view_button_,
           recent_list_}) {
    if (widget == nullptr) {
      continue;
    }
    if (previous != nullptr) {
      setTabOrder(previous, widget);
    }
    previous = widget;
  }
}

int StartPanel::buttons_column_width() const {
  int widest = 0;
  for (auto* button : buttons_->findChildren<QPushButton*>(QString(), Qt::FindDirectChildrenOnly)) {
    if (!button->isHidden()) {
      button->ensurePolished();
      widest = std::max(widest, button->sizeHint().width());
    }
  }
  return widest;
}

bool StartPanel::buttons_fit_beside_header() const {
  return desktop_header_ && width() - 2*kSideMargin >= kArtworkSize + kHeaderSpacing +
         header_text_->sizeHint().width() + kButtonColumnGap + buttons_column_width();
}

void StartPanel::pin_recent_header_buttons() {
  // The application's QToolButton rule gives every tool button a small minimum width, which a
  // layout takes over the width its text needs: a narrow panel cut the text. A style change
  // puts that minimum back, so this runs again after one.
  for (auto* button : {recent_clear_button_, recent_sort_button_, recent_sort_direction_button_,
                       recent_list_view_button_, recent_grid_view_button_}) {
    button->ensurePolished();
    if (const int width = button->sizeHint().width(); button->minimumWidth() != width) {
      button->setMinimumWidth(width);
    }
  }
}

void StartPanel::update_buttons_placement() {
  if (desktop_header_) {
    // The translated shortcut button can be wider than its share at high UI scale.
    const int needed = desktop_header_->itemAt(0)->sizeHint().width() +
                       desktop_header_->itemAt(1)->sizeHint().width() + desktop_header_->spacing();
    desktop_header_->setDirection(width() - 2*kSideMargin < needed ? QBoxLayout::TopToBottom
                                                                   : QBoxLayout::LeftToRight);
  }
  pin_recent_header_buttons();
  const bool beside = buttons_fit_beside_header();
  buttons_beside_header_ = beside;
  if (auto* hint = buttons_->findChild<QWidget*>("homeDropHint")) {
    hint->setVisible(!beside);
  }
  if ((beside ? header_row_->indexOf(buttons_) : column_layout_->indexOf(buttons_)) < 0) {
    header_row_->removeWidget(buttons_);
    column_layout_->removeWidget(buttons_);
    if (beside) {
      // A column of equal-width buttons right of the header's text, centered on its height;
      // the trailing stretch stays last, so the header and the column center together.
      buttons_layout_->setDirection(QBoxLayout::TopToBottom);
      buttons_layout_->setSpacing(kButtonColumnSpacing);
      buttons_layout_->setContentsMargins(kButtonColumnGap - kHeaderSpacing, 0, 0, 0);
      header_row_->insertWidget(header_row_->count() - 1, buttons_, 0, Qt::AlignVCenter);
    } else {
      buttons_layout_->setDirection(QBoxLayout::LeftToRight);
      buttons_layout_->setSpacing(kButtonRowSpacing);
      buttons_layout_->setContentsMargins(0, kButtonRowTopGap, 0, 0);
      // Right under the header: index 1, before the browser build's card and notes.
      column_layout_->insertWidget(1, buttons_, 0, Qt::AlignHCenter);
    }
  }
  // Every pass, not only on a move: a language change or the first polish changes the
  // buttons' widths, and the block's cap and the grid's floor follow them.
  const bool wide = desktop_header_ != nullptr;
  const int cap = wide ? QWIDGETSIZE_MAX
                       : ui_text_length(kColumnMaxWidth) + (beside ? kButtonColumnGap + buttons_column_width() : 0);
  if (column_->maximumWidth() != cap) {
    column_->setMaximumWidth(cap);
  }
  update_recent_section_width();
  place_recent_sort_controls();
  refresh_minimum_size();
}

int StartPanel::required_width() const {
  // The row the three buttons fall back to under the header.
  int buttons = 0;
  int shown = 0;
  for (auto* button : buttons_->findChildren<QPushButton*>(QString(), Qt::FindDirectChildrenOnly)) {
    if (!button->isHidden()) {
      button->ensurePolished();
      buttons += button->sizeHint().width();
      ++shown;
    }
  }
  buttons += kButtonRowSpacing * std::max(0, shown - 1);
  // The header with its text wrapped as far as it goes (the longest word of each line).
  const int header = kArtworkSize + kHeaderSpacing + header_text_->minimumSize().width();
  // The Recent Files header: the label, Clear, the filter at its minimum, List and Grid (while
  // shown; pin_recent_header_buttons has set the buttons' minimum widths). The Sort pair goes
  // on a line of its own when the header cannot hold it, so it never widens the floor past
  // its own width.
  const int recent =
      std::max(recent_header_minimum_without_sort(),
               recent_sort_button_->isHidden() ? 0 : recent_sort_pair_->minimumSize().width());
  return std::max({buttons, header, recent}) + 2 * kSideMargin;
}

QSize StartPanel::minimumSizeHint() const {
  const int width = required_width();
  // Down the panel at that width: the block, the gap, the Recent Files header and one row of
  // its box, between the margins (the outer layout's own minimum for that width).
  auto* outer = layout();
  const int height = outer == nullptr ? 0
                     : outer->hasHeightForWidth() ? outer->minimumHeightForWidth(width)
                                                  : outer->minimumSize().height();
  return {width, height};
}

void StartPanel::refresh_minimum_size() {
  const auto size = minimumSizeHint();
  if (size != last_minimum_size_) {
    last_minimum_size_ = size;
    emit minimum_size_changed();
  }
}

void StartPanel::resizeEvent(QResizeEvent* event) {
  QWidget::resizeEvent(event);
  position_return_button();
  update_buttons_placement();
}

bool StartPanel::focusNextPrevChild(bool next) {
  // Tab and Shift+Tab go round the panel's own controls (GitHub issue 750 follow-up): the
  // Home Screen hides the panels around it, and MainWindow lets Tab through to here instead
  // of toggling Hide Panels. The window's focus chain is a ring, so walking it from the
  // focused control finds the next control of the panel, wrapping at its end.
  // Qt also asks here while the panel is being hidden with the focus inside it (a document
  // opening): the focus must then leave the panel, which Qt's own walk does.
  if (!isVisible()) {
    return QWidget::focusNextPrevChild(next);
  }
  auto* start = QApplication::focusWidget();
  if (start == nullptr || (start != this && !isAncestorOf(start))) {
    start = this;
  }
  auto* candidate = start;
  for (int guard = 0; guard < 4096; ++guard) {
    candidate = next ? candidate->nextInFocusChain() : candidate->previousInFocusChain();
    if (candidate == nullptr || candidate == start) {
      break;
    }
    if (isAncestorOf(candidate) && candidate->isVisible() && candidate->isEnabled() &&
        (candidate->focusPolicy() & Qt::TabFocus) == Qt::TabFocus && candidate->focusProxy() == nullptr) {
      candidate->setFocus(next ? Qt::TabFocusReason : Qt::BacktabFocusReason);
      return true;
    }
  }
  return QWidget::focusNextPrevChild(next);
}

void StartPanel::set_recent_grid_view(bool grid) {
#ifdef Q_OS_WASM
  grid = false;  // no recent files in the browser build, so no grid of them
#endif
  if (grid == recent_grid_view_) {
    apply_recent_view();  // a click on the checked button of the pair leaves it checked
    return;
  }
  recent_grid_view_ = grid;
  set_stored_start_panel_recent_grid_view(grid);
  // The list shows no pictures, but the grid's stay while Patchy runs, so going back to the
  // grid shows them without making them again (GitHub issue 750). Quitting with the list
  // still chosen deletes them: choosing List is how a user keeps no pictures of their files
  // on disk (MainWindow::delete_recent_thumbnails_for_list_view), unless Preferences says
  // to keep them.
  apply_recent_view();
  emit recent_grid_view_changed(grid);
}

void StartPanel::apply_recent_view() {
  if (recent_zoom_) recent_zoom_->setEnabled(recent_grid_view_);
  recent_list_view_button_->setChecked(!recent_grid_view_);
  recent_grid_view_button_->setChecked(recent_grid_view_);
  recent_list_->set_grid_view(recent_grid_view_, recent_thumbnails_, 8);
  update_recent_section_width();
  recent_list_->updateGeometry();
}

void StartPanel::update_recent_section_width() {
#ifndef Q_OS_WASM
  recent_section_->setMaximumWidth(QWIDGETSIZE_MAX);
#endif
}

void StartPanel::set_recent_files(const QStringList& paths) {
  QStringList shown;
  for (const auto& path : paths) {
    if (shown.size() >= kMaxRecentEntries) {
      break;
    }
    // No stat here: MainWindow drops missing entries after its background
    // existence check, and a click on one that vanished since reports it.
    shown << QFileInfo(path).absoluteFilePath();
  }
  if (shown == recent_paths_) {
    return;
  }
  recent_paths_ = std::move(shown);
  // Loaded pictures of entries that left the list are dropped; their cache files are
  // MainWindow's to delete, which knows a removed entry from one that is only missing.
  recent_thumbnails_->keep_loaded_only(recent_paths_);
  rebuild_recent_rows();
}

void StartPanel::set_open_files(const QStringList& paths) { recent_list_->set_open_paths(paths); }

void StartPanel::show_newest_recent_file() {
  recent_filter_edit_->clear();  // rebuilds the rows when a filter was typed
  // The rows are refilled inside one layout pass, so a list as long as before would
  // keep its scroll position and leave the newest file out of view.
  if (recent_sort_key_ == RecentFileSortKey::Recent && !recent_sort_reversed_) {
    recent_list_->scrollToTop();
    return;
  }
  // Another order (GitHub issue 793): the newest file is wherever its key puts it, and the
  // list scrolls just far enough to show its row (the order stays the one the user chose).
  if (recent_paths_.isEmpty()) {
    return;
  }
  const auto& newest = recent_paths_.first();
  for (int row = 0; row < recent_list_->count(); ++row) {
    if (auto* item = recent_list_->item(row); item->data(kRecentPathRole).toString() == newest) {
      recent_list_->scrollToItem(item, QAbstractItemView::EnsureVisible);
      return;
    }
  }
}

void StartPanel::rebuild_recent_rows() {
  // The box keeps the height of the whole list while a filter narrows it: typing must not
  // resize the box or move the header (the Open Recent menus pin theirs the same way).
  recent_list_->set_fixed_rows(static_cast<int>(recent_paths_.size()));
  const auto keyboard_path = recent_list_->keyboard_path();
  const int keyboard_row = recent_list_->currentRow();
  recent_paths_in_order_ = sorted_recent_paths(recent_paths_, recent_sort_key_, recent_sort_reversed_, recent_file_sizes_);
  fill_recent_file_list(*recent_list_, recent_paths_in_order_.mid(0,app_settings().value("studio/recentLimit",50).toInt()), recent_filter_edit_->text(),
                        tr("No matching recent files"));
  update_recent_badges();
  if (!keyboard_path.isEmpty()) {
    // The keyboard is in the list (an entry was removed, another Patchy opened a file): it
    // stays on its file, or on the row that took a removed one's place.
    recent_list_->select_keyboard_path(keyboard_path, keyboard_row);
  }
  update_recent_section_width();
  const bool has_entries = !recent_paths_.isEmpty();
  if (const auto* focus = window()->focusWidget();
      !has_entries && isVisible() && focus != nullptr && recent_section_->isAncestorOf(focus)) {
    // The list was emptied with the keyboard in the section (Clear, or its last entry removed).
    // It goes to the panel, as it does when the panel shows with no files: Qt leaves it on the
    // hidden control while a dialog is closing and the window is not active yet.
    setFocus(Qt::OtherFocusReason);
  }
#ifdef Q_OS_WASM
  recent_section_->setVisible(has_entries);
  recent_label_->setVisible(has_entries);
#else
  recent_section_->setVisible(!property("homeFolderSelected").toBool());
  recent_label_->show();
  if (recent_zoom_) recent_zoom_->setVisible(has_entries);

#endif
  recent_filter_edit_->setVisible(has_entries);
#ifdef Q_OS_WASM
  const bool view_buttons = false;
#else
  const bool view_buttons = has_entries;
#endif
  recent_clear_button_->setVisible(view_buttons);
  recent_sort_button_->setVisible(view_buttons);
  recent_sort_direction_button_->setVisible(view_buttons);
  recent_list_view_button_->setVisible(view_buttons);
  recent_grid_view_button_->setVisible(view_buttons);
  recent_list_->setVisible(has_entries);
  place_recent_sort_controls();  // the Sort pair's line shows only with entries
  recent_list_->updateGeometry();  // RecentFileList sizes itself from the new row count
  refresh_minimum_size();  // the Recent Files header shows or hides with the entries
}

void StartPanel::open_first_recent_match() {
  for (int index = 0; index < recent_list_->count(); ++index) {
    const auto path = recent_list_->item(index)->data(kRecentPathRole).toString();
    if (!path.isEmpty()) {
      emit recent_file_requested(path);
      return;
    }
  }
}

bool StartPanel::eventFilter(QObject* watched, QEvent* event) {
  if ((event->type() == QEvent::DragEnter || event->type() == QEvent::Drop) &&
      watched->objectName() == QStringLiteral("homeSidebar")) {
    auto* drop = static_cast<QDropEvent*>(event);
    QStringList paths;
    for (const auto& url : drop->mimeData()->urls()) {
      if (url.isLocalFile()) paths.append(url.toLocalFile());
    }
    if (paths.isEmpty() || !drop->possibleActions().testFlag(Qt::CopyAction)) return false;
    drop->setDropAction(Qt::CopyAction);
    drop->accept();
    // Finish the native drag before rebuilding a list that may be its source.
    if (event->type() == QEvent::Drop)
      QTimer::singleShot(0, this, [this, paths] { pin_paths(paths, false); });
    return true;
  }
  if (event->type() == QEvent::MouseButtonPress && watched->objectName() == QStringLiteral("startPanelTitle")) {
    setFocus(Qt::MouseFocusReason);
  }
  // Escape leaves the filter the way a background click does. The key still
  // travels on, so MainWindow's Escape (leaving full screen) keeps working.
  if (watched == recent_filter_edit_ && event->type() == QEvent::KeyPress) {
    const auto* key_event = static_cast<QKeyEvent*>(event);
    if (key_event->key() == Qt::Key_Escape && key_event->modifiers() == Qt::NoModifier &&
        recent_filter_edit_->hasFocus()) {
      setFocus(Qt::OtherFocusReason);
    }
  }
  if (watched == recent_list_ && event->type() == QEvent::KeyPress) {
    const auto* key_event = static_cast<QKeyEvent*>(event);
    const auto path = recent_list_->keyboard_path();
    if ((key_event->key() == Qt::Key_Return || key_event->key() == Qt::Key_Enter) &&
        (key_event->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier && !key_event->isAutoRepeat() &&
        !path.isEmpty()) {
      emit recent_file_requested(path);
      return true;
    }
  }
  return QWidget::eventFilter(watched, event);
}

void StartPanel::position_return_button() {
  if (!return_button_ || return_button_->isHidden()) return;
  const QPoint corner = mapFromGlobal(window()->mapToGlobal(return_anchor_.topLeft()));
  return_button_->setGeometry(QRect(QPoint(std::max(0, corner.x()), std::max(0, corner.y())), return_anchor_.size()));
}

void StartPanel::set_return_available(bool available) {
  return_button_->setVisible(available);
  if (available) {
    position_return_button();
    return_button_->raise();
    QTimer::singleShot(0, this, &StartPanel::position_return_button);
  }
  layout()->setContentsMargins(kSideMargin, available ? std::max(kPanelMargin, return_button_->height() + 8) : kPanelMargin,
                              kSideMargin, kPanelMargin);
}

void StartPanel::set_clipboard_available(bool available) {
#ifdef Q_OS_WASM
  available = false;
#endif
  clipboard_button_->setEnabled(available);
}

void StartPanel::changeEvent(QEvent* event) {
  QWidget::changeEvent(event);
  if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
    // The text size setting and a theme change the controls' widths.
    update_buttons_placement();
    return;
  }
  if (event->type() != QEvent::LanguageChange) return;
  for (auto* child : findChildren<QObject*>()) apply_bound_translation(child);
  for (const auto& callback : retranslation_callbacks_) callback();
  update_recent_sort_controls();
  rebuild_recent_rows();
  update_buttons_placement();  // a translation's header or buttons may need more room
}

void StartPanel::paintEvent(QPaintEvent* event) {
  QPainter painter(this);
  QStyleOption option;
  option.initFrom(this);
  style()->drawPrimitive(QStyle::PE_Widget, &option, &painter, this);
  paint_theme_backdrop(painter, event != nullptr ? event->rect() : rect(), *this, theme().canvas_backdrop);
}

void StartPanel::pin_folders(const QStringList& folders) {
  pin_paths(folders, true);
}

void StartPanel::pin_paths(const QStringList& entries, bool open_folder) {
  auto paths = app_settings().value("studio/pinnedFolders").toStringList();
  bool changed = false;
  for (const auto& entry : entries) {
    const QFileInfo info(entry);
    const auto path = info.canonicalFilePath();
    if (path.isEmpty() || paths.contains(path) || (!info.isDir() && (open_folder || !info.isFile()))) continue;
    paths << path;
    changed = true;
  }
  if (changed) {
    app_settings().setValue("studio/pinnedFolders", paths);
    if (open_folder) setProperty("homeLocation", paths.last());
    if (rebuild_folder_cards_) rebuild_folder_cards_();
  }

}

void StartPanel::set_network_thumbnails_enabled(bool enabled) {
  if (recent_thumbnails_->network_reads_enabled() == enabled) {
    return;
  }
  recent_thumbnails_->set_network_reads_enabled(enabled);
  recent_thumbnails_->refresh_all();
  recent_list_->viewport()->update();
}

void StartPanel::showEvent(QShowEvent* event) {
  QWidget::showEvent(event);
  if (rebuild_folder_cards_) rebuild_folder_cards_();
  // The panel comes back with a clean filter, focused, so the next file can be
  // found by typing its name without clicking first, and at the top of the list,
  // where the file just closed is.
  show_newest_recent_file();
  recent_list_->setCurrentRow(-1);  // Tab into the list starts at that file
  // A file may have changed while a document was open: each picture gets one more look at
  // its file's size and time (on the worker) the next time its cell is painted.
  recent_thumbnails_->refresh_all();
  if (!recent_paths_.isEmpty() && recent_filter_edit_->isVisible()) {
    recent_filter_edit_->setFocus(Qt::OtherFocusReason);
  } else if (auto* focus = QApplication::focusWidget(); focus == nullptr || !isAncestorOf(focus)) {
    // Nothing to filter: the panel itself holds the keyboard, so the first Tab reaches New.
    setFocus(Qt::OtherFocusReason);
  }
}

void StartPanel::set_update_status(const QString& text) {
  if (update_status_label_ == nullptr) {
    return;
  }
  update_status_label_->setText(text);
  update_status_label_->setVisible(!text.isEmpty());
  if (update_status_area_ != nullptr) {
    // The gap over the line exists only with the line: hidden, the area has no height at all.
    update_status_area_->setContentsMargins(0, text.isEmpty() ? 0 : kUpdateStatusTopGap, 0, 0);
  }
}

void StartPanel::set_recent_sort(RecentFileSortKey key, bool reversed) {
#ifdef Q_OS_WASM
  key = RecentFileSortKey::Recent;  // no recent files in the browser build
  reversed = false;
#endif
  const bool key_changed = key != recent_sort_key_;
  if (!key_changed && reversed == recent_sort_reversed_) {
    update_recent_sort_controls();  // a click on the checked key leaves it checked
    return;
  }
  recent_sort_key_ = key;
  recent_sort_reversed_ = reversed;
  set_stored_start_panel_recent_sort_key(recent_file_sort_key_token(key));
  set_stored_start_panel_recent_sort_reversed(reversed);
  update_recent_sort_controls();
  rebuild_recent_rows();
  // A new order starts at its beginning; the keyboard, if it is in the list, stays on its file
  // (rebuild_recent_rows) and scrolls it into view.
  if (recent_list_->keyboard_path().isEmpty()) {
    recent_list_->scrollToTop();
  }
  update_buttons_placement();  // the Sort button's text changed width
  if (key_changed && key == RecentFileSortKey::FileSize) {
    emit recent_file_sizes_wanted();
  }
}

QStringList StartPanel::recent_paths_in_order() const { return recent_paths_in_order_; }

void StartPanel::set_recent_file_sizes(const QHash<QString, qint64>& sizes) {
  // The panel's entries are absolute paths (set_recent_files); so are the stored ones the
  // sizes are keyed by, but the same cleaning keeps the two spelled alike. Text only, no stat.
  QHash<QString, qint64> cleaned;
  cleaned.reserve(sizes.size());
  for (auto it = sizes.cbegin(); it != sizes.cend(); ++it) {
    cleaned.insert(QFileInfo(it.key()).absoluteFilePath(), it.value());
  }
  if (cleaned == recent_file_sizes_) {
    return;
  }
  recent_file_sizes_ = std::move(cleaned);
  if (recent_sort_key_ != RecentFileSortKey::FileSize) {
    return;
  }
  // Only a change that moves an entry refills the rows: the keyboard row and the scroll
  // position stay put otherwise, and a size that arrives only changes its own cell's badge.
  if (sorted_recent_paths(recent_paths_, recent_sort_key_, recent_sort_reversed_, recent_file_sizes_) !=
      recent_paths_in_order_) {
    rebuild_recent_rows();
  } else {
    update_recent_badges();
  }
}

void StartPanel::update_recent_badges() {
  for (int row = 0; row < recent_list_->count(); ++row) {
    auto* item = recent_list_->item(row);
    const auto path = item->data(kRecentPathRole).toString();
    if (path.isEmpty()) {
      continue;  // the no-match placeholder
    }
    const auto text = recent_file_badge_text(recent_sort_key_, path, recent_file_sizes_.value(path, -1));
    if (item->data(kRecentBadgeRole).toString() != text) {
      item->setData(kRecentBadgeRole, text);
    }
  }
}

void StartPanel::update_recent_sort_controls() {
  const auto key_text = [](RecentFileSortKey key) {
    switch (key) {
      case RecentFileSortKey::Name:
        return tr("Name", "Recent Files sort order: by file name");
      case RecentFileSortKey::Type:
        return tr("Type", "Recent Files sort order: by file extension");
      case RecentFileSortKey::FileSize:
        return tr("File size", "Recent Files sort order: by size in bytes");
      case RecentFileSortKey::Recent:
        break;
    }
    return tr("Recent", "Recent Files sort order: by when the file was last opened");
  };
  for (auto* action : recent_sort_menu_->actions()) {
    const auto key = static_cast<RecentFileSortKey>(action->data().toInt());
    action->setText(key_text(key));
    // Explicit, so a language change replaces it with the text (a tooltip Qt derives from the
    // first text stayed in the language the panel was built in).
    action->setToolTip(key_text(key));
    action->setChecked(key == recent_sort_key_);
  }
  // "Sort:" says what the button does; the menu opens on a click. No style indicator (hidden,
  // as on Patchy's other text menu buttons) and no triangle glyph, which the bundled fonts lack.
  recent_sort_button_->setText(tr("Sort: %1").arg(key_text(recent_sort_key_)));
  recent_sort_button_->setToolTip(tr("Sort the recent files"));
  recent_sort_button_->setAccessibleName(tr("Sort: %1").arg(key_text(recent_sort_key_)));
  QString order;
  switch (recent_sort_key_) {
    case RecentFileSortKey::Name:
    case RecentFileSortKey::Type:
      order = recent_sort_reversed_ ? tr("Z to A") : tr("A to Z");
      break;
    case RecentFileSortKey::FileSize:
      order = recent_sort_reversed_ ? tr("Smallest first") : tr("Largest first");
      break;
    case RecentFileSortKey::Recent:
      order = recent_sort_reversed_ ? tr("Oldest first") : tr("Newest first");
      break;
  }
  // Down for the key's own order, up for the reverse of it; the tooltip says which it is.
  recent_sort_direction_button_->setText(recent_sort_reversed_ ? QStringLiteral("\u2191") : QStringLiteral("\u2193"));
  recent_sort_direction_button_->setToolTip(tr("%1. Click to reverse the order.").arg(order));
  recent_sort_direction_button_->setAccessibleName(tr("Sort direction: %1").arg(order));
}

int StartPanel::recent_header_minimum_without_sort() const {
  const int header = recent_header_->minimumSize().width();
  if (recent_header_->indexOf(recent_sort_pair_) < 0 || recent_sort_button_->isHidden()) {
    return header;
  }
  return header - recent_header_->spacing() - recent_sort_pair_->minimumSize().width();
}

void StartPanel::place_recent_sort_controls() {
#ifndef Q_OS_WASM
  // Desktop sorting lives in the expandable view settings row.
  return;
#endif
  // The layouts cache their minimum until their next activation; the Sort button's text may
  // have changed just now (another key, a language).
  recent_sort_pair_->invalidate();
  recent_header_->invalidate();
  const bool shown = !recent_sort_button_->isHidden();
  // The section's width: the panel's, up to the section's cap. Computed, not read from the
  // section's geometry, so the choice never depends on a layout pass that has not run yet.
  const int available = std::min(width() - 2 * kSideMargin, recent_section_->maximumWidth());
  const int needed =
      recent_header_minimum_without_sort() + recent_header_->spacing() + recent_sort_pair_->minimumSize().width();
  const bool beside = !shown || available >= needed;
  const bool in_header = recent_header_->indexOf(recent_sort_pair_) >= 0;
  if (beside != in_header) {
    // Taking a layout out of its parent layout leaves it parented; it must be free before it
    // goes into the other one. Both are layouts of the section, so no button changes parent.
    if (in_header) {
      recent_header_->removeItem(recent_sort_pair_);
    } else {
      recent_sort_line_->removeItem(recent_sort_pair_);
    }
    recent_sort_pair_->setParent(nullptr);
    if (beside) {
      // Right after the filter, before List and Grid (the label, Clear, the stretch, the
      // filter come first).
      recent_header_->insertLayout(recent_header_->indexOf(recent_filter_edit_) + 1, recent_sort_pair_);
    } else {
      recent_sort_line_->addLayout(recent_sort_pair_);
    }
  }
  sort_beside_filter_ = beside;
}

}  // namespace patchy::ui
