#import "LDAppDelegate.h"

#import "LDDocument.h"
#import "LDDocumentWindowController.h"
#import "LDLanguage.h"
#import "LDTiming.h"

#include "leandoc-version.h"
#include "core/UpdateCheck.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <optional>
#include <string>

namespace {

NSMenuItem *MenuItem(NSString *title, SEL action, NSString *keyEquivalent, id target) {
    NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:title
                                                 action:action
                                          keyEquivalent:keyEquivalent];
    item.target = target;
    return item;
}

NSString *const LDUpdateCheckKey = @"LeanDocUpdateCheck";
NSString *const LDUpdateCheckLastKey = @"LeanDocUpdateCheckLast";
NSString *const LDUpdateDismissedKey = @"LeanDocUpdateDismissed";

}  // namespace

@interface LDAppDelegate () <NSURLSessionTaskDelegate> {
    BOOL _smokeTesting;
    NSString *_smokePath;
    NSArray<NSString *> *_commandLinePaths;
    long _exitAfterRenderMs;
    BOOL _renderSeen;
    // Update check state for this session.
    std::optional<leandoc::update::LocalEndpoint> _updateEndpoint;
    std::optional<std::int64_t> _updateNow;
    BOOL _firstPageShown;
    BOOL _updateStarted;
    NSString *_updateFound;
}
@end

@implementation LDAppDelegate

- (instancetype)init {
    self = [super init];
    if (self != nil) {
        _exitAfterRenderMs = -1;
        [self parseCommandLine];
    }
    return self;
}

- (BOOL)smokeTesting {
    return _smokeTesting;
}

- (long)exitAfterRenderMs {
    return _exitAfterRenderMs;
}

- (void)parseCommandLine {
    NSArray<NSString *> *arguments = NSProcessInfo.processInfo.arguments;
    NSMutableArray<NSString *> *paths = [NSMutableArray array];
    BOOL pathsOnly = NO;
    for (NSUInteger index = 1; index < arguments.count; ++index) {
        NSString *argument = arguments[index];
        if (!pathsOnly && [argument isEqualToString:@"--smoke-test"] &&
            index + 1 < arguments.count) {
            _smokeTesting = YES;
            _smokePath = arguments[++index];
            continue;
        }
        if (!pathsOnly && [argument isEqualToString:@"--"]) {
            pathsOnly = YES;
            continue;
        }
        if (!pathsOnly && [argument hasPrefix:@"--exit-after-render="]) {
            _exitAfterRenderMs = LDParseExitAfterRender(argument);
            continue;
        }
        if (!pathsOnly && [argument hasPrefix:@"--update-check-"]) {
            const std::string text = argument.UTF8String != nullptr ? argument.UTF8String : "";
            if (const auto endpoint = leandoc::update::ParseTestUrlFlag(text)) {
                _updateEndpoint = endpoint;
            } else if (const auto now = leandoc::update::ParseTestNowFlag(text)) {
                _updateNow = now;
            }
            continue;
        }
        if (!pathsOnly && [argument hasPrefix:@"-"]) {
            // --trace-timing, and AppKit's own -Key value pairs, which
            // NSUserDefaults reads itself.
            if (![argument hasPrefix:@"--"] && index + 1 < arguments.count) {
                ++index;
            }
            continue;
        }
        [paths addObject:argument];
    }
    _commandLinePaths = [paths copy];
}

