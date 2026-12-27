#pragma once

#include "ui/theme_qss.hpp"
#include <QApplication>
#include <QDockWidget>
#include <QKeyEvent>
#include <QMouseEvent>
#include <functional>
#include <QLabel>
#include <QMainWindow>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <QPointer>
#include <QScrollArea>
#include <QToolButton>
#include <QTimer>
#include <QScrollBar>
#include <QVBoxLayout>

namespace patchy::ui {

// Draw at the screen's own scale. The dock name, unlike its title, survives a language switch.
class StudioPanelIcon final : public QToolButton {
 public:
  StudioPanelIcon(QDockWidget* panel, QWidget* parent) : QToolButton(parent), id_(panel->objectName()) {
    setObjectName("studioPanelIcon");
    setProperty("panelId", id_);
    setFixedHeight(32);
    setMinimumWidth(30);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    setCheckable(true);
    setAutoRaise(true);
    setCursor(Qt::PointingHandCursor);
    const auto label = [this, panel] {
      setToolTip(panel->windowTitle());
      setAccessibleName(panel->windowTitle());
      update();
    };
    label();
    connect(panel, &QDockWidget::windowTitleChanged, this, label);
    connect(panel, &QObject::destroyed, this, &QWidget::hide);
  }

 protected:
  void paintEvent(QPaintEvent* event) override {
    QToolButton::paintEvent(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool names = width() >= 62;
    const qreal cx = names ? 16. : width()/2.;
    p.translate(cx,height()/2.);
    const auto ink = palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled,
                                     isChecked() ? QPalette::HighlightedText : QPalette::ButtonText);
    if (isChecked()) {
      p.setBrush(palette().highlight());
      p.setPen(Qt::NoPen);
      p.drawRoundedRect(QRectF(2-cx,-14,width()-4.,28),4,4);
    }
    if (names) {
      p.setPen(ink);
      p.drawText(QRect(16,-15,width()-36,30),Qt::AlignVCenter|Qt::AlignLeft,
                 fontMetrics().elidedText(accessibleName(),Qt::ElideRight,width()-36));
    }
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(ink,1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    if (id_ == "studio.layersDock") {
      p.setBrush(ink);
      p.drawPolygon(QPolygonF{{-8,-4},{0,-8},{8,-4},{0,0}});
      for (int y : {0,4}) p.drawPolyline(QPolygonF{{-8.,qreal(y)},{0.,y+4.},{8.,qreal(y)}});
    } else if (id_ == "studio.channelsDock") {
      for (auto center : {QPointF(0,-3.6),QPointF(-4,3.2),QPointF(4,3.2)}) p.drawEllipse(center,4.4,4.4);
    } else if (id_ == "studio.pathsDock") {
      QPainterPath path;
      path.moveTo(-7,6);
      path.cubicTo(-6,-10,6,10,7,-6);
      p.drawPath(path);
      for (int x : {-1,1}) p.drawRect(QRectF(7*x-1.5,-6*x-1.5,3,3));
    } else if (id_ == "studio.colorDock" || id_ == "studio.paletteDock") {
      p.drawEllipse(QPointF(),8,8);
      for (int i=0; i<6; ++i) {
        p.setBrush(QColor::fromHsv(i*60,170,235));
        p.setPen(Qt::NoPen);
        p.drawPie(QRectF(-7,-7,14,14),i*960,960);
      }
    } else if (id_ == "studio.propertiesDock") {
      for (int y : {-6,0,6}) {
        const int x = y == 0 ? 3 : -3;
        p.drawLine(-7,y,7,y);
        p.drawLine(x,y-2,x,y+2);
      }
    } else if (id_ == "customActionsDock") {
      p.setBrush(ink);
      p.drawPolygon(QPolygonF{{-5,-7},{7,0},{-5,7}});
    } else if (id_ == "studio.historyDock") {
      p.drawEllipse(QPointF(),8,8);
      p.drawPolyline(QPolygonF{{0,-5},{0,0},{4,2}});
    } else if (id_ == "studio.openAiToolsDock") {
      // Match the history ring. Draw the initials independently of the UI font.
      p.drawEllipse(QPointF(),8,8);
      p.setPen(QPen(ink,1.35,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
      p.drawPolyline(QPolygonF{{-4.5,2.9},{-2.4,-2.9},{-0.3,2.9}});
      p.drawLine(QPointF(-3.8,1),QPointF(-1,1));
      p.drawLine(QPointF(2.9,-2.9),QPointF(2.9,2.9));
      for (qreal y : {-2.9,2.9}) p.drawLine(QPointF(1.7,y),QPointF(4.1,y));
    } else {
      auto f = font();
      f.setPixelSize(16);
      p.setFont(f);
      const QString symbol = id_ == "customCharacterDock" ? "A|" : id_ == "studioParagraphDock" ? "¶" :
          id_ == "studio.infoDock" ? "ⓘ" : accessibleName().left(1);
      p.drawText(QRectF(-14,-14,28,28), Qt::AlignCenter, symbol);
    }
  }

 private:
  QString id_;
};

// A child overlay keeps keyboard focus, menus and application shortcuts in the
// main window. Borrow the live inspector, never duplicate its model or editor.
class StudioPanelCard final : public QFrame {
 public:
  explicit StudioPanelCard(QMainWindow* window) : QFrame(window) {
    setObjectName("studioPanelCard");
    setAutoFillBackground(true);
    set_themed_style(*this, QStringLiteral(
        "QFrame#studioPanelCard {background:@panel_bg;border:1px solid @field_border;border-radius:5px;}"
        "QWidget#studioCardHeader {background:@panel_title_bg;border-bottom:1px solid @panel_border_strong;}"
        "QLabel#studioCardHeading {font-size:14px;font-weight:600;color:@text_primary;background:transparent;}"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(2,2,2,4);
    layout->setSpacing(4);
    auto* header = new QWidget(this);
    header->setObjectName("studioCardHeader");
    auto* row = new QHBoxLayout(header);
    row->setContentsMargins(9,3,4,3);
    title_ = new QLabel(this);
    title_->setObjectName("studioCardHeading");
    title_->setAttribute(Qt::WA_TransparentForMouseEvents);
    header->setCursor(Qt::OpenHandCursor);
    title_->setTextFormat(Qt::PlainText);
    row->addWidget(title_,1);
    auto* close = new QToolButton(this);
    close->setAutoRaise(true);
    close->setText("×");
    close->setAccessibleName(QObject::tr("Close"));
    connect(close,&QToolButton::clicked,this,[this] { dismiss(); });
    row->addWidget(close);
    layout->addWidget(header);
    scroll_ = new QScrollArea(this);
    scroll_->setFrameShape(QFrame::NoFrame);
    scroll_->setWidgetResizable(true);
    layout->addWidget(scroll_,1);
    grip_=new QFrame(this);
    grip_->setObjectName("studioCardResize");
    grip_->setFixedHeight(7);
    grip_->setCursor(Qt::SizeVerCursor);
    grip_->setFrameShape(QFrame::HLine);
    layout->addWidget(grip_);
    hide();
  }

  std::function<void(QDockWidget*,QPoint,QPoint,bool)> dragPanel;
  std::function<void()> cancelDrag;

  void activate(QDockWidget* owner, QDockWidget* panel, QToolButton* button, QWidget* ownerBody) {
    const bool same = panel_ == panel;
    dismiss();
    auto* body = panel == owner ? ownerBody : (panel ? panel->widget() : nullptr);
    if (same || !body) {
      button->setChecked(false);
      return;
    }
    owner_ = owner;
    panel_ = panel;
    button_ = button;
    button->setChecked(true);
    title_->setText(panel->windowTitle());
    if (panel != owner) {
      placeholder_ = new QWidget(panel);
      panel->setWidget(placeholder_);
      placeholder_->hide();
    }
    scroll_->setWidget(body);
    body->show();
    position();
    show();
    raise();
    qApp->installEventFilter(this);
  }

  void position() {
    if (!owner_ || !button_ || !panel_ || !scroll_->widget()) return;
    title_->setText(panel_->windowTitle());
    const QRect area = parentWidget()->rect().adjusted(4,4,-4,-4);
    const QRect rail = owner_->geometry();
    const bool left = rail.left()-area.left() >= area.right()-rail.right();
    const int room = left ? rail.left()-area.left() : area.right()-rail.right();
    const int width = std::min(std::max(1,room-4), std::max(panel_->objectName()=="studio.openAiToolsDock" ? 386 : 310,owner_->property("expandedWidth").toInt()+12));
    const int top = std::max(area.top(),rail.top());
    auto* body=scroll_->widget();
    const auto margins=layout()->contentsMargins();
    const int inner=std::max(1,width-margins.left()-margins.right()-2*scroll_->frameWidth());
    int needed=std::max({body->minimumHeight(),body->minimumSizeHint().height(),
                         body->hasHeightForWidth()?body->heightForWidth(inner):body->sizeHint().height()});
    if (auto* nested=qobject_cast<QScrollArea*>(body); nested && nested->widget()) {
      auto* content=nested->widget();
      const int innerWidth=std::max(1,inner-2*nested->frameWidth());
      needed=std::max(needed,(content->hasHeightForWidth()?content->heightForWidth(innerWidth):content->sizeHint().height())+2*nested->frameWidth());
    }
    // At narrow widths, localized paragraph controls can wrap to another row.
    if (panel_->objectName()=="studioParagraphDock")
      needed=std::max(needed,body->minimumSizeHint().height()+body->fontMetrics().height()+6);
    if (panel_->objectName()=="studio.layersDock") needed=std::max(needed,470);
    if (panel_->objectName()=="studio.openAiToolsDock") {
      // Measure the embedded form and its fixed footer independently of the last popup size.
      if (auto* form=body->findChild<QScrollArea*>(QString(),Qt::FindDirectChildrenOnly); form && form->widget()) {
        auto* content=form->widget();
        const int contentHeight=content->hasHeightForWidth()?content->heightForWidth(inner):content->sizeHint().height();
        needed=std::max(body->minimumSizeHint().height(),contentHeight+2*form->frameWidth());
        for (int i=0;i<body->layout()->count();++i) {
          auto* item=body->layout()->itemAt(i);
          if (item->widget()!=form && !item->isEmpty()) needed+=item->sizeHint().height();
        }
      }
    }
    const int desired=needed+grip_->height()+layout()->spacing()+layout()->itemAt(0)->sizeHint().height()+layout()->spacing()
                      +margins.top()+margins.bottom()+2*scroll_->frameWidth()+8;
    const int height=std::min(std::max(1,area.bottom()-top),std::max(140,panel_->property("railHeight").isValid()?panel_->property("railHeight").toInt():desired));
    const int y = std::clamp(button_->mapTo(parentWidget(),QPoint()).y(),top,std::max(top,area.bottom()-height));
    setGeometry(left ? rail.left()-width-3 : rail.right()+4,y,width,height);
  }

  void dismiss() {
    if (!panel_ && !button_ && !scroll_->widget()) return;
    if (moving_ && cancelDrag) cancelDrag();
    resizing_=false;
    held_=moving_=false;
    qApp->removeEventFilter(this);
    hide();
    if (button_) button_->setChecked(false);
    if (auto* body = scroll_->takeWidget()) {
      if (panel_ && panel_ == owner_) {
        body->hide();
        body->setParent(owner_);
      } else if (panel_) {
        panel_->setWidget(body);
        body->show();
      } else body->deleteLater();
    }
    if (placeholder_) placeholder_->deleteLater();
    placeholder_.clear();
    panel_.clear();
    owner_.clear();
    button_.clear();
  }

 protected:
  bool eventFilter(QObject* object, QEvent* event) override {
    if (object==grip_ && panel_) {
      if (event->type()==QEvent::MouseButtonPress && static_cast<QMouseEvent*>(event)->button()==Qt::LeftButton) {
        resizing_=true;
        resizeOrigin_=static_cast<QMouseEvent*>(event)->globalPosition().toPoint().y()-height();
        return true;
      }
      if (event->type()==QEvent::MouseMove && resizing_) {
        const int h=static_cast<QMouseEvent*>(event)->globalPosition().toPoint().y()-resizeOrigin_;
        panel_->setProperty("railHeight",std::clamp(h,140,std::max(140,parentWidget()->height()-y()-4)));
        position();
        return true;
      }
      if (event->type()==QEvent::MouseButtonDblClick) {panel_->setProperty("railHeight",QVariant());position();}
      if (event->type()==QEvent::MouseButtonRelease || event->type()==QEvent::UngrabMouse) resizing_=false;
    }
    if (object->parent()==this && object->objectName()=="studioCardHeader") {
      if (event->type()==QEvent::MouseButtonPress || event->type()==QEvent::MouseMove ||
          event->type()==QEvent::MouseButtonRelease) {
        auto* mouse=static_cast<QMouseEvent*>(event);
        const QPoint pos=mouse->globalPosition().toPoint();
        if (event->type()==QEvent::MouseButtonPress && mouse->button()==Qt::LeftButton) {
          held_=true; press_=pos; offset_=pos-mapToGlobal(QPoint()); return true;
        }
        if (held_ && event->type()==QEvent::MouseMove && mouse->buttons().testFlag(Qt::LeftButton)) {
          moving_|=(pos-press_).manhattanLength()>=QApplication::startDragDistance();
          if (moving_ && panel_ && dragPanel) dragPanel(panel_,pos,offset_,false);
          return true;
        }
        if (held_ && event->type()==QEvent::MouseButtonRelease && mouse->button()==Qt::LeftButton) {
          const bool drop=moving_;
          moving_=held_=false;
          if (drop && panel_ && dragPanel) dragPanel(panel_,pos,offset_,true);
          return true;
        }
      } else if (event->type()==QEvent::UngrabMouse) {
        if (moving_ && cancelDrag) cancelDrag();
        moving_=held_=false;
      }
    }
    if (event->type()==QEvent::LayoutRequest && (object==scroll_->widget() || object==this))
      QTimer::singleShot(0,this,[this]{if (isVisible()) position();});
    if ((object == owner_ && event->type() == QEvent::Hide) ||
        (object == parentWidget() && event->type() == QEvent::Close)) {
      dismiss();
      return false;
    }
    if (event->type()!=QEvent::MouseButtonPress && event->type()!=QEvent::KeyPress) return false;
    auto* target = qobject_cast<QWidget*>(object);
    if (!target || target->window()!=parentWidget() || QApplication::activePopupWidget()) return false;
    if (event->type()==QEvent::KeyPress) {
      if (static_cast<QKeyEvent*>(event)->key()!=Qt::Key_Escape) return false;
      dismiss();
      return true;
    }
    if (target != this && !isAncestorOf(target) && target->objectName()!="studioPanelIcon")
      dismiss();
    return false;
  }

 private:
  QFrame* grip_{};
  bool resizing_{};
  int resizeOrigin_{};
  QPoint press_,offset_;
  bool held_=false,moving_=false;
  QLabel* title_;
  QScrollArea* scroll_;
  QPointer<QDockWidget> owner_, panel_;
  QPointer<QToolButton> button_;
  QPointer<QWidget> placeholder_;
};
}  // namespace patchy::ui
