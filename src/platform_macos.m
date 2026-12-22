#import <AppKit/AppKit.h>

// Sets the Dock icon for runs outside the .app bundle (raylib's SetWindowIcon is
// a no-op on macOS). Bundled launches get their icon from Info.plist instead.
void blockfallSetDockIcon(const char* path) {
    @autoreleasepool {
        NSString* nsPath = [NSString stringWithUTF8String:path];
        if (nsPath == nil) {
            return;
        }
        NSImage* image = [[NSImage alloc] initWithContentsOfFile:nsPath];
        if (image != nil) {
            [NSApp setApplicationIconImage:image];
        }
    }
}