// Built again when the reader picks another language, so the menus follow it.
- (void)installMainMenu {
    using namespace leandoc::interface_text;
    NSMenu *mainMenu = [[NSMenu alloc] initWithTitle:@""];

    NSMenuItem *applicationRoot = [[NSMenuItem alloc] initWithTitle:@"LeanDoc"
                                                            action:nil
                                                     keyEquivalent:@""];
    NSMenu *applicationMenu = [[NSMenu alloc] initWithTitle:@"LeanDoc"];
    [applicationMenu addItem:MenuItem(LDText(kMenuAbout),
                                      @selector(orderFrontStandardAboutPanel:), @"", NSApp)];
    [applicationMenu addItem:NSMenuItem.separatorItem];
    NSMenuItem *services = [[NSMenuItem alloc] initWithTitle:LDText(kMenuServices)
                                                     action:nil
                                              keyEquivalent:@""];
    services.submenu = [[NSMenu alloc] initWithTitle:LDText(kMenuServices)];
    NSApp.servicesMenu = services.submenu;
    [applicationMenu addItem:services];
    [applicationMenu addItem:NSMenuItem.separatorItem];
    [applicationMenu addItem:MenuItem(LDText(kMenuHide), @selector(hide:), @"h", NSApp)];
    NSMenuItem *hideOthers =
        MenuItem(LDText(kMenuHideOthers), @selector(hideOtherApplications:), @"h", NSApp);
    hideOthers.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption;
    [applicationMenu addItem:hideOthers];
    [applicationMenu addItem:MenuItem(LDText(kMenuShowAll), @selector(unhideAllApplications:), @"", NSApp)];
    [applicationMenu addItem:NSMenuItem.separatorItem];
    [applicationMenu addItem:MenuItem(LDText(kMenuQuit), @selector(terminate:), @"q", NSApp)];
    applicationRoot.submenu = applicationMenu;
    [mainMenu addItem:applicationRoot];

    // The reader handles its own shortcuts (find, zoom, theme, view, editor)
    // with Command on macOS, so the menus only add what AppKit must own.
    NSMenuItem *fileRoot = [[NSMenuItem alloc] initWithTitle:LDText(kMenuFile)
                                                     action:nil
                                              keyEquivalent:@""];
    NSMenu *fileMenu = [[NSMenu alloc] initWithTitle:LDText(kMenuFile)];
    [fileMenu addItem:MenuItem(LDText(kMenuOpen), @selector(openDocument:), @"o",
                               NSDocumentController.sharedDocumentController)];
    [fileMenu addItem:NSMenuItem.separatorItem];
    [fileMenu addItem:MenuItem(LDText(kMenuClose), @selector(performClose:), @"w", nil)];
    fileRoot.submenu = fileMenu;
    [mainMenu addItem:fileRoot];

    NSMenuItem *editRoot = [[NSMenuItem alloc] initWithTitle:LDText(kMenuEdit)
                                                     action:nil
                                              keyEquivalent:@""];
    NSMenu *editMenu = [[NSMenu alloc] initWithTitle:LDText(kMenuEdit)];
    [editMenu addItem:MenuItem(LDText(kMenuCopy), @selector(copy:), @"c", nil)];
    [editMenu addItem:MenuItem(LDText(kMenuSelectAll), @selector(selectAll:), @"a", nil)];
    editRoot.submenu = editMenu;
    [mainMenu addItem:editRoot];

    NSMenuItem *windowRoot = [[NSMenuItem alloc] initWithTitle:LDText(kMenuWindow)
                                                       action:nil
                                                keyEquivalent:@""];
    NSMenu *windowMenu = [[NSMenu alloc] initWithTitle:LDText(kMenuWindow)];
    [windowMenu addItem:MenuItem(LDText(kMenuMinimize), @selector(performMiniaturize:), @"m", nil)];
    [windowMenu addItem:MenuItem(LDText(kMenuZoom), @selector(performZoom:), @"", nil)];
    [windowMenu addItem:NSMenuItem.separatorItem];
    [windowMenu addItem:MenuItem(LDText(kMenuBringAllToFront), @selector(arrangeInFront:), @"", NSApp)];
    windowRoot.submenu = windowMenu;
    NSApp.windowsMenu = windowMenu;
    [mainMenu addItem:windowRoot];

    NSApp.mainMenu = mainMenu;
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    (void)notification;
    if (_smokeTesting) {
        NSApp.activationPolicy = NSApplicationActivationPolicyAccessory;
        [self beginSmokeTest];
        return;
    }
    [NSApp activateIgnoringOtherApps:YES];

    if (_commandLinePaths.count > 0) {
        for (NSString *path in _commandLinePaths) {
            [self openURL:[NSURL fileURLWithPath:path]];
        }
        return;
    }
    dispatch_async(dispatch_get_main_queue(), ^{
      if (NSDocumentController.sharedDocumentController.documents.count == 0) {
          [self openWelcomeWindow];
      }
    });
}

