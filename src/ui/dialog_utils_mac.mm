#include "ui/studio_controls.hpp"
#include "ui/app_settings.hpp"
#include "ui/action_icons.hpp"
// macOS half of keep_dialog_above_parent_window (see dialog_utils.hpp).
//
// macOS has no Win32-style "owned window" z-order: a non-modal QDialog is an
// ordinary sibling window, so clicking the main window raises it OVER the open
// dialog. With the main window edit-locked while a preview dialog runs, the app
// then looks frozen. AppKit's native answer is the child-window relationship:
// [parent addChildWindow:child ordered:NSWindowAbove] makes the window server
// keep the child above its parent no matter which window is clicked, at every
// level of a dialog chain (main window -> Layer Style -> its color picker).
//
// A child window cannot leave its parent's Space, and with "Displays have separate
// Spaces" on (the macOS default) every display has its own: a child dropped on
// another display is taken off screen the moment the mouse is released (issue 769).
// So the link exists only while the dialog and its parent sit on the same display,
// and never during a drag. See docs/platform.md, "macOS non-modal dialog anchoring".

#include "ui/dialog_utils.hpp"

#include <QAction>
#include <QApplication>
#include <QPointer>
#include <QCursor>
#include <QDebug>
#include <QDialog>
#include <QEvent>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QTimer>
#include <QWidget>
#include <QWindow>

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#include <cmath>
#include "ui/export_card_motion.hpp"
#include "ui/localization.hpp"
#include "ui/theme_manager.hpp"
#include "ui/theme_palette.hpp"

namespace patchy::ui {
// AppKit re-evaluates the non-key document's cursor after Qt has
// processed the picker activation and again at the end of layout.
void sync_native_picker_cursor(const QCursor* cursor) {
  if (QGuiApplication::platformName() != QStringLiteral("cocoa")) return;
  static NSCursor* dropper = nil;
  static CFRunLoopObserverRef observer = nullptr;
  if (!cursor && observer) {
    CFRunLoopObserverInvalidate(observer);
    CFRelease(observer);
    observer = nullptr;
  }
  if (!cursor) {
    if (dropper && NSCursor.currentCursor == dropper) [NSCursor.arrowCursor set];
    return;
  }
  if (!NSApp.active) return;
  if (!dropper) {
    const auto pixels = cursor->pixmap();
    CGImageRef bitmap = pixels.toImage().toCGImage();
    if (!bitmap) return;
    const auto size = pixels.deviceIndependentSize();
    NSImage* image = [[NSImage alloc] initWithCGImage:bitmap size:NSMakeSize(size.width(), size.height())];
    CGImageRelease(bitmap);
    const auto tip = cursor->hotSpot();
    dropper = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(tip.x(), tip.y())];
    [image release];
  }
  if (!observer) {
    // Run after AppKit's display-cycle observers. Do not wake the loop
    // or touch the cursor if another operation has taken the override.
    observer = CFRunLoopObserverCreateWithHandler(nullptr, kCFRunLoopBeforeWaiting | kCFRunLoopExit,
        true, LONG_MAX, ^(CFRunLoopObserverRef, CFRunLoopActivity) {
          if (!NSApp.active || NSCursor.currentCursor == dropper || QApplication::activePopupWidget()) return;
          const auto* top = QApplication::overrideCursor();
          if (top && top->shape() == Qt::BitmapCursor &&
              top->hotSpot() == QPoint(dropper.hotSpot.x, dropper.hotSpot.y))
            [dropper set];
        });
    CFRunLoopAddObserver(CFRunLoopGetMain(), observer, kCFRunLoopCommonModes);
  }
  if (NSCursor.currentCursor != dropper) [dropper set];
}
}  // namespace patchy::ui

// A separate, click-through view lets Core Animation move a single uploaded image
// while Qt is encoding the final export. It never replaces the editor's backing layer.
@interface PatchyLiftView : NSView
@end
@implementation PatchyLiftView
- (NSView*)hitTest:(NSPoint)point { return nil; }
@end

