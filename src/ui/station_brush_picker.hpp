#pragma once
#include "ui/station_brush_presets.hpp"
#include <QTreeWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QSpinBox>
#include <cmath>

namespace patchy::ui {
class StationTipDial final : public QWidget {
  QSpinBox *angle_, *round_;
  bool squash_ = false;
public:
  StationTipDial(QSpinBox* angle, QSpinBox* round, QWidget* parent)
      : QWidget(parent), angle_(angle), round_(round) {
    setFixedSize(96,96);
    setCursor(Qt::CrossCursor);
    for (auto* spin : {angle, round})
      connect(spin, &QSpinBox::valueChanged, this, [this]{update();});
  }
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(48,48);
    p.setBrush(palette().base());
    p.setPen(palette().mid().color());
    p.drawEllipse(QPoint(),46,46);
    p.rotate(-angle_->value());
    const double r = round_->value()*.39;
    p.setBrush(palette().alternateBase());
    p.setPen(QPen(palette().text(),1.5));
    p.drawEllipse(QPointF(),39.,r);
    p.setPen(palette().highlight().color());
    p.drawLine(0,0,44,0);
    p.setBrush(palette().highlight());
    p.drawPolygon(QPolygon{{38,-4},{46,0},{38,4}});
    p.setBrush(palette().text());
    for(double y : {-r,r}) p.drawEllipse(QPointF(0,y),4.,4.);
  }
  void drag(QMouseEvent* e,bool start) {
    auto v=e->position()-QPointF(48,48);
    auto q=QTransform().rotate(angle_->value()).map(v);
    if(start) squash_=std::abs(q.x())<9 && std::abs(std::abs(q.y())-round_->value()*.39)<9;
    if(squash_) round_->setValue(qRound(std::abs(q.y())/.39));
    else angle_->setValue(qRound(-std::atan2(v.y(),v.x())*180/3.141592653589793));
  }
  void mousePressEvent(QMouseEvent* e) override {if(e->button()==Qt::LeftButton) drag(e,true);}
  void mouseMoveEvent(QMouseEvent* e) override {if(e->buttons() & Qt::LeftButton) drag(e,false);}
};

// A small silhouette drawn from the preset tip. The live preview above follows edits.
inline QIcon station_sample(int i, QColor ink) {
  const auto s=station_stroke(i);
  QImage a(216,56,QImage::Format_ARGB32_Premultiplied);
  a.fill(Qt::transparent);
  QPainter p(&a);
  const auto r=std::clamp(6.0+std::sqrt(s.size)*1.5,7.,19.);
  const int n=48;
  QImage dab(n,n,QImage::Format_ARGB32_Premultiplied);
  for(int y=0;y<n;++y) for(int x=0;x<n;++x) {
    const double d=std::hypot(x-23.5,y-23.5)/24.;
    const auto alpha=s.tip ? s.tip->mask[(y*s.tip->height/n)*s.tip->width+x*s.tip->width/n]/255.
        : i==kPcsSoftRound ? std::exp(-2.27*d*d)
        : (s.softness==100 ? .65*std::exp(-5.4*d*d)+.35*std::exp(-1.85*d*d)
           : std::clamp((1.-d)/std::max(.025,s.softness*.01),0.,1.));
    ink.setAlphaF(alpha);
    dab.setPixelColor(x,y,ink);
  }
  p.setRenderHint(QPainter::SmoothPixmapTransform);
  p.setOpacity(std::min(1.,s.flow*.01));
  for(double x=22.;x<195.;x+=std::max(1.,2*r*s.spacing.value_or(.25))) {
    const double t=(x-22.)/173.;
    const double k=s.dynamics.size_control==BrushDynamicControl::PenPressure ? .2+.8*t : 1.;
    p.save();
    if(s.dynamics.opacity_control==BrushDynamicControl::PenPressure) p.setOpacity(.1+.9*t);
    p.translate(x,28.-8.*std::sin(6.28*t));
    p.rotate(-s.angle+std::sin(x)*s.dynamics.angle_jitter*180.);
    p.scale(k,k*s.roundness*.01);
    p.drawImage(QRectF(-r,-r,2*r,2*r),dab);
    p.restore();
  }
  p.end();
  return QIcon(QPixmap::fromImage(a));
}
}
