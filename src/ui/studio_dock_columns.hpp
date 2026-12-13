#pragma once

#include "ui/app_settings.hpp"
#include "ui/localization.hpp"
#include <QDockWidget>
#include <QApplication>
#include <functional>
#include <QPainter>
#include <QStyleOptionToolButton>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QTimer>
#include <QVariantAnimation>
#include <QTabBar>
#include <QSet>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QMenu>
#include <QMouseEvent>
#include <QStyle>
#include <QToolButton>
#include <algorithm>

#include "ui/studio_panel_rail.hpp"
namespace patchy::ui {

// Center the ink on the clickable rectangle independently of the UI font baseline.
class StudioHeaderButton final : public QToolButton {
 public:
  using QToolButton::QToolButton;
 protected:
  void changeEvent(QEvent* e) override {
    QToolButton::changeEvent(e);
    if (e->type()==QEvent::LanguageChange && objectName()=="bigBangClose") {
      setAccessibleName(QObject::tr("Close"));
      setToolTip(QObject::tr("Close") + QStringLiteral(" (Esc)"));
    }
  }
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    QStyleOptionToolButton option;
    initStyleOption(&option);
    option.text.clear();
    option.features = QStyleOptionToolButton::None;
    style()->drawComplexControl(QStyle::CC_ToolButton, &option, &painter, this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(QRectF(rect()).center());
    painter.setPen(QPen(palette().color(QPalette::ButtonText), 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (text()==QStringLiteral("≡")) {
      for (const int y : {-4,0,4}) painter.drawLine(QPointF(-6,y),QPointF(6,y));
    } else if (text()==QStringLiteral("×")) {
      painter.drawLine(QPointF(-4.5,-4.5),QPointF(4.5,4.5));
      painter.drawLine(QPointF(-4.5,4.5),QPointF(4.5,-4.5));
    } else {
      if (text()==QStringLiteral("«")) painter.scale(-1,1);
      for (const int x : {-5,1}) painter.drawPolyline(QPolygonF{{qreal(x),-4},{x+4.,0},{qreal(x),4}});
    }
  }
};
class StudioTitleTabBar final : public QTabBar {
public:
  using QTabBar::QTabBar;
  std::function<void(int)> activateTab;
  std::function<void()> finishedGesture;
  std::function<void(QString,QPoint)> droppedOutside;
  [[nodiscard]] bool pressed() const noexcept { return pressed_; }

protected:
  void mousePressEvent(QMouseEvent* event) override {
    if (event->button()==Qt::LeftButton && tabAt(event->position().toPoint())>=0) {
      draggedPanel_=tabData(tabAt(event->position().toPoint())).toString();
      press_=event->globalPosition().toPoint();
      pressed_=true;
      moved_=false;
    }
    QTabBar::mousePressEvent(event);
  }
  void mouseMoveEvent(QMouseEvent* event) override {
    if (pressed_ && (event->globalPosition().toPoint()-press_).manhattanLength()>=QApplication::startDragDistance())
      moved_=true;
    QTabBar::mouseMoveEvent(event);
  }
  void mouseReleaseEvent(QMouseEvent* event) override {
    const bool completed=pressed_ && event->button()==Qt::LeftButton;
    if (completed) pressed_=false;
    QTabBar::mouseReleaseEvent(event);
    if (!completed) return;
    const int index=tabAt(event->position().toPoint());
    if (moved_ && droppedOutside && !rect().adjusted(-8,-8,8,8).contains(event->position().toPoint()))
      droppedOutside(draggedPanel_,event->globalPosition().toPoint());
    if (!moved_ && index>=0 && activateTab) activateTab(index);
    if (finishedGesture) finishedGesture();
  }
  bool event(QEvent* event) override {
    if (event->type()==QEvent::UngrabMouse && pressed_) {
      pressed_=false;
      if (finishedGesture) finishedGesture();
    }
    return QTabBar::event(event);
  }
private:
  QString draggedPanel_;
  QPoint press_;
  bool pressed_{}, moved_{};
};

// Follow the current Qt layout, including tab groups. A panel moved by the
// user belongs to the column it actually occupies, regardless of its tool.
class StudioDockColumns final : public QObject {
public:
  StudioDockColumns(QMainWindow *window, QDockWidget *character,
                    QDockWidget *paragraph)
      : QObject(window), window_(window), character_(character),
        paragraph_(paragraph) {
    tabOrders_=app_settings().value(QStringLiteral("studio/dockTabOrder")).toMap();
    refresh_.setSingleShot(true);
    connect(&refresh_, &QTimer::timeout, this, [this] { refreshHeaders(); });
    for (auto *d : window_->findChildren<QDockWidget *>(
             QString(), Qt::FindDirectChildrenOnly)) {
      if (!d->objectName().startsWith("studio.") && d != character &&
          d != paragraph && d->objectName() != "customActionsDock")
        continue;
      installPanel(d);
    }
    // QObject child order changes whenever a dock is raised.
    const QStringList defaults{character_->objectName(),paragraph_->objectName(),"studio.colorDock",
                               "studio.layersDock","studio.channelsDock","studio.pathsDock","studio.propertiesDock"};
    std::stable_sort(panels_.begin(),panels_.end(),[&](auto* a, auto* b) {
      const auto rank=[&](auto* panel) {
        const auto index=defaults.indexOf(panel->objectName());
        return index<0 ? defaults.size() : index;
      };
      return rank(a)<rank(b);
    });
    window_->installEventFilter(this);
    refresh_.start(0);
  }
  void expandCollapsed() {
    for (auto* dock : panels_)
      if (collapsed(dock)) toggle(dock);
  }
  void restoreCollapsed() {
    for (auto *d : panels_) {
      auto saved = app_settings().value(key(d)).toStringList();
      if (!d->isHidden() && !saved.isEmpty())
        setCollapsed(d, saved);
    }
  }

protected:
  bool eventFilter(QObject *watched, QEvent *e) override {
    if (watched == window_ && e->type() == QEvent::ChildAdded) {
      // A canvas creates its assistant dock on demand, after workspace setup.
      discoverAssistantDocks_ = true;
      if (!refresh_.isActive()) refresh_.start(0);
    }
    if (watched == window_ && handleDivider(e)) return true;
    switch (e->type()) {
    case QEvent::Move:
      // A floating panel's screen position has no effect on the dock columns.
      // A drag delivers many Move events without changing any tab or column.
      if (const auto* dock = qobject_cast<QDockWidget*>(watched); dock && dock->isFloating()) return false;
      [[fallthrough]];
    case QEvent::Resize:
    case QEvent::Show:
    case QEvent::Hide:
    case QEvent::LayoutRequest:
      if (!refresh_.isActive())
        refresh_.start(0);
      break;
    default:
      break;
    }
    return false;
  }

private:
  void installPanel(QDockWidget* d) {
    panels_.append(d);
    d->setAcceptDrops(true);
    auto *title = new QWidget(d);
    title->setObjectName("studioPanelTitle");
    if (d->objectName()=="studio.bigBangDock") title->setProperty("bigBangTitle",true);
    auto *row = new QHBoxLayout(title);
    row->setContentsMargins(4, 0, 4, 0);
    row->setSpacing(0);
    auto* tabs = new StudioTitleTabBar(title);
    tabs->setObjectName("studioTitleTabs");
    tabs->setMovable(true);
    tabs->setDrawBase(false);
    tabs->setExpanding(false);
    tabs->setLayoutDirection(Qt::LeftToRight);
    tabs->setUsesScrollButtons(true);
    tabs->setContextMenuPolicy(Qt::CustomContextMenu);
    tabs->finishedGesture=[this]{refresh_.start(0);};
    tabs->droppedOutside=[this](const QString& id,QPoint point) {
      auto* moving=window_->findChild<QDockWidget*>(id);
      if (!moving) return;
      QWidget* hit=QApplication::widgetAt(point);
      while(hit && !qobject_cast<QDockWidget*>(hit)) hit=hit->parentWidget();
      auto* target=qobject_cast<QDockWidget*>(hit);
      if(target==moving) return;
      if(target && panels_.contains(target) && !target->isFloating()) {
        moving->setFloating(false);
        window_->tabifyDockWidget(target,moving);
      } else {
        moving->setFloating(true);
        moving->move(point-QPoint(25,12));
      }
      moving->show();
      moving->raise();
    };
    tabs->activateTab=[this,tabs](int index) {
      const auto id=tabs->tabData(index).toString();
      for (auto* panel : panels_)
        if (panel->objectName()==id) { panel->raise(); break; }
    };
    connect(tabs, &QTabBar::tabMoved, this, [this, tabs](int,int) {
      QStringList order;
      for (int i=0; i<tabs->count(); ++i) order.append(tabs->tabData(i).toString());
      tabOrders_.insert(tabs->property("group").toString(),order);
      app_settings().setValue(QStringLiteral("studio/dockTabOrder"),tabOrders_);
      refresh_.start(0);
    });
    connect(tabs, &QTabBar::customContextMenuRequested, tabs, [tabs](const QPoint& pos) {
      const int index=tabs->tabAt(pos);
      if (index<0 || tabs->count()<2) return;
      const bool chinese=LocalizationManager::instance().current_language().startsWith("zh");
      QMenu menu(tabs);
      auto* left=menu.addAction(chinese ? QStringLiteral("标签左移") : QStringLiteral("Move Tab Left"));
      auto* right=menu.addAction(chinese ? QStringLiteral("标签右移") : QStringLiteral("Move Tab Right"));
      left->setEnabled(index>0);
      right->setEnabled(index+1<tabs->count());
      auto* chosen=menu.exec(tabs->mapToGlobal(pos));
      if (chosen==left || chosen==right) tabs->moveTab(index,index+(chosen==left ? -1 : 1));
    });
    tabs->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
    row->addWidget(tabs,1);
    auto *name = new QLabel(d->windowTitle(), title);
    name->setObjectName("studioPanelName");
    name->setAttribute(Qt::WA_TransparentForMouseEvents);
    connect(d, &QWidget::windowTitleChanged, name, &QLabel::setText);
    row->addWidget(name,1,Qt::AlignLeft | Qt::AlignVCenter);
    auto button = [&](QString text) {
      auto *b = new StudioHeaderButton(title);
      b->setText(text);
      b->setAutoRaise(true);
      b->setFocusPolicy(Qt::NoFocus);
      b->setFixedSize(26, 26);
      row->addWidget(b,0,Qt::AlignVCenter);
      return b;
    };
    if (d->objectName() == "studio.bigBangDock") {
      auto* dismiss = button(QStringLiteral("×"));
      dismiss->setObjectName("bigBangClose");
      auto translate_close = [dismiss] {
        dismiss->setAccessibleName(QObject::tr("Close"));
        dismiss->setToolTip(QObject::tr("Close") + QStringLiteral(" (Esc)"));
      };
      translate_close();
      connect(d,&QWidget::windowTitleChanged,dismiss,translate_close);
      connect(dismiss,&QToolButton::clicked,d,&QWidget::hide);
    }
    auto* options = button(QStringLiteral("≡"));
    auto* menu = new QMenu(options);
    auto* detach = menu->addAction(QStringLiteral("浮动／停靠"));
    auto* close = menu->addAction(QStringLiteral("关闭面板"));
    options->setMenu(menu);
    options->setPopupMode(QToolButton::InstantPopup);
    auto *fold = button(QStringLiteral("»"));
    options->setAccessibleName(QStringLiteral("面板菜单"));
    fold->setAccessibleName(QStringLiteral("收起或展开这一列"));
    fold->setObjectName("studioColumnFold");
    connect(detach, &QAction::triggered, d,
            [d] { d->setFloating(!d->isFloating()); });
    connect(close, &QAction::triggered, d, &QWidget::close);
    connect(fold, &QToolButton::clicked, this, [this, d] { toggle(d); });
    d->setTitleBarWidget(title);
    d->setMinimumWidth(minWidth);
    if (d == character_ || d == paragraph_)
      capHeight(d);
    connect(d, &QDockWidget::dockLocationChanged, this,
            [this, d, previous = window_->dockWidgetArea(d)](
                Qt::DockWidgetArea area) mutable {
              if (previous == area)
                return;
              previous = area;
              if (area == Qt::LeftDockWidgetArea ||
                  area == Qt::RightDockWidgetArea)
                QTimer::singleShot(0, d, [this, d] {
                  if (!d->isHidden() && !d->isFloating() && !collapsed(d))
                    window_->resizeDocks({d}, {preferredWidth},
                                         Qt::Horizontal);
                });
            });
    connect(d, &QDockWidget::topLevelChanged, this, [d](bool floating) {
      if (floating && !collapsed(d))
        d->resize(std::max(preferredWidth, d->minimumSizeHint().width()),
                  std::min({d->height(), d->maximumHeight(), 500}));
    });
    d->installEventFilter(this);
    if (d->widget()) {
      d->widget()->installEventFilter(this);
      if (!collapsed(d) && (d->objectName() == "studio.propertiesDock" || d->objectName() == "studio.openAiToolsDock"))
        for (auto* child : d->widget()->findChildren<QWidget*>()) child->installEventFilter(this);
    }
  }
  bool discoverAssistantDocks_ = true;
  QVariantMap tabOrders_;
  static constexpr int minWidth = 280, preferredWidth = 280;
  static QString key(QDockWidget *d) {
    return "studio/fold5/" + d->objectName();
  }
  static bool collapsed(QDockWidget *d) {
    return !d->property("foldMembers").toStringList().isEmpty();
  }
  void capHeight(QDockWidget* dock) {
    if (!dock->widget()) return;
    int height = dock->widget()->sizeHint().height();
    for (auto* tab : window_->tabifiedDockWidgets(dock)) {
      if ((tab == character_ || tab == paragraph_) && tab->widget() && !tab->isHidden())
        height = std::max(height, tab->widget()->sizeHint().height());
    }
    dock->setMaximumHeight(height + 28);
  }
  void fitStackedInspector(QDockWidget* dock) {
    auto* scroll = qobject_cast<QScrollArea*>(dock->widget());
    if (!scroll && dock->widget()) scroll = dock->widget()->findChild<QScrollArea*>();
    if (!scroll || !scroll->widget()) return;
    bool stacked = onScreen(dock) && !collapsed(dock);
    if (stacked) {
      stacked = std::ranges::any_of(panels_, [this,dock](auto* other) {
        return other != dock && onScreen(other) && sameColumn(dock,other) &&
            other->y() >= dock->y() + dock->height() - 3;
      });
    }
    auto* motion = dock->findChild<QVariantAnimation*>(QStringLiteral("studioInspectorHeightMotion"),
                                                       Qt::FindDirectChildrenOnly);
    if (stacked) {
      auto* content = scroll->widget();
      const int width = scroll->viewport()->width();
      const int desired = content->hasHeightForWidth() ? content->heightForWidth(width)
                                                       : content->sizeHint().height();
      const int title = dock->titleBarWidget()->sizeHint().height();
      const int available = window_->height() - dock->y() - 130;
      const int fullHeight = title + std::max({desired,content->minimumSizeHint().height(),120}) +
          2 * scroll->frameWidth() + 6;
      const int limit = std::min(fullHeight,std::max(available,180));
      const auto scrollPolicy = fullHeight <= limit ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded;
      if (!motion) {
        motion = new QVariantAnimation(dock);
        motion->setObjectName(QStringLiteral("studioInspectorHeightMotion"));
        motion->setEndValue(limit);
        motion->setDuration(180);
        motion->setEasingCurve(QEasingCurve::OutCubic);
        connect(motion,&QVariantAnimation::valueChanged,dock,[dock](const QVariant& value) {
          if (value.isValid()) dock->setFixedHeight(value.toInt());
        });
        dock->setFixedHeight(limit);
      } else if (motion->endValue().toInt() != limit) {
        motion->stop();
        {
          const QSignalBlocker blocker(motion);
          motion->setStartValue(dock->height());
          motion->setEndValue(limit);
        }
        motion->start();
      }
      if (scroll->verticalScrollBarPolicy() != scrollPolicy) scroll->setVerticalScrollBarPolicy(scrollPolicy);
      return;
    }

    delete motion;
    if (scroll->verticalScrollBarPolicy() != Qt::ScrollBarAsNeeded)
      scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    if (dock->minimumHeight() != 0) dock->setMinimumHeight(0);
    if (dock->maximumHeight() != QWIDGETSIZE_MAX) dock->setMaximumHeight(QWIDGETSIZE_MAX);
  }
  bool onScreen(QDockWidget *d) const {
    return d->isVisible() && !d->isFloating() &&
           d->geometry().intersects(window_->rect());
  }
  bool sameColumn(QDockWidget *a, QDockWidget *b) const {
    return window_->dockWidgetArea(a) == window_->dockWidgetArea(b) &&
           std::abs(a->x() - b->x()) < 5 &&
           std::abs(a->width() - b->width()) < 5;
  }
  struct ColumnWidth {
    QDockWidget* dock;
    int initial, minimum, maximum;
    bool resizing;
  };
  QList<ColumnWidth> drag_;
  int pressX_ = 0, minimumDelta_ = 0, maximumDelta_ = 0;

  bool handleDivider(QEvent* event) {
    if (event->type() == QEvent::MouseButtonPress) {
      auto* mouse = static_cast<QMouseEvent*>(event);
      if (mouse->button() != Qt::LeftButton || !drag_.isEmpty()) return false;
      const QPoint pos = mouse->position().toPoint();
      if (window_->childAt(pos)) return false;
      const int gap = window_->style()->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent, nullptr, window_);
      QDockWidget* target = nullptr;
      for (auto* dock : panels_) {
        if (!onScreen(dock) || collapsed(dock) || window_->dockWidgetArea(dock) != Qt::RightDockWidgetArea) continue;
        const auto r = dock->geometry();
        if (pos.x() >= r.left()-gap && pos.x() < r.left() && pos.y() >= r.top() && pos.y() <= r.bottom()) {
          target = dock;
          break;
        }
      }
      if (!target || !window_->centralWidget()) return false;
      pressX_ = mouse->globalPosition().toPoint().x();
      minimumDelta_ = -target->width();
      auto* canvas = window_->centralWidget();
      maximumDelta_ = std::max(0, canvas->width() - std::max(canvas->minimumWidth(), canvas->minimumSizeHint().width()));
      // Constrain all visible stacks for this gesture. Only the target column
      // takes space from the central canvas, even with nested or tabbed docks.
      for (auto* dock : panels_) {
        if (!onScreen(dock) || window_->dockWidgetArea(dock) != Qt::RightDockWidgetArea) continue;
        const bool resizing = sameColumn(target, dock);
        drag_.append({dock, dock->width(), dock->minimumWidth(), dock->maximumWidth(), resizing});
        if (resizing) {
          const int floor = std::max(dock->minimumWidth(), dock->minimumSizeHint().width());
          minimumDelta_ = std::max(minimumDelta_, std::min(0, floor-dock->width()));
          maximumDelta_ = std::min(maximumDelta_, dock->maximumWidth()-dock->width());
        }
      }
      return true;
    }
    if (drag_.isEmpty()) return false;
    if (event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonRelease) {
      auto* mouse = static_cast<QMouseEvent*>(event);
      const int dx = std::clamp(pressX_ - mouse->globalPosition().toPoint().x(), minimumDelta_, maximumDelta_);
      for (const auto& item : drag_)
        item.dock->setFixedWidth(item.initial + (item.resizing ? dx : 0));
      window_->layout()->activate();
      if (event->type() == QEvent::MouseMove) return true;
      finishDivider();
      return true;
    }
    if (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::UngrabMouse || event->type() == QEvent::Hide)
      finishDivider();
    return false;
  }
  void finishDivider() {
    QList<QDockWidget*> columns;
    QList<int> widths;
    for (const auto& item : drag_) {
      if (std::none_of(columns.begin(), columns.end(), [&](auto* d) { return sameColumn(d, item.dock); })) {
        columns.append(item.dock);
        widths.append(item.dock->width());
      }
      item.dock->setProperty("dividerWidth",item.dock->width());
      item.dock->setMinimumWidth(item.minimum);
      item.dock->setMaximumWidth(item.maximum);
    }
    drag_.clear();
    window_->resizeDocks(columns, widths, Qt::Horizontal);
  }
  void syncTabs(QDockWidget* dock) {
    auto* title = dock->titleBarWidget();
    auto* tabs = static_cast<StudioTitleTabBar*>(title->findChild<QTabBar*>("studioTitleTabs"));
    auto* label = title->findChild<QLabel*>("studioPanelName");
    if (collapsed(dock) || tabs->pressed()) return;

    auto members=window_->tabifiedDockWidgets(dock);
    members.removeIf([](auto* member) { return member->isHidden(); });
    if (members.isEmpty() || dock->isFloating()) {
      tabs->hide();
      label->show();
      return;
    }

    members.append(dock);
    std::sort(members.begin(),members.end(),[this](auto* a,auto* b) {
      return panels_.indexOf(a)<panels_.indexOf(b);
    });
    QStringList groupIds;
    for (auto* member : members) groupIds.append(member->objectName());
    auto groupKey=groupIds;
    groupKey.sort(Qt::CaseSensitive);
    const auto key=groupKey.join(u',');
    auto order=tabOrders_.value(key).toStringList();
    if (order.size()!=groupIds.size() || QSet<QString>(order.begin(),order.end())!=
                                         QSet<QString>(groupIds.begin(),groupIds.end()))
      order=groupIds;

    QStringList existing;
    for (int i=0;i<tabs->count();++i) existing.append(tabs->tabData(i).toString());
    const QSignalBlocker blocked(tabs);
    if (existing!=order) {
      while (tabs->count()) tabs->removeTab(tabs->count()-1);
      for (const auto& id : order) tabs->setTabData(tabs->addTab(QString{}),id);
    }
    tabs->setProperty("group",key);
    for (int i=0;i<order.size();++i) {
      const auto index=groupIds.indexOf(order[i]);
      const auto text=members[index]->windowTitle();
      if (tabs->tabText(i)!=text) tabs->setTabText(i,text);
    }
    tabs->setCurrentIndex(order.indexOf(dock->objectName()));
    tabs->show();
    label->hide();
  }
  bool startupLayersPending_ = true;
  void selectStartupTabs() {
    // Restoring a saved workspace also restores the active dock. Wait for the
    // Layers stack itself to be on screen, after Home has restored the layout.
    if (startupLayersPending_) {
      auto* layers = window_->findChild<QDockWidget*>("studio.layersDock", Qt::FindDirectChildrenOnly);
      if (layers && !layers->isHidden() && !layers->isFloating() && !collapsed(layers)) {
        const auto group = window_->tabifiedDockWidgets(layers);
        if (onScreen(layers) || std::ranges::any_of(group, [this](auto* dock) { return onScreen(dock); })) {
          startupLayersPending_ = false;
          layers->raise();
        }
      }
    }
    if (!window_->property("studioFirstTabsPending").toBool() || std::ranges::none_of(panels_, [this](auto* dock) { return onScreen(dock); }))
      return;
    window_->setProperty("studioFirstTabsPending",false);
    QSet<QDockWidget*> seen;
    for (auto* dock : panels_) {
      if (seen.contains(dock) || dock->isHidden() || dock->isFloating() || collapsed(dock)) continue;
      auto group = window_->tabifiedDockWidgets(dock);
      group.removeIf([](auto* member) { return member->isHidden(); });
      if (group.isEmpty()) continue;
      group.append(dock);
      seen.unite(QSet<QDockWidget*>(group.begin(),group.end()));
      std::sort(group.begin(),group.end(),[this](auto* a,auto* b) { return panels_.indexOf(a) < panels_.indexOf(b); });
      QStringList ids;
      for (auto* member : group) ids.append(member->objectName());
      ids.sort(Qt::CaseSensitive);
      const auto order = tabOrders_.value(ids.join(u',')).toStringList();
      const bool validOrder = order.size() == ids.size() &&
          QSet<QString>(order.begin(),order.end()) == QSet<QString>(ids.begin(),ids.end());
      const auto first = ids.contains("studio.layersDock") ? QStringLiteral("studio.layersDock")
                         : validOrder ? order.front() : group.front()->objectName();
      for (auto* member : group) if (member->objectName() == first) member->raise();
    }
  }

  void refreshHeaders() {
    if (discoverAssistantDocks_) {
      discoverAssistantDocks_ = false;
      for (auto* dock : window_->findChildren<QDockWidget*>("assistantPhotoDock", Qt::FindDirectChildrenOnly)) {
        if (panels_.contains(dock)) continue;
        installPanel(dock);
        connect(dock, &QObject::destroyed, this, [this,dock] {
          panels_.removeAll(dock);
          drag_.removeIf([dock](const ColumnWidth& item) { return item.dock == dock; });
        });
      }
    }
    selectStartupTabs();
    // QMainWindow creates these tab bars lazily. The visible switchers share
    // the draggable title row with the column controls.
    for (auto* bar : window_->findChildren<QTabBar*>(QString(), Qt::FindDirectChildrenOnly))
      if (bar->maximumHeight() != 0) {
        bar->setStyleSheet("QTabBar::tab {min-height:0; max-height:0; height:0; border:0; padding:0; margin:0;}");
        bar->setFixedHeight(0);
        bar->setFocusPolicy(Qt::NoFocus);
      }
    for (auto *d : panels_) {
      if (!d->isVisible())
        continue;
      if ((d == character_ || d == paragraph_) && !collapsed(d))
        capHeight(d);
      if (!collapsed(d) && (d->objectName() == "studio.propertiesDock" || d->objectName() == "studio.openAiToolsDock"))
        fitStackedInspector(d);
      auto *fold =
          d->titleBarWidget()->findChild<QToolButton *>("studioColumnFold");
      syncTabs(d);
      bool top = onScreen(d);
      for (auto *other : panels_)
        if (onScreen(other) && sameColumn(d, other) && other->y() < d->y() - 3)
          top = false;
      fold->setVisible(top || collapsed(d));
    }
    if (card_ && card_->isVisible()) card_->position();
  }
  void setCollapsed(QDockWidget *d, const QStringList &members) {
    d->setProperty("foldMembers", members);
    for (auto *p : panels_)
      if (p != d && members.contains(p->objectName()))
        p->hide();
    auto *bar = d->titleBarWidget();
    for (auto *w :
         bar->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
      w->setVisible(w->objectName() == "studioColumnFold");
    bar->findChild<QToolButton *>("studioColumnFold")
        ->setText(QStringLiteral("«"));
    if (collapsedBodies_.contains(d)) return;
    collapsedBodies_[d] = d->widget();
    d->widget()->hide();
    d->setProperty("expandedWidth", app_settings().value(key(d)+"/width",preferredWidth));
    d->setMinimumHeight(0);
    d->setMaximumHeight(QWIDGETSIZE_MAX);
    auto* rail = new QScrollArea(d);
    rail->setObjectName("studioIconRail");
    rail->setFrameShape(QFrame::NoFrame);
    rail->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    rail->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* body = new QWidget;
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(0,3,0,2);
    layout->setSpacing(1);
    const auto active = app_settings().value(key(d)+"/active").toStringList();
    for (const auto& name : members) {
      auto* panel = window_->findChild<QDockWidget*>(name);
      if (!panel) continue;
      if (layout->count() && active.contains(name)) {
        auto* line = new QFrame(body);
        line->setFrameShape(QFrame::HLine);
        line->setFixedHeight(5);
        layout->addWidget(line);
      }
      auto* icon = new StudioPanelIcon(panel,body);
      layout->addWidget(icon,0,Qt::AlignHCenter);
      connect(icon,&QToolButton::clicked,this,[this,d,icon,p=QPointer<QDockWidget>(panel)] {
        if (!card_) card_ = new StudioPanelCard(window_);
        card_->activate(d,p,icon,collapsedBodies_.value(d));
      });
    }
    layout->addStretch();
    const int stripHeight = std::min(340,layout->sizeHint().height()+18);
    rail->setWidget(body);
    rail->setWidgetResizable(true);
    d->setWidget(rail);
    rail->show();
    // Resize only after the new content is visible. Otherwise Qt caches the
    // title-only maximum height and clips the entire strip.
    d->setFixedWidth(34);
    d->setMinimumHeight(stripHeight+bar->sizeHint().height());
    d->updateGeometry();
    window_->resizeDocks({d}, {34}, Qt::Horizontal);
    window_->resizeDocks({d}, {window_->height()}, Qt::Vertical);
  }
  QHash<QDockWidget*, QPointer<QWidget>> collapsedBodies_;
  QPointer<StudioPanelCard> card_;
  void toggle(QDockWidget *d) {
    if (card_) card_->dismiss();
    auto members = d->property("foldMembers").toStringList();
    QList<ColumnWidth> held;
    auto hold = [&held](QDockWidget* panel, int width) {
      held.append({panel, panel->width(), panel->minimumWidth(), panel->maximumWidth(), false});
      panel->setFixedWidth(width);
    };
    // Qt redistributes a vacated column across its neighbours. Keep their
    // widths for the layout pass so the canvas receives the released space.
    for (auto* panel : panels_)
      if (onScreen(panel) && window_->dockWidgetArea(panel)==window_->dockWidgetArea(d) && !sameColumn(panel,d))
        hold(panel,panel->width());
    if (members.isEmpty()) {
      QStringList active;
      for (auto *p : panels_) {
        if (!onScreen(p) || !sameColumn(d, p))
          continue;
        active.append(p->objectName());
        members.append(p->objectName());
        for (auto *tab : window_->tabifiedDockWidgets(p))
          if (!tab->isHidden())
            members.append(tab->objectName());
      }
      members.removeDuplicates();
      if (members.isEmpty()) members.append(d->objectName());
      // A folded neighbour removes its separator. Qt may add that strip
      // to this column. Store the dragged width without accumulating strips.
      const int lastWidth=d->property("dividerWidth").toInt();
      const int separator=window_->style()->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent,nullptr,window_);
      const int width=lastWidth>0 && std::abs(lastWidth-d->width())<=separator ? lastWidth : d->width();
      d->setProperty("expandedWidth", width);
      d->setProperty("expandedMaximum",d->maximumWidth());
      app_settings().setValue(key(d), members);
      app_settings().setValue(key(d) + "/width", width);
      app_settings().setValue(key(d) + "/active", active);
      setCollapsed(d, members);
    } else {
      const auto active =
          app_settings().value(key(d) + "/active").toStringList();
      int expandedWidth = app_settings().value(key(d) + "/width", d->property("expandedWidth")).toInt();
      if (auto* rail = d->findChild<QScrollArea*>("studioIconRail",Qt::FindDirectChildrenOnly)) {
        d->setMinimumHeight(0);
        rail->hide();
        d->setWidget(collapsedBodies_.take(d));
        rail->setObjectName({});
        rail->deleteLater();
      }
      app_settings().remove(key(d));
      d->setProperty("foldMembers", QStringList{});
      d->setMaximumWidth(QWIDGETSIZE_MAX);
      d->setMinimumWidth(minWidth);
      for (auto *w : d->titleBarWidget()->findChildren<QWidget *>(
               QString(), Qt::FindDirectChildrenOnly))
        w->show();
      d->titleBarWidget()
          ->findChild<QToolButton *>("studioColumnFold")
          ->setText(QStringLiteral("»"));
      d->widget()->show();
      for (auto *p : panels_)
        if (members.contains(p->objectName()))
          p->show();
      for (auto *p : panels_)
        if (active.contains(p->objectName()))
          p->raise();
      d->raise();
      // The collapsed title alone has a small maximum size hint. Restore
      // the cap after the dock's full body and its tab stack are visible.
      d->setMaximumWidth(d->property("expandedMaximum").isValid()
                             ? d->property("expandedMaximum").toInt() : QWIDGETSIZE_MAX);
      for (auto* panel : panels_)
        if (members.contains(panel->objectName()))
          hold(panel,std::max(preferredWidth,expandedWidth));
      window_->resizeDocks({d}, {std::max(preferredWidth, expandedWidth)}, Qt::Horizontal);
    }
    // A hide/show rebuilds the nested tab layout through posted LayoutRequests.
    // Let that pass see the desired widths before restoring the panel constraints.
    QCoreApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest);
    window_->layout()->activate();
    QList<QDockWidget*> columns{d};
    QList<int> widths{d->width()};
    for (const auto& item : held) {
      if (onScreen(item.dock) && std::none_of(columns.begin(), columns.end(), [&](auto* p) { return sameColumn(p,item.dock); })) {
        columns.append(item.dock);
        widths.append(item.dock->width());
      }
      item.dock->setMinimumWidth(item.minimum);
      item.dock->setMaximumWidth(item.maximum);
    }
    window_->resizeDocks(columns,widths,Qt::Horizontal);
    refreshHeaders();
  }

  QMainWindow *window_;
  QDockWidget *character_, *paragraph_;
  QList<QDockWidget *> panels_;
  QTimer refresh_;
};
} // namespace patchy::ui
