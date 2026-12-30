#import "LDAppDelegate.h"

#import "LDDocument.h"
#import "LDDocumentWindowController.h"
#import "LDLanguage.h"
#import "LDTiming.h"

#include "leandoc-version.h"
#include "core/FirstRun.h"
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

@interface LDAppDelegate () <NSURLSessionDataDelegate> {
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
    // Test mode (core/UpdateCheck.h): the update values come from and go to
    // the user's defaults, a test suite (--update-check-store), or nowhere.
    BOOL _updateTestHook;
    NSString *_updateStoreName;
    leandoc::update::LaunchRules _updateRules;
    // The preferences domain the update values live in: the app's own, the
    // test suite, or nil (memory).
    NSString *_updateDomain;
    // Bumped each time the user turns the check off; an answer to a request
    // started before is dropped, even if the check is on again.
    std::uint64_t _updateGeneration;
    std::uint64_t _updateRequestGeneration;
    // The first run (core/FirstRun.h): recorded once in the app's
    // preferences or, in test mode, only in --first-run-store's suite.
    NSString *_firstRunStoreName;
    NSString *_firstRunDomain;
    // The record is read after the first page, once a launch.
    BOOL _firstRunHandled;
    BOOL _updateEnabled;
    std::int64_t _updateLastCheck;
    NSString *_updateDismissed;
    // The answer so far; touched only on the session's delegate queue.
    NSMutableData *_updateBody;
}
@end

@implementation LDAppDelegate

- (instancetype)init {
    self = [super init];
    if (self != nil) {
        _exitAfterRenderMs = -1;
        _updateDismissed = @"";
        [self parseCommandLine];
        [self loadUpdateValues];
    }
    return self;
}

- (BOOL)smokeTesting {
    return _smokeTesting;
}

