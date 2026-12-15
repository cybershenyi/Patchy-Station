#import <AppKit/AppKit.h>
#import <objc/runtime.h>

#include <QImage>
#include <QUrl>
#include <functional>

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
    if (window) {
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