bool patchy::ui::animate_export_photo(QWidget* owner, const QPixmap& picture, QRectF from,
                                      QRectF to, QRectF source, int duration, ExportCardEffect effect) {
  const bool archive = effect == ExportCardEffect::Archive;
  const bool paired = archive || effect == ExportCardEffect::ArchiveReceipt;
  if (QGuiApplication::platformName()!=QStringLiteral("cocoa") || picture.isNull()) return false;
  NSView* parent = reinterpret_cast<NSView*>(owner->window()->winId());
  if (!parent.window || NSIsEmptyRect(parent.bounds)) return false;
  CGImageRef bitmap = picture.toImage().toCGImage();
  if (!bitmap) return false;
  auto* overlay = [[PatchyLiftView alloc] initWithFrame:parent.bounds];
  overlay.wantsLayer = YES;
  [parent addSubview:overlay positioned:NSWindowAbove relativeTo:nil];
  auto* root = overlay.layer;
  auto* photo = [CALayer layer];
  photo.name = archive ? @"patchy.export.archive" : @"patchy.export.lift";
  photo.contents = (id)bitmap;
  CGImageRelease(bitmap);
  photo.contentsGravity = kCAGravityResize;
  photo.shadowOpacity = .42;
  photo.shadowRadius = 10;
  photo.shadowOffset = CGSizeMake(0,-5);
  auto* positions = [NSMutableArray array];
  auto* sizes = [NSMutableArray array];
  auto* crops = [NSMutableArray array];
  auto* shadows = [NSMutableArray array];
  // Qt coordinates include the user's interface scale; AppKit points do not.
  const qreal pointsPerQtUnit = owner->window()->devicePixelRatioF() / parent.window.backingScaleFactor;
  auto* opacities = [NSMutableArray array];
  const QRectF normalized(source.x()/picture.width(),source.y()/picture.height(),
                          source.width()/picture.width(),source.height()/picture.height());
  const auto mix=[](QRectF a,QRectF b,double t){return QRectF(a.topLeft()*(1-t)+b.topLeft()*t,a.size()*(1-t)+b.size()*t);};
  const int sampleCount = paired ? 72 : 48;
  for (int i=0;i<=sampleCount;++i) {
    const double t=double(i)/sampleCount;
    const auto [rect, travel, elevation] = export_photo_frame(from,to,t,effect);
    const QPointF center = rect.center()*pointsPerQtUnit;
    const auto bounds=CGRectMake(0,0,rect.width()*pointsPerQtUnit,rect.height()*pointsPerQtUnit);
    const CGFloat y = overlay.isFlipped ? NSMinY(overlay.bounds)+center.y() : NSMaxY(overlay.bounds)-center.y();
    [positions addObject:[NSValue valueWithPoint:NSMakePoint(NSMinX(overlay.bounds)+center.x(),y)]];
    [opacities addObject:@(.42*elevation)];
    [sizes addObject:[NSValue valueWithRect:bounds]];
    const auto crop=mix(normalized,QRectF(0,0,1,1),travel);
    [crops addObject:[NSValue valueWithRect:NSMakeRect(crop.x(),crop.y(),crop.width(),crop.height())]];
    CGPathRef path=CGPathCreateWithRect(bounds,nullptr);
    [shadows addObject:(id)path];
    CGPathRelease(path);
  }
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  photo.position=[[positions lastObject] pointValue];
  photo.bounds=[[sizes lastObject] rectValue];
  photo.shadowPath=(CGPathRef)[shadows lastObject];
  if (archive) photo.shadowOpacity = 0.f;
  [root addSublayer:photo];
  for (NSString* key in @[@"position",@"bounds",@"contentsRect",@"shadowPath",@"shadowOpacity"]) {
    CAKeyframeAnimation* animation=[CAKeyframeAnimation animationWithKeyPath:key];
    animation.values=([key isEqual:@"position"] ? positions : [key isEqual:@"bounds"] ? sizes :
                      [key isEqual:@"contentsRect"] ? crops : [key isEqual:@"shadowOpacity"] ? opacities : shadows);
    animation.duration=duration/1000.;
    [photo addAnimation:animation forKey:key];
  }
  [CATransaction commit];
  if (!paired) [CATransaction flush];
  QObject::connect(owner,&QObject::destroyed,[overlay]{[overlay removeFromSuperview];[overlay release];});
  return true;
}

API_AVAILABLE(macos(14.0))
@interface PatchyExportFrames : NSObject {
@public
  std::function<bool(double)> frame;
}
- (void)tick:(CADisplayLink*)link;
@end

@implementation PatchyExportFrames
- (void)tick:(CADisplayLink*)link {
  if (!frame(link.targetTimestamp)) [link invalidate];
}
@end

