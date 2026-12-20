#import <AppKit/AppKit.h>
#import <objc/runtime.h>

#include "ui/export_drag_mac.hpp"
#include <QWidget>

using patchy::ui::ReceiptMouse;

// Only the image of an inactive receipt intercepts clicks. Keep the editor's
// normal activation policy everywhere else, including its export controls.
@interface PatchyReceiptView : NSView
@property(copy) void (^sendMouse)(ReceiptMouse);
@property NSPoint origin;
@property BOOL started;
@end

@implementation PatchyReceiptView
- (BOOL)acceptsFirstMouse:(NSEvent*)event { return YES; }
- (void)drawRect:(NSRect)rect {
  [[NSColor colorWithWhite:0 alpha:0.01] setFill];
  NSRectFill(rect);
}
- (void)mouseDown:(NSEvent*)event {
  self.started = NO;
  self.origin = event.locationInWindow;
  self.sendMouse(ReceiptMouse::Press);
}
- (void)mouseDragged:(NSEvent*)event {
  NSPoint p = event.locationInWindow;
  if (self.started || std::abs(p.x-self.origin.x)+std::abs(p.y-self.origin.y)<5) return;
  self.started = YES;
  self.sendMouse(ReceiptMouse::Drag);
}
- (void)mouseUp:(NSEvent*)event {
  if (!self.started) self.sendMouse(ReceiptMouse::Release);
}
@end

// Qt's Cocoa drag loop can return IgnoreAction when the pointer leaves the
// source window, before the other application has accepted the files.
@interface PatchyExportSource : NSObject <NSDraggingSource>
@property(copy) void (^finished)(BOOL);
@end

@implementation PatchyExportSource
- (NSDragOperation)draggingSession:(NSDraggingSession*)session
    sourceOperationMaskForDraggingContext:(NSDraggingContext)context {
  return NSDragOperationCopy;
}
- (void)draggingSession:(NSDraggingSession*)session endedAtPoint:(NSPoint)point
              operation:(NSDragOperation)operation {
  self.finished(operation != NSDragOperationNone);
}
@end

namespace patchy::ui {
std::shared_ptr<void> background_receipt(QWidget* image, std::function<void(ReceiptMouse)> handler) {
  QWidget* top = image->window();
  NSView* root = (__bridge NSView*)reinterpret_cast<void*>(top->winId());
  NSWindow* owner = root.window;
  if (!owner || NSApp.active) return {};
  const QPoint p = image->mapTo(top, QPoint());
  const CGFloat y = root.isFlipped ? p.y() : NSHeight(root.bounds)-p.y()-image->height();
  NSRect box = NSMakeRect(p.x(), y, image->width(), image->height());
  NSRect frame = [owner convertRectToScreen:[root convertRect:box toView:nil]];
  NSPanel* panel = [[NSPanel alloc] initWithContentRect:frame
      styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
      backing:NSBackingStoreBuffered defer:NO];
  panel.releasedWhenClosed = NO;
  panel.hidesOnDeactivate = NO;
  panel.becomesKeyOnlyIfNeeded = YES;
  panel.hasShadow = NO;
  panel.opaque = NO;
  panel.backgroundColor = NSColor.clearColor;
  PatchyReceiptView* view = [[PatchyReceiptView alloc] initWithFrame:NSMakeRect(0,0,box.size.width,box.size.height)];
  view.sendMouse = ^(ReceiptMouse action) { handler(action); };
  panel.contentView = view;
  [owner addChildWindow:panel ordered:NSWindowAbove];
  return std::shared_ptr<void>((__bridge void*)panel, [panel](void*) {
    [panel.parentWindow removeChildWindow:panel];
    [panel orderOut:nil];
  });
}

bool begin_export_drag(const QList<QUrl>& urls, const QImage& thumbnail, std::function<void(bool)> finish) {
  NSEvent* event = NSApp.currentEvent;
  NSView* view = event.window.contentView;
  if (!view || event.type != NSEventTypeLeftMouseDragged) return false;
  CGImageRef pixels = thumbnail.toCGImage();
  if (!pixels) return false;
  const auto size = thumbnail.deviceIndependentSize();
  NSImage* image = [[NSImage alloc] initWithCGImage:pixels size:NSMakeSize(size.width(), size.height())];
  CGImageRelease(pixels);
  NSPoint center = [view convertPoint:event.locationInWindow fromView:nil];
  NSMutableArray* items = [NSMutableArray array];
  for (const auto& url : urls) {
    NSURL* file = [NSURL fileURLWithPath:url.toLocalFile().toNSString()];
    auto* item = [[NSDraggingItem alloc] initWithPasteboardWriter:file];
    [item setDraggingFrame:NSMakeRect(center.x-size.width()/2, center.y-size.height()/2,
                                      size.width(), size.height()) contents:image];
    [items addObject:item];
  }
  auto* source = [PatchyExportSource new];
  __weak NSWindow* origin = event.window;
  source.finished = ^(BOOL accepted) {
    // AppKit consumes the mouse-up. Release Qt's implicit mouse grab as well.
    NSWindow* window = origin;
    if (window && ![window.contentView isKindOfClass:PatchyReceiptView.class]) {
      NSEvent* up = [NSEvent mouseEventWithType:NSEventTypeLeftMouseUp
          location:window.mouseLocationOutsideOfEventStream modifierFlags:NSEvent.modifierFlags
          timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:window.windowNumber
          context:nil eventNumber:0 clickCount:1 pressure:0];
      [NSApp postEvent:up atStart:YES];
    }
    finish(accepted);
  };
  auto* session = [view beginDraggingSessionWithItems:items event:event source:source];
  if (!session) return false;
  static char key;
  objc_setAssociatedObject(session, &key, source, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
  return true;
}
}
