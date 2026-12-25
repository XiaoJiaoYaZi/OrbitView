#import <TargetConditionals.h>
#if TARGET_OS_IOS
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif
#include "globe.h"
#include <QPointer>
#include <QQuickWindow>

// The QML item owns layout, including safe-area insets and compact presentations.
// Keep Qt Quick rendering normally if either the SDK or the OS predates glass.
#if (TARGET_OS_IOS && __IPHONE_OS_VERSION_MAX_ALLOWED >= 260000) ||                                               \
    (TARGET_OS_OSX && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000)
@interface OrbitViewModeTarget : NSObject {
  @public
    QPointer<Globe> globe;
}
- (void)chooseMode:(id)sender;
@end

@implementation OrbitViewModeTarget
- (void)chooseMode:(id)sender {
#if TARGET_OS_IOS
    NSInteger segment = [(UISegmentedControl *)sender selectedSegmentIndex];
#else
    NSInteger segment = [(NSSegmentedControl *)sender selectedSegment];
#endif
    if (globe && segment >= 0)
        globe->flyView(segment == 0);
}
@end

void installAppleGlass(QQuickWindow *window, Globe *globe) {
    auto host = window->findChild<QQuickItem *>("viewModes");
    if (!host || !globe)
        return;
    if (@available(iOS 26.0, macOS 26.0, *)) {
        auto target = [OrbitViewModeTarget new];
        target->globe = globe;
        auto labels = @[ @"天体总览", @"卫星近景" ];
#if TARGET_OS_IOS
        auto root = (__bridge UIView *)reinterpret_cast<void *>(window->winId());
        auto glass =
            [[UIVisualEffectView alloc] initWithEffect:[UIGlassEffect effectWithStyle:UIGlassEffectStyleRegular]];
        glass.layer.cornerRadius = host->height() / 2;
        glass.clipsToBounds = YES;
        auto control = [[UISegmentedControl alloc] initWithItems:labels];
        [control addTarget:target action:@selector(chooseMode:) forControlEvents:UIControlEventValueChanged];
        [glass.contentView addSubview:control];
#else
        auto root = (__bridge NSView *)reinterpret_cast<void *>(window->winId());
        auto glass = [[NSGlassEffectView alloc] initWithFrame:NSZeroRect];
        glass.cornerRadius = host->height() / 2;
        auto control = [NSSegmentedControl segmentedControlWithLabels:labels
                                                         trackingMode:NSSegmentSwitchTrackingSelectOne
                                                               target:target
                                                               action:@selector(chooseMode:)];
        control.controlSize = NSControlSizeLarge;
        glass.contentView = [[NSView alloc] initWithFrame:NSZeroRect];
        [glass.contentView addSubview:control];
#endif
        if (!root || !glass || !control)
            return;
        [root addSubview:glass];
        // Platform targets are weak. Retain the action receiver for the lifetime of the host.
        QObject::connect(host, &QObject::destroyed, [glass, target] {
            target->globe.clear();
            [glass removeFromSuperview];
        });
        auto syncSelection = [globe, control] {
#if TARGET_OS_IOS
            control.selectedSegmentIndex = globe->overview() ? 0 : 1;
#else
            control.selectedSegment = globe->overview() ? 0 : 1;
#endif
        };
        QObject::connect(globe, &Globe::viewZoomChanged, host, syncSelection);
        auto layout = [host, glass, control] {
            glass.hidden = !host->isVisible();
            if (glass.hidden)
                return;
            const auto p = host->mapToScene({});
            auto frame = CGRectMake(p.x(), p.y(), host->width(), host->height());
#if !TARGET_OS_IOS
            if (![glass.superview isFlipped])
                frame.origin.y = CGRectGetHeight(glass.superview.bounds) - CGRectGetMaxY(frame);
#endif
            if (CGRectEqualToRect(glass.frame, frame))
                return;
            glass.frame = frame;
#if TARGET_OS_IOS
            control.frame = CGRectInset(glass.bounds, 4, 4);
#else
            glass.contentView.frame = glass.bounds;
            [control sizeToFit];
            const auto inset = (host->height() - CGRectGetHeight(control.frame)) / 2;
            control.frame = CGRectInset(glass.bounds, 6, inset);
#endif
        };
        QObject::connect(window, &QQuickWindow::afterAnimating, host, layout);
        syncSelection();
        layout();
        host->setProperty("nativeGlass", true);
    }
}
#else
void installAppleGlass(QQuickWindow *, Globe *) {}
#endif
