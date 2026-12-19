#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
/* (main thread, all the time) the game's picture as big as fits in its window at 16:9, black around it, and drawn at
   exactly w x h pixels whatever its size on the Mac */
void thor_view_fit(void *view, void *layer, int w, int h) {
    NSView *v = (__bridge NSView *)view, *s = v.superview;
    CAMetalLayer *l = (__bridge CAMetalLayer *)layer;
    if (!s || s.bounds.size.width < 16 || s.bounds.size.height < 9) return;
    CGFloat sw = s.bounds.size.width, sh = s.bounds.size.height, fw = sw, fh = sw * h / w;
    if (fh > sh) { fh = sh; fw = sh * w / h; }
    NSRect f = NSMakeRect((sw - fw) / 2, (sh - fh) / 2, fw, fh);
    if (NSEqualRects(v.frame, f) && l.drawableSize.width == w && l.drawableSize.height == h) return;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    v.autoresizingMask = NSViewNotSizable;
    v.window.backgroundColor = NSColor.blackColor;
    v.frame = f;
    l.contentsScale = (CGFloat)w / fw;
    l.drawableSize = CGSizeMake(w, h);
    [CATransaction commit];
}
