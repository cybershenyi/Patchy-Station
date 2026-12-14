#include "ui/one_step_panel.hpp"
#include "ui/canvas_widget.hpp"
#include "ui/layer_list_widget.hpp"
#include "ui/start_panel.hpp"
#include <algorithm>
#include <utility>
#include <QApplication>
#include "ui/app_settings.hpp"
#include <QGraphicsOpacityEffect>
#include <QFontInfo>
#include <QScrollBar>
#include <QMenu>
#include <QToolButton>
#include <QLabel>
#include "ui/theme_qss.hpp"
#include <QPainter>
#include <QStyledItemDelegate>
#include <QPainterPath>
#include "ui/localization.hpp"
#include "ui/theme_palette.hpp"
#include "ui/theme_manager.hpp"
#include <QDrag>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPropertyAnimation>
#include <QStackedWidget>
#include <QStyle>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>

namespace patchy::ui {
namespace {
// Persisted values; 1 belongs to the retired small two-column mode.
constexpr int kLargeSingleColumn = 0;
constexpr int kSmallSingleColumn = 2;
constexpr int kLargeTwoColumns = 3;
constexpr int kLargeSidebarWidth = 158;
constexpr int kLargeCardMinimumWidth = 144;
constexpr int kSmallSidebarWidth = 86;
constexpr int kPairedChildRole = Qt::UserRole + 5;
constexpr int kPreviewHeightRole = Qt::UserRole + 6;
constexpr int kLandscapePreviewHeight = 88;
constexpr int kMaximumPreviewHeight = 244;
constexpr int kCaptionGap = 5;
constexpr int kCardTop = 6;
constexpr int kCardBottom = 7;
constexpr int kHeaderHeight = 32;
constexpr int kSmallPreviewHeight = 53;

int next_thumbnail_mode(int mode) {
  return mode == kLargeSingleColumn ? kSmallSingleColumn
       : mode == kSmallSingleColumn ? kLargeTwoColumns : kLargeSingleColumn;
}

class ThumbnailSwitch final : public QToolButton {
public:
  explicit ThumbnailSwitch(QWidget* parent) : QToolButton(parent) {
    setObjectName("oneStepCycleLayout");
    setAutoRaise(true);
    setFixedSize(26,26);
    setCursor(Qt::PointingHandCursor);
    set_themed_style(*this, "QToolButton {border:0; padding:0; min-width:0; min-height:0; border-radius:5px;background:transparent;}"
                            "QToolButton:hover{background:@list_row_hover_bg;} QToolButton:pressed{background:@accent;}");
  }
  void paintEvent(QPaintEvent* event) override {
    QToolButton::paintEvent(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    auto ink=theme().text_primary;
    if(!isEnabled()) ink=theme().text_disabled;
    painter.setPen(QPen(ink,1.0,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    const auto mode=parentWidget()->property("thumbnailMode").toInt();
    if (mode == kSmallSingleColumn) {
      // A single photo between the edges of its neighbours in the filmstrip.
      painter.drawLine(QLineF(9.5, 6.5, 16.5, 6.5));
      painter.drawLine(QLineF(9.5, 19.5, 16.5, 19.5));
      painter.drawRoundedRect(QRectF(7.5, 9.5, 11, 7), 1.5, 1.5);
      painter.drawPolyline(QPolygonF{QPointF(9, 16), QPointF(11.5, 13.5),
                                     QPointF(13, 15), QPointF(16, 12), QPointF(18.5, 14.5)});
      painter.setBrush(ink);
      painter.setPen(Qt::NoPen);
      painter.drawEllipse(QPointF(10.5, 11.75), .85, .85);
      return;
    }
    const int columns = mode == kLargeTwoColumns ? 2 : 1;
    const qreal width = columns == 2 ? 5. : 13.;
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < columns; ++x)
        painter.drawRoundedRect(QRectF(6.5 + x * 8, 6.5 + y * 8, width, 5), .8, .8);
  }
};

bool is_two_column(const QObject& view) {
  return view.property("thumbnailMode").toInt() == kLargeTwoColumns;
}

int scrollbar_reserve(const QListWidget& view) {
  const auto* bar = view.verticalScrollBar();
  if (view.style()->pixelMetric(QStyle::PM_ScrollView_ScrollBarOverlap, nullptr, bar)) return 0;
  int extent = view.style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, bar);
  if (view.style()->styleHint(QStyle::SH_ScrollView_FrameOnlyAroundContents, nullptr, &view)) {
    QStyleOption option;
    option.initFrom(&view);
    extent += 2 * view.style()->pixelMetric(QStyle::PM_DefaultFrameWidth, &option, &view);
  }
  return extent;
}

QListWidgetItem* project_at(const QListWidget& view, const QPoint& pos) {
  if (!view.viewport()->rect().contains(pos)) return nullptr;
  auto* item = view.itemAt(pos);
  return item && item->data(Qt::UserRole).isValid() ? item : nullptr;
}

QRect caption_rect(const QRect& card, const QFontMetrics& font) {
  return {card.left(), card.bottom() - kCardBottom - font.height() + 1,
          card.width(), font.height()};
}

class ProjectCard final : public QStyledItemDelegate {
 public:
  using QStyledItemDelegate::QStyledItemDelegate;
  QSize sizeHint(const QStyleOptionViewItem& opt,const QModelIndex& index) const override {
    const auto& view = *static_cast<const QListWidget*>(parent());
    const bool compact = view.property("compact").toBool();
    // Horizontal ListMode wraps at >= its layout width and reserves a non-overlay scrollbar.
    const int width = is_two_column(view)
        ? std::max(1, (view.maximumViewportSize().width() - scrollbar_reserve(view) - 1) / 2)
        : compact ? 70 : kLargeCardMinimumWidth;
    if (!index.data(Qt::UserRole).isValid()) return {width, 1};
    const auto preview = compact ? kSmallPreviewHeight
        : std::max(kLandscapePreviewHeight, index.data(kPreviewHeightRole).toInt());
    return {width, kCardTop + preview + kCaptionGap + opt.fontMetrics.height() + kCardBottom};
  }
  void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& index) const override {
    if (!index.data(Qt::UserRole).isValid()) return;
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    const int depth = index.data(Qt::UserRole + 2).toInt();
    const int inset = std::min(depth, 4) * 5;
    const bool family = depth > 0 || index.data(Qt::UserRole + 4).toBool();
    const int margin = family ? 12 : 9;
    auto cell = opt.rect;
    const auto& view = *static_cast<const QListWidget*>(parent());
    if (is_two_column(view)) {
      const int sidebar_chrome = view.width() - view.viewport()->width();
      cell.setWidth(std::min(cell.width(), std::max(kLargeCardMinimumWidth, kLargeSidebarWidth - sidebar_chrome)));
    }
    const auto card = cell.adjusted(margin + inset, 0, -margin - inset, 0);
    const auto caption = caption_rect(card, opt.fontMetrics);
    const auto image = card.adjusted(0, kCardTop, 0, caption.top() - kCaptionGap - card.bottom() - 1);
    const bool active = opt.state.testFlag(QStyle::State_Selected);
    if (opt.state.testFlag(QStyle::State_MouseOver))
      p->fillRect(opt.rect.adjusted(3, 1, -3, -1), theme().list_row_hover_bg);

    QPainterPath frame;
    frame.addRoundedRect(QRectF(image), 5, 5);
    p->fillPath(frame, theme().panel_inset_bg);
    const auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
    if (!icon.isNull() && image.isValid()) {
      const auto pixmap = icon.pixmap(QSize(256, 384), p->device()->devicePixelRatioF());
      if (!pixmap.isNull()) {
        const auto crop = QSizeF(image.size()).scaled(pixmap.size(), Qt::KeepAspectRatio);
        const QRectF source((pixmap.width() - crop.width()) / 2, (pixmap.height() - crop.height()) / 2,
                            crop.width(), crop.height());
        p->save();
        p->setClipPath(frame, Qt::IntersectClip);
        p->drawPixmap(QRectF(image), pixmap, source);
        p->restore();
      }
    }
    const auto selectedBorder = ThemeManager::instance().active_custom_theme_id()
        ? theme().accent : theme().icon_warning;
    p->strokePath(frame, QPen(active ? selectedBorder : theme().panel_card_border, active ? 1.5 : 1.0));
    p->setFont(opt.font);
    p->setPen(active ? theme().text_primary : theme().text_secondary);
    p->drawText(caption, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                opt.fontMetrics.elidedText(index.data().toString(), Qt::ElideRight, caption.width()));
    p->restore();
  }
};
}
QRect home_rect_with_project_sidebar(const QTabWidget& tabs) {
  const auto* sidebar = tabs.findChild<QWidget*>(QStringLiteral("studioOneStepProjects"), Qt::FindDirectChildrenOnly);
  const int occupied = sidebar && !sidebar->isHidden() ? std::max(0, sidebar->x() + sidebar->width()) : 0;
  return tabs.rect().adjusted(occupied, 0, 0, 0);
}

OneStepPanel::OneStepPanel(QTabWidget* tabs) : QListWidget(tabs), tabs_(tabs), slide_(new QPropertyAnimation(this,"pos",this)), width_slide_(new QPropertyAnimation(this,"size",this)) {
  setObjectName("studioOneStepProjects");
  setAccessibleName(QObject::tr("OneStep"));
  set_themed_style(*this, "QListWidget#studioOneStepProjects {background:@panel_bg;"
                          "border:0;border-right:1px solid @panel_card_border;}");
  title_ = new QLabel(this);
  title_->setObjectName("oneStepTitle");
  auto* cycle = new ThumbnailSwitch(this);
  connect(cycle,&QToolButton::clicked,this,[this]{
    set_thumbnail_mode(next_thumbnail_mode(property("thumbnailMode").toInt()),true);
  });
  set_themed_style(*title_, "color:@text_primary; background:transparent;font-weight:600;");
  close_button_ = new QToolButton(this);
  close_button_->setObjectName("oneStepClose");
  close_button_->setText(QStringLiteral("×"));
  close_button_->setAutoRaise(true);
  close_button_->setFixedSize(28, 26);
  connect(close_button_, &QToolButton::clicked, this, [this]{ if (request_close) request_close(); });
  credit_=new QLabel(this);
  credit_->setObjectName("oneStepCredit");
  credit_->setAlignment(Qt::AlignCenter);
  credit_->setWordWrap(false);
  credit_->setTextFormat(Qt::PlainText);
  set_themed_style(*credit_, "QLabel#oneStepCredit {font-size:6px;font-weight:normal;"
                             "color:@text_disabled;background:transparent;}");
  layoutCredit();
  setViewMode(QListView::ListMode);
  setItemDelegate(new ProjectCard(this));
  setFlow(QListView::TopToBottom);
  setMovement(QListView::Static);
  setWrapping(false);
  setMouseTracking(true);
  viewport()->setMouseTracking(true);
  setUniformItemSizes(false);
  setSpacing(0);
  setContextMenuPolicy(Qt::CustomContextMenu);
  connect(this,&QWidget::customContextMenuRequested,this,[this](QPoint pos) {
    const auto* card=project_at(*this, pos);
    const qint64 id=card ? card->data(Qt::UserRole).toLongLong() : -1;
    const bool zh=LocalizationManager::instance().current_language().startsWith("zh");
    QMenu menu(this);
    auto* views = menu.addMenu(zh ? "缩略图布局" : "Thumbnail layout");
    QStringList labels = zh ? QStringList{"大图单列", "小图单列"}
                            : QStringList{"Large single column", "Small single column"};
    labels.append(QObject::tr("Large two columns"));
    static constexpr int kModes[] = {kLargeSingleColumn, kSmallSingleColumn, kLargeTwoColumns};
    for (int i=0;i<labels.size();++i) {
      const int mode=kModes[i];
      auto* action=views->addAction(labels[i]);
      action->setCheckable(true);
      action->setChecked(property("thumbnailMode").toInt()==mode);
      connect(action,&QAction::triggered,this,[this,mode]{ set_thumbnail_mode(mode,true); });
    }
    if (card && close_document) {
      const auto label = QObject::tr("Close Document");
      auto* close = menu.addAction(zh && label == QStringLiteral("Close Document")
                                       ? QStringLiteral("关闭文档") : label);
      close->setObjectName(QStringLiteral("oneStepCloseDocumentAction"));
      connect(close, &QAction::triggered, this, [this, id] { request_document_close(id); });
    }
    auto* hide=card ? menu.addAction(QObject::tr("Remove from OneStep")) : nullptr;
    auto* restore=excluded_.isEmpty() ? nullptr : menu.addAction(zh ? QStringLiteral("显示已移除的工程") : QStringLiteral("Restore hidden projects"));
    if (menu.isEmpty()) return;
    if (hide) connect(hide,&QAction::triggered,this,[this,id] { excluded_.insert(id); sync(); });
    if (restore) connect(restore,&QAction::triggered,this,[this] { excluded_.clear(); sync(); });
    menu.exec(viewport()->mapToGlobal(pos));
  });
  setIconSize({118,78});
  int saved_mode = app_settings().value("studio/oneStepThumbnailMode", kLargeSingleColumn).toInt();
  // The retired small two-column layout keeps its small-thumbnail preference.
  if (saved_mode == 1) saved_mode = kSmallSingleColumn;
  set_thumbnail_mode(saved_mode,false);
  setTextElideMode(Qt::ElideMiddle);
  setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
  setDragDropMode(QAbstractItemView::DropOnly);
  setDropIndicatorShown(false);
  setAcceptDrops(true);
  viewport()->setAcceptDrops(true);
  // The tab pages share a stack, so one inset also covers document switches.
  auto* pages = tabs_->findChild<QStackedWidget*>(QStringLiteral("qt_tabwidget_stackedwidget"), Qt::FindDirectChildrenOnly);
  if (pages) {
    const auto margins = pages->contentsMargins();
    auto update_inset = [this, pages, margins] {
      auto inset = margins;
      inset.setLeft(margins.left() + std::clamp(x() + width(), 0, width()));
      pages->setContentsMargins(inset);
      if (auto* home = tabs_->findChild<StartPanel*>(QString{}, Qt::FindDirectChildrenOnly)) {
        home->setGeometry(home_rect_with_project_sidebar(*tabs_));
      }
    };
    connect(slide_, &QVariantAnimation::valueChanged, pages, update_inset);
    connect(slide_, &QPropertyAnimation::finished, pages, update_inset);
    connect(width_slide_, &QVariantAnimation::valueChanged, pages, update_inset);
    connect(width_slide_, &QPropertyAnimation::finished, pages, update_inset);
  }
  slide_->setDuration(180);
  slide_->setEasingCurve(QEasingCurve::OutCubic);
  width_slide_->setDuration(180);
  width_slide_->setEasingCurve(QEasingCurve::OutCubic);
  connect(slide_, &QPropertyAnimation::finished, this, [this]{ if (!open_) hide(); });
  connect(this, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
    if (item->data(Qt::UserRole).isValid()) activate(item->data(Qt::UserRole).toLongLong());
  });
  auto* timer = new QTimer(this);
  timer->setInterval(450);
  connect(timer,&QTimer::timeout,this,[this]{ if (open_ && isVisible()) sync(); });
  timer->start();
  hide();
  class InputObserver final : public QObject {
  public:
    explicit InputObserver(OneStepPanel* panel) : QObject(panel), panel_(panel) {}
    bool eventFilter(QObject* watched, QEvent* event) override { return panel_->handle_pointer_event(watched,event); }
  private:
    OneStepPanel* panel_;
  };
  qApp->installEventFilter(new InputObserver(this));
}
void OneStepPanel::set_thumbnail_mode(int mode,bool user) {
  if (mode != kSmallSingleColumn && mode != kLargeTwoColumns) mode = kLargeSingleColumn;
  setProperty("thumbnailMode", mode);
  setProperty("compact", mode == kSmallSingleColumn);
  layoutCredit();
  setFlow(mode == kLargeTwoColumns ? QListView::LeftToRight : QListView::TopToBottom);
  setWrapping(mode == kLargeTwoColumns);
  setResizeMode(QListView::Adjust);
  setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  set_position(user);
  setGridSize({});
  if (projects) sync();
  doItemsLayout();
  if (user) {
    app_settings().setValue("studio/oneStepThumbnailMode",mode);
    if (currentItem()) scrollToItem(currentItem());
    auto* effect=new QGraphicsOpacityEffect(viewport());
    viewport()->setGraphicsEffect(effect);
    auto* fade=new QPropertyAnimation(effect,"opacity",effect);
    fade->setStartValue(.65);fade->setEndValue(1.0);fade->setDuration(140);
    connect(fade, &QPropertyAnimation::finished, viewport(), [this, expected = QPointer(effect)] {
      if (expected && viewport()->graphicsEffect() == expected) viewport()->setGraphicsEffect(nullptr);
    }, Qt::QueuedConnection);
    fade->start();
  }
}
void OneStepPanel::layoutCredit() {
  if (!credit_) return;
  const bool zh=LocalizationManager::instance().current_language().startsWith("zh");
  const auto credit = QObject::tr("Inspired by SmartisanOS");
  const int side = this->width() <= kSmallSidebarWidth ? 4 : 8;
  constexpr int credit_side = 2, top = 6, bottom = 7, credit_gap = 12;
  auto* cycle=findChild<QToolButton*>("oneStepCycleLayout",Qt::FindDirectChildrenOnly);
  if(!cycle)return;
  cycle->move(this->width()-cycle->width()-4,(kHeaderHeight-cycle->height())/2);
  const int mode=property("thumbnailMode").toInt();
  const auto label=[zh](int layout) {
    if(layout==kLargeTwoColumns)return QObject::tr("Large two columns");
    if(layout==kSmallSingleColumn)return zh?QStringLiteral("小图单列"):QStringLiteral("Small single column");
    return zh?QStringLiteral("大图单列"):QStringLiteral("Large single column");
  };
  cycle->setToolTip(label(mode)+" → "+label(next_thumbnail_mode(mode)));
  cycle->setAccessibleName(cycle->toolTip());
  cycle->update();
  const int width=std::max(1,cycle->x()-side-2);
  const int credit_width = std::max(1, this->width() - 2 * credit_side);
  credit_->ensurePolished();
  const int text_height = credit_->fontMetrics().height();
  credit_->setText(credit_->fontMetrics().elidedText(credit, Qt::ElideRight, credit_width));
  credit_->setToolTip(credit);
  close_button_->setToolTip(zh ? QStringLiteral("收起侧栏") : QStringLiteral("Close sidebar"));
  close_button_->setAccessibleName(close_button_->toolTip());
  const int footer = top + close_button_->height() + credit_gap + text_height + bottom;
  close_button_->move((this->width() - close_button_->width()) / 2,
                      height() - footer + top);
  title_->setGeometry(side, 0, width, kHeaderHeight);
  title_->setText(QObject::tr("OneStep"));
  auto title_font = font();
  title_font.setWeight(QFont::DemiBold);
  const int base_pixels = QFontInfo(title_font).pixelSize();
  const int text_width = QFontMetrics(title_font).horizontalAdvance(title_->text());
  if (text_width > width - 2) {
    int px=std::max(8,base_pixels * (width-2) / text_width);
    title_font.setPixelSize(px);
    while(px>8 && QFontMetrics(title_font).horizontalAdvance(title_->text())>width)
      title_font.setPixelSize(--px);
  }
  if (title_->font() != title_font) title_->setFont(title_font);
  if (viewportMargins().top() != kHeaderHeight || viewportMargins().bottom() != footer)
    setViewportMargins(0, kHeaderHeight, 0, footer);
  credit_->setGeometry(credit_side, height() - text_height - bottom, credit_width, text_height);
}
void OneStepPanel::resizeEvent(QResizeEvent* e) {
  QListWidget::resizeEvent(e);
  layoutCredit();
}
void OneStepPanel::changeEvent(QEvent* e) {
  QListWidget::changeEvent(e);
  if(e->type()==QEvent::LanguageChange || e->type()==QEvent::FontChange) layoutCredit();
}
void OneStepPanel::sync() {
  const auto docs = projects();
  QHash<qint64,Project> live;
  for (const auto& doc:docs) {
    live.insert(doc.id,doc);
    if(!order_.contains(doc.id)) order_.append(doc.id);
  }
  order_.removeIf([&](qint64 id) { return !live.contains(id); });
  excluded_.removeIf([&](qint64 id) { return !live.contains(id); });
  QHash<qint64, QList<qint64>> children;
  for (const auto id : order_) {
    if (excluded_.contains(id)) continue;
    auto parent = live[id].parent_id;
    children[live.contains(parent) && !excluded_.contains(parent) ? parent : 0].append(id);
  }
  QList<qint64> visible;
  QHash<qint64,int> depths;
  auto append = [&](auto&& self, qint64 id, int depth) -> void {
    if (depths.contains(id)) return;
    depths.insert(id,depth);
    visible.append(id);
    for (auto child : children.value(id)) self(self,child,depth+1);
  };
  for (auto root : children.value(0)) append(append,root,0);
  QHash<qint64, qint64> paired_children;
  QList<qint64> cells;
  if (is_two_column(*this)) {
    for (qsizetype first = 0; first < visible.size();) {
      const auto root = visible[first];
      auto last = first + 1;
      while (last < visible.size() && depths.value(visible[last]) > 0) ++last;
      const bool family = last > first + 1;
      // A family starts in the left column, even when an unrelated document
      // leaves a gap. Its children (including nested ones) keep the existing
      // session order and never share the family's last row with another root.
      if (family && cells.size() % 2 != 0) cells.append(0);
      if (family) paired_children.insert(root, visible[first + 1]);
      for (; first < last; ++first) cells.append(visible[first]);
      if (family && first < visible.size() && cells.size() % 2 != 0) cells.append(0);
    }
  } else {
    cells = visible;
  }
  int i=0;
  for (const auto id : cells) {
    auto* row = item(i);
    if (id == 0) {
      if (!row || row->data(Qt::UserRole).isValid()) {
        auto* spacer = new QListWidgetItem;
        spacer->setFlags(Qt::NoItemFlags);
        insertItem(i, spacer);
      }
      ++i;
      continue;
    }
    const auto doc=live.value(id);
    if (!row || row->data(Qt::UserRole).toLongLong() != id) {
      row = nullptr;
      for(int j=i+1;j<count();++j) {
        if(item(j)->data(Qt::UserRole).toLongLong()==id) { row=takeItem(j); break; }
      }
      if (!row) row = new QListWidgetItem;
      row->setData(Qt::UserRole, doc.id);
      insertItem(i,row);
    }
    row->setData(Qt::UserRole+2,depths[id]);
    row->setData(Qt::UserRole+3,doc.psb);
    row->setData(Qt::UserRole+4,!children.value(id).isEmpty());
    row->setData(kPairedChildRole, paired_children.value(id));
    row->setText(doc.title);
    row->setToolTip(doc.title);
    if (!row->data(Qt::UserRole+1).isValid() || row->data(Qt::UserRole+1).toLongLong() != doc.revision) {
      const auto image = thumbnail(doc.id);
      if (image.isNull()) {
        row->setIcon({});
        row->setData(kPreviewHeightRole, {});
      } else {
        const auto preview_height = image.height() > image.width()
            ? std::clamp(qRound(double(iconSize().width()) * image.height() / image.width()),
                         kLandscapePreviewHeight, kMaximumPreviewHeight)
            : kLandscapePreviewHeight;
        row->setData(kPreviewHeightRole, preview_height);
        const auto scale = devicePixelRatioF();
        auto preview = QPixmap::fromImage(image.scaled(QSize(iconSize().width(), preview_height) * scale,
                                                       Qt::KeepAspectRatio, Qt::SmoothTransformation));
        preview.setDevicePixelRatio(scale);
        row->setIcon(QIcon(preview));
      }
      row->setData(Qt::UserRole+1, doc.revision);
    }
    if (doc.active && !reordering_) setCurrentItem(row);
    ++i;
  }
  while (count()>i) delete takeItem(count()-1);
  if (std::any_of(docs.begin(),docs.end(),[this](const auto& doc) { return doc.active && excluded_.contains(doc.id); }))
    setCurrentRow(-1);
}
void OneStepPanel::paintEvent(QPaintEvent* event) {
  QListWidget::paintEvent(event);
  QPainter painter(viewport());
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setBrush(Qt::NoBrush);
  painter.setPen(QPen(theme().text_secondary,1.5));
  for(int i=0;i<count();++i){
    auto* root=item(i);
    if(root->data(Qt::UserRole+2).toInt()!=0 || !root->data(Qt::UserRole+4).toBool())continue;
    auto* last=root;
    if (is_two_column(*this)) {
      const auto child_id = root->data(kPairedChildRole).toLongLong();
      if (child_id == 0 || i + 1 >= count()) continue;
      last = item(++i);
      if (last->data(Qt::UserRole).toLongLong() != child_id ||
          visualItemRect(root).top() != visualItemRect(last).top()) continue;
    } else {
      while(i+1<count() && item(i+1)->data(Qt::UserRole+2).toInt()>0)last=item(++i);
    }
    const auto frame=QRectF(visualItemRect(root).united(visualItemRect(last))).adjusted(3,3,-3,-3);
    if(frame.intersects(viewport()->rect()))painter.drawRoundedRect(frame,9,9);
  }
}
void OneStepPanel::set_position(bool animate) {
  const auto* bar=tabs_->tabBar();
  const int top = bar->isHidden() ? 0 : bar->mapTo(tabs_,QPoint(0,0)).y()+std::max(bar->height(),bar->sizeHint().height());
  const int mode = property("thumbnailMode").toInt();
  const int sidebar_width = mode == kLargeTwoColumns ? 2 * kLargeSidebarWidth + scrollbar_reserve(*this) + 1
      : mode == kSmallSingleColumn ? kSmallSidebarWidth : kLargeSidebarWidth;
  const int target_width = std::min(sidebar_width, tabs_->width());
  const int target_height = std::max(1,tabs_->height()-top);
  const QPoint end(open_ ? 0 : -target_width,top);
  slide_->stop();
  width_slide_->stop();
  if (animate && open_ && isVisible() && width() != target_width) {
    move(end);
    if (height() != target_height) resize(width(), target_height);
    width_slide_->setStartValue(QSize(width(), height()));
    width_slide_->setEndValue(QSize(target_width, target_height));
    width_slide_->start();
    slide_->setStartValue(end);
    slide_->setEndValue(end);
    return;
  }
  resize(target_width, target_height);
  if (!animate) { move(end); slide_->setStartValue(end); slide_->setEndValue(end); return; }
  slide_->setStartValue(pos());
  slide_->setEndValue(end);
  slide_->start();
}
void OneStepPanel::set_open(bool open) {
  open_ = open;
  if (open) {
    if (!isVisible()) { set_position(false); move(-width(),y()); }
    sync(); show(); raise();
  }
  set_position(true);
}
bool OneStepPanel::accept_drag(QDropEvent* event, bool drop) {
  auto* row = project_at(*this, event->position().toPoint());
  const auto src = layer_drag_source_session_from_mime_data(event->mimeData());
  const auto ids = layer_ids_from_mime_data(event->mimeData());
  if (!row || !src || ids.empty()) return false;
  const auto dst = row->data(Qt::UserRole).toLongLong();
  if (dst == *src) return false;
  if (drop) QTimer::singleShot(0,this,[this,src,ids,dst]{transfer(*src,ids,dst);});
  setCurrentItem(row);
  event->setDropAction(Qt::CopyAction);
  event->accept();
  return true;
}
void OneStepPanel::request_document_close(qint64 id) {
  QTimer::singleShot(0, this, [this, id] {
    const QPointer guard(this);
    if (close_document) close_document(id);
    if (guard) sync();
  });
}
void OneStepPanel::mousePressEvent(QMouseEvent* e) {
  middle_pressed_.reset();
  if (e->button() == Qt::MiddleButton) {
    if (const auto* card = project_at(*this, e->position().toPoint())) {
      middle_pressed_ = card->data(Qt::UserRole).toLongLong();
      e->accept();
      return;
    }
  }
  pressed_.reset();
  reordering_=false;
  if(e->button()==Qt::LeftButton) {
    press_=e->position().toPoint();
    if (auto* card=project_at(*this, press_)) pressed_=card->data(Qt::UserRole).toLongLong();
  }
  QListWidget::mousePressEvent(e);
}
void OneStepPanel::mouseDoubleClickEvent(QMouseEvent* event) {
  auto* card = project_at(*this, event->position().toPoint());
  if (event->button() == Qt::LeftButton && card && rename) {
    const QRect bounds = visualItemRect(card);
    const QRect caption = caption_rect(bounds, fontMetrics());
    if (caption.contains(event->position().toPoint())) {
      auto anchor = caption;
      anchor.moveTopLeft(viewport()->mapToGlobal(anchor.topLeft()));
      const auto id = card->data(Qt::UserRole).toLongLong();
      pressed_.reset();
      QTimer::singleShot(0, this, [this, id, anchor] { rename(id, anchor); });
      event->accept();
      return;
    }
  }
  QListWidget::mouseDoubleClickEvent(event);
}
void OneStepPanel::mouseMoveEvent(QMouseEvent* e) {
  const auto pos=e->position().toPoint();
  if(pressed_ && (e->buttons() & Qt::LeftButton) &&
     (reordering_ || (pos-press_).manhattanLength() >= QApplication::startDragDistance())) {
    // Keep the sidebar's own reorder gesture until the pointer leaves its
    // right edge. Only the visible tile page takes a document-session drag.
    const auto* page = tabs_->currentWidget();
    if (viewport()->mapTo(this, pos).x() >= width() && page && page->isVisible() &&
        page->objectName() == QStringLiteral("documentTilePage")) {
      auto* drag = new QDrag(this);
      auto* mime = new QMimeData;
      mime->setData(kOneStepDocumentSessionMimeType, QByteArray::number(*pressed_));
      drag->setMimeData(mime);
      pressed_.reset();
      if (reordering_) order_ = std::move(order_before_drag_);
      reordering_ = false;
      setState(NoState);
      sync();
      e->accept();
      drag->exec(Qt::MoveAction);
      return;
    }
    if (!reordering_) order_before_drag_ = order_;
    reordering_=true;
    if (pos.y()<14) scrollToItem(item(std::max(0,indexAt(pos).row()-1)));
    if (pos.y()>viewport()->height()-14) scrollToItem(item(std::min(count()-1,indexAt(pos).row()+1)));
    if (auto* dest=project_at(*this, pos)) {
      const int a=order_.indexOf(*pressed_), b=order_.indexOf(dest->data(Qt::UserRole).toLongLong());
      if(a>=0 && b>=0 && a!=b) { order_.move(a,b); sync(); }
    }
    e->accept(); return;
  }
  QListWidget::mouseMoveEvent(e);
}
void OneStepPanel::mouseReleaseEvent(QMouseEvent* e) {
  if (e->button() == Qt::MiddleButton && middle_pressed_) {
    const auto id = *middle_pressed_;
    middle_pressed_.reset();
    if (const auto* card = project_at(*this, e->position().toPoint());
        card && card->data(Qt::UserRole).toLongLong() == id) {
      request_document_close(id);
    }
    e->accept();
    return;
  }
  pressed_.reset();
  if (reordering_) {
    order_before_drag_.clear();
    reordering_=false; setState(NoState); sync(); e->accept(); return;
  }
  QListWidget::mouseReleaseEvent(e);
}
void OneStepPanel::dragEnterEvent(QDragEnterEvent* e) {
  if (layer_drag_source_session_from_mime_data(e->mimeData())) { e->setDropAction(Qt::CopyAction); e->accept(); }
}
void OneStepPanel::dragMoveEvent(QDragMoveEvent* e) { if (!accept_drag(e,false)) e->ignore(); }
void OneStepPanel::dropEvent(QDropEvent* e) { if (!accept_drag(e,true)) e->ignore(); }
bool OneStepPanel::handle_pointer_event(QObject* watched,QEvent* event) {
  const bool idle_layout = event->type() == QEvent::LayoutRequest &&
      width_slide_->state() != QAbstractAnimation::Running && slide_->state() != QAbstractAnimation::Running;
  if (open_ && ((watched == tabs_ && (event->type() == QEvent::Resize || idle_layout)) ||
                (watched == tabs_->tabBar() && (event->type() == QEvent::Show || event->type() == QEvent::Hide || event->type() == QEvent::Move || event->type() == QEvent::Resize))))
    set_position(false);
  if (open_ && isVisible() && (event->type()==QEvent::MouseMove || event->type()==QEvent::MouseButtonRelease)) {
    auto* canvas = qobject_cast<CanvasWidget*>(watched);
    auto* mouse = static_cast<QMouseEvent*>(event);
    if (!canvas || canvas->tool()!=CanvasTool::Move) return false;
    const QPoint pt=viewport()->mapFromGlobal(mouse->globalPosition().toPoint());
    auto* row = viewport()->rect().contains(pt) ? project_at(*this, pt) : nullptr;
    if (!row) return false;
    const auto src=source_id(canvas);
    const auto dst=row->data(Qt::UserRole).toLongLong();
    if (!src || *src==dst) return false;
    if (event->type()==QEvent::MouseMove && mouse->buttons().testFlag(Qt::LeftButton)) setCurrentItem(row);
    if (event->type()==QEvent::MouseButtonRelease && mouse->button()==Qt::LeftButton) {
      const auto ids=selection();
      QEvent finish(one_step_transfer_event());
      finish.ignore();
      if (!ids.empty()) QApplication::sendEvent(canvas,&finish);
      if (finish.isAccepted()) {
        transfer(*src,ids,dst);
        return true;
      }
    }
  }
  return false;
}
} // namespace patchy::ui
