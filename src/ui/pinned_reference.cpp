#include "ui/pinned_reference.hpp"
#include <QVariantAnimation>
#include "ui/app_settings.hpp"
#include "ui/tool_cursors.hpp"
#include "ui/theme_palette.hpp"
#include "ui/localization.hpp"
#include <QApplication>
#include <QClipboard>
#include <QMenu>
#include "ui/image_reference_drop.hpp"
#include <QDockWidget>
#include <QToolBar>
#include <QLabel>
#include <QTimer>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QHoverEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QWindow>
#include <QPainterPath>
#include <QScreen>
#include <QToolTip>
#include <QWheelEvent>
#include <algorithm>
#include <array>
#include <cmath>

namespace patchy::ui {
namespace {
QIcon red_pin() {
  QPixmap pix(96,96);
  pix.fill(Qt::transparent);
  QPainter p(&pix);
  p.setRenderHint(QPainter::Antialiasing);
  p.scale(3,3);
  p.translate(16,15);
  QLinearGradient metal(-1.8,0,2,0);
  metal.setColorAt(0,QColor("#717a84")); metal.setColorAt(.55,Qt::white); metal.setColorAt(1,QColor("#69747b"));  // color-literal-ok: reference pin artwork over the image
  p.setPen(Qt::NoPen); p.setBrush(metal);
  p.drawPolygon(QPolygonF{{-2.0,2},{2.1,2},{1.15,12},{.3,15},{-.95,12}});
  QLinearGradient lacquer(-8,0,8,0);
  lacquer.setColorAt(0,QColor("#851525")); lacquer.setColorAt(.24,QColor("#f3414a"));  // color-literal-ok: reference pin artwork over the image
  lacquer.setColorAt(.48,QColor("#ff7970")); lacquer.setColorAt(.76,QColor("#d72230")); lacquer.setColorAt(1,QColor("#98192c"));  // color-literal-ok: reference pin artwork over the image
  QPainterPath body;
  body.moveTo(-5,-9);body.cubicTo(-4,-5,-3,-2,-6,0);body.cubicTo(-12,4,-7,7,0,7);
  body.cubicTo(7,7,12,4,6,0);body.cubicTo(3,-2,4,-6,5,-9);body.closeSubpath();
  p.setPen(QPen(QColor("#861626"),.65));p.setBrush(lacquer);p.drawPath(body);  // color-literal-ok: reference pin artwork over the image
  p.drawRoundedRect(QRectF(-6.4,-12.3,12.8,5.3),2.5,2);
  p.setPen(QPen(QColor("#ffd0bb"),.85,Qt::SolidLine,Qt::RoundCap));p.drawLine(QPointF(-3,-11),QPointF(1,-11.2));  // color-literal-ok: reference pin artwork over the image
  p.end(); pix.setDevicePixelRatio(3); return QIcon(pix);
}
QImage read_image(const QString& path) {
  QImageReader reader(path); reader.setAutoTransform(true); return reader.read();
}
constexpr int pinSize = 44;
constexpr int pinOverhang = 17;
class ReferenceActionButton final : public QToolButton {
public:
  ReferenceActionButton(QWidget* parent, bool close, const QString& label, const QImage& image, std::function<QRect()> bounds)
      : QToolButton(parent), close_(close), image_(image), bounds_(std::move(bounds)) {
    setFixedSize(26,26);
    setCursor(Qt::PointingHandCursor);
    setToolTip(label);
    setAccessibleName(label);
    setFocusPolicy(Qt::StrongFocus);
    hide();
  }
protected:
  void paintEvent(QPaintEvent*) override {
    const auto& colors = theme();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool active = underMouse() || hasFocus() || isDown();
    const QRectF lens(1.5,1,23,23);
    auto shadow=colors.text_primary; shadow.setAlpha(45);
    p.setPen(Qt::NoPen); p.setBrush(shadow);
    p.drawEllipse(lens.translated(0,1.4));
    const QRect bounds=bounds_();
    const QRectF src((x()-bounds.x())*image_.width()/double(bounds.width()),
                     (y()-bounds.y())*image_.height()/double(bounds.height()),
                     width()*image_.width()/double(bounds.width()),
                     height()*image_.height()/double(bounds.height()));
    // Downsample only the small lens, then expand it to blur the underlying photo.
    QImage backdrop(4,4,QImage::Format_ARGB32_Premultiplied);
    backdrop.fill(Qt::transparent);
    { QPainter blur(&backdrop); blur.setRenderHint(QPainter::SmoothPixmapTransform);
      blur.drawImage(backdrop.rect(), image_, src); }
    QPainterPath clip; clip.addEllipse(lens);
    p.save(); p.setClipPath(clip); p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(rect(),backdrop);
    QColor tint=active ? (close_ ? colors.icon_danger : colors.accent) : palette().color(QPalette::Base);
    QLinearGradient glass(lens.topLeft(),lens.bottomLeft());
    tint.setAlpha(isDown()?226:active?194:150); glass.setColorAt(0,tint);
    tint.setAlpha(active?204:130); glass.setColorAt(.55,tint);
    tint.setAlpha(active?225:177); glass.setColorAt(1,tint);
    p.fillRect(rect(),glass); p.restore();
    auto edge=palette().color(QPalette::Light); edge.setAlpha(220);
    auto clear=edge;clear.setAlpha(0);
    QLinearGradient rim(lens.topLeft(),lens.bottomRight());
    rim.setColorAt(0,edge);rim.setColorAt(.64,clear);
    edge.setAlpha(135);rim.setColorAt(1,edge);
    p.setPen(QPen(rim,1)); p.setBrush(Qt::NoBrush); p.drawEllipse(lens);
    p.translate(0,isDown() ? 1 : 0);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(active ? colors.text_on_accent : colors.text_primary, 1.7,
                  Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (objectName()=="pinRotate") {
      p.drawArc(QRectF(7,7,12,12),-25*16,-285*16);
      p.drawPolyline(QPolygonF{{14,11},{18,11},{18,7}});
    } else if (close_) {
      p.drawLine(9,9,17,17);
      p.drawLine(17,9,9,17);
    } else {
      QPainterPath path;
      path.moveTo(12,8); path.lineTo(7.5,8); path.lineTo(7.5,18.5); path.lineTo(18,18.5); path.lineTo(18,14);
      path.moveTo(12,14); path.lineTo(18.5,7.5); path.lineTo(14,7.5);
      path.moveTo(18.5,7.5); path.lineTo(18.5,12);
      p.drawPath(path);
    }
  }
private:
  bool close_;
  const QImage& image_;
  std::function<QRect()> bounds_;
};
// Separate the pin from the paper so its lift leads the wind by a few frames.
class PinDeparture final : public QWidget {
public:
  PinDeparture(QWidget* owner, QRect photo, QPixmap image, QIcon pin)
      : QWidget(owner, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint |
                        Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus),
        image_(std::move(image)), pin_(std::move(pin)) {
    setObjectName("pinDismissAnimation");
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    const int travel = qRound(photo.width() * .52);
    const QRect area = photo.adjusted(-32, -photo.height()/2-70, travel+60, 56);
    setGeometry(area);
    paper_ = QRectF(photo.translated(-area.topLeft()));
    clock_.setDuration(590);
    clock_.setStartValue(0.);
    clock_.setEndValue(1.);
    // The wave is sin(4u - 3*wind). Precompute the per-strip phase terms once so each
    // animation frame needs only two trig calls (for the shared wind phase) instead of
    // one sin() per strip.
    for (int i = 0; i < kStrips; ++i) {
      const double a = 4. * double(i) / kStrips;
      sin4u_[i] = std::sin(a);
      cos4u_[i] = std::cos(a);
    }
    connect(&clock_, &QVariantAnimation::valueChanged, this, [this] { update(); });
    connect(&clock_, &QVariantAnimation::finished, this, &QWidget::deleteLater);
    show();
    clock_.start();
  }
protected:
  void paintEvent(QPaintEvent*) override {
    const double t = clock_.currentValue().toDouble();
    const double wind = std::clamp((t-.23)/.77, 0., 1.);
    const double lift = std::min(1., t/.38);
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    // Each strip is one textured draw into a translucent top-level window. 14 strips
    // sample the same gentle wave (sin(4u) spans under one period) as 40 did, at roughly
    // a third of the per-frame compositing cost — this is what caused the frame drops.
    const double paperOpacity = 1.-wind*wind;
    if (paperOpacity > .004) {
      p.save();
      p.setOpacity(paperOpacity);
      p.translate(paper_.center() + QPointF(.52*paper_.width()*wind*wind, -.36*paper_.height()*wind));
      p.rotate(-11.*wind);
      p.scale(1.-.24*wind, 1.-.38*wind);
      // sin(4u - 3wind) = sin4u*cos(3wind) - cos4u*sin(3wind); the shared phase is
      // evaluated once per frame, the per-strip terms were cached in the constructor.
      const double phase = 3.*wind;
      const double sp = std::sin(phase), cp = std::cos(phase);
      const double w = paper_.width(), h = paper_.height();
      const double stripW = w/kStrips, srcW = image_.width()/double(kStrips);
      // The leading edge lifts first; neighbouring strips overlap slightly to hide seams.
      for (int i=0; i<kStrips; ++i) {
        const double u = double(i)/kStrips;
        const double bend = .12*h*wind*(sin4u_[i]*cp - cos4u_[i]*sp);
        p.drawPixmap(QRectF((u-.5)*w, bend-h/2, stripW+.35, h), image_,
                     QRectF(u*image_.width(), 0, srcW, image_.height()));
      }
      p.restore();
    }
    // The pin fades out by lift==1 (38% into the animation); skip drawing it once
    // fully transparent instead of compositing an invisible icon every remaining frame.
    if (lift < 1.) {
      p.setOpacity(1.-lift*lift);
      p.translate(paper_.center().x()+16*lift, paper_.top()-pinOverhang+pinSize*.5-42*lift);
      p.rotate(22*lift);
      pin_.paint(&p,QRect(-pinSize/2,-pinSize/2,pinSize,pinSize));
    }
  }
private:
  static constexpr int kStrips = 14;
  std::array<double, kStrips> sin4u_{}, cos4u_{};
  QPixmap image_;
  QIcon pin_;
  QRectF paper_;
  QVariantAnimation clock_;
};
class PinWindow final : public QWidget {
public:
  PinWindow(QWidget* parent,QImage img,QString title,
            std::function<void(const QImage&,const QString&)> open,
            std::function<bool(std::optional<QColor>,bool)> sample)
      : QWidget(parent,Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint),
        image_(std::move(img)),sample_(std::move(sample)) {
    setObjectName("studioPinnedReference");
    setWindowTitle(title);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_MacAlwaysShowToolWindow);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setMouseTracking(true);
    setAttribute(Qt::WA_Hover);
    const auto available=screen()->availableGeometry();
    QSize initial=image_.size();
    initial.scale(std::min(400,available.width()/2),std::min(440,available.height()/2),Qt::KeepAspectRatio);
    scale_window(initial);
    rotate_=new ReferenceActionButton(this,false,
        LocalizationManager::instance().current_language().startsWith("zh") ?
            QStringLiteral("顺时针旋转 90°") : QStringLiteral("Rotate clockwise 90°"),image_,[this]{return image_rect();});
    rotate_->setObjectName("pinRotate");
    rotate_->move(4,pinOverhang+4);
    connect(rotate_,&QToolButton::clicked,this,[this] {
      auto rotated=image_.transformed(QTransform().rotate(90));
      if(rotated.isNull())return;
      image_=std::move(rotated);
      display_=QPixmap();
      scale_window(image_rect().size().transposed());
      const auto area=screen()->availableGeometry();
      move(std::clamp(x(),area.left(),std::max(area.left(),area.right()+1-width())),
           std::clamp(y(),area.top(),std::max(area.top(),area.bottom()+1-height())));
      update();
    });
    open_=new ReferenceActionButton(this,false,QObject::tr("Open as document"),image_,[this]{return image_rect();});
    close_=new ReferenceActionButton(this,true,QObject::tr("Close"),image_,[this]{return image_rect();});
    open_->setObjectName("pinOpenDocument");close_->setObjectName("pinClose");
    connect(close_,&QToolButton::clicked,this,[this] {
      if (!isVisible()) return;
      const QRect photo(mapToGlobal(image_rect().topLeft()), image_rect().size());
      new PinDeparture(parentWidget(), photo, display_image(), red_pin_icon_);
      close();
    });
    connect(open_,&QToolButton::clicked,this,[this,open,title]{open(image_,title);});
  }
protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawPixmap(image_rect(), display_image());
    p.save();
    p.translate(pin_rect().topLeft());
    p.scale(pinSize / 32.0, pinSize / 32.0);
    QRadialGradient shadow(QPointF(18,21),12);
    shadow.setColorAt(0,QColor(0,0,0,105));shadow.setColorAt(1,Qt::transparent);  // color-literal-ok: reference pin artwork over the image
    p.setPen(Qt::NoPen);p.setBrush(shadow);p.drawEllipse(QRectF(7,11,22,21));
    red_pin_icon_.paint(&p,QRect(0,0,32,32));
    p.restore();
    if (underMouse()) {
      p.setPen(QPen(Qt::white,1.5));for (int k : {5,9,13}) p.drawLine(width()-k,height()-3,width()-3,height()-k);  // color-literal-ok: reference pin artwork over the image
    }
  }
  void resizeEvent(QResizeEvent*) override {
    if (close_) {
      close_->move(width()-close_->width()-4,pinOverhang+4);
      open_->move(close_->x()-open_->width()-3,pinOverhang+4);
      rotate_->move(4,pinOverhang+(open_->x()<32 ? 34 : 4));
    }
  }
  void enterEvent(QEnterEvent* event) override {
    update_pointer(event->position().toPoint());
    rotate_->show();
    open_->show();
    close_->show();
    update();
    QWidget::enterEvent(event);
  }
  bool event(QEvent* event) override {
    if (event->type() == QEvent::HoverMove && QApplication::mouseButtons() == Qt::NoButton)
      update_pointer(static_cast<QHoverEvent*>(event)->position().toPoint());
    return QWidget::event(event);
  }
  void leaveEvent(QEvent*) override {rotate_->hide();open_->hide();close_->hide();update();}
  void mousePressEvent(QMouseEvent* e) override {
    if (e->button()==Qt::RightButton) { close_->click(); return; }
    if(e->button()!=Qt::LeftButton)return;
    system_moving_=false;
    start_=e->globalPosition().toPoint(); original_=geometry();
    const auto pt=e->position().toPoint();
    pin_click_=pin_rect().contains(pt);
    resizing_=pt.x()>=width()-17 && pt.y()>=height()-17;
    picking_=!resizing_ && image_rect().contains(pt) && !pin_rect().contains(pt) && sample_(std::nullopt,false);
    if (picking_) pick(pt);
    else if (!resizing_ && !pin_click_ && windowHandle() && windowHandle()->startSystemMove()) {
      // The window server owns the drag now. A manual move() in mouseMoveEvent would fight it
      // frame by frame and make the reference jitter, so leave positioning to the system.
      system_moving_=true;
      e->accept();
    }
  }
  void mouseMoveEvent(QMouseEvent* e) override {
    const auto pt=e->position().toPoint();
    if(!e->buttons().testFlag(Qt::LeftButton)) {
      update_pointer(pt);
      return;
    }
    if (system_moving_) return;
    const QPoint delta=e->globalPosition().toPoint()-start_;
    if (pin_click_ && delta.manhattanLength()<QApplication::startDragDistance()) return;
    pin_click_=false;
    if(picking_) pick(pt);
    else if(resizing_) {
      const QSize original_image(original_.width(), original_.height()-pinOverhang);
      const double scale=std::abs(delta.x())>=std::abs(delta.y()) ?
          (original_.width()+delta.x())/double(original_.width()) :
          (original_image.height()+delta.y())/double(original_image.height());
      scale_window(original_image*std::max(0.05,scale));
    } else move(original_.topLeft()+delta);
  }
  void mouseReleaseEvent(QMouseEvent* e) override {
    system_moving_=false;
    if (pin_click_ && e->button()==Qt::LeftButton) {
      pin_click_=false;
      if (pin_rect().contains(e->position().toPoint()) &&
          (e->globalPosition().toPoint()-start_).manhattanLength()<QApplication::startDragDistance()) close_->click();
      return;
    }
    if (picking_ && e->button()==Qt::LeftButton) {pick(e->position().toPoint(),true); picking_=false;}
  }
  void wheelEvent(QWheelEvent* e) override {
    const auto d=e->pixelDelta().isNull() ? e->angleDelta().y()/120. : e->pixelDelta().y()/60.;
    scale_window(image_rect().size()*std::pow(1.12,d));e->accept();
  }
private:
  const QPixmap& display_image() {
    const QSize pixels = image_rect().size()*devicePixelRatioF();
    const qreal ratio = devicePixelRatioF();
    if (display_.size()!=pixels || display_.devicePixelRatio()!=ratio) {
      display_=QPixmap::fromImage(image_.scaled(pixels,Qt::IgnoreAspectRatio,Qt::SmoothTransformation));
      display_.setDevicePixelRatio(ratio);
    }
    return display_;
  }
  QPixmap display_;
  bool pin_click_{};
  void update_pointer(QPoint pt) {
    if (pt.x() >= width()-17 && pt.y() >= height()-17) setCursor(Qt::SizeFDiagCursor);
    else if (image_rect().contains(pt) && !pin_rect().contains(pt) && sample_(std::nullopt,false))
      setCursor(eyedropper_cursor());
    else setCursor(Qt::OpenHandCursor);
  }
  QRect pin_rect() const { return {(width()-pinSize)/2, 0, pinSize, pinSize}; }
  QRect image_rect() const { return {0, pinOverhang, width(), height()-pinOverhang}; }
  void scale_window(QSize next) {
    const auto available = screen()->availableGeometry().size();
    const double w = image_.width(), h = image_.height();
    const double maximum = std::min(available.width()/w, (available.height()-pinOverhang)/h);
    const double minimum = std::min(maximum, 86.0/std::max(w,h));
    const double scale = std::clamp(std::min(next.width()/w, next.height()/h), minimum, maximum);
    setFixedSize(std::max(1,qRound(w*scale)), std::max(1,qRound(h*scale)) + pinOverhang);
  }
  void pick(QPoint pt,bool finish=false) {
    const auto dst=image_rect();
    if (dst.isEmpty() || (!dst.contains(pt) && !finish)) return;
    pt.setX(std::clamp(pt.x(), dst.left(), dst.right()));
    pt.setY(std::clamp(pt.y(), dst.top(), dst.bottom()));
    QPoint pos((pt.x()-dst.x())*qint64(image_.width())/dst.width(),(pt.y()-dst.y())*qint64(image_.height())/dst.height());
    sample_(image_.pixelColor(pos),finish);
  }
  QImage image_;
  std::function<bool(std::optional<QColor>,bool)> sample_;
  QIcon red_pin_icon_{red_pin()};
  QToolButton *open_{},*close_{},*rotate_{};
  QPoint start_;QRect original_;
  bool resizing_{},picking_{},system_moving_{};
};
}
PinReferenceButton::PinReferenceButton(QWidget* parent):QToolButton(parent) {
  setObjectName("studioPinReference");
  setIcon(red_pin());
  setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  setAcceptDrops(true);
  setStyleSheet("QToolButton#studioPinReference {border: 1px solid transparent; border-radius: 4px; padding: 2px 3px 2px 9px; min-width: 64px;}"
                "QToolButton#studioPinReference:hover {border-color: palette(highlight); background: palette(midlight);}");
  target_=new QLabel(this, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
  target_->setObjectName("studioPinDropZone");
  target_->setAttribute(Qt::WA_ShowWithoutActivating);
  target_->setAcceptDrops(true);
  target_->setAlignment(Qt::AlignCenter);
  target_->setStyleSheet("QLabel#studioPinDropZone {border: 2px dashed palette(highlight); border-radius: 5px;"
                         " background: palette(window); color: palette(window-text); padding: 15px;}");
  target_->installEventFilter(this);
  dismiss_=new QTimer(this);
  dismiss_->setSingleShot(true);
  dismiss_->setInterval(190);
  connect(dismiss_, &QTimer::timeout, target_, [this] {
    const QPoint pos=QCursor::pos();
    if (!rect().contains(mapFromGlobal(pos)) && !target_->rect().contains(target_->mapFromGlobal(pos))) target_->hide();
  });
  auto* menu = new QMenu(this);
  menu->setObjectName("pinReferenceMenu");
  auto* paste = menu->addAction(QString());
  paste->setObjectName("pinPasteReference");
  connect(menu, &QMenu::aboutToShow, this, [this, paste] {
    target_->hide();
    paste->setText(LocalizationManager::instance().current_language().startsWith("zh")
        ? QStringLiteral("粘贴参考图") : QStringLiteral("Paste reference image"));
    paste->setEnabled(mime_offers_reference(QApplication::clipboard()->mimeData()));
  });
  connect(paste, &QAction::triggered, this, [this] {
    if (!pinMime(QApplication::clipboard()->mimeData()))
      QToolTip::showText(mapToGlobal(rect().center()), QObject::tr("Could not read image"), this);
  });
  for (auto* area : {static_cast<QWidget*>(this), static_cast<QWidget*>(target_)}) {
    area->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(area, &QWidget::customContextMenuRequested, menu, [area, menu](QPoint point) {
      menu->popup(area->mapToGlobal(point));
    });
  }
  connect(this,&QToolButton::clicked,this,[this]{
    target_->hide();
    const auto paths=QFileDialog::getOpenFileNames(this,QObject::tr("Pin reference image"),
        app_settings().value("studio/pinnedReferenceDirectory").toString(),QObject::tr("Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tif *.tiff *.heic *.avif);;All files (*)"));
    for(const auto& path:paths) {
      auto image=read_image(path);
      if(image.isNull()){QToolTip::showText(mapToGlobal(rect().center()),QObject::tr("Could not read image"),this);continue;}
      app_settings().setValue("studio/pinnedReferenceDirectory",QFileInfo(path).absolutePath());
      pin(std::move(image),QFileInfo(path).fileName());
    }
  });
}
void PinReferenceButton::show_target() {
  dismiss_->stop();
  const bool zh=LocalizationManager::instance().current_language().startsWith("zh");
  target_->setText(zh ? QStringLiteral("拖入图片，置顶为参考图") : QStringLiteral("Drop an image to pin it as a reference"));
  target_->adjustSize();
  const QRect available=screen()->availableGeometry();
  QPoint pos=mapToGlobal(QPoint(0,height()));
  pos.setX(std::clamp(pos.x(),available.left(),std::max(available.left(),available.right()-target_->width()+1)));
  if (pos.y()+target_->height()>available.bottom()+1) pos.setY(mapToGlobal(QPoint()).y()-target_->height());
  target_->move(pos);
  target_->show();
}
void PinReferenceButton::paintEvent(QPaintEvent* event) {
  QToolButton::paintEvent(event);
  QPainter painter(this);
  const qreal ratio = devicePixelRatioF();
  painter.scale(1.0/ratio,1.0/ratio);
  QPen pen(palette().color(QPalette::ButtonText),1,Qt::DashLine,Qt::FlatCap);
  painter.setPen(pen);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.drawRoundedRect(QRectF(1.5,1.5,qRound(width()*ratio)-3,qRound(height()*ratio)-3),4*ratio,4*ratio);
}
void PinReferenceButton::enterEvent(QEnterEvent* event) { QToolButton::enterEvent(event); show_target(); }
void PinReferenceButton::leaveEvent(QEvent* event) { QToolButton::leaveEvent(event); dismiss_->start(); }
void PinReferenceButton::hideEvent(QHideEvent* event) { target_->hide(); QToolButton::hideEvent(event); }
void PinReferenceButton::dragLeaveEvent(QDragLeaveEvent* event) { dismiss_->start(); event->accept(); }
bool PinReferenceButton::eventFilter(QObject* object,QEvent* event) {
  if (object==target_) {
    switch (event->type()) {
      case QEvent::Enter: dismiss_->stop(); break;
      case QEvent::Leave:
      case QEvent::DragLeave: dismiss_->start(); break;
      case QEvent::DragEnter: {
        auto* drag=static_cast<QDragEnterEvent*>(event);
        if (drag->mimeData()->hasImage() || drag->mimeData()->hasUrls()) {
          dismiss_->stop(); drag->acceptProposedAction(); return true;
        }
        break;
      }
      case QEvent::Drop: dropEvent(static_cast<QDropEvent*>(event)); return true;
      default: break;
    }
  }
  return QToolButton::eventFilter(object,event);
}
bool PinReferenceButton::route_external_image(QWidget* receiver,QDropEvent* event) {
  if (!receiver || !isVisible() || event->source() || QApplication::activeModalWidget()) return false;
  auto* main=window();
  auto* root=receiver->window();
  if (receiver==target_ || (root!=main && (!qobject_cast<QDockWidget*>(root) || !main->isAncestorOf(root)))) return false;
  const auto* mime=event->mimeData();
  if (!mime->hasImage()) {
    if (!mime->hasUrls()) return false;
    static const auto formats=QImageReader::supportedImageFormats();
    for (const auto& url : mime->urls()) {
      if (!url.isLocalFile() || !formats.contains(QFileInfo(url.toLocalFile()).suffix().toLower().toLatin1())) return false;
    }
  }
  auto* last=main->findChild<QWidget*>("studioAreaCompression");
  auto* toolbar=qobject_cast<QToolBar*>(parentWidget());
  if (!toolbar) return false;
  const auto global=receiver->mapToGlobal(event->position().toPoint());
  const auto toolbar_rect=QRect(toolbar->mapToGlobal(QPoint()),toolbar->size());
  const auto start=mapToGlobal(QPoint(-width()/2,0));
  const int right=(last && last->isVisible()) ? last->mapToGlobal(last->rect().topRight()).x() : mapToGlobal(rect().topRight()).x();
  const QRect green(QPoint(start.x(),toolbar_rect.top()),QPoint(right,toolbar_rect.bottom()+2*toolbar_rect.height()));
  auto* actual=QApplication::widgetAt(global);
  if (!actual || (actual->window()!=main && !main->isAncestorOf(actual))) actual=receiver;
  bool dock=false;
  for (QWidget* ancestor=actual; ancestor && ancestor!=main; ancestor=ancestor->parentWidget())
    if (qobject_cast<QDockWidget*>(ancestor)) { dock=true; break; }
  const bool pin_zone=green.contains(global) && !dock && root==main;
  if (!pin_zone && !dock && !(global.y()<=toolbar_rect.bottom()+height() && global.y()>=toolbar_rect.top())) return false;
  if (event->type()==QEvent::Drop) {
    target_->hide();
    if (pin_zone) { dropEvent(event); return event->isAccepted(); }
    if (mime->hasUrls() && open_files && open_files(event)) return true;
    const auto image=qvariant_cast<QImage>(mime->imageData());
    if (image.isNull() || !open_project) return false;
    QTimer::singleShot(0,this,[this,image] { open_project(image,QObject::tr("Reference image")); });
  } else if (pin_zone) show_target();
  else target_->hide();
  event->setDropAction(Qt::CopyAction);
  event->accept();
  return true;
}
void PinReferenceButton::pin(QImage image,QString title) {
  auto* ref=new PinWindow(window(),std::move(image),std::move(title),open_project,sample);
  auto* screen=this->screen();
  const auto bounds=screen->availableGeometry();
  auto point=mapToGlobal(QPoint(0,height()+8));
  point.setX(std::clamp(point.x(),bounds.left(),std::max(bounds.left(),bounds.right()-ref->width()+1)));
  point.setY(std::clamp(point.y(),bounds.top(),std::max(bounds.top(),bounds.bottom()-ref->height()+1)));
  ref->move(point);ref->show();ref->raise();
}
void PinReferenceButton::dragEnterEvent(QDragEnterEvent* e) {
  if(e->mimeData()->hasUrls() || e->mimeData()->hasImage()) {show_target();e->setDropAction(Qt::CopyAction);e->accept();}
}
void PinReferenceButton::dropEvent(QDropEvent* e) {
  target_->hide();
  if (pinMime(e->mimeData())) { e->setDropAction(Qt::CopyAction); e->accept(); }
}
bool PinReferenceButton::pinMime(const QMimeData* mime) {
  if (!mime) return false;
  bool added=false;
  for(const auto& url:mime->urls()) {
    if(!url.isLocalFile())continue;
    auto image=read_image(url.toLocalFile());
    if(!image.isNull()){pin(std::move(image),QFileInfo(url.toLocalFile()).fileName());added=true;}
  }
  if(!added && mime->hasImage()){
    const auto image=qvariant_cast<QImage>(mime->imageData());
    if(!image.isNull()){pin(image,QObject::tr("Reference image"));added=true;}
  }
  return added;
}
} // namespace patchy::ui
