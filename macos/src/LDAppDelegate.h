#pragma once

#import <AppKit/AppKit.h>

NS_ASSUME_NONNULL_BEGIN

@class LDDocumentWindowController;

@interface LDAppDelegate : NSObject <NSApplicationDelegate>

@property(nonatomic, readonly) BOOL smokeTesting;
// A smoke test or any test hook: the user's own settings and places are
// neither read nor written.
@property(nonatomic, readonly) BOOL testRun;
// --exit-after-render=MS, or -1 when it was not given.
@property(nonatomic, readonly) long exitAfterRenderMs;

- (void)installMainMenu;
// Opens a file from the reader's recent list or the open panel, replacing an
// empty welcome window.
- (void)openURL:(NSURL *)URL;
// Called by a window when the reader reports its first rendered document.
- (void)documentDidRender;

// The optional update check (docs/update-check.md). Off unless the user
// turns it on; at most one request a day, after the first page is shown.
@property(nonatomic, readonly) BOOL updateCheckEnabled;
- (void)setUpdateCheckEnabled:(BOOL)enabled;
// Called by a window once it shows its first page (a document or the empty
// page). The first such window may show the first-run panel.
- (void)pageShownBy:(LDDocumentWindowController *)controller;
// The newer version this session found and the user has not dismissed.
- (nullable NSString *)pendingUpdateVersion;
- (void)openReleaseForVersion:(NSString *)version;
- (void)dismissUpdateVersion:(NSString *)version;

@end

NS_ASSUME_NONNULL_END