- (void)application:(NSApplication *)application openURLs:(NSArray<NSURL *> *)URLs {
    (void)application;
    if (_smokeTesting) {
        return;
    }
    for (NSURL *URL in URLs) {
        [self openURL:URL];
    }
}

- (BOOL)applicationShouldHandleReopen:(NSApplication *)sender hasVisibleWindows:(BOOL)flag {
    (void)sender;
    if (!flag) {
        NSArray<NSDocument *> *documents = NSDocumentController.sharedDocumentController.documents;
        if (documents.count == 0) {
            [self openWelcomeWindow];
        } else {
            for (NSDocument *document in documents) {
                [document showWindows];
            }
        }
    }
    return YES;
}

- (BOOL)applicationShouldOpenUntitledFile:(NSApplication *)sender {
    (void)sender;
    return NO;
}

- (BOOL)applicationSupportsSecureRestorableState:(NSApplication *)app {
    (void)app;
    return YES;
}

- (void)openWelcomeWindow {
    LDDocument *document = [[LDDocument alloc] init];
    [NSDocumentController.sharedDocumentController addDocument:document];
    [document makeWindowControllers];
    [document showWindows];
}

- (void)closeWelcomeDocuments {
    for (NSDocument *document in [NSDocumentController.sharedDocumentController.documents copy]) {
        if ([document isKindOfClass:LDDocument.class] && ![(LDDocument *)document hasSourceFile]) {
            [document close];
        }
    }
}

- (void)openURL:(NSURL *)URL {
    [NSDocumentController.sharedDocumentController
        openDocumentWithContentsOfURL:URL
                              display:YES
                    completionHandler:^(NSDocument *document, BOOL wasOpen, NSError *error) {
                      (void)wasOpen;
                      if (error != nil || document == nil) {
                          if (error != nil) {
                              [NSApp presentError:error];
                          }
                          if (NSDocumentController.sharedDocumentController.documents.count == 0) {
                              [self openWelcomeWindow];
                          }
                          return;
                      }
                      [self closeWelcomeDocuments];
                    }];
}

#pragma mark - Update check

- (BOOL)updateCheckEnabled {
    return [NSUserDefaults.standardUserDefaults boolForKey:LDUpdateCheckKey];
}

- (void)setUpdateCheckEnabled:(BOOL)enabled {
    [NSUserDefaults.standardUserDefaults setBool:enabled forKey:LDUpdateCheckKey];
    // Every window shows the same choice.
    for (NSWindow *window in NSApp.windows) {
        id controller = window.windowController;
        if ([controller isKindOfClass:LDDocumentWindowController.class]) {
            [controller sendHost];
        }
    }
    [self maybeCheckForUpdate];
}

- (void)pageShown {
    _firstPageShown = YES;
    [self maybeCheckForUpdate];
}

- (nullable NSString *)pendingUpdateVersion {
    NSString *dismissed = [NSUserDefaults.standardUserDefaults stringForKey:LDUpdateDismissedKey];
    return _updateFound != nil && ![_updateFound isEqualToString:dismissed ?: @""] ? _updateFound : nil;
}

