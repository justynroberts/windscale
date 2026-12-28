// MIT License - Copyright (c) fintonlabs.com
// The system's "Reduce motion" setting. The window then leaves out the moving step marker.
#import <AppKit/AppKit.h>
bool systemReducesMotion();
bool systemReducesMotion() { return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion]; }
