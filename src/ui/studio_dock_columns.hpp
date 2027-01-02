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
#include <QRubberBand>
#include <QMap>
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
  std::function<void(QString,QPoint)> droppedOutside, previewDrop;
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
    if (pressed_ && moved_ && previewDrop) previewDrop(draggedPanel_,event->globalPosition().toPoint());
    if (!pressed_ || rect().contains(event->position().toPoint())) QTabBar::mouseMoveEvent(event);
  }
  void mouseReleaseEvent(QMouseEvent* event) override {
    const bool completed=pressed_ && event->button()==Qt::LeftButton;
    if (completed) pressed_=false;
    QTabBar::mouseReleaseEvent(event);
    if (!completed) return;
    const int index=tabAt(event->position().toPoint());
    if (moved_ && droppedOutside && !rect().contains(mapFromGlobal(event->globalPosition().toPoint())))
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
    setObjectName("studioDockColumns");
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
    const QStringList defaults{character_ ? character_->objectName() : QString{},
                               paragraph_ ? paragraph_->objectName() : QString{},"studio.colorDock",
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
  static StudioDockColumns* of(QMainWindow* window) {
    return static_cast<StudioDockColumns*>(window->findChild<QObject*>("studioDockColumns",Qt::FindDirectChildrenOnly));
  }
  void installRail(QDockWidget* owner,const QStringList& members) {
    app_settings().setValue(key(owner),members);
    setCollapsed(owner,members);
  }
  void restoreWorkspaceRails(const QString& preset) {
    const auto saved=app_settings().value("studio/workspaces/rails/"+preset);
    if (!saved.isValid()) return restoreCollapsed();
    auto rails=saved.toMap();
    if (preset=="default") {
      const QString history="studio.historyDock", ai="studio.openAiToolsDock";
      auto list=rails.value(history).toStringList();
      if (list.contains(history)) {
        auto* owner=window_->findChild<QDockWidget*>(history);
        auto* tools=window_->findChild<QDockWidget*>(ai);
        if (owner && tools && tools->isFloating()) {
          tools->hide();
          tools->setFloating(false);
          window_->tabifyDockWidget(owner,tools);
          owner->raise();
        }
      }
      if (list.contains(history) && !list.contains(ai)) {
        for (auto it=rails.begin();it!=rails.end();++it) {
          auto entries=it.value().toStringList();
          if (entries.removeAll(ai)) it.value()=entries;
        }
        list.append(ai);
        rails.insert(history,list);
      }
    }
    for (auto* d : panels_) {
      const auto members=rails.value(d->objectName()).toStringList();
      if (!d->isHidden() && !members.isEmpty()) installRail(d,members);
    }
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
    if (watched->objectName()=="studioPanelIcon" && reorderIcon(static_cast<QToolButton*>(watched),e)) return true;
    if (titleDrag(watched,e)) return true;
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
  struct Landing {
    QDockWidget *target = nullptr;
    bool column = false;
    bool below = false;
    bool reverse = false;
  };
  QPointer<QDockWidget> heldPanel_;
  QPoint heldAt_, heldOffset_;
  bool draggingPanel_ = false;
  QPointer<QRubberBand> guide_;

  QPointer<QLabel> ghost_;
  QPoint tabOffset_;
  void clearPreview() {
    if (guide_) guide_->hide();
    if (ghost_) { ghost_->hide(); ghost_->deleteLater(); ghost_.clear(); }
  }
  // One snapshot per gesture. Keep the actual widgets in their layouts until
  // release, so transient reparenting never interrupts the mouse grab.
  void follow(QWidget* source,QPoint point,QPoint offset) {
    if (!ghost_) {
      ghost_=new QLabel(window_,Qt::ToolTip|Qt::FramelessWindowHint|Qt::WindowTransparentForInput|Qt::WindowDoesNotAcceptFocus);
      ghost_->setObjectName("studioPanelDragPreview");
      ghost_->setAttribute(Qt::WA_TransparentForMouseEvents);
      ghost_->setAttribute(Qt::WA_ShowWithoutActivating);
      ghost_->setPixmap(source->grab());
      ghost_->resize(source->size());
      ghost_->setMaximumSize(340,420);
      ghost_->setAlignment(Qt::AlignTop|Qt::AlignLeft);
      ghost_->setWindowOpacity(0.72);
    }
    ghost_->move(point-offset);
    ghost_->show();
  }
  Landing landing(QDockWidget *moving, QPoint global) const {
    if (!moving || moving->allowedAreas() == Qt::NoDockWidgetArea) return {};
    const QPoint local=window_->mapFromGlobal(global);
    if (local.x()>=window_->width()-36 && local.x()<=window_->width()+16 &&
        local.y()>=0 && local.y()<window_->height()) {
      QDockWidget* outer=nullptr;
      for (auto* d:panels_) {
        if (d==moving || d->allowedAreas()==Qt::NoDockWidgetArea || !onScreen(d) || window_->dockWidgetArea(d)!=Qt::RightDockWidgetArea) continue;
        if (!outer || d->geometry().right()>outer->geometry().right()) outer=d;
      }
      if (outer) return {outer,true,false,true};
    }
    // Floating targets may lie outside the main window. Ignore inactive tabs,
    // which Qt parks at negative coordinates behind the visible dock.
    for (bool floating:{true,false}) for (auto *d : panels_) {
      if (d==moving || d->allowedAreas()==Qt::NoDockWidgetArea || !d->isVisible() || d->visibleRegion().isEmpty() || collapsed(d)) continue;
      const bool detached=groupHost(d)||d->isFloating();
      if (detached!=floating || (!detached && window_->dockWidgetArea(d)!=Qt::RightDockWidgetArea)) continue;
      const QRect r(d->mapToGlobal(QPoint()),d->size());
      if (!r.adjusted(-9,-4,9,4).contains(global)) continue;
      const int x=global.x()-r.left(),y=global.y()-r.top();
      const int edge=std::clamp(r.width()/7,12,42);
      if (x<edge) return {d,true,false,false};
      if (x>=r.width()-edge) return {d,true,false,true};
      if (y<12) return {d,false,true,true};
      if (y>=r.height()-std::clamp(r.height()/5,12,48)) return {d,false,true,false};
      return {d};
    }
    return {};
  }
  void preview(QDockWidget *moving, QPoint global) {
    const auto place=landing(moving,global);
    if (ghost_) ghost_->setVisible(!place.target);
    if (!place.target) { if (guide_) guide_->hide(); return; }
    if (!guide_) {
      guide_=new QRubberBand(QRubberBand::Rectangle,window_);
      guide_->setWindowFlags(Qt::ToolTip|Qt::FramelessWindowHint|Qt::WindowTransparentForInput|Qt::WindowDoesNotAcceptFocus);
      guide_->setAttribute(Qt::WA_ShowWithoutActivating);
    }
    QRect r(place.target->mapToGlobal(QPoint()),place.target->size());
    if (place.below) {
      if (place.reverse) r.setBottom(r.center().y()); else r.setTop(r.center().y());
    } else if (place.column) {
      if (onScreen(place.target)) {
        for (auto* d:panels_) if (onScreen(d) && sameColumn(place.target,d))
          r=r.united(QRect(d->mapToGlobal(QPoint()),d->size()));
        const int edge=place.reverse?r.right():r.left();
        r.setLeft(place.reverse?edge-preferredWidth+1:edge-preferredWidth/2);
        r.setWidth(preferredWidth);
      } else if (place.reverse) r.setLeft(r.center().x()); else r.setRight(r.center().x());
    } else r.setHeight(std::max(26,place.target->titleBarWidget()->height()));
    guide_->setGeometry(r);
    guide_->show();
    guide_->raise();
  }
  // QMainWindow only splits after a dock and tabifies when the anchor
  // has tabs. Reassemble the right-hand columns from their visible rows.
  void insertBefore(QDockWidget* moving,QDockWidget* anchor,bool below=false,bool reverse=false) {
    struct Row { QDockWidget* active; QList<QDockWidget*> tabs; int height; };
    QMap<int,QMap<int,Row>> columns;
    for (auto* d:panels_) {
      if (d==moving || d->allowedAreas()==Qt::NoDockWidgetArea || !onScreen(d) || window_->dockWidgetArea(d)!=Qt::RightDockWidgetArea) continue;
      auto tabs=window_->tabifiedDockWidgets(d);
      tabs.removeAll(moving);
      tabs.removeIf([](auto* t){return t->isFloating() || t->isHidden();});
      columns[d->x()].insert(d->y(),{d,tabs,d->height()});
    }
    const int left=anchor->x();
    if (below) {
      auto& rows=columns[left];
      if (!rows.contains(anchor->y())) return;
      auto& row=rows[anchor->y()];
      row.height=std::max(1,row.height/2);
      rows.insert(anchor->y()+(reverse?-1:1),{moving,{},row.height});
    }
    const bool enabled=window_->updatesEnabled();
    window_->setUpdatesEnabled(false);
    moving->setFloating(false);
    window_->removeDockWidget(moving);
    for (const auto& col:std::as_const(columns)) for (const auto& row:col) {
      for (auto* t:row.tabs) window_->removeDockWidget(t);
      window_->removeDockWidget(row.active);
    }
    QDockWidget* previous=nullptr;
    auto append=[&](QDockWidget* d) {
      if (previous) window_->splitDockWidget(previous,d,Qt::Horizontal);
      else window_->addDockWidget(Qt::RightDockWidgetArea,d);
      d->show();
      previous=d;
    };
    moving->setFloating(false);
    for (auto it=columns.cbegin();it!=columns.cend();++it) {
      if (!below && !reverse && it.key()==left) append(moving);
      append(it.value().first().active);
      if (!below && reverse && it.key()==left) append(moving);
    }
    for (const auto& col:std::as_const(columns)) {
      QDockWidget* above=nullptr;
      for (const auto& row:col) {
        if (above) window_->splitDockWidget(above,row.active,Qt::Vertical);
        row.active->show();
        above=row.active;
      }
      QList<QDockWidget*> rows;
      QList<int> heights;
      for (const auto& row:col) {
        for (auto* t:row.tabs) {
          window_->tabifyDockWidget(row.active,t);
          t->show();
        }
        row.active->raise();
        rows<<row.active;
        heights<<row.height;
      }
      window_->resizeDocks(rows,heights,Qt::Vertical);
    }
    moving->show();
    if (!below) window_->resizeDocks({moving},{preferredWidth},Qt::Horizontal);
    window_->setUpdatesEnabled(enabled);
  }
  QMainWindow* groupHost(QDockWidget* d) const {
    auto* host=qobject_cast<QMainWindow*>(d->parentWidget());
    return host && host->objectName()=="studioFloatingGroup" ? host : nullptr;
  }
  QList<QDockWidget*> groupOf(QDockWidget* dock) const {
    auto* host=groupHost(dock);
    auto members=(host?host:window_)->tabifiedDockWidgets(dock);
    members.removeIf([](auto* p){return p->isHidden() || p->isFloating();});
    return members;
  }
  void placePanel(QDockWidget* moving,QPoint point,QPoint offset,bool whole=false,const Landing* indicated=nullptr) {
    clearPreview();
    if (!moving) return;
    const auto place=indicated?*indicated:landing(moving,point);
    auto* source=groupHost(moving);
    if (whole && source && !place.target && source->findChildren<QDockWidget*>(QString(),Qt::FindDirectChildrenOnly).size()==groupOf(moving).size()+1) {
      source->move(point-offset);
      return;
    }
    if (card_) card_->dismiss();
    const auto size=moving->size();
    const auto peers=whole ? groupOf(moving) : QList<QDockWidget*>{};
    if (!source && peers.isEmpty() && !place.target) {
      moving->setFloating(true);
      moving->move(point-offset);
      moving->show();
      moving->raise();
      return;
    }
    const bool updates=window_->updatesEnabled();
    window_->setUpdatesEnabled(false);
    auto* from=source?source:window_;
    auto detach=[&](QDockWidget* d) {
      if (d->isFloating()) d->setFloating(false);
      from->removeDockWidget(d);
      if (source) d->setParent(window_);
    };
    for (auto* tab:peers) detach(tab);
    detach(moving);
    if (source && source->findChildren<QDockWidget*>(QString(),Qt::FindDirectChildrenOnly).isEmpty()) {
      source->hide();
      source->deleteLater();
    }
    auto* dest=window_;
    if (place.target) {
      auto* target=place.target;
      if (auto* host=groupHost(target)) {
        dest=host;
      } else if (target->isFloating()) {
        const QRect frame(target->mapToGlobal(QPoint()),target->size());
        target->setFloating(false);
        window_->removeDockWidget(target);
        dest=new QMainWindow(window_,Qt::Tool|Qt::FramelessWindowHint);
        dest->setObjectName("studioFloatingGroup");
        dest->setGeometry(frame);
        dest->addDockWidget(Qt::RightDockWidgetArea,target);
        target->show();
      }
      if (!place.column && !place.below) dest->tabifyDockWidget(target,moving);
      else if (dest==window_) insertBefore(moving,target,place.below,place.reverse);
      else {
        // Split the row as a unit, including tabs on the target.
        const auto siblings=groupOf(target);
        for (auto* tab:siblings) dest->removeDockWidget(tab);
        const bool before=place.column ? !place.reverse : place.reverse;
        const auto orientation=place.column?Qt::Horizontal:Qt::Vertical;
        if (before) {
          // Replace the target in situ before inserting the old row after it.
          const auto key=target->objectName();
          const auto saved=dest->saveState();
          dest->removeDockWidget(target);
          target->setObjectName(QString{});
          const auto movingKey=moving->objectName();
          moving->setObjectName(key);
          dest->addDockWidget(Qt::RightDockWidgetArea,moving);
          dest->restoreState(saved);
          moving->setObjectName(movingKey);
          target->setObjectName(key);
          dest->splitDockWidget(moving,target,orientation);
        } else dest->splitDockWidget(target,moving,orientation);
        target->show();
        for (auto* tab:siblings) {dest->tabifyDockWidget(target,tab);tab->show();}
        target->raise();
      }
    } else if (!peers.isEmpty()) {
      dest=new QMainWindow(window_,Qt::Tool|Qt::FramelessWindowHint);
      dest->setObjectName("studioFloatingGroup");
      dest->setWindowTitle(moving->windowTitle());
      dest->addDockWidget(Qt::RightDockWidgetArea,moving);
      dest->resize(size);
      dest->move(point-offset);
    } else {
      window_->addDockWidget(Qt::RightDockWidgetArea,moving);
      moving->setFloating(true);
      moving->move(point-offset);
    }
    moving->show();
    for (auto* tab:peers) {
      dest->tabifyDockWidget(moving,tab);
      tab->show();
    }
    if (dest!=window_) dest->show();
    moving->raise();
    window_->setUpdatesEnabled(updates);
    refresh_.start(0);
  }
  void extractPanel(QDockWidget* panel,QPoint point,QPoint offset,QSize size) {
    if (!panel->widget()) {
      if (auto* prepare=panel->findChild<QAction*>("prepareRailContent")) prepare->trigger();
      if (!panel->widget()) {clearPreview();return;}
    }
    auto place=landing(panel,point);
    if (card_) card_->dismiss();
    const bool enabled=window_->updatesEnabled();
    window_->setUpdatesEnabled(false);
    for (auto* owner:panels_) {
      auto rest=owner->property("foldMembers").toStringList();
      if (!rest.removeAll(panel->objectName())) continue;
      auto active=app_settings().value(key(owner)+"/active").toStringList();
      active.removeAll(panel->objectName());
      if (owner!=panel) {
        // The rail stays mounted. Reopening all its tabs here can hide the new floating window.
        owner->setProperty("foldMembers",rest);
        app_settings().setValue(key(owner),rest);
        app_settings().setValue(key(owner)+"/active",active);
        for (auto* icon:owner->widget()->findChildren<QToolButton*>("studioPanelIcon"))
          if (icon->property("panelId").toString()==panel->objectName()) {
            icon->hide();
            icon->deleteLater();
          }
        break;
      }
      const auto width=owner->property("expandedWidth");
      const int stripWidth=owner->width();
      toggle(owner);
      if (!rest.isEmpty()) {
        auto* next=owner==panel?window_->findChild<QDockWidget*>(rest.first()):owner;
        if (next) {
          app_settings().setValue(key(next)+"/active",active);
          app_settings().setValue(key(next)+"/width",width);
          app_settings().setValue(key(next)+"-railWidth",stripWidth);
          next->show();
          next->raise();
          installRail(next,rest);
          if (owner==panel && window_->mapFromGlobal(point).x()>=window_->width()-36)
            place={next,true,false,true};
        }
      }
      break;
    }
    window_->layout()->activate();
    placePanel(panel,point,offset,false,&place);
    window_->setUpdatesEnabled(enabled);
    if (panel->isFloating()) {
      panel->setGeometry(QRect(point-offset,size));
      panel->setUpdatesEnabled(true);
      if (panel->widget()) panel->widget()->show();
      panel->show();
      panel->raise();
    }
    clearPreview();
  }
  QPointer<QToolButton> heldIcon_;
  QPoint iconOrigin_;
  bool movedIcon_ = false;
  bool outsideRail(QPoint pos) const {
    const int diff=std::abs(pos.x()-iconOrigin_.x());
    return diff>22 || (diff>=QApplication::startDragDistance() && window_->mapFromGlobal(pos).x()>=window_->width()-8);
  }
  bool reorderIcon(QToolButton* icon,QEvent* event) {
    if (event->type()==QEvent::MouseButtonPress) {
      auto* mouse=static_cast<QMouseEvent*>(event);
      if (mouse->button()!=Qt::LeftButton) return false;
      heldIcon_=icon;
      iconOrigin_=mouse->globalPosition().toPoint();
      movedIcon_=false;
      return false;
    }
    if (heldIcon_!=icon) return false;
    if (event->type()==QEvent::MouseButtonRelease || event->type()==QEvent::UngrabMouse ||
        event->type()==QEvent::Hide) {
      heldIcon_.clear();
      if (movedIcon_) {
        icon->setDown(false);
        clearPreview();
        if (event->type()==QEvent::MouseButtonRelease) {
          const auto pos=static_cast<QMouseEvent*>(event)->globalPosition().toPoint();
          if (outsideRail(pos)) {
            const auto id=icon->property("panelId").toString();
            QTimer::singleShot(0,this,[this,id,pos]{
              if (auto* dock=window_->findChild<QDockWidget*>(id))
                extractPanel(dock,pos,{20,14},{preferredWidth,id=="studio.openAiToolsDock"?660:420});
            });
          }
        }
      }
      return movedIcon_ && event->type()==QEvent::MouseButtonRelease;
    }
    if (event->type()!=QEvent::MouseMove) return false;
    auto* mouse=static_cast<QMouseEvent*>(event);
    const auto pos=mouse->globalPosition().toPoint();
    if (!mouse->buttons().testFlag(Qt::LeftButton) ||
        (!movedIcon_ && (pos-iconOrigin_).manhattanLength()<QApplication::startDragDistance())) return false;
    movedIcon_=true;
    if (outsideRail(pos)) {
      follow(icon,pos,{14,14});
      preview(window_->findChild<QDockWidget*>(icon->property("panelId").toString()),pos);
      return true;
    }
    clearPreview();
    auto* body=icon->parentWidget();
    auto* layout=static_cast<QVBoxLayout*>(body->layout());
    auto* dock=body->parentWidget();
    while (dock && !qobject_cast<QDockWidget*>(dock)) dock=dock->parentWidget();
    if (!dock) return true;
    auto* owner=static_cast<QDockWidget*>(dock);
    const int y=body->mapFromGlobal(pos).y();
    int dest=layout->indexOf(icon);
    for (int i=0;i<layout->count();++i) {
      auto* other=layout->itemAt(i)->widget();
      if (!other || other==icon || other->objectName()!="studioPanelIcon") continue;
      if ((i<dest && y<other->geometry().center().y()) ||
          (i>dest && y>other->geometry().center().y())) dest=i;
    }
    if (dest!=layout->indexOf(icon)) {
      layout->removeWidget(icon);
      layout->insertWidget(dest,icon);
      QStringList order;
      for (int i=0;i<layout->count();++i)
        if (auto* item=layout->itemAt(i)->widget(); item && item->objectName()=="studioPanelIcon")
          order.append(item->property("panelId").toString());
      owner->setProperty("foldMembers",order);
      app_settings().setValue(key(owner),order);
    }
    return true;
  }
  bool titleDrag(QObject* watched,QEvent* event) {
    auto* title=watched;
    if (watched->objectName()=="studioTitleTabs") {
      auto* tabs=static_cast<StudioTitleTabBar*>(watched);
      if (event->type()==QEvent::MouseButtonPress &&
          tabs->tabAt(static_cast<QMouseEvent*>(event)->position().toPoint())>=0) {
        // Capture the visible title's origin now. Qt can move an inactive
        // dock offscreen when its tab is activated or reordered.
        auto* mouse=static_cast<QMouseEvent*>(event);
        if (mouse->button()==Qt::LeftButton)
          tabOffset_=tabs->parentWidget()->parentWidget()->mapFromGlobal(mouse->globalPosition().toPoint());
        return false;
      }
      if (tabs->pressed()) return false;
      title=tabs->parent();
    }
    if (!title || title->objectName()!="studioPanelTitle") return false;
    auto *d=qobject_cast<QDockWidget*>(title->parent());
    if (!d || collapsed(d)) return false;
    if (d->allowedAreas()==Qt::NoDockWidgetArea && event->type()==QEvent::MouseButtonDblClick) return true;
    if (event->type()==QEvent::UngrabMouse || event->type()==QEvent::Hide) {
      if (heldPanel_==d) {heldPanel_.clear(); clearPreview();}
      return false;
    }
    if (event->type()!=QEvent::MouseButtonPress && event->type()!=QEvent::MouseMove && event->type()!=QEvent::MouseButtonRelease) return false;
    auto *mouse=static_cast<QMouseEvent*>(event);
    const auto pos=mouse->globalPosition().toPoint();
    if (event->type()==QEvent::MouseButtonPress && mouse->button()==Qt::LeftButton) {
      heldPanel_=d;
      heldAt_=pos;
      heldOffset_=pos-d->mapToGlobal(QPoint());
      draggingPanel_=false;
      return true;
    }
    if (heldPanel_!=d) return false;
    if (event->type()==QEvent::MouseMove && mouse->buttons().testFlag(Qt::LeftButton)) {
      if ((pos-heldAt_).manhattanLength()>=QApplication::startDragDistance()) draggingPanel_=true;
      if (draggingPanel_) {
        if (d->allowedAreas()==Qt::NoDockWidgetArea) {
          d->move(d->pos() + (pos - heldOffset_ - d->mapToGlobal(QPoint())));
          return true;
        }
        follow(d,pos,heldOffset_);
        preview(d,pos);
      }
      return true;
    }
    if (event->type()==QEvent::MouseButtonRelease && mouse->button()==Qt::LeftButton) {
      heldPanel_.clear();
      if (draggingPanel_ && d->allowedAreas()!=Qt::NoDockWidgetArea && (groupHost(d) || d->isFloating() || !d->rect().contains(d->mapFromGlobal(pos)))) placePanel(d,pos,heldOffset_,true);
      clearPreview();
      return true;
    }
    return false;
  }
  void installPanel(QDockWidget* d) {
    panels_.append(d);
    d->setAcceptDrops(true);
    auto *title = new QWidget(d);
    title->setObjectName("studioPanelTitle");
    title->installEventFilter(this);
    if (d->objectName()=="studio.bigBangDock") title->setProperty("bigBangTitle",true);
    auto *row = new QHBoxLayout(title);
    row->setContentsMargins(4, 0, 4, 0);
    row->setSpacing(0);
    auto* tabs = new StudioTitleTabBar(title);
    tabs->setObjectName("studioTitleTabs");
    tabs->installEventFilter(this);
    tabs->setMovable(true);
    tabs->setDrawBase(false);
    tabs->setExpanding(false);
    tabs->setLayoutDirection(Qt::LeftToRight);
    tabs->setUsesScrollButtons(true);
    tabs->setContextMenuPolicy(Qt::CustomContextMenu);
    tabs->finishedGesture=[this]{clearPreview(); refresh_.start(0);};
    tabs->droppedOutside=[this](const QString& id,QPoint point) {
      placePanel(window_->findChild<QDockWidget*>(id),point,tabOffset_);
    };
    tabs->previewDrop=[this,tabs](const QString& id,QPoint point){
      if (tabs->rect().contains(tabs->mapFromGlobal(point))) { clearPreview();return; }
      if (auto* panel=window_->findChild<QDockWidget*>(id)) {
        follow(panel,point,tabOffset_);
        preview(panel,point);
      }
    };
    tabs->activateTab=[this,tabs](int index) {
      const auto id=tabs->tabData(index).toString();
      const auto group = tabs->property("group").toString();
      if (!group.isEmpty() && !id.isEmpty())
        app_settings().setValue("studio/activeTab/" + group, id);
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
    if (d->allowedAreas()==Qt::NoDockWidgetArea) options->hide();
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
                  if (!groupHost(d) && !d->isHidden() && !d->isFloating() && !collapsed(d))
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
    if (window_->tabifiedDockWidgets(dock).contains(window_->findChild<QDockWidget*>("studio.propertiesDock"))) {
      dock->setMaximumHeight(QWIDGETSIZE_MAX);
      return;
    }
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
    // A saved or user-resized split owns the height. Never feed content
    // size back into the splitter while the user moves it.
    if (scroll->verticalScrollBarPolicy() != Qt::ScrollBarAsNeeded)
      scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    if (dock->minimumHeight() != 0) dock->setMinimumHeight(0);
    if (dock->maximumHeight() != QWIDGETSIZE_MAX) dock->setMaximumHeight(QWIDGETSIZE_MAX);
  }
  bool onScreen(QDockWidget *d) const {
    return d->parentWidget()==window_ && d->isVisible() && !d->isFloating() &&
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
        if (!onScreen(dock) || window_->dockWidgetArea(dock) != Qt::RightDockWidgetArea) continue;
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
          const int floor = collapsed(dock) ? 34 : std::max(dock->minimumWidth(), dock->minimumSizeHint().width());
          minimumDelta_ = std::max(minimumDelta_, std::min(0, floor-dock->width()));
          maximumDelta_ = std::min(maximumDelta_, (collapsed(dock)?240:dock->maximumWidth())-dock->width());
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
      if (item.resizing && collapsed(item.dock)) {
        app_settings().setValue(key(item.dock)+"-railWidth",item.dock->width());
        continue;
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

    auto members=groupOf(dock);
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
  QSet<QString> restoredTabs_;
  void selectStartupTabs() {
    if (window_->property("studioFirstTabsPending").toBool()) {
      restoredTabs_.clear();
      window_->setProperty("studioFirstTabsPending",false);
    }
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
      const auto key = ids.join(u',');
      if (restoredTabs_.contains(key) ||
          std::ranges::none_of(group, [this](auto* d) { return onScreen(d); })) continue;
      restoredTabs_.insert(key);
      const auto order = tabOrders_.value(key).toStringList();
      const bool validOrder = order.size() == ids.size() &&
          QSet<QString>(order.begin(),order.end()) == QSet<QString>(ids.begin(),ids.end());
      const auto saved = app_settings().value("studio/activeTab/" + key).toString();
      const auto preferred = group.contains(character_) && ids.contains("studio.propertiesDock")
          ? QStringLiteral("studio.propertiesDock") : group.front()->objectName();
      const auto first = ids.contains(saved) ? saved : validOrder ? order.front() : preferred;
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
    for (auto* host:window_->findChildren<QMainWindow*>("studioFloatingGroup",Qt::FindDirectChildrenOnly)) {
      for (auto* bar:host->findChildren<QTabBar*>(QString(),Qt::FindDirectChildrenOnly))
        if (bar->maximumHeight()!=0) bar->setFixedHeight(0);
      const auto docks=host->findChildren<QDockWidget*>(QString(),Qt::FindDirectChildrenOnly);
      if (std::ranges::none_of(docks,[](auto* dock){return !dock->isHidden();})) host->hide();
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
      fold->setVisible(d->allowedAreas()!=Qt::NoDockWidgetArea && (top || collapsed(d)));
    }
    if (card_ && card_->isVisible()) card_->position();
  }
  void setCollapsed(QDockWidget *d, QStringList members) {
    // Old workspaces may still list Big Bang in an icon rail.
    members.removeAll("studio.bigBangDock");
    if (d->allowedAreas()==Qt::NoDockWidgetArea || members.isEmpty()) return;
    if (!d->widget()) {
      if (auto* prepare=d->findChild<QAction*>("prepareRailContent")) prepare->trigger();
      if (!d->widget()) return;
    }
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
      icon->installEventFilter(this);
      layout->addWidget(icon);
      connect(icon,&QToolButton::clicked,this,[this,d,icon,p=QPointer<QDockWidget>(panel)] {
        if (p && !p->widget())
          if (auto* prepare=p->findChild<QAction*>("prepareRailContent")) prepare->trigger();
        if (!card_) {
          card_ = new StudioPanelCard(window_);
          card_->cancelDrag=[this]{clearPreview();};
          card_->dragPanel=[this](QDockWidget* panel,QPoint point,QPoint offset,bool drop){
            if (!drop) {follow(card_,point,offset);preview(panel,point);return;}
            const auto size=card_->size();
            card_->dismiss();
            clearPreview();
            QTimer::singleShot(0,panel,[this,panel,point,offset,size]{ extractPanel(panel,point,offset,size); });
          };
        }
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
    const int railWidth=std::clamp(app_settings().value(key(d)+"-railWidth",34).toInt(),34,240);
    d->setFixedWidth(railWidth);
    d->setMinimumHeight(stripHeight+bar->sizeHint().height());
    d->updateGeometry();
    window_->resizeDocks({d}, {railWidth}, Qt::Horizontal);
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