- (BOOL)testRun {
    return _smokeTesting || LDTimingEnabled() || _exitAfterRenderMs >= 0 || _updateTestHook;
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
        // Any test hook, even one whose value cannot be read, puts the launch
        // in test mode (core/UpdateCheck.h).
        if (!pathsOnly && leandoc::update::IsTestHookArgument(argument.UTF8String ?: "")) {
            _updateTestHook = YES;
        }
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
        if (!pathsOnly && [argument hasPrefix:@"--first-run-"]) {
            const std::string text = argument.UTF8String != nullptr ? argument.UTF8String : "";
            NSString *ownIdentifier = NSBundle.mainBundle.bundleIdentifier ?: @"";
            if (const auto store = leandoc::first_run::ParseTestStoreFlag(
                    text, leandoc::update::TestStoreKind::Name, ownIdentifier.UTF8String ?: "")) {
                _firstRunStoreName = @(store->c_str());
            }
            continue;
        }
        if (!pathsOnly && [argument hasPrefix:@"--update-check-"]) {
            const std::string text = argument.UTF8String != nullptr ? argument.UTF8String : "";
            NSString *ownIdentifier = NSBundle.mainBundle.bundleIdentifier ?: @"";
            if (const auto endpoint = leandoc::update::ParseTestUrlFlag(text)) {
                _updateEndpoint = endpoint;
            } else if (const auto now = leandoc::update::ParseTestNowFlag(text)) {
                _updateNow = now;
            } else if (const auto store = leandoc::update::ParseTestStoreFlag(
                           text, leandoc::update::TestStoreKind::Name, ownIdentifier.UTF8String ?: "")) {
                _updateStoreName = @(store->c_str());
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

// Test mode is a smoke test or any test hook; then the update values never
// come from or go to the user's own preferences.
- (void)loadUpdateValues {
    const bool testHook = LDTimingEnabled() || _exitAfterRenderMs >= 0 || _updateTestHook;
    _updateRules = leandoc::update::RulesForLaunch(_smokeTesting, testHook, _updateEndpoint.has_value(),
                                                   _updateStoreName != nil);
    switch (_updateRules.values) {
        case leandoc::update::UpdateValues::UserSettings:
            _updateDomain = NSBundle.mainBundle.bundleIdentifier;
            break;
        case leandoc::update::UpdateValues::TestStore:
            _updateDomain = _updateStoreName;
            break;
        case leandoc::update::UpdateValues::Memory:
            _updateDomain = nil;
            break;
    }
    [self reloadUpdateValues];
    _firstRunDomain = _smokeTesting ? nil
                    : _updateRules.values == leandoc::update::UpdateValues::UserSettings
                        ? NSBundle.mainBundle.bundleIdentifier
                        : _firstRunStoreName;
}

// The values are read from the domain's stored preferences only, through
// CFPreferences, so a launch argument such as -LeanDocUpdateCheck YES (which
// NSUserDefaults would read) cannot turn the check on.
- (nullable id)storedUpdateValue:(NSString *)key {
    if (_updateDomain == nil) {
        return nil;
    }
    return CFBridgingRelease(
        CFPreferencesCopyAppValue((__bridge CFStringRef)key, (__bridge CFStringRef)_updateDomain));
}

- (void)reloadUpdateValues {
    if (_updateDomain == nil) {
        return;
    }
    id enabled = [self storedUpdateValue:LDUpdateCheckKey];
    _updateEnabled = [enabled isKindOfClass:NSNumber.class] && [enabled boolValue];
    id last = [self storedUpdateValue:LDUpdateCheckLastKey];
    _updateLastCheck = [last isKindOfClass:NSNumber.class] ? [last longLongValue] : 0;
    id dismissed = [self storedUpdateValue:LDUpdateDismissedKey];
    _updateDismissed = [dismissed isKindOfClass:NSString.class] &&
                               leandoc::update::ParseVersion([dismissed UTF8String] ?: "")
                           ? dismissed
                           : @"";
}

// Reads the saved values again and, when the setting differs from what the
// pages show, tells every window, so the box always shows what the next
// launch will do.
- (void)refreshUpdateValues {
    const BOOL shown = _updateEnabled;
    [self reloadUpdateValues];
    if (shown && !_updateEnabled) {
        _updateFound = nil;
        ++_updateGeneration;
    }
    if (shown != _updateEnabled) {
        [self sendHostToEveryWindow];
    }
}

- (void)sendHostToEveryWindow {
    for (NSWindow *window in NSApp.windows) {
        id controller = window.windowController;
        if ([controller isKindOfClass:LDDocumentWindowController.class]) {
            [controller sendHost];
        }
    }
}

// Writes one value alone, so a newer value another process wrote is never
// overwritten with this process's older copy. NO when it was not saved.
- (BOOL)writeUpdateValue:(id)value forKey:(NSString *)key {
    if (_updateDomain == nil) {
        return YES;
    }
    CFPreferencesSetAppValue((__bridge CFStringRef)key, (__bridge CFPropertyListRef)value,
                             (__bridge CFStringRef)_updateDomain);
    return CFPreferencesAppSynchronize((__bridge CFStringRef)_updateDomain) &&
           [[self storedUpdateValue:key] isEqual:value];
}

- (BOOL)updateCheckEnabled {
    return _updateEnabled;
}

- (void)setUpdateCheckEnabled:(BOOL)enabled {
    _updateEnabled = enabled;
    if (!enabled) {
        // Turned off: nothing found earlier is kept or shown, and an answer
        // still on its way is dropped.
        _updateFound = nil;
        ++_updateGeneration;
    }
    [self writeUpdateValue:@(enabled) forKey:LDUpdateCheckKey];
    // Every window shows the saved choice: one that could not be written
    // does not stay shown.
    const BOOL requested = _updateEnabled;
    [self reloadUpdateValues];
    if (requested && !_updateEnabled) {
        _updateFound = nil;
        ++_updateGeneration;
    }
    [self sendHostToEveryWindow];
    [self maybeCheckForUpdate];
}

- (void)pageShownBy:(LDDocumentWindowController *)controller {
    _firstPageShown = YES;
    [self maybeShowFirstRunIn:controller];
    [self maybeCheckForUpdate];
}

// Once a launch, after its first page. macOS has no default app part:
// there is no simple, safe page to send the user to, and LeanDoc never
// changes a default itself.
- (void)maybeShowFirstRunIn:(LDDocumentWindowController *)controller {
    if (_firstRunHandled) {
        return;
    }
    _firstRunHandled = YES;
    leandoc::first_run::Situation situation;
    situation.smokeTest = _smokeTesting;
    situation.testMode = _updateRules.values != leandoc::update::UpdateValues::UserSettings;
    situation.testStore = _firstRunStoreName != nil;
    // Read again just before deciding: another process may have recorded
    // the first run since this one started.
    situation.decided = [self storedFirstRunShown];
    situation.updateCheckAvailable = true;
    situation.updateCheckOn = _updateEnabled;
    const leandoc::first_run::Offer offer = leandoc::first_run::Decide(situation);
    if (!offer.decide) {
        return;
    }
    // The panel appears only when its record was saved; one that could not
    // be saved would bring it back on every launch.
    if (![self saveFirstRun] || !offer.show) {
        return;
    }
    [controller sendFirstRunWithUpdateCheck:offer.updateCheck defaultApp:offer.defaultApp];
    LDTraceTiming(@"first-run-shown", nil);
}

// The record lives in the app's preferences or, in test mode, only in
// --first-run-store's suite; a smoke test has none. Stored values only,
// through CFPreferences, so a launch argument cannot stand in for it.
- (BOOL)storedFirstRunShown {
    if (_firstRunDomain == nil) {
        return NO;
    }
    id shown = CFBridgingRelease(
        CFPreferencesCopyAppValue(CFSTR("LeanDocFirstRunShown"), (__bridge CFStringRef)_firstRunDomain));
    return [shown isKindOfClass:NSNumber.class] && [shown boolValue];
}

// The record is written alone. NO when it was not saved.
- (BOOL)saveFirstRun {
    if (_firstRunDomain == nil) {
        return NO;
    }
    CFPreferencesSetAppValue(CFSTR("LeanDocFirstRunShown"), kCFBooleanTrue, (__bridge CFStringRef)_firstRunDomain);
    return CFPreferencesAppSynchronize((__bridge CFStringRef)_firstRunDomain) && [self storedFirstRunShown];
}

- (nullable NSString *)pendingUpdateVersion {
    const auto found = _updateFound != nil ? leandoc::update::ParseVersion(_updateFound.UTF8String ?: "")
                                           : std::nullopt;
    const std::string dismissed = _updateDismissed.UTF8String ?: "";
    return leandoc::update::ShowsNotice(_updateEnabled, found, dismissed) ? _updateFound : nil;
}

// At most one request a day, and only when the user turned the check on,
// after the first page is shown, never in a smoke test, and with another
// test hook only against a test address. The time is saved before the
// request starts, so a failed or slow check still counts. NSURLSession runs
// it off the main thread: an ephemeral session with no cookies, no cache,
// and no redirect followed, a fixed User-Agent and Accept header, and
// nothing else. Reading stops once the answer passes kMaximumResponseBytes.
- (void)maybeCheckForUpdate {
    if (!_updateRules.mayCheck || !_updateEnabled || !_firstPageShown || _updateStarted) {
        return;
    }
    // Another process may have checked, or turned the check off, meanwhile.
    [self refreshUpdateValues];
    if (!_updateEnabled) {
        return;
    }
    const std::int64_t now = _updateNow ? *_updateNow : static_cast<std::int64_t>(std::time(nullptr));
    if (!leandoc::update::CheckIsDue(now, _updateLastCheck)) {
        return;
    }
    // The time is saved before the request; if it does not stick, there is
    // no request, or every launch would make one.
    const std::int64_t previous = _updateLastCheck;
    _updateLastCheck = now;
    if (![self writeUpdateValue:@(static_cast<long long>(now)) forKey:LDUpdateCheckLastKey]) {
        _updateLastCheck = previous;
        return;
    }
    _updateStarted = YES;
    _updateRequestGeneration = _updateGeneration;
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
    // NSURLSession would otherwise add the user's preferred languages.
    [request setValue:@"en" forHTTPHeaderField:@"Accept-Language"];
    request.HTTPShouldHandleCookies = NO;
    NSURLSessionDataTask *task = [session dataTaskWithRequest:request];
    [task resume];
    [session finishTasksAndInvalidate];
}

// Only a 200 answer that says it is no larger than the limit is read.
- (void)URLSession:(NSURLSession *)session
              dataTask:(NSURLSessionDataTask *)dataTask
    didReceiveResponse:(NSURLResponse *)response
     completionHandler:(void (^)(NSURLSessionResponseDisposition))completionHandler {
    (void)session;
    (void)dataTask;
    const long long limit = static_cast<long long>(leandoc::update::kMaximumResponseBytes);
    if (![response isKindOfClass:NSHTTPURLResponse.class] ||
        ((NSHTTPURLResponse *)response).statusCode != 200 || response.expectedContentLength > limit) {
        _updateBody = nil;
        completionHandler(NSURLSessionResponseCancel);
        return;
    }
    _updateBody = [NSMutableData data];
    completionHandler(NSURLSessionResponseAllow);
}

// Reading stops, and the answer is dropped, once it passes the limit.
- (void)URLSession:(NSURLSession *)session dataTask:(NSURLSessionDataTask *)dataTask didReceiveData:(NSData *)data {
    (void)session;
    if (_updateBody == nil) {
        return;
    }
    if (_updateBody.length + data.length > leandoc::update::kMaximumResponseBytes) {
        _updateBody = nil;
        [dataTask cancel];
        return;
    }
    [_updateBody appendData:data];
}

- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task didCompleteWithError:(NSError *)error {
    (void)session;
    (void)task;
    NSData *body = error == nil && _updateBody != nil ? [_updateBody copy] : nil;
    _updateBody = nil;
    __weak LDAppDelegate *weakSelf = self;
    dispatch_async(dispatch_get_main_queue(), ^{
      [weakSelf finishUpdateCheck:body];
    });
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
    // A check the user turned off while it was in flight keeps nothing, even
    // if it is on again now.
    if (!found || !_updateEnabled || _updateRequestGeneration != _updateGeneration) {
        return;
    }
    _updateFound = @(leandoc::update::VersionString(*found).c_str());
    // A version dismissed, or the check turned off, in another process
    // meanwhile is not shown.
    [self refreshUpdateValues];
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
    _updateDismissed = _updateFound;
    [self writeUpdateValue:_updateDismissed forKey:LDUpdateDismissedKey];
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
