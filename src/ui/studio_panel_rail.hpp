#pragma once

#include "ui/theme_qss.hpp"
#include <QApplication>
#include <QDockWidget>
#include <QKeyEvent>
#include <QLabel>
#include <QMainWindow>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <QPointer>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

namespace patchy::ui {

// Draw at the screen's own scale. The dock name, unlike its title, survives a language switch.
class StudioPanelIcon final : public QToolButton {
 public:
  StudioPanelIcon(QDockWidget* panel, QWidget* parent) : QToolButton(parent), id_(panel->objectName()) {
    setObjectName("studioPanelIcon");
    setProperty("panelId", id_);
    setFixedSize(30, 32);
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
    p.translate(QRectF(rect()).center());
    const auto ink = palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled,
                                     isChecked() ? QPalette::HighlightedText : QPalette::ButtonText);
    if (isChecked()) {
      p.setBrush(palette().highlight());
      p.setPen(Qt::NoPen);
      p.drawRoundedRect(QRectF(-14,-14,28,28),4,4);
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
    } else {
      auto f = font();
      f.setPixelSize(16);
      p.setFont(f);
      const QString symbol = id_ == "customCharacterDock" ? "A|" : id_ == "studioParagraphDock" ? "¶" :
          id_ == "studio.openAiToolsDock" ? "✦" : id_ == "studio.infoDock" ? "ⓘ" : accessibleName().left(1);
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
        "QFrame#studioPanelCard {background:@panel_bg;border:1px solid @field_border;border-radius:5px;}"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(5,4,5,5);
    layout->setSpacing(4);
    auto* row = new QHBoxLayout;
    title_ = new QLabel(this);
    title_->setTextFormat(Qt::PlainText);
    row->addWidget(title_,1);
    auto* close = new QToolButton(this);
    close->setAutoRaise(true);
    close->setText("×");
    close->setAccessibleName(QObject::tr("Close"));
    connect(close,&QToolButton::clicked,this,[this] { dismiss(); });
    row->addWidget(close);
    layout->addLayout(row);
    scroll_ = new QScrollArea(this);
    scroll_->setFrameShape(QFrame::NoFrame);
    scroll_->setWidgetResizable(true);
    layout->addWidget(scroll_,1);
    hide();
  }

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
    const int width = std::min(std::max(1,room-4), std::max(310,owner_->property("expandedWidth").toInt()+12));
    const int top = std::max(area.top(),rail.top());
    const int desired = panel_->objectName()=="studio.layersDock" ? 520 : scroll_->widget()->sizeHint().height()+48;
    const int height = std::min(std::max(1,area.bottom()-top),std::clamp(desired,260,640));
    const int y = std::clamp(button_->mapTo(parentWidget(),QPoint()).y(),top,std::max(top,area.bottom()-height));
    setGeometry(left ? rail.left()-width-3 : rail.right()+4,y,width,height);
  }

  void dismiss() {
    if (!panel_ && !button_ && !scroll_->widget()) return;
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
  QLabel* title_;
  QScrollArea* scroll_;
  QPointer<QDockWidget> owner_, panel_;
  QPointer<QToolButton> button_;
  QPointer<QWidget> placeholder_;
};
}  // namespace patchy::ui
