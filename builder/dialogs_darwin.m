#import <AppKit/AppKit.h>
#include <stdlib.h>
#include <string.h>

static void prepareApp(void) {
    static BOOL ready = NO;
    if (!ready) {
        NSApplication *app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        [app finishLaunching];
        ready = YES;
    }
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 140000
    if (@available(macOS 14.0, *)) [NSApp activate];
    else
#endif
        [NSApp activateIgnoringOtherApps:YES];
}

char *tourChoose(int mode, const char *label) {
    @autoreleasepool {
        prepareApp();
        NSSavePanel *panel;
        if (mode == 1) {
            panel = [NSSavePanel savePanel];
            panel.nameFieldStringValue = [NSString stringWithUTF8String:label];
            panel.message = @"Choose a new .gba file. Existing files are kept.";
            panel.canCreateDirectories = YES;
            [panel setExtensionHidden:NO];
            panel.prompt = @"Build ROM";
        } else {
            NSOpenPanel *open = [NSOpenPanel openPanel];
            open.canChooseDirectories = NO;
            open.canChooseFiles = YES;
            open.allowsMultipleSelection = NO;
            open.message = [NSString stringWithUTF8String:label];
            open.prompt = @"Continue";
            panel = open;
        }
        panel.title = @"Initial D GBA Tour 0.8.0 • ROM Builder";
        if ([panel runModal] != NSModalResponseOK) return NULL;
        const char *path = panel.URL.fileSystemRepresentation;
        return strdup(path ? path : "");
    }
}

void tourNotice(const char *text, int failed) {
    @autoreleasepool {
        prepareApp();
        NSAlert *a = [[[NSAlert alloc] init] autorelease];
        a.alertStyle = failed ? NSAlertStyleCritical : NSAlertStyleInformational;
        a.messageText = failed ? @"Could not build the ROM" : @"ROM created and verified";
        a.informativeText = [NSString stringWithUTF8String:text] ?: @"Invalid file path.";
        [a addButtonWithTitle:@"OK"];
        [a runModal];
    }
}