bool patchy::ui::follow_export_display(QWidget* owner,std::function<bool(double)> frame) {
  if (@available(macOS 14.0, *)) {
    if (QGuiApplication::platformName()!=QStringLiteral("cocoa")) return false;
    auto* view=reinterpret_cast<NSView*>(owner->window()->winId());
    if (!view.window.screen) return false;
    auto* target=[[[PatchyExportFrames alloc] init] autorelease];
    target->frame=[guard=QPointer<QWidget>(owner),frame=std::move(frame)](double t) {
      return guard && frame(t);
    };
    auto* link=[view displayLinkWithTarget:target selector:@selector(tick:)];
    const float hz=MAX(1,view.window.screen.maximumFramesPerSecond);
    link.preferredFrameRateRange=CAFrameRateRangeMake(MIN(60.f,hz),hz,hz);
    [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    // Keep the link valid for disconnect even when its final frame invalidated it earlier.
    [link retain];
    QObject::connect(owner,&QObject::destroyed,[link]{[link invalidate]; [link release];});
    return true;
  }
  return false;
}

// The traffic lights can live in a frame view as large as the entire window.
// Give the tint its own title-height frame and clip every fill to the chrome.
@interface PatchyTitleBackground : NSView
@end
@implementation PatchyTitleBackground
- (NSView*)hitTest:(NSPoint)point { return nil; }
- (void)drawRect:(NSRect)dirty {
  const NSRect frame = [self convertRect:self.bounds toView:nil];
  const CGFloat contentTop = NSMaxY(self.window.contentLayoutRect);
  const CGFloat bottom = MAX(NSMinY(frame), contentTop);
  if (NSMaxY(frame) <= bottom) return;
  const NSRect band = NSMakeRect(NSMinX(frame), bottom, NSWidth(frame), NSMaxY(frame) - bottom);
  const NSRect paint = NSIntersectionRect(dirty, [self convertRect:band fromView:nil]);
  const auto& color = patchy::ui::theme().toolbar_bg;
  [[NSColor colorWithSRGBRed:color.redF() green:color.greenF() blue:color.blueF() alpha:1] setFill];
  NSRectFill(NSIntersectionRect(self.bounds, paint));
}
@end

@interface PatchyLocaleButton : NSButton
- (void)refreshLanguage;
@end
@implementation PatchyLocaleButton
- (void)refreshLanguage {
  bool chinese = patchy::ui::LocalizationManager::instance().current_language() == "zh_CN";
  self.title = chinese ? @"🇨🇳 简中" : @"🇺🇸 EN";
  [self setAccessibilityLabel:chinese ? @"简体中文" : @"English"];
  self.toolTip = chinese ? @"切换到 English" : @"Switch to Simplified Chinese";
}
- (void)toggleLocale:(id)sender {
  auto& locale = patchy::ui::LocalizationManager::instance();
  locale.set_language(locale.current_language() == "zh_CN" ? "en" : "zh_CN");
  [self refreshLanguage];
}
@end

static constexpr CGFloat kCopyMcpWidth = 78;

// Keeping the buttons in one accessory gives them a stable order across fullscreen changes.
@interface PatchyTitleControls : NSView {
@public
  QPointer<QWidget> owner;
}
- (void)refresh;
@end
@implementation PatchyTitleControls
- (instancetype)initWithFrame:(NSRect)frame {
  self = [super initWithFrame:frame];
  if (self) {
    auto* copy = [[[NSButton alloc] initWithFrame:NSMakeRect(0, 0, kCopyMcpWidth - 2, 24)] autorelease];
    copy.identifier = @"patchy.title.mcp";
    copy.title = @"MCP";
    copy.bezelStyle = NSBezelStyleRounded;
    copy.showsBorderOnlyWhileMouseInside = YES;
    copy.imagePosition = NSImageLeft;
    copy.font = [NSFont systemFontOfSize:12 weight:NSFontWeightMedium];
    copy.target = self;
    copy.action = @selector(copyForAI:);
    [self addSubview:copy];
    auto* zoom=[[[NSPopUpButton alloc] initWithFrame:NSMakeRect(kCopyMcpWidth,0,75,24) pullsDown:YES] autorelease];
    [zoom addItemWithTitle:@""]; zoom.identifier=@"patchy.title.zoom";
    for(int percent : {75,85,100,110,125,135,150,175,200,250,300}) {
      if(percent<patchy::ui::kMinGuiScalePercent || percent>patchy::ui::kMaxGuiScalePercent) continue;
      [zoom addItemWithTitle:[NSString stringWithFormat:@"%d%%",percent]];
      zoom.lastItem.tag=percent;
    }
    zoom.bezelStyle = NSBezelStyleRounded;
    zoom.showsBorderOnlyWhileMouseInside = YES;
    zoom.font = [NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightMedium];
    zoom.target=self; zoom.action=@selector(changeScale:); [self addSubview:zoom];
    auto* settings = [[[NSButton alloc] initWithFrame:NSMakeRect(kCopyMcpWidth + 77, 0, 34, 24)] autorelease];
    settings.identifier = @"patchy.title.settings";
    settings.bezelStyle = NSBezelStyleRounded;
    settings.showsBorderOnlyWhileMouseInside=YES;
    settings.imagePosition = NSImageOnly;
    settings.image = [NSImage imageWithSystemSymbolName:@"slider.horizontal.3" accessibilityDescription:nil];
    settings.target = self;
    settings.action = @selector(interfaceSettings:);
    [self addSubview:settings];
    auto* themeButton = [[[NSButton alloc] initWithFrame:NSMakeRect(kCopyMcpWidth + 114, 0, 34, 24)] autorelease];
    themeButton.identifier = @"patchy.title.theme";
    themeButton.bezelStyle = NSBezelStyleRounded;
    themeButton.showsBorderOnlyWhileMouseInside=YES;
    themeButton.imagePosition = NSImageOnly;
    themeButton.image = [NSImage imageWithSystemSymbolName:@"circle.lefthalf.filled" accessibilityDescription:nil];
    themeButton.target = self;
    themeButton.action = @selector(toggleTheme:);
    [self addSubview:themeButton];

    auto* locale = [[[PatchyLocaleButton alloc] initWithFrame:NSMakeRect(kCopyMcpWidth + 151, 0, 88, 24)] autorelease];
    locale.target = locale;
    locale.action = @selector(toggleLocale:);
    locale.bezelStyle = NSBezelStyleRounded;
    locale.showsBorderOnlyWhileMouseInside = YES;
    locale.imagePosition = NSNoImage;
    locale.font = [NSFont systemFontOfSize:12 weight:NSFontWeightMedium];
    [self addSubview:locale];
    [self refresh];
  }
  return self;
}
- (void)refresh {
  for (NSButton* button in self.subviews) {
    if ([button isKindOfClass:[NSPopUpButton class]]) {
      NSPopUpButton* zoom=(NSPopUpButton*)button;
      zoom.itemArray.firstObject.title=[NSString stringWithFormat:@"%d%%",patchy::ui::stored_gui_scale_percent()];
      [zoom synchronizeTitleAndSelectedItem];
    } else if ([button isKindOfClass:[PatchyLocaleButton class]]) {
      [(PatchyLocaleButton*)button refreshLanguage];
    } else if ([button.identifier isEqualToString:@"patchy.title.mcp"]) {
      auto* action = owner ? owner->findChild<QAction*>("stationCopyMCPAction") : nullptr;
      button.enabled = action && action->isEnabled();
      if (!action) continue;
      button.toolTip = action->toolTip().toNSString();
      [button setAccessibilityLabel:button.toolTip];
      if (!button.image) {
        CGImageRef bitmap = action->icon().pixmap(36, 36).toImage().toCGImage();
        if (bitmap) {
          NSImage* icon = [[[NSImage alloc] initWithCGImage:bitmap size:NSMakeSize(18, 18)] autorelease];
          [icon setTemplate:YES];
          button.image = icon;
          CGImageRelease(bitmap);
        }
      }
    } else if ([button.identifier isEqualToString:@"patchy.title.settings"]) {
      button.toolTip = patchy::ui::LocalizationManager::instance().current_language().startsWith("zh")
                          ? @"界面设置 · 缩放和工具外观" : @"Interface settings";
      [button setAccessibilityLabel:button.toolTip];
    } else {
      const bool dark = patchy::ui::active_color_scheme() == patchy::ui::ColorScheme::Dark;
      const bool chinese = patchy::ui::LocalizationManager::instance().current_language().startsWith("zh");
      button.toolTip = chinese ? (dark ? @"切换到浅色主题" : @"切换到深色主题")
                               : (dark ? @"Switch to light theme" : @"Switch to dark theme");
      [button setAccessibilityLabel:button.toolTip];
    }
  }
}
- (void)copyForAI:(id)sender {
  if (owner) {
    if (auto* action = owner->findChild<QAction*>("stationCopyMCPAction")) {
      NSButton* button = sender;
      NSView* content = button.window.contentView;
      const NSRect frame = [button convertRect:button.bounds toView:content];
      if (NSWidth(content.bounds) > 0)
        action->setProperty("titleAnchorX", NSMaxX(frame) / NSWidth(content.bounds));
      QTimer::singleShot(0, action, &QAction::trigger);
    }
  }
}
- (void)changeScale:(NSPopUpButton*)sender {
  if(sender.selectedTag>0) patchy::ui::StudioControls::instance().set_scale((int)sender.selectedTag);
  [self refresh];
}
- (void)interfaceSettings:(id)sender {
  if (owner) {
    if (auto* action = owner->findChild<QAction*>("studioInterfaceSettings"))
      QTimer::singleShot(0, action, &QAction::trigger);
  }
}
- (void)toggleTheme:(id)sender {
  using namespace patchy::ui;
  auto& themes = ThemeManager::instance();
  themes.set_preference(active_color_scheme() == ColorScheme::Dark ? ColorSchemePreference::Light
                                                                  : ColorSchemePreference::Dark, true);
}
@end

#include <optional>

namespace patchy::ui {

namespace {

constexpr auto kDialogAnchorInstalledProperty = "patchy.macDialogAnchorInstalled";

// How long both windows must sit still (no move, no screen change, mouse button up)
// before the link is made or dropped: AppKit reports a window's new frame and screen
// a moment after the drop, and a link made on stale positions loses the dialog.
constexpr int kAnchorSettleMs = 250;
// How often a drag in progress is checked for its mouse release (AppKit announces
// the start of a window drag but not its end).
constexpr int kAnchorDragPollMs = 100;

// Silent unless QT_LOGGING_RULES="patchy.mac.dialoganchor.debug=true": then every
// link change prints with its reason.
Q_LOGGING_CATEGORY(lc_dialog_anchor, "patchy.mac.dialoganchor", QtWarningMsg)

// winId() is an NSView* only on the cocoa platform; under the offscreen test
// platform it is an opaque token that must never be dereferenced.
bool platform_is_cocoa() {
  static const bool is_cocoa =
      QGuiApplication::platformName().compare(QStringLiteral("cocoa"), Qt::CaseInsensitive) == 0;
  return is_cocoa;
}

NSWindow* ns_window_for_widget(QWidget* widget) {
  if (widget == nullptr) {
    return nil;
  }
  QWindow* handle = widget->windowHandle();
  if (handle == nullptr || handle->handle() == nullptr) {
    return nil;  // no native window (never created, or already torn down)
  }
  auto* view = reinterpret_cast<NSView*>(handle->winId());
  return view != nil ? view.window : nil;
}

// True when a child window can be lost by sitting on another display than its
// parent: more than one display, each with its own Space. Otherwise (one display, or
// one Space spanning them all) the link is always safe.
bool displays_have_separate_spaces() {
  return NSScreen.screens.count > 1 && NSScreen.screensHaveSeparateSpaces;
}

// The display AppKit places the window on (the one holding most of it), as its
// CGDirectDisplayID; nullopt while the window is on none.
std::optional<unsigned int> display_id_of(NSWindow* window) {
  NSNumber* number = window.screen.deviceDescription[@"NSScreenNumber"];
  return number != nil ? std::optional<unsigned int>(number.unsignedIntValue) : std::nullopt;
}

// Links the dialog to its parent's window on Show and unlinks on Hide/Close. The
// unlink must happen before the window goes away: AppKit keeps ordering attached
// children with their parent even when hidden, which would flash closed dialogs
// back on screen. While shown, the link follows the rule in the file comment:
//  - a drag of the dialog drops the link when it begins, so the drop is that of an
//    ordinary window whatever display it lands on;
//  - once both windows are still, the link is made when they are on the same
//    display and dropped when they are on different ones.
// On another display the dialog needs no z-order help: the parent cannot cover it.
class MacDialogChildWindowAnchor final : public QObject {
public:
  explicit MacDialogChildWindowAnchor(QDialog& dialog)
      : QObject(&dialog), dialog_(dialog), observers_([[NSMutableArray alloc] init]) {
    settle_timer_.setSingleShot(true);
    settle_timer_.setInterval(kAnchorSettleMs);
    connect(&settle_timer_, &QTimer::timeout, this, [this] { evaluate(); });
    drag_timer_.setInterval(kAnchorDragPollMs);
    connect(&drag_timer_, &QTimer::timeout, this, [this] { poll_drag(); });
  }

  ~MacDialogChildWindowAnchor() override {
    // Only the observers: dialog_ is already past its QWidget destructor here.
    unwatch();
    [observers_ release];
  }

protected:
  bool eventFilter(QObject* watched, QEvent* event) override {
    Q_UNUSED(watched);
    switch (event->type()) {
      case QEvent::Show:
        // The NSWindow exists but is not ordered on screen yet; attaching now would
        // order it in prematurely. Defer to the next event-loop turn
        // (run_non_modal_dialog enters an event loop right after show()).
        QTimer::singleShot(0, &dialog_, [this] {
          watch();
          evaluate();
        });
        break;
      case QEvent::Hide:
      case QEvent::Close:
        unwatch();
        settle_timer_.stop();
        drag_timer_.stop();
        detach("hidden");
        break;
      default:
        break;
    }
    return QObject::eventFilter(watched, event);
  }

private:
  using Handler = void (MacDialogChildWindowAnchor::*)();

  NSWindow* child_window() const { return ns_window_for_widget(&dialog_); }

  NSWindow* parent_window() const {
    QWidget* parent_widget = dialog_.parentWidget();
    if (const auto* handle = dialog_.windowHandle(); handle && handle->transientParent()) {
      for (auto* candidate : QApplication::topLevelWidgets()) {
        if (candidate->windowHandle() == handle->transientParent()) {
          parent_widget = candidate;
          break;
        }
      }
    }
    return ns_window_for_widget(parent_widget != nullptr ? parent_widget->window() : nullptr);
  }

  void observe(NSNotificationName name, id object, Handler handler) {
    // queue:nil runs the block on the posting thread, which for window notifications
    // is the main thread, inside the post.
    void (^block)(NSNotification*) = ^(NSNotification* notification) {
      Q_UNUSED(notification);
      (this->*handler)();
    };
    id token = [NSNotificationCenter.defaultCenter addObserverForName:name object:object queue:nil usingBlock:block];
    [observers_ addObject:token];
  }

  // Follows both windows while the dialog is shown. The tokens are dropped on
  // Hide/Close and in the destructor, so no block outlives this object.
  void watch() {
    unwatch();
    if (!dialog_.isVisible()) {
      return;
    }
    NSWindow* child = child_window();
    NSWindow* parent = parent_window();
    if (child == nil || parent == nil || parent == child) {
      return;
    }
    observe(NSWindowWillMoveNotification, child, &MacDialogChildWindowAnchor::dialog_drag_began);
    observe(NSWindowWillMoveNotification, parent, &MacDialogChildWindowAnchor::parent_drag_began);
    for (NSWindow* window in @[child, parent]) {
      observe(NSWindowDidMoveNotification, window, &MacDialogChildWindowAnchor::windows_changed);
      observe(NSWindowDidChangeScreenNotification, window, &MacDialogChildWindowAnchor::windows_changed);
    }
    // A display plugged in, unplugged or rearranged.
    observe(NSApplicationDidChangeScreenParametersNotification, nil, &MacDialogChildWindowAnchor::windows_changed);
  }

  void unwatch() {
    for (id token in observers_) {
      [NSNotificationCenter.defaultCenter removeObserver:token];
    }
    [observers_ removeAllObjects];
  }

  void dialog_drag_began() {
    if (!displays_have_separate_spaces()) {
      return;
    }
    detach("dialog drag began");
    watch_drag();
  }

  // The dialog rides along with a dragged parent while linked, so the link stays;
  // only a new link waits for the drop.
  void parent_drag_began() {
    if (displays_have_separate_spaces()) {
      watch_drag();
    }
  }

  void watch_drag() {
    settle_timer_.stop();
    if (!drag_timer_.isActive()) {
      drag_timer_.start();
    }
  }

  void poll_drag() {
    if (([NSEvent pressedMouseButtons] & 1U) != 0) {
      return;
    }
    drag_timer_.stop();
    settle_timer_.start();
  }

  // Never decides at once: a parent that moves its children reports the frames one
  // window at a time, and a drag reports them before it ends.
  void windows_changed() {
    if (!drag_timer_.isActive()) {
      settle_timer_.start();
    }
  }

  void evaluate() {
    if (drag_timer_.isActive() || !dialog_.isVisible()) {
      return;
    }
    NSWindow* child = child_window();
    NSWindow* parent = parent_window();
    if (child == nil || parent == nil || parent == child) {
      return;
    }
    const bool attached = child.parentWindow == parent;
    if (child.parentWindow != nil && !attached) {
      return;
    }
    if (!displays_have_separate_spaces()) {
      if (!attached) {
        attach(parent, child, "one Space");
      }
      return;
    }
    const auto child_display = display_id_of(child);
    const auto parent_display = display_id_of(parent);
    if (!child_display.has_value() || !parent_display.has_value()) {
      return;  // a window on no display: keep the link as it is
    }
    if (*child_display == *parent_display) {
      if (!attached) {
        attach(parent, child, "same display");
      }
    } else if (attached) {
      // Reached only when something other than a drag of the dialog moved it (a
      // system window command, a script): the window server may already have taken
      // it off screen, so order it back in on the display it is on now.
      detach("other display");
      [child orderFront:nil];
    }
  }

  void attach(NSWindow* parent, NSWindow* child, const char* reason) {
    qCDebug(lc_dialog_anchor) << "attached:" << &dialog_ << reason;
    [parent addChildWindow:child ordered:NSWindowAbove];
  }

  void detach(const char* reason) {
    NSWindow* child = child_window();
    if (child != nil && child.parentWindow != nil) {
      qCDebug(lc_dialog_anchor) << "detached:" << &dialog_ << reason;
      [child.parentWindow removeChildWindow:child];
    }
  }

  QDialog& dialog_;
  NSMutableArray* observers_;
  QTimer settle_timer_;
  QTimer drag_timer_;
};

}  // namespace

void install_title_language_button(QWidget* owner) {
  if (!platform_is_cocoa() || owner->property("studioNativeTitleStyled").toBool()) return;
  owner->setProperty("studioNativeTitleStyled",true);
  static id shortcutMonitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent*(NSEvent* event) {
    const auto modifiers=event.modifierFlags & (NSEventModifierFlagCommand|NSEventModifierFlagControl|NSEventModifierFlagOption|NSEventModifierFlagShift);
    // A native save panel has its own field editor, outside Qt's focus chain.
    NSWindow* panel = event.window ? event.window : NSApp.keyWindow;
    if (modifiers == NSEventModifierFlagCommand &&
        ([panel isKindOfClass:[NSSavePanel class]] || qApp->property("studioSavePanelActive").toBool()) &&
        [event.charactersIgnoringModifiers.lowercaseString isEqualToString:@"v"]) {
      // A remote save panel need not expose an NSTextView in this process.
      // Route the standard Paste command just like the native context menu.
      if ([NSApp sendAction:@selector(paste:) to:nil from:panel]) return nil;
    }
    if(modifiers==NSEventModifierFlagCommand && [event.charactersIgnoringModifiers.lowercaseString isEqualToString:@"h"]) {
      auto* active=QApplication::activeWindow();
      auto* action=active ? active->findChild<QAction*>("viewExtrasAction") : nullptr;
      if(action && action->isEnabled() && action->shortcuts().contains(QKeySequence(Qt::CTRL|Qt::Key_H))) {
        if (!event.isARepeat) action->trigger();
        return nil;
      }
    }
    return event;
  }];
  (void)shortcutMonitor;
  // Cocoa may replace Qt's NSWindow as the welcome screen becomes a document.
  // Reattach to the current window after it is mapped and after fullscreen transitions.
  class TitleStyle final : public QObject {
  public:
    explicit TitleStyle(QWidget* owner) : QObject(owner), owner_(owner) {
      owner->installEventFilter(this);
      connect(&StudioControls::instance(),&StudioControls::scale_changed,this,[this]{apply();});
      connect(&ThemeManager::instance(), &ThemeManager::color_scheme_changed, this, [this] { apply(); });
    }
    void apply() {
      const bool assistantDock = owner_->objectName() == "assistantPhotoDock";
      if (assistantDock && !owner_->isWindow()) return;
      auto* window = ns_window_for_widget(owner_);
      if (!window) return;
      if (owner_->objectName() == "patchyColorDialog") {
        const auto bg = theme().window_bg;
        window.backgroundColor = [NSColor colorWithSRGBRed:bg.redF() green:bg.greenF() blue:bg.blueF() alpha:1];
        window.opaque = YES;
        window.contentView.layer.backgroundColor = window.backgroundColor.CGColor;
        return;
      }
      window.appearance = [NSAppearance appearanceNamed:active_color_scheme() == ColorScheme::Dark
                                                        ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
      const auto color = theme().toolbar_bg;
      window.backgroundColor = [NSColor colorWithSRGBRed:color.redF() green:color.greenF() blue:color.blueF() alpha:1];
      window.titlebarAppearsTransparent = YES;
      NSButton* close = [window standardWindowButton:NSWindowCloseButton];
      NSView* host = close.superview;
      if (host) {
        PatchyTitleBackground* background = nil;
        for (NSView* view in host.subviews)
          if ([view isKindOfClass:[PatchyTitleBackground class]]) background = (PatchyTitleBackground*)view;
        if (!background) {
          background = [[[PatchyTitleBackground alloc] initWithFrame:NSZeroRect] autorelease];
          background.translatesAutoresizingMaskIntoConstraints = NO;
          [host addSubview:background positioned:NSWindowBelow relativeTo:nil];
          [NSLayoutConstraint activateConstraints:@[
            [background.leadingAnchor constraintEqualToAnchor:host.leadingAnchor],
            [background.trailingAnchor constraintEqualToAnchor:host.trailingAnchor],
            [background.centerYAnchor constraintEqualToAnchor:close.centerYAnchor],
            [background.heightAnchor constraintEqualToAnchor:close.heightAnchor multiplier:2]
          ]];
        }
        [background setNeedsDisplay:YES];
      }
      if (assistantDock || qobject_cast<QDialog*>(owner_)) {
        if (owner_->objectName() == "studioDealer") window.titleVisibility = NSWindowTitleHidden;
        if (host && owner_->objectName() != "studioDealer" && owner_->objectName() != "patchyPreferencesDialog") {
          window.titleVisibility = NSWindowTitleHidden;
          NSTextField* label=nil;
          for(NSView* child in host.subviews)
            if([child.identifier isEqualToString:@"patchy.dialog.title"]) label=(NSTextField*)child;
          if (!label) {
            label=[NSTextField labelWithString:@""];
            label.identifier=@"patchy.dialog.title";
            label.font=[NSFont boldSystemFontOfSize:15];
            label.translatesAutoresizingMaskIntoConstraints=NO;
            [host addSubview:label];
            [label.centerXAnchor constraintEqualToAnchor:host.centerXAnchor].active=YES;
            [label.centerYAnchor constraintEqualToAnchor:close.centerYAnchor].active=YES;
          }
          label.stringValue=owner_->windowTitle().toNSString();
        }
        if (host && owner_->objectName() == "patchyPreferencesDialog") {
          window.titleVisibility = NSWindowTitleHidden;
          NSStackView* group = nil;
          for (NSView* view in host.subviews)
            if ([view.identifier isEqualToString:@"patchy.preferences.title"]) group = (NSStackView*)view;
          if (!group) {
            CGImageRef bitmap = patchy_app_icon().pixmap(32,32).toImage().toCGImage();
            NSImage* image = bitmap ? [[[NSImage alloc] initWithCGImage:bitmap size:NSMakeSize(16,16)] autorelease]
                                    : NSApp.applicationIconImage;
            if (bitmap) CGImageRelease(bitmap);
            auto* icon = [NSImageView imageViewWithImage:image];
            [icon.widthAnchor constraintEqualToConstant:16].active = YES;
            [icon.heightAnchor constraintEqualToConstant:16].active = YES;
            auto* label = [NSTextField labelWithString:owner_->windowTitle().toNSString()];
            label.font = [NSFont boldSystemFontOfSize:[NSFont systemFontSize]];
            group = [NSStackView stackViewWithViews:@[icon, label]];
            group.identifier = @"patchy.preferences.title";
            group.spacing = 5;
            group.translatesAutoresizingMaskIntoConstraints = NO;
            [host addSubview:group];
            [group.centerXAnchor constraintEqualToAnchor:host.centerXAnchor].active = YES;
            [group.centerYAnchor constraintEqualToAnchor:close.centerYAnchor].active = YES;
          }
        }
        return;
      }
      auto* start = owner_->findChild<QWidget*>("startPanel");
      if (start && !trackingStart_) {
        start->installEventFilter(this);
        trackingStart_ = true;
      }
      const bool welcomeVisible = start && start->isVisible();
      for (NSTitlebarAccessoryViewController* accessory in window.titlebarAccessoryViewControllers) {
        if ([accessory.view isKindOfClass:[PatchyTitleControls class]]) {
          accessory.view.hidden = welcomeVisible;
          [(PatchyTitleControls*)accessory.view refresh];
          return;
        }
      }
      auto* accessory = [[[NSTitlebarAccessoryViewController alloc] init] autorelease];
      auto* controls = [[[PatchyTitleControls alloc] initWithFrame:NSMakeRect(0, 0, 239 + kCopyMcpWidth, 24)] autorelease];
      controls->owner = owner_;
      [controls refresh];
      controls.hidden = welcomeVisible;
      accessory.view = controls;
      accessory.layoutAttribute = NSLayoutAttributeRight;
      [window addTitlebarAccessoryViewController:accessory];
    }
  protected:
    bool eventFilter(QObject*, QEvent* e) override {
      if (e->type() == QEvent::Hide || e->type() == QEvent::Show || e->type() == QEvent::WinIdChange || e->type() == QEvent::LanguageChange ||
          e->type() == QEvent::WindowTitleChange || e->type() == QEvent::WindowStateChange || e->type() == QEvent::WindowActivate)
        QTimer::singleShot(0, this, [this] { apply(); });
      return false;
    }
  private:
    bool trackingStart_{false};
    QWidget* owner_;
  };
  (new TitleStyle(owner))->apply();
}

// Cocoa puts Qt::Tool panels above ordinary dialogs. While the dealer is on
// screen, keep its selection bar at the dealer's level and just below it.
// Never promote the dealer above other apps or change a pin's screen position.
class DealerWindowOrder final : public QObject {
 public:
  explicit DealerWindowOrder(QWidget* dealer) : QObject(dealer), dealer_(dealer) {
    qApp->installEventFilter(this);
  }
  ~DealerWindowOrder() override { restore(); }

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override {
    switch (event->type()) {
      case QEvent::Show:
      case QEvent::Hide:
      case QEvent::WindowActivate:
      case QEvent::WindowStateChange:
      case QEvent::ZOrderChange:
        break;
      default: return false;
    }
    if (watched != dealer_ && watched->objectName() != "openAiSelectionBar") return false;
    if (!pending_) {
      pending_ = true;
      QTimer::singleShot(0, this, [this] { pending_ = false; sync(); });
    }
    return false;
  }

 private:
  void restore() {
    if (bar_) {
      if (NSWindow* panel = ns_window_for_widget(bar_)) panel.level = level_;
      bar_.clear();
    }
  }
  void sync() {
    NSWindow* board = ns_window_for_widget(dealer_);
    if (!board || !dealer_->isVisible() || dealer_->isMinimized()) {
      restore();
      return;
    }
    if (bar_ && !bar_->isVisible()) restore();
    if (!bar_) {
      QWidget* root = dealer_;
      while (root->parentWidget()) root = root->parentWidget();
      for (auto* candidate : root->findChildren<QWidget*>("openAiSelectionBar")) {
        if (!candidate->isVisible()) continue;
        if (NSWindow* panel = ns_window_for_widget(candidate)) {
          bar_ = candidate;
          level_ = panel.level;
          break;
        }
      }
    }
    NSWindow* panel = ns_window_for_widget(bar_);
    if (!panel || !panel.visible || !board.visible) return;
    if (panel.level != board.level) panel.level = board.level;
    // orderedWindows excludes utility panels. Use this application's window numbers.
    NSArray* order = [NSWindow windowNumbersWithOptions:0];
    if ([order indexOfObject:@(panel.windowNumber)] < [order indexOfObject:@(board.windowNumber)])
      [panel orderWindow:NSWindowBelow relativeTo:board.windowNumber];
  }
  QWidget* dealer_;
  QPointer<QWidget> bar_;
  NSInteger level_{};
  bool pending_{};
};

void studio_dialog_title(QWidget* dialog) {
  install_title_language_button(dialog);
  if (platform_is_cocoa() && dialog->objectName() == "studioDealer") new DealerWindowOrder(dialog);
}

void keep_dialog_above_parent_window(QDialog& dialog) {
  if (!platform_is_cocoa() || dialog.property(kDialogAnchorInstalledProperty).toBool()) {
    return;
  }
  dialog.installEventFilter(new MacDialogChildWindowAnchor(dialog));
  dialog.setProperty(kDialogAnchorInstalledProperty, true);
}

void move_pointer_to_global_position(QPoint global_position) {
  if (!platform_is_cocoa()) {
    QCursor::setPos(global_position);
    return;
  }
  // Qt's cocoa QCursor::setPos posts a CGEvent, which raises the Accessibility
  // ("control this computer") prompt. A warp needs no permission. Qt global
  // coordinates and Quartz display coordinates share the top-left origin.
  CGWarpMouseCursorPosition(CGPointMake(global_position.x(), global_position.y()));
  // A warp suppresses pointer movement for a moment unless re-associated.
  CGAssociateMouseAndMouseCursorPosition(true);
}

}  // namespace patchy::ui
