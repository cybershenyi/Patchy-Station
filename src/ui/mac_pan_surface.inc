// Included at file scope by display_mip_metal.mm (ARC).
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <IOSurface/IOSurface.h>
#include <QPainter>
#include "ui/mac_pan_surface.hpp"
#include <QApplication>
#include <QWidget>
#include <QScrollBar>
#include <QWindow>

// The view owns only display layers. All events (including release outside
// the canvas) stay with the existing Qt mouse grab.
@interface PatchyPanSurfaceView : NSView {
@public
  std::function<void()> sampleFrame;
}
- (void)displayTick:(id)sender;
@end
@implementation PatchyPanSurfaceView
- (void)displayTick:(id)sender { (void)sender; if (sampleFrame) sampleFrame(); }
- (NSView*)hitTest:(NSPoint)point { (void)point; return nil; }
- (BOOL)isAccessibilityElement { return NO; }
@end

namespace patchy::ui {
namespace {
struct PanSurface {
  PatchyPanSurfaceView* view = nil;
  CALayer* image = nil;
  CALayer* grid = nil;
  CALayer* picture = nil;
  CALayer* cursor = nil;
  QRect crop;
  qreal radius = 0;
  bool smooth = false;
  CFTimeInterval lastChrome = 0;
  QRect clip;
  QPoint origin;
  QSizeF extent;
  qint64 sourceKey{};
  CGFloat scale{};
  qreal dpr{};
  QColor background;
  // Each swap buffer can be several dabs behind. Track its own damage and
  // require a full refresh whenever the source revision chain is broken.
  IOSurfaceRef buffers[3]{};
  QRect damage[3];
  qint64 expectedKey{};
  int last = -1;
  id frameClock = nil;
  ~PanSurface() {
    [frameClock invalidate];
    if (view) view->sampleFrame = {};
    [view removeFromSuperview];
    for (auto buffer : buffers) if (buffer) CFRelease(buffer);
  }
  // Keep the presentation copies out of the document. The compositor can
  // hold the previous frame past commit, so never write a busy surface.
  bool upload(const QImage& source, QRect area) {
    for (int k=1; k<=3; ++k) {
      const int index=(last+k)%3;
      auto& buffer=buffers[index];
      if (index==last || (buffer && IOSurfaceIsInUse(buffer))) continue;
      if (buffer && (IOSurfaceGetWidth(buffer)!=size_t(area.width()) ||
                     IOSurfaceGetHeight(buffer)!=size_t(area.height()))) {
        CFRelease(buffer);
        buffer=nullptr;
      }
      if (!buffer) {
        NSDictionary* props=@{(__bridge NSString*)kIOSurfaceWidth:@(area.width()),
                              (__bridge NSString*)kIOSurfaceHeight:@(area.height()),
                              (__bridge NSString*)kIOSurfaceBytesPerElement:@4,
                              (__bridge NSString*)kIOSurfacePixelFormat:@(0x42475241)};
        buffer=IOSurfaceCreate((__bridge CFDictionaryRef)props);
        damage[index]=area;
        if (buffer) IOSurfaceSetValue(buffer,CFSTR("IOSurfaceColorSpace"),kCGColorSpaceSRGB);
      }
      if (!buffer || IOSurfaceLock(buffer,0,nullptr)!=0) return false;
      bool ok=false;
      {
        QImage dst(static_cast<uchar*>(IOSurfaceGetBaseAddress(buffer)),area.width(),area.height(),
                   IOSurfaceGetBytesPerRow(buffer),QImage::Format_ARGB32_Premultiplied);
        if (!dst.isNull()) {
          QPainter painter(&dst);
          painter.setCompositionMode(QPainter::CompositionMode_Source);
          const auto patch=area.intersected(damage[index]);
          if (!patch.isEmpty()) painter.drawImage(patch.topLeft()-area.topLeft(),source,patch);
          ok=painter.end();
        }
      }
      IOSurfaceUnlock(buffer,0,nullptr);
      if (!ok) return false;
      damage[index]={};
      picture.contents=(__bridge id)buffer;
      last=index;
      return true;
    }
    return false;
  }
  void place(QPointF at) {
    // Cocoa's default layer coordinates start at the bottom left.
    const auto local = at - clip.topLeft();
    // Only a viewport plus one tile of checkerboard is needed, even at 3200%.
    if (grid) {
      auto offset = [](double n) { return std::floor(n / 24.) * 24.; };
      grid.position = CGPointMake(offset(-local.x())*scale,
          (extent.height()-offset(-local.y()))*scale);
    }
    image.position = CGPointMake(std::round(local.x()*dpr)*scale/dpr,
                                 (clip.height()-std::round(local.y()*dpr)/dpr)*scale);
  }
};
using SurfacePtr = std::shared_ptr<PanSurface>;
constexpr auto prop = "studioPanSurface";
NSColor* native_color(QColor c) {
  return [NSColor colorWithSRGBRed:c.redF() green:c.greenF() blue:c.blueF() alpha:1.0];
}
// A nested replicator submits thousands of layers per frame at high zoom.
CALayer* grid_layer(QSize viewport, CGFloat scale, QColor light, QColor dark) {
  QImage texture(viewport + QSize(24,24), QImage::Format_RGB32);
  if (texture.isNull()) return nil;
  const QRgb colors[]={dark.rgb(),light.rgb()};
  for (int y=0;y<texture.height();++y) {
    auto line=reinterpret_cast<QRgb*>(texture.scanLine(y));
    for(int x=0;x<texture.width();x+=12)
      std::fill_n(line+x,std::min(12,texture.width()-x),colors[(x/12+y/12)%2]);
  }
  CGImageRef pixels = texture.toCGImage();
  if (!pixels) return nil;
  auto grid=[CALayer layer];
  grid.anchorPoint=CGPointMake(0,1);
  grid.bounds=CGRectMake(0,0,texture.width()*scale,texture.height()*scale);
  grid.contents=(__bridge id)pixels;
  grid.magnificationFilter=kCAFilterNearest;
  CGImageRelease(pixels);
  return grid;
}
}
bool pan_chrome_due(QWidget& canvas) {
  auto s = canvas.property(prop).value<SurfacePtr>();
  const auto now = CACurrentMediaTime();
  if (!s || now - s->lastChrome < .065) return false;
  s->lastChrome = now;
  return true;
}
void note_brush_patch(QWidget& canvas, qint64 before, qint64 after, QRect region) {
  auto s=canvas.property(prop).value<SurfacePtr>();
  if (!s || !s->cursor) return;
  for (auto& dirty:s->damage)
    dirty = s->expectedKey==before ? dirty.united(region) : s->crop;
  s->expectedKey=after;
}
bool brush_surface_active(const QWidget& canvas) {
  auto s = canvas.property(prop).value<SurfacePtr>();
  return s && s->cursor;
}
void discard_pan_surface(QWidget& canvas) {
  // A brush surface has been presenting changes above Qt's backing store.
  if (brush_surface_active(canvas)) canvas.update();
  if (canvas.property(prop).isValid()) canvas.setProperty(prop,{});
}
bool translate_pan_surface(QWidget& canvas, QPointF at) {
  auto s = canvas.property(prop).value<SurfacePtr>();
  if (!s || s->cursor || !s->view.window || s->origin!=canvas.mapTo(canvas.window(),QPoint()) ||
      s->dpr!=canvas.devicePixelRatioF()) return false;
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  s->place(at);
  [CATransaction commit];
  return true;
}
// A stroke changes the backing image, unlike a pan. Keep only the visible
// source pixels (+ a sampling border) above Qt and let the compositor scale
// them. Never retain the mutable render cache: even a single shared reference
// would force a full-document detach on the next dab.
bool present_brush_surface(QWidget& canvas, QRect clip, QRectF target, const QImage& source,
                           bool smooth, QColor background, QColor light, QColor dark,
                           QPoint center, qreal radius) {
  if (clip.isEmpty() || target.isEmpty() || source.isNull() || !canvas.isVisible() ||
      qApp->platformName()!="cocoa" || qgetenv("PATCHY_NATIVE_BRUSH")=="0" ||
      qgetenv("PATCHY_METAL_PREVIEW")=="0" || qgetenv("PATCHY_METAL_BRUSH")=="0") return false;
  const double sx=target.width()/source.width(), sy=target.height()/source.height();
  auto local=QRectF(clip).translated(-target.topLeft());
  QRect crop=QRectF(local.x()/sx,local.y()/sy,local.width()/sx,local.height()/sy)
                 .toAlignedRect().adjusted(-2,-2,2,2).intersected(source.rect());
  if (crop.isEmpty() || qint64(crop.width())*crop.height()>12582912) return false;
  auto* top=canvas.window();
  NSView* root=(__bridge NSView*)reinterpret_cast<void*>(top->winId());
  if (!root.window || !root.window.visible || root.window.miniaturized) return false;
  auto s=canvas.property(prop).value<SurfacePtr>();
  auto origin=canvas.mapTo(top,QPoint());
  const bool reuse=s && s->cursor && s->view.superview==root && s->clip==clip &&
      s->origin==origin && s->extent==target.size() && s->dpr==canvas.devicePixelRatioF() &&
      s->radius==radius && s->background==background && s->smooth==smooth;
  @autoreleasepool {
    const bool changed=!reuse || s->sourceKey!=source.cacheKey() || s->crop!=crop;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    if (!reuse) {
      s=std::make_shared<PanSurface>();
      s->clip=clip;
      s->origin=origin;
      s->extent=target.size();
      s->dpr=canvas.devicePixelRatioF();
      s->background=background;
      s->radius=radius;
      s->smooth=smooth;
      const CGFloat scale=s->scale=s->dpr/root.window.backingScaleFactor;
      const QPoint pos=origin+clip.topLeft();
      NSRect frame=NSMakeRect(NSMinX(root.bounds)+pos.x()*scale,
          root.isFlipped ? NSMinY(root.bounds)+pos.y()*scale : NSMaxY(root.bounds)-(pos.y()+clip.height())*scale,
          clip.width()*scale,clip.height()*scale);
      s->view=[[PatchyPanSurfaceView alloc] initWithFrame:frame];
      s->view.wantsLayer=YES;
      auto host=s->view.layer;
      host.masksToBounds=YES;
      host.backgroundColor=native_color(background).CGColor;
      s->image=[CALayer layer];
      s->image.anchorPoint=CGPointMake(0,1);
      s->image.bounds=CGRectMake(0,0,target.width()*scale,target.height()*scale);
      s->image.masksToBounds=YES;
      if (source.hasAlphaChannel()) {
        s->grid=grid_layer(clip.size(),scale,light,dark);
        if (!s->grid) { [CATransaction commit]; return false; }
        [s->image addSublayer:s->grid];
      }
      s->picture=[CALayer layer];
      s->picture.magnificationFilter=smooth?kCAFilterLinear:kCAFilterNearest;
      s->picture.minificationFilter=s->picture.magnificationFilter;
      [s->image addSublayer:s->picture];
      [host addSublayer:s->image];
      s->cursor=[CALayer layer];
      for (int i=0;i<2 && radius>1;++i) {
        auto ring=[CAShapeLayer layer];
        const auto r=(radius-i)*scale;
        auto path=CGPathCreateWithEllipseInRect(CGRectMake(-r,-r,2*r,2*r),nullptr);
        ring.path=path;
        CGPathRelease(path);
        ring.fillColor=nil;
        ring.lineWidth=scale;
        ring.strokeColor=native_color(i?QColor(Qt::white):QColor(25,25,25)).CGColor;
        ring.contentsScale=root.window.backingScaleFactor;
        [s->cursor addSublayer:ring];
      }
      [host addSublayer:s->cursor];
      [root addSubview:s->view];
      canvas.setProperty(prop,QVariant::fromValue(s));
      if (qEnvironmentVariableIntValue("PATCHY_METAL_TRACE")==1)
        NSLog(@"Patchy Core Animation brush %dx%d",crop.width(),crop.height());
    }
    if (changed) {
      if (s->crop!=crop || s->expectedKey!=source.cacheKey())
        for (auto& dirty:s->damage) dirty=crop;
      s->expectedKey=source.cacheKey();
      s->crop=crop;
      s->sourceKey=source.cacheKey();
      s->picture.frame=CGRectMake(crop.x()*sx*s->scale,(source.height()-crop.bottom()-1)*sy*s->scale,
                                 crop.width()*sx*s->scale,crop.height()*sy*s->scale);
      if (!s->upload(source,crop)) {
        CGImageRef pixels=source.copy(crop).toCGImage();
        if (!pixels) { [CATransaction commit]; return false; }
        s->picture.contents=(__bridge id)pixels;
        CGImageRelease(pixels);
      }
    }
    s->place(target.topLeft());
    s->cursor.position=CGPointMake((center.x()-clip.x())*s->scale,
        (clip.height()-center.y()+clip.y())*s->scale);
    [CATransaction commit];
    return true;
  }
}
bool present_pan_surface(QWidget& canvas, QRect clip, QRectF target, const QImage& source,
                         bool smooth, QColor background, QColor light, QColor dark, std::function<void()> recordFrame) {
  if (source.isNull() || clip.isEmpty() || target.isEmpty() || !canvas.isVisible() ||
      source.sizeInBytes()>256LL*1024*1024 || qApp->platformName()!="cocoa" ||
      qgetenv("PATCHY_NATIVE_PAN")=="0" || qgetenv("PATCHY_METAL_PREVIEW")=="0") return false;
  auto* top = canvas.window();
  NSView* root = (__bridge NSView*)reinterpret_cast<void*>(top->winId());
  if (!root.window || !root.window.visible || root.window.miniaturized) return false;
  const auto origin = canvas.mapTo(top,QPoint());
  auto previous = canvas.property(prop).value<SurfacePtr>();
  if (previous && !previous->cursor && previous->view.superview==root && previous->clip==clip &&
      previous->extent==target.size() && previous->sourceKey==source.cacheKey() &&
      previous->origin==origin && previous->dpr==canvas.devicePixelRatioF() &&
      previous->background==background) return translate_pan_surface(canvas,target.topLeft());
  @autoreleasepool {
    CGImageRef pixels = source.toCGImage();
    if (!pixels) return false;
    auto s = std::make_shared<PanSurface>();
    s->clip=clip;
    s->origin=origin;
    s->extent=target.size();
    s->sourceKey=source.cacheKey();
    s->dpr=canvas.devicePixelRatioF();
    s->background=background;
    const CGFloat scale = s->scale = s->dpr/root.window.backingScaleFactor;
    const QPoint pos = origin+clip.topLeft();
    NSRect frame = NSMakeRect(NSMinX(root.bounds)+pos.x()*scale,
        root.isFlipped ? NSMinY(root.bounds)+pos.y()*scale : NSMaxY(root.bounds)-(pos.y()+clip.height())*scale,
        clip.width()*scale,clip.height()*scale);
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    s->view = [[PatchyPanSurfaceView alloc] initWithFrame:frame];
    s->view.wantsLayer = YES;
    auto host = s->view.layer;
    host.masksToBounds=YES;
    host.backgroundColor=native_color(background).CGColor;
    const CGSize size=CGSizeMake(target.width()*scale,target.height()*scale);
    s->image=[CALayer layer];
    s->image.anchorPoint=CGPointMake(0,1);
    s->image.bounds=CGRectMake(0,0,size.width,size.height);
    auto picture=s->picture=[CALayer layer];
    picture.frame=s->image.bounds;
    picture.contents=(__bridge id)pixels;
    CGImageRelease(pixels);
    picture.magnificationFilter=smooth?kCAFilterLinear:kCAFilterNearest;
    picture.minificationFilter=picture.magnificationFilter;
    if (source.hasAlphaChannel()) {
      s->grid=grid_layer(clip.size(),scale,light,dark);
      if (!s->grid) { [CATransaction commit]; return false; }
      s->image.masksToBounds=YES;
      [s->image addSublayer:s->grid];
    }
    [s->image addSublayer:picture];
    [host addSublayer:s->image];
    s->place(target.topLeft());
    [root addSubview:s->view];
    [CATransaction commit];
    // Sample the presented image once per display tick. Pointer events and
    // ruler repaints are independent of the compositor's refresh cadence.
    s->view->sampleFrame = [layer=s->image, last=s->image.position, recordFrame]() mutable {
      CALayer* presented = layer.presentationLayer;
      if (!presented || CGPointEqualToPoint(last, presented.position)) return;
      last = presented.position;
      recordFrame();
    };
    if (@available(macOS 14.0, *)) {
      auto link = [s->view displayLinkWithTarget:s->view selector:@selector(displayTick:)];
      [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
      s->frameClock = link;
    } else {
      const auto rate = std::max<NSInteger>(60,root.window.screen.maximumFramesPerSecond);
      auto timer = [NSTimer timerWithTimeInterval:1.0/rate target:s->view selector:@selector(displayTick:) userInfo:nil repeats:YES];
      [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
      s->frameClock = timer;
    }
    canvas.setProperty(prop,QVariant::fromValue(s));
    if (qEnvironmentVariableIntValue("PATCHY_METAL_TRACE")==1)
      NSLog(@"Patchy Core Animation pan %dx%d",source.width(),source.height());
    return true;
  }
}
}
