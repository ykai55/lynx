// Copyright 2026 The Lynx Authors. All rights reserved.
// Licensed under the Apache License Version 2.0 that can be found in the
// LICENSE file in the root directory of this source tree.

#import "clay/shell/platform/darwin/macos/framework/Source/ClayOverlayView.h"

#import "clay/shell/platform/darwin/macos/framework/Headers/ClayViewProvider.h"

@implementation ClayOverlayView {
  NSArray<NSValue*>* _opaqueRects;
}

- (instancetype)initWithFrame:(NSRect)frameRect {
  self = [super initWithFrame:frameRect];
  if (self) {
    _opaqueRects = @[];
    // Host overlay content in a transparent layer.
    self.wantsLayer = YES;
    self.layer.opaque = NO;

    self.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;

    self.layer.masksToBounds = NO;
  }
  return self;
}

- (BOOL)isOpaque {
  return NO;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)event {
  return YES;
}

- (void)updateOpaqueRects:(NSArray<NSValue*>*)rects {
  _opaqueRects = [rects copy];
}

- (NSRect)viewRectFromDevicePixelRect:(NSRect)rect contentsScale:(CGFloat)scale {
  if (scale <= 0.0) {
    scale = self.window ? self.window.backingScaleFactor : self.layer.contentsScale;
  }
  if (scale <= 0.0) {
    scale = 1.0;
  }

  NSRect view_rect = NSMakeRect(rect.origin.x / scale, rect.origin.y / scale,
                                rect.size.width / scale, rect.size.height / scale);
  view_rect.origin.y = self.bounds.size.height - NSMaxY(view_rect);
  return view_rect;
}

- (void)viewDidChangeBackingProperties {
  [super viewDidChangeBackingProperties];
  // Keep overlay content aligned with the current backing scale.
  CGFloat scale = self.window ? self.window.backingScaleFactor : 1.0;
  self.layer.contentsScale = scale;
}

- (NSView*)hitTest:(NSPoint)point {
  // Pass through events outside painted overlay regions.
  for (NSValue* val in _opaqueRects) {
    if (NSPointInRect(point, [val rectValue])) {
      return self;
    }
  }
  return nil;
}

#define FORWARD_EVENT_TO_DELEGATE_OR_SUPER(METHOD) \
  self.eventDelegate ? [self.eventDelegate METHOD:event] : [super METHOD:event]

- (void)mouseDown:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(mouseDown);
}

- (void)rightMouseDown:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(rightMouseDown);
}

- (void)otherMouseDown:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(otherMouseDown);
}

- (void)mouseUp:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(mouseUp);
}

- (void)rightMouseUp:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(rightMouseUp);
}

- (void)otherMouseUp:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(otherMouseUp);
}

- (void)mouseMoved:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(mouseMoved);
}

- (void)mouseDragged:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(mouseDragged);
}

- (void)rightMouseDragged:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(rightMouseDragged);
}

- (void)otherMouseDragged:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(otherMouseDragged);
}

- (void)mouseEntered:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(mouseEntered);
}

- (void)mouseExited:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(mouseExited);
}

- (void)scrollWheel:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(scrollWheel);
}

- (void)magnifyWithEvent:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(magnifyWithEvent);
}

- (void)rotateWithEvent:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(rotateWithEvent);
}

- (void)swipeWithEvent:(NSEvent*)event {
  FORWARD_EVENT_TO_DELEGATE_OR_SUPER(swipeWithEvent);
}

#undef FORWARD_EVENT_TO_DELEGATE_OR_SUPER

@end