// At most one request a day, and only when the user turned the check on,
// after the first page is shown, never in a smoke test. The time is saved
// before the request starts, so a failed or slow check still counts.
// NSURLSession runs it off the main thread: an ephemeral session with no
// cookies, no cache, and no redirect followed, a fixed User-Agent and Accept
// header, and nothing else.
- (void)maybeCheckForUpdate {
    if (_smokeTesting || !self.updateCheckEnabled || !_firstPageShown || _updateStarted) {
        return;
    }
    const std::int64_t now = _updateNow ? *_updateNow : static_cast<std::int64_t>(std::time(nullptr));
    NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
    const std::int64_t last = [[defaults objectForKey:LDUpdateCheckLastKey] isKindOfClass:NSNumber.class]
                                  ? [[defaults objectForKey:LDUpdateCheckLastKey] longLongValue]
                                  : 0;
    if (!leandoc::update::CheckIsDue(now, last)) {
        return;
    }
    _updateStarted = YES;
    [defaults setObject:@(now) forKey:LDUpdateCheckLastKey];
    LDTraceTiming(@"update-check-started", nil);
    NSString *address = _updateEndpoint
                            ? [NSString stringWithFormat:@"http://127.0.0.1:%u%s", _updateEndpoint->port,
                                                         _updateEndpoint->path.c_str()]
                            : @(leandoc::update::kUrl);
    NSURL *URL = [NSURL URLWithString:address];
    if (URL == nil) {
        [self finishUpdateCheck:nil];
        return;
    }
    NSURLSessionConfiguration *configuration = NSURLSessionConfiguration.ephemeralSessionConfiguration;
    configuration.HTTPCookieAcceptPolicy = NSHTTPCookieAcceptPolicyNever;
    configuration.HTTPShouldSetCookies = NO;
    configuration.HTTPCookieStorage = nil;
    configuration.URLCache = nil;
    configuration.requestCachePolicy = NSURLRequestReloadIgnoringLocalCacheData;
    configuration.timeoutIntervalForRequest = leandoc::update::kTimeoutSeconds;
    configuration.timeoutIntervalForResource = leandoc::update::kTimeoutSeconds;
    NSURLSession *session = [NSURLSession sessionWithConfiguration:configuration
                                                          delegate:self
                                                     delegateQueue:nil];
    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:URL];
    [request setValue:@(leandoc::update::kUserAgent) forHTTPHeaderField:@"User-Agent"];
    [request setValue:@(leandoc::update::kAccept) forHTTPHeaderField:@"Accept"];
    request.HTTPShouldHandleCookies = NO;
    __weak LDAppDelegate *weakSelf = self;
    NSURLSessionDataTask *task = [session
        dataTaskWithRequest:request
          completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
            NSData *body = nil;
            if (error == nil && [response isKindOfClass:NSHTTPURLResponse.class] &&
                ((NSHTTPURLResponse *)response).statusCode == 200 &&
                data.length <= leandoc::update::kMaximumResponseBytes) {
                body = data;
            }
            dispatch_async(dispatch_get_main_queue(), ^{
              [weakSelf finishUpdateCheck:body];
            });
          }];
    [task resume];
    [session finishTasksAndInvalidate];
}

// One request, never a second: a redirect is not followed.
- (void)URLSession:(NSURLSession *)session
                          task:(NSURLSessionTask *)task
    willPerformHTTPRedirection:(NSHTTPURLResponse *)response
                    newRequest:(NSURLRequest *)request
             completionHandler:(void (^)(NSURLRequest *_Nullable))completionHandler {
    (void)session;
    (void)task;
    (void)response;
    (void)request;
    completionHandler(nil);
}

// Offline, rate limited, an error status, or JSON that is not a newer
// release: nothing is shown.
- (void)finishUpdateCheck:(nullable NSData *)body {
    const auto current = leandoc::update::ParseVersion(LEANDOC_VERSION_STRING);
    std::optional<leandoc::update::Version> found;
    if (body != nil && current) {
        const std::string text(static_cast<const char *>(body.bytes), body.length);
        found = leandoc::update::NewerRelease(text, *current);
    }
    LDTraceTiming(@"update-check-finished",
                  [NSString stringWithFormat:@"found=%s",
                                             found ? leandoc::update::VersionString(*found).c_str() : "none"]);
    if (!found) {
        return;
    }
    _updateFound = @(leandoc::update::VersionString(*found).c_str());
    for (NSWindow *window in NSApp.windows) {
        id controller = window.windowController;
        if ([controller isKindOfClass:LDDocumentWindowController.class]) {
            [controller sendUpdate];
        }
    }
}

// The release page is built from the version this session found; the page
// only names it.
- (void)openReleaseForVersion:(NSString *)version {
    const auto asked = leandoc::update::ParseVersion(version.UTF8String != nullptr ? version.UTF8String : "");
    if (_updateFound == nil || !asked ||
        ![_updateFound isEqualToString:@(leandoc::update::VersionString(*asked).c_str())]) {
        return;
    }
    const auto parsed = leandoc::update::ParseVersion(_updateFound.UTF8String);
    NSURL *URL = parsed ? [NSURL URLWithString:@(leandoc::update::ReleaseUrl(*parsed).c_str())] : nil;
    if (URL != nil) {
        [NSWorkspace.sharedWorkspace openURL:URL];
    }
}

- (void)dismissUpdateVersion:(NSString *)version {
    const auto asked = leandoc::update::ParseVersion(version.UTF8String != nullptr ? version.UTF8String : "");
    if (_updateFound == nil || !asked ||
        ![_updateFound isEqualToString:@(leandoc::update::VersionString(*asked).c_str())]) {
        return;
    }
    [NSUserDefaults.standardUserDefaults setObject:_updateFound forKey:LDUpdateDismissedKey];
}

- (void)documentDidRender {
    if (_renderSeen) {
        return;
    }
    _renderSeen = YES;
    if (_exitAfterRenderMs < 0) {
        return;
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, _exitAfterRenderMs * NSEC_PER_MSEC),
                   dispatch_get_main_queue(), ^{
                     [NSApp terminate:nil];
                   });
}

- (void)beginSmokeTest {
    if (_smokePath.length == 0) {
        [self finishSmokeTest:NO detail:@"--smoke-test requires a document path"];
        return;
    }
    // The whole check, including a hung web process, must end within 20 s.
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 19 * NSEC_PER_SEC), dispatch_get_main_queue(),
                   ^{
                     [self finishSmokeTest:NO detail:@"timed out before the smoke check finished"];
                   });
    NSURL *URL = [NSURL fileURLWithPath:_smokePath];
    [NSDocumentController.sharedDocumentController
        openDocumentWithContentsOfURL:URL
                              display:YES
                    completionHandler:^(NSDocument *document, BOOL wasOpen, NSError *error) {
                      (void)wasOpen;
                      if (error != nil || document == nil) {
                          NSString *detail = error.localizedDescription;
                          [self finishSmokeTest:NO
                                         detail:detail != nil ? detail : @"document did not open"];
                          return;
                      }
                      LDDocumentWindowController *controller =
                          (LDDocumentWindowController *)document.windowControllers.firstObject;
                      if (![controller isKindOfClass:LDDocumentWindowController.class]) {
                          [self finishSmokeTest:NO detail:@"reader window was not created"];
                          return;
                      }
                      [controller runSmokeCheckWithCompletion:^(BOOL success, NSString *detail) {
                        [self finishSmokeTest:success detail:detail];
                      }];
                    }];
}

- (void)finishSmokeTest:(BOOL)success detail:(NSString *)detail {
    FILE *stream = success ? stdout : stderr;
    const char *text = detail.UTF8String;
    std::fprintf(stream, "LeanDoc macOS smoke: %s: %s\n", success ? "PASS" : "FAIL",
                 text != nullptr ? text : "unknown");
    std::fflush(stream);
    std::exit(success ? EXIT_SUCCESS : EXIT_FAILURE);
}

@end
