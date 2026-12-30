#import "LDDocumentWindowController.h"

#import "LDAppDelegate.h"
#import "LDDocument.h"
#import "LDEditor.h"
#import "LDLanguage.h"
#import "LDSchemeHandler.h"
#import "LDTiming.h"

#import <WebKit/WebKit.h>

#include "leandoc-version.h"
#include "core/FirstRun.h"
#include "core/Links.h"
#include "core/ReaderSettings.h"
#include "core/WindowFrame.h"

#include <optional>
#include <string>
#include <vector>

namespace {

NSString *const LDThemeKey = @"LeanDocTheme";
NSString *const LDViewKey = @"LeanDocView";
NSString *const LDPageColorKey = @"LeanDocPageColor";
NSString *const LDReaderURLString = @"leandoc://app/reader.html";
constexpr NSUInteger kMaximumMessageLength = 65536;
// The defaults name of the saved document window frame (issue #76).
NSString *const LDWindowFrameName = @"LeanDocDocumentWindow";

NSString *ThemeString(leandoc::settings::Theme theme) {
    return @(leandoc::settings::ThemeName(theme));
}

leandoc::settings::Theme ThemeFromString(NSString *name) {
    return leandoc::settings::ParseTheme(name.UTF8String != nullptr ? name.UTF8String : "");
}

// One of system, light, dark, dim, or dusk; anything else saved reads as System.
NSString *CurrentTheme(void) {
    NSString *theme = [NSUserDefaults.standardUserDefaults stringForKey:LDThemeKey];
    return ThemeString(ThemeFromString(theme));
}

// paper or theme; anything else saved reads as paper.
NSString *CurrentPageColor(void) {
    NSString *saved = [NSUserDefaults.standardUserDefaults stringForKey:LDPageColorKey];
    return @(leandoc::settings::PageColorName(
        leandoc::settings::ParsePageColor(saved.UTF8String != nullptr ? saved.UTF8String : "")));
}

NSString *CurrentView(void) {
    NSString *view = [NSUserDefaults.standardUserDefaults stringForKey:LDViewKey];
    return [view isEqualToString:@"reading"] ? @"reading" : @"page";
}

BOOL IsAppURL(NSURL *URL) {
    return [URL.scheme.lowercaseString isEqualToString:@"leandoc"] &&
           [URL.host.lowercaseString isEqualToString:@"app"] && URL.port == nil;
}

BOOL ContainsNUL(NSString *value) {
    const unichar nul = 0;
    return [value rangeOfString:[NSString stringWithCharacters:&nul length:1]].location !=
           NSNotFound;
}

NSString *StringValue(NSDictionary *message, NSString *key) {
    id value = message[key];
    return [value isKindOfClass:NSString.class] ? value : nil;
}

// A non-negative whole number that fits in 32 bits, or nil.
NSNumber *UnsignedValue(NSDictionary *message, NSString *key) {
    id value = message[key];
    if (![value isKindOfClass:NSNumber.class]) {
        return nil;
    }
    const double number = [value doubleValue];
    if (number < 0 || number > 4294967295.0 ||
        number != static_cast<double>(static_cast<unsigned long long>(number))) {
        return nil;
    }
    return @(static_cast<unsigned long long>(number));
}

LDAppDelegate *Delegate(void) {
    id delegate = NSApp.delegate;
    return [delegate isKindOfClass:LDAppDelegate.class] ? delegate : nil;
}

// Smoke tests and test hooks neither read nor write the saved window frame,
// so a test run leaves the user's window where it was.
BOOL UsesSavedWindowFrame(void) {
    LDAppDelegate *delegate = Delegate();
    return !(delegate.smokeTesting || delegate.exitAfterRenderMs >= 0 || LDTimingEnabled());
}

leandoc::window_frame::Rect FrameRect(NSRect frame) {
    return {frame.origin.x, frame.origin.y, frame.size.width, frame.size.height};
}

// The visible frame of every display, the main display (the one with the
// menu bar) first.
std::vector<leandoc::window_frame::Rect> ScreenRects(void) {
    std::vector<leandoc::window_frame::Rect> rects;
    for (NSScreen *screen in NSScreen.screens) {
        rects.push_back(FrameRect(screen.visibleFrame));
    }
    return rects;
}

// The frontmost visible document window other than the given one.
NSWindow *FrontDocumentWindow(NSWindow *except) {
    for (NSWindow *window in NSApp.orderedWindows) {
        if (window != except && window.isVisible &&
            [window.windowController isKindOfClass:LDDocumentWindowController.class]) {
            return window;
        }
    }
    return nil;
}

}  // namespace

// WKUserContentController keeps its handler alive; this proxy keeps the
// window controller from being retained by its own web view.
@interface LDWeakScriptMessageHandler : NSObject <WKScriptMessageHandler>
@property(nonatomic, weak) id<WKScriptMessageHandler> delegate;
@end

@implementation LDWeakScriptMessageHandler
- (void)userContentController:(WKUserContentController *)userContentController
      didReceiveScriptMessage:(WKScriptMessage *)message {
    [self.delegate userContentController:userContentController didReceiveScriptMessage:message];
}
@end

// The page's context menu keeps only copy and text-editing items. WebKit's
// own items such as "Download Linked File", "Open Link", and "Open Image in
// New Window" would fetch what the document points to.
static BOOL LDIsAllowedMenuItem(NSMenuItem *item) {
    if (item.isSeparatorItem) {
        return YES;
    }
    if (item.hasSubmenu) {
        return NO;
    }
    static NSSet<NSString *> *allowedIdentifiers;
    static NSSet<NSString *> *allowedActions;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
      allowedIdentifiers = [NSSet setWithArray:@[
          @"WKMenuItemIdentifierCopy", @"WKMenuItemIdentifierCopyLink",
          @"WKMenuItemIdentifierPaste"
      ]];
      allowedActions = [NSSet setWithArray:@[
          @"cut:", @"copy:", @"paste:", @"pasteAsPlainText:", @"selectAll:", @"delete:"
      ]];
    });
    if (item.identifier != nil && [allowedIdentifiers containsObject:item.identifier]) {
        return YES;
    }
    return item.action != nullptr &&
           [allowedActions containsObject:NSStringFromSelector(item.action)];
}

@interface LDReaderWebView : WKWebView
@end

@implementation LDReaderWebView
- (void)willOpenMenu:(NSMenu *)menu withEvent:(NSEvent *)event {
    [super willOpenMenu:menu withEvent:event];
    for (NSMenuItem *item in [menu.itemArray copy]) {
        if (!LDIsAllowedMenuItem(item)) {
            [menu removeItem:item];
        }
    }
    // Drop separators left at either end or doubled up.
    BOOL previousSeparator = YES;
    for (NSMenuItem *item in [menu.itemArray copy]) {
        if (item.isSeparatorItem && previousSeparator) {
            [menu removeItem:item];
            continue;
        }
        previousSeparator = item.isSeparatorItem;
    }
    if (menu.itemArray.lastObject.isSeparatorItem) {
        [menu removeItem:menu.itemArray.lastObject];
    }
}
@end

@interface LDDocumentWindowController () <WKNavigationDelegate, WKUIDelegate,
                                          WKScriptMessageHandler> {
    WKWebView *_webView;
    LDSchemeHandler *_schemeHandler;
    LDWeakScriptMessageHandler *_messageProxy;
    BOOL _readerReady;
    BOOL _windowShown;
    void (^_smokeCompletion)(BOOL, NSString *);
    BOOL _smokeRendered;
    NSUInteger _smokeRenderMs;
    // Web content recoveries in the current minute: at most three reloads,
    // as on Windows and Linux, then an error page for this document.
    NSTimeInterval _recoveryWindowStart;
    NSUInteger _recoveriesInWindow;
    BOOL _rendererStopped;
    // The saved frame is read at creation and written on move, resize, and
    // close; off under smoke tests and test hooks.
    BOOL _savesFrame;
}
@end

@implementation LDDocumentWindowController

- (instancetype)initWithDocument:(LDDocument *)document {
    NSRect frame = NSMakeRect(0, 0, 1120, 820);
    NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                              NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    NSWindow *window = [[NSWindow alloc] initWithContentRect:frame
                                                   styleMask:style
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    window.title = @"LeanDoc";
    window.minSize = NSMakeSize(640, 480);
    // Documents group as system window tabs, which is LeanDoc's tab strip on
    // macOS; the reader's own strip stays hidden.
    window.tabbingMode = NSWindowTabbingModePreferred;
    window.tabbingIdentifier = @"io.github.abooodbah.LeanDoc.reader";

    self = [super initWithWindow:window];
    if (self != nil) {
        // placeWindow decides where the window goes, so AppKit must not
        // cascade it again when it is shown.
        self.shouldCascadeWindows = NO;
        [self configureWebViewForDocument:document];
        [self applyWindowTheme:CurrentTheme()];
        [self placeWindow];
    }
    return self;
}

// Issue #76: a window opens with the frame saved when a document window was
// last moved, resized, or closed, on the same display, unless that display
// is gone. Runs before the window is first shown.
- (void)placeWindow {
    NSWindow *window = self.window;
    _savesFrame = UsesSavedWindowFrame();
    if (!_savesFrame) {
        [window center];
        return;
    }
    const NSRect fallback = window.frame;
    NSWindow *front = FrontDocumentWindow(window);
    // Only one window at a time may hold an autosave name, so a second
    // window's call returns NO. Every window still writes the frame in
    // saveFrame:, so the last one moved, resized, or closed wins.
    [window setFrameAutosaveName:LDWindowFrameName];
    BOOL placed = [window setFrameUsingName:LDWindowFrameName];
    if (front != nil && (front.styleMask & NSWindowStyleMaskFullScreen) == 0) {
        // A window opened beside another takes its size, one step down and
        // to the right, instead of covering it. A document that opens as a
        // tab takes the tab group's frame instead.
        [window setFrame:front.frame display:NO];
        const NSPoint topLeft = NSMakePoint(NSMinX(front.frame), NSMaxY(front.frame));
        [window cascadeTopLeftFromPoint:[window cascadeTopLeftFromPoint:topLeft]];
        placed = YES;
    }
    if (placed) {
        const auto chosen = leandoc::window_frame::ChooseFrame(
            FrameRect(window.frame), ScreenRects(), FrameRect(fallback));
        [window setFrame:NSMakeRect(chosen.x, chosen.y, chosen.width, chosen.height) display:NO];
    } else {
        [window center];
    }

    NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
    for (NSNotificationName name in @[
             NSWindowDidMoveNotification, NSWindowDidResizeNotification,
             NSWindowWillCloseNotification
         ]) {
        [center addObserver:self selector:@selector(saveFrame:) name:name object:window];
    }
}

- (void)saveFrame:(NSNotification *)notification {
    (void)notification;
    NSWindow *window = self.window;
    // A full screen window's frame is the display's; its own frame comes
    // back when it leaves full screen and is saved then.
    if (!_savesFrame || (window.styleMask & NSWindowStyleMaskFullScreen) != 0) {
        return;
    }
    [window saveFrameUsingName:LDWindowFrameName];
}

- (LDDocument *)leanDocDocument {
    return (LDDocument *)self.document;
}

- (void)configureWebViewForDocument:(LDDocument *)document {
    WKWebViewConfiguration *configuration = [[WKWebViewConfiguration alloc] init];
    configuration.websiteDataStore = WKWebsiteDataStore.nonPersistentDataStore;
    configuration.preferences.javaScriptCanOpenWindowsAutomatically = NO;
    if (@available(macOS 12.3, *)) {
        configuration.preferences.elementFullscreenEnabled = NO;
    }

    NSURL *assetRoot = [NSBundle.mainBundle.resourceURL URLByAppendingPathComponent:@"assets"
                                                                        isDirectory:YES];
    NSString *overrideRoot = NSProcessInfo.processInfo.environment[@"LEANDOC_ASSETS_DIR"];
    if (overrideRoot.length > 0) {
        assetRoot = [NSURL fileURLWithPath:overrideRoot isDirectory:YES];
    }
    // The package provider asks the document, which answers only for its
    // current tab id and generation.
    __weak LDDocument *weakDocument = document;
    _schemeHandler = [[LDSchemeHandler alloc]
        initWithAssetRoot:assetRoot
          packageProvider:^NSData *(NSUInteger tab, NSUInteger generation) {
            LDDocument *strongDocument = weakDocument;
            NSData *package = [strongDocument packageForTab:tab generation:generation];
            if (package != nil && LDTimingEnabled()) {
                LDTraceTiming(@"package-served",
                              [NSString stringWithFormat:@"tab=%lu generation=%lu coreMs=%lu bytes=%lu",
                                                         static_cast<unsigned long>(tab),
                                                         static_cast<unsigned long>(generation),
                                                         static_cast<unsigned long>(
                                                             strongDocument.lastCoreMilliseconds),
                                                         static_cast<unsigned long>(package.length)]);
            }
            return package;
          }];
    [configuration setURLSchemeHandler:_schemeHandler forURLScheme:@"leandoc"];

    _messageProxy = [[LDWeakScriptMessageHandler alloc] init];
    _messageProxy.delegate = self;
    [configuration.userContentController addScriptMessageHandler:_messageProxy name:@"leandoc"];

    if (Delegate().smokeTesting) {
        // The smoke check counts Content Security Policy violations from the
        // first script onwards.
        WKUserScript *probe = [[WKUserScript alloc]
              initWithSource:@"window.__leandocCspViolations = 0;"
                             @"document.addEventListener('securitypolicyviolation', function () {"
                             @"  window.__leandocCspViolations += 1; });"
               injectionTime:WKUserScriptInjectionTimeAtDocumentStart
            forMainFrameOnly:YES];
        [configuration.userContentController addUserScript:probe];
    }

    _webView = [[LDReaderWebView alloc] initWithFrame:NSZeroRect configuration:configuration];
    _webView.translatesAutoresizingMaskIntoConstraints = NO;
    _webView.navigationDelegate = self;
    _webView.UIDelegate = self;
    _webView.allowsMagnification = NO;
    _webView.allowsBackForwardNavigationGestures = NO;
    if (@available(macOS 13.3, *)) {
        _webView.inspectable = NO;
    }

    NSView *contentView = self.window.contentView;
    [contentView addSubview:_webView];
    [NSLayoutConstraint activateConstraints:@[
        [_webView.leadingAnchor constraintEqualToAnchor:contentView.leadingAnchor],
        [_webView.trailingAnchor constraintEqualToAnchor:contentView.trailingAnchor],
        [_webView.topAnchor constraintEqualToAnchor:contentView.topAnchor],
        [_webView.bottomAnchor constraintEqualToAnchor:contentView.bottomAnchor],
    ]];

    [self loadReader];
}

- (void)loadReader {
    _readerReady = NO;
    // reader.html?lang=<language>, so the first paint is translated.
    NSString *system = LDSystemLanguage();
    const std::string address = leandoc::settings::ReaderUrl(
        LDReaderURLString.UTF8String, LDLanguageSetting(),
        system.UTF8String != nullptr ? system.UTF8String : "");
    NSURL *readerURL = [NSURL URLWithString:@(address.c_str())];
    [_webView loadRequest:[NSURLRequest requestWithURL:readerURL
                                           cachePolicy:NSURLRequestReloadIgnoringLocalCacheData
                                       timeoutInterval:15.0]];
}

- (void)dealloc {
    [_webView.configuration.userContentController removeScriptMessageHandlerForName:@"leandoc"];
    _webView.navigationDelegate = nil;
    _webView.UIDelegate = nil;
}

- (void)showWindow:(id)sender {
    [super showWindow:sender];
    if (!_windowShown) {
        _windowShown = YES;
        LDTraceTiming(@"window-visible", nil);
    }
}

- (void)windowDidLoad {
    [super windowDidLoad];
    [self updateTitle];
}

- (void)updateTitle {
    NSString *name = self.leanDocDocument.hasSourceFile ? self.leanDocDocument.displayName : nil;
    self.window.title = name.length > 0 ? name : @"LeanDoc";
}

#pragma mark - Host to reader

- (void)deliver:(NSDictionary<NSString *, id> *)payload {
    if (!_readerReady) {
        return;
    }
    NSData *data = [NSJSONSerialization dataWithJSONObject:payload options:0 error:nil];
    NSString *json = data == nil ? nil : [[NSString alloc] initWithData:data
                                                               encoding:NSUTF8StringEncoding];
    if (json == nil) {
        return;
    }
    // The message travels as JSON text and is parsed in the page, so numbers
    // and booleans keep their JSON types.
    [_webView callAsyncJavaScript:@"window.dispatchEvent(new CustomEvent('leandoc-message', "
                                  @"{detail: JSON.parse(payload)}))"
                        arguments:@{@"payload" : json}
                          inFrame:nil
                   inContentWorld:WKContentWorld.pageWorld
                completionHandler:^(id result, NSError *error) {
                  (void)result;
                  if (error != nil) {
                      NSLog(@"LeanDoc could not deliver a message to its reader: %@", error);
                  }
                }];
}

- (void)sendHost {
    LDEditor *editor = LDEditor.shared;
    [self deliver:@{
        @"type" : @"host",
        @"platform" : @"macos",
        @"version" : @LEANDOC_VERSION_STRING,
        @"editor" : @{@"kind" : editor.kind, @"label" : editor.label},
        @"webEditor" : LDEditor.webEditorName,
        @"tabs" : @NO,
        @"places" : @YES,
        @"language" : @(leandoc::settings::LanguageName(LDLanguageSetting())),
        @"systemLanguage" : LDSystemLanguage(),
        @"updateCheck" : @{@"available" : @YES, @"enabled" : @(Delegate().updateCheckEnabled)},
    }];
}

- (void)sendFirstRunWithUpdateCheck:(BOOL)updateCheck defaultApp:(BOOL)defaultApp {
    [self deliver:@{@"type" : @"firstRun", @"updateCheck" : @(updateCheck), @"defaultApp" : @(defaultApp)}];
}

- (void)sendUpdate {
    NSString *version = [Delegate() pendingUpdateVersion];
    if (_readerReady && version != nil) {
        [self deliver:@{@"type" : @"update", @"version" : version}];
    }
}

- (void)sendTheme {
    [self deliver:@{
        @"type" : @"theme",
        @"theme" : CurrentTheme(),
        @"view" : CurrentView(),
        @"pageColor" : CurrentPageColor()
    }];
}

- (void)sendCurrentDocument {
    if (!_readerReady) {
        return;
    }
    if (!_rendererStopped) {
        [self.leanDocDocument preparePackage];
    }
    NSDictionary<NSString *, id> *payload = [self.leanDocDocument readerPayload];
    if (_rendererStopped && [payload[@"type"] isEqualToString:@"document"]) {
        NSMutableDictionary<NSString *, id> *stopped = [payload mutableCopy];
        stopped[@"type"] = @"fallback";
        [stopped removeObjectForKey:@"packageUrl"];
        stopped[@"report"] = @{
            @"ok" : @NO,
            @"kind" : @"docx",
            @"errorCode" : @"renderer-stopped",
            @"errorMessage" : @"",
            @"features" : @[],
            @"outline" : @[],
        };
        payload = stopped;
    }
    [self deliver:payload];
    // The empty page is the first page a launch without a document shows.
    if ([payload[@"type"] isEqualToString:@"empty"]) {
        [Delegate() pageShownBy:self];
    }
    if (_smokeCompletion != nil && ![payload[@"type"] isEqualToString:@"document"]) {
        [self finishSmoke:NO detail:@"the smoke fixture did not produce a renderable package"];
    }
}

- (void)documentContentDidChange {
    [self updateTitle];
    [self sendCurrentDocument];
}

- (void)showStatus:(NSString *)message tone:(NSString *)tone {
    [self deliver:@{@"type" : @"status", @"message" : message, @"tone" : tone}];
}

#pragma mark - Reader to host

- (void)userContentController:(WKUserContentController *)userContentController
      didReceiveScriptMessage:(WKScriptMessage *)message {
    (void)userContentController;
    if (!message.frameInfo.isMainFrame || !IsAppURL(message.frameInfo.request.URL) ||
        ![message.body isKindOfClass:NSString.class]) {
        return;
    }
    NSString *text = (NSString *)message.body;
    if (text.length == 0 || text.length > kMaximumMessageLength || ContainsNUL(text)) {
        return;
    }
    id parsed = [NSJSONSerialization JSONObjectWithData:[text dataUsingEncoding:NSUTF8StringEncoding]
                                                options:0
                                                  error:nil];
    if (![parsed isKindOfClass:NSDictionary.class]) {
        return;
    }
    NSDictionary *body = parsed;
    NSString *type = StringValue(body, @"type");
    if (type == nil) {
        return;
    }
    if ([type isEqualToString:@"ready"]) {
        LDTraceTiming(@"webview-ready", nil);
        _readerReady = YES;
        [self sendHost];
        [self sendTheme];
        [self sendUpdate];
        [self sendCurrentDocument];
        return;
    }
    if (!_readerReady) {
        return;
    }
    if ([type isEqualToString:@"rendered"] || [type isEqualToString:@"renderFailed"]) {
        [self handleRendered:body failed:[type isEqualToString:@"renderFailed"]];
    } else if ([type isEqualToString:@"open"]) {
        [NSDocumentController.sharedDocumentController openDocument:nil];
    } else if ([type isEqualToString:@"openRecent"]) {
        NSString *path = StringValue(body, @"path");
        if (path != nil && [[LDDocument recentPaths] containsObject:path]) {
            [Delegate() openURL:[NSURL fileURLWithPath:path]];
        }
    } else if ([type isEqualToString:@"clearRecent"]) {
        [LDDocument clearRecent];
        if (!self.leanDocDocument.hasSourceFile) {
            [self sendCurrentDocument];
        }
    } else if ([type isEqualToString:@"openInEditor"]) {
        [self openInEditor];
    } else if ([type isEqualToString:@"link"]) {
        [self handleLink:StringValue(body, @"href")];
    } else if ([type isEqualToString:@"setTheme"]) {
        NSString *theme = StringValue(body, @"theme");
        if (theme != nil && theme.UTF8String != nullptr &&
            leandoc::settings::IsThemeName(theme.UTF8String)) {
            [self storeTheme:ThemeString(ThemeFromString(theme))];
        }
    } else if ([type isEqualToString:@"setPageColor"]) {
        NSString *pageColor = StringValue(body, @"pageColor");
        if (pageColor != nil && pageColor.UTF8String != nullptr &&
            leandoc::settings::IsPageColorName(pageColor.UTF8String)) {
            [NSUserDefaults.standardUserDefaults
                setObject:@(leandoc::settings::PageColorName(
                              leandoc::settings::ParsePageColor(pageColor.UTF8String)))
                   forKey:LDPageColorKey];
            // Every window follows the same page colour, as with the theme.
            for (NSWindow *window in NSApp.windows) {
                id controller = window.windowController;
                if ([controller isKindOfClass:LDDocumentWindowController.class]) {
                    [controller sendTheme];
                }
            }
        }
    } else if ([type isEqualToString:@"setWebEditor"]) {
        NSString *webEditor = StringValue(body, @"webEditor");
        if (webEditor != nil && webEditor.UTF8String != nullptr &&
            leandoc::settings::IsWebEditorName(webEditor.UTF8String)) {
            [LDEditor setWebEditorName:webEditor];
            // Every window offers the same web editor.
            for (NSWindow *window in NSApp.windows) {
                id controller = window.windowController;
                if ([controller isKindOfClass:LDDocumentWindowController.class]) {
                    [controller sendHost];
                }
            }
        }
    } else if ([type isEqualToString:@"setLanguage"]) {
        NSString *language = StringValue(body, @"language");
        if (language != nil && language.UTF8String != nullptr &&
            leandoc::settings::IsLanguageName(language.UTF8String)) {
            [NSUserDefaults.standardUserDefaults
                setObject:@(leandoc::settings::LanguageName(
                              leandoc::settings::ParseLanguage(language.UTF8String)))
                   forKey:LDLanguageKey];
            // The menus follow the choice, and so does every other window.
            [Delegate() installMainMenu];
            for (NSWindow *window in NSApp.windows) {
                id controller = window.windowController;
                if (controller != self && [controller isKindOfClass:LDDocumentWindowController.class]) {
                    [controller sendHost];
                }
            }
        }
    } else if ([type isEqualToString:@"setView"]) {
        NSString *view = StringValue(body, @"view");
        if ([view isEqualToString:@"page"] || [view isEqualToString:@"reading"]) {
            [NSUserDefaults.standardUserDefaults setObject:view forKey:LDViewKey];
        }
    } else if ([type isEqualToString:@"place"]) {
        NSString *place = StringValue(body, @"place");
        NSNumber *tab = UnsignedValue(body, @"tab");
        NSNumber *generation = UnsignedValue(body, @"generation");
        if (place != nil && generation != nil && tab.unsignedIntegerValue == self.leanDocDocument.tabId) {
            [self.leanDocDocument rememberPlace:place generation:generation.unsignedIntegerValue];
        }
    } else if ([type isEqualToString:@"clearPlaces"]) {
        [self deliver:@{@"type" : @"placesCleared", @"ok" : @([LDDocument forgetPlaces])}];
    } else if ([type isEqualToString:@"setUpdateCheck"]) {
        id enabled = body[@"enabled"];
        if (enabled == (__bridge id)kCFBooleanTrue || enabled == (__bridge id)kCFBooleanFalse) {
            [Delegate() setUpdateCheckEnabled:[enabled boolValue]];
        }
    } else if ([type isEqualToString:@"openRelease"]) {
        NSString *version = StringValue(body, @"version");
        if (version != nil) {
            [Delegate() openReleaseForVersion:version];
        }
    } else if ([type isEqualToString:@"dismissUpdate"]) {
        NSString *version = StringValue(body, @"version");
        if (version != nil) {
            [Delegate() dismissUpdateVersion:version];
        }
    } else if ([type isEqualToString:@"firstRunAnswer"]) {
        // The first run is recorded when the panel appears; only the trace
        // hears which button closed it. Save's choice arrives as
        // setUpdateCheck.
        NSString *choice = StringValue(body, @"choice");
        if (choice != nil && leandoc::first_run::ParseChoice(choice.UTF8String ?: "") && LDTimingEnabled()) {
            LDTraceTiming(@"first-run-answered", [@"choice=" stringByAppendingString:choice]);
        }
    } else if ([type isEqualToString:@"reload"]) {
        // A reload asks for the document again, even after the renderer
        // stopped on it.
        _rendererStopped = NO;
        [self.leanDocDocument reloadFromDisk];
    }
    // selectTab and closeTab do not arrive: macOS uses system window tabs.
}

- (void)handleRendered:(NSDictionary *)body failed:(BOOL)failed {
    NSNumber *tab = UnsignedValue(body, @"tab");
    NSNumber *generation = UnsignedValue(body, @"generation");
    LDDocument *document = self.leanDocDocument;
    // A message for an older generation describes a view that is gone.
    if (tab == nil || generation == nil || tab.unsignedIntegerValue != document.tabId ||
        generation.unsignedIntegerValue != document.generation) {
        return;
    }
    if (failed) {
        if (_smokeCompletion != nil) {
            [self finishSmoke:NO
                       detail:[@"the reader reported renderFailed: "
                                  stringByAppendingString:StringValue(body, @"message") ?: @""]];
        }
        return;
    }
    NSNumber *pages = UnsignedValue(body, @"pages");
    NSNumber *milliseconds = UnsignedValue(body, @"ms");
    if (LDTimingEnabled()) {
        LDTraceTiming(@"rendered",
                      [NSString stringWithFormat:@"tab=%@ generation=%@ pages=%@ readerMs=%@", tab,
                                                 generation, pages ?: @0, milliseconds ?: @0]);
    }
    [Delegate() documentDidRender];
    [Delegate() pageShownBy:self];
    if (_smokeCompletion != nil && !_smokeRendered) {
        _smokeRendered = YES;
        _smokeRenderMs = milliseconds.unsignedIntegerValue;
        [self probeSmokeDOM];
    }
}

- (void)openInEditor {
    LDDocument *document = self.leanDocDocument;
    if (!document.hasSourceFile || document.fileURL == nil) {
        return;
    }
    __weak LDDocumentWindowController *weakSelf = self;
    [LDEditor.shared openFileURL:document.fileURL
                      completion:^(NSString *message, NSString *tone) {
                        if (message != nil) {
                            [weakSelf showStatus:message tone:tone];
                        }
                      }];
}

- (void)handleLink:(NSString *)href {
    if (href.length == 0 || href.length > 8192 || ContainsNUL(href)) {
        return;
    }
    // The same rule as every host (src/core/Links.h): http and https with a
    // host, and mailto with only its addresses, subject, body, cc, and bcc.
    const char *utf8 = href.UTF8String;
    const auto normalized =
        utf8 == nullptr ? std::nullopt : leandoc::core::NormalizeExternalLink(utf8);
    NSURL *URL = normalized ? [NSURL URLWithString:@(normalized->c_str())] : nil;
    if (URL == nil) {
        [self showStatus:@"LeanDoc opens web and email links only." tone:@"warning"];
        return;
    }
    if (![NSWorkspace.sharedWorkspace openURL:URL]) {
        [self showStatus:@"macOS could not open that link." tone:@"error"];
    }
}

- (void)storeTheme:(NSString *)theme {
    [NSUserDefaults.standardUserDefaults setObject:theme forKey:LDThemeKey];
    // Every window follows the same theme, as on Windows and Linux.
    for (NSWindow *window in NSApp.windows) {
        id controller = window.windowController;
        if ([controller isKindOfClass:LDDocumentWindowController.class]) {
            [controller applyWindowTheme:theme];
            [controller sendTheme];
        }
    }
}

- (void)cycleTheme {
    [self storeTheme:ThemeString(leandoc::settings::NextTheme(ThemeFromString(CurrentTheme())))];
}

// Dark, Dim, and Dusk give the window a dark frame; System follows macOS.
- (void)applyWindowTheme:(NSString *)theme {
    const leandoc::settings::Theme parsed = ThemeFromString(theme);
    if (parsed == leandoc::settings::Theme::Dark || parsed == leandoc::settings::Theme::Dim ||
        parsed == leandoc::settings::Theme::Dusk) {
        self.window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    } else if (parsed == leandoc::settings::Theme::Light) {
        self.window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameAqua];
    } else {
        self.window.appearance = nil;
    }
}

#pragma mark - Smoke test

- (void)runSmokeCheckWithCompletion:(void (^)(BOOL success, NSString *detail))completion {
    _smokeCompletion = [completion copy];
    if (_readerReady && ![[self.leanDocDocument readerPayload][@"type"]
                            isEqualToString:@"document"]) {
        [self finishSmoke:NO detail:@"the smoke fixture did not produce a renderable package"];
    }
}

- (void)finishSmoke:(BOOL)success detail:(NSString *)detail {
    void (^completion)(BOOL, NSString *) = _smokeCompletion;
    _smokeCompletion = nil;
    if (completion != nil) {
        completion(success, detail);
    }
}

- (void)probeSmokeDOM {
    // A page exists in the DOM and has text, no resource came from outside the
    // app origin, and the Content Security Policy reported nothing.
    NSString *script =
        @"(function () {"
         "  var root = document.documentElement;"
         "  var origin = location.protocol + '//' + location.host + '/';"
         "  var pages = Math.min(document.querySelectorAll('section.docx').length,"
         "    parseInt(root.dataset.pages || '0', 10) || 0);"
         "  var text = (document.body ? document.body.innerText : '').trim().length;"
         "  var offOrigin = performance.getEntriesByType('resource').filter(function (entry) {"
         "    return entry.name.indexOf(origin) !== 0 && !/^(blob|data):/i.test(entry.name);"
         "  }).length;"
         "  var open = document.getElementById('openButton');"
         "  return JSON.stringify({state: root.dataset.renderState || '', pages: pages,"
         "    text: text, offOrigin: offOrigin, csp: window.__leandocCspViolations || 0,"
         "    lang: root.lang, open: open ? open.textContent : ''});"
         "}())";
    [_webView evaluateJavaScript:script
               completionHandler:^(id result, NSError *error) {
                 if (error != nil || ![result isKindOfClass:NSString.class]) {
                     [self finishSmoke:NO
                                detail:error.localizedDescription ?: @"the DOM probe returned nothing"];
                     return;
                 }
                 NSString *summary = result;
                 NSDictionary *values = [NSJSONSerialization
                     JSONObjectWithData:[summary dataUsingEncoding:NSUTF8StringEncoding]
                                options:0
                                  error:nil];
                 // The page shows the interface language the host resolved,
                 // and a language other than English is translated.
                 NSString *expected = @(LDInterfaceLanguage());
                 const BOOL translated =
                     [values isKindOfClass:NSDictionary.class] &&
                     [values[@"lang"] isEqual:expected] &&
                     ([expected isEqualToString:@"en"] || ![values[@"open"] isEqual:@"Open"]);
                 const BOOL success = translated &&
                                      [values isKindOfClass:NSDictionary.class] &&
                                      [values[@"state"] isEqual:@"ready"] &&
                                      [values[@"pages"] integerValue] >= 1 &&
                                      [values[@"text"] integerValue] > 0 &&
                                      [values[@"offOrigin"] integerValue] == 0 &&
                                      [values[@"csp"] integerValue] == 0;
                 [self finishSmoke:success
                            detail:[NSString stringWithFormat:@"%@ renderMs=%lu", summary,
                                                              static_cast<unsigned long>(
                                                                  self->_smokeRenderMs)]];
               }];
}

#pragma mark - WKNavigationDelegate

- (void)webView:(WKWebView *)webView
    decidePolicyForNavigationAction:(WKNavigationAction *)navigationAction
                    decisionHandler:(void (^)(WKNavigationActionPolicy))decisionHandler {
    (void)webView;
    NSURL *URL = navigationAction.request.URL;
    // Only the reader page itself may load in the main frame; the page never
    // navigates anywhere else, and subframes are refused by its CSP.
    const BOOL reader = IsAppURL(URL) && [URL.path isEqualToString:@"/reader.html"];
    const BOOL blank = [URL.absoluteString isEqualToString:@"about:blank"];
    decisionHandler(reader || blank ? WKNavigationActionPolicyAllow
                                    : WKNavigationActionPolicyCancel);
}

- (void)webView:(WKWebView *)webView
    decidePolicyForNavigationResponse:(WKNavigationResponse *)navigationResponse
                      decisionHandler:(void (^)(WKNavigationResponsePolicy))decisionHandler {
    (void)webView;
    const BOOL allow = IsAppURL(navigationResponse.response.URL) &&
                       navigationResponse.canShowMIMEType;
    decisionHandler(allow ? WKNavigationResponsePolicyAllow : WKNavigationResponsePolicyCancel);
}

- (void)webViewWebContentProcessDidTerminate:(WKWebView *)webView {
    (void)webView;
    if (_smokeCompletion != nil) {
        [self finishSmoke:NO detail:@"the WebKit web content process exited"];
        return;
    }
    // A document that keeps crashing the web content process must not trap
    // the window in a reload loop: three recoveries a minute, then an error
    // page for this document, then the window stays as it is.
    const NSTimeInterval now = NSProcessInfo.processInfo.systemUptime;
    if (_recoveriesInWindow == 0 || now - _recoveryWindowStart > 60.0) {
        _recoveryWindowStart = now;
        _recoveriesInWindow = 0;
    }
    _recoveriesInWindow += 1;
    if (_recoveriesInWindow > 4) {
        return;
    }
    if (_recoveriesInWindow == 4) {
        _rendererStopped = YES;
    } else {
        [self.leanDocDocument reloadFromDisk];
    }
    [self loadReader];
}

#pragma mark - WKUIDelegate

- (WKWebView *)webView:(WKWebView *)webView
    createWebViewWithConfiguration:(WKWebViewConfiguration *)configuration
               forNavigationAction:(WKNavigationAction *)navigationAction
                    windowFeatures:(WKWindowFeatures *)windowFeatures {
    (void)webView;
    (void)configuration;
    (void)navigationAction;
    (void)windowFeatures;
    return nil;
}

- (void)webView:(WKWebView *)webView
    runJavaScriptAlertPanelWithMessage:(NSString *)message
                      initiatedByFrame:(WKFrameInfo *)frame
                     completionHandler:(void (^)(void))completionHandler {
    (void)webView;
    (void)message;
    (void)frame;
    completionHandler();
}

- (void)webView:(WKWebView *)webView
    runJavaScriptConfirmPanelWithMessage:(NSString *)message
                        initiatedByFrame:(WKFrameInfo *)frame
                       completionHandler:(void (^)(BOOL result))completionHandler {
    (void)webView;
    (void)message;
    (void)frame;
    completionHandler(NO);
}

- (void)webView:(WKWebView *)webView
    runJavaScriptTextInputPanelWithPrompt:(NSString *)prompt
                              defaultText:(NSString *)defaultText
                         initiatedByFrame:(WKFrameInfo *)frame
                        completionHandler:(void (^)(NSString *result))completionHandler {
    (void)webView;
    (void)prompt;
    (void)defaultText;
    (void)frame;
    completionHandler(nil);
}

- (void)webView:(WKWebView *)webView
    runOpenPanelWithParameters:(WKOpenPanelParameters *)parameters
              initiatedByFrame:(WKFrameInfo *)frame
             completionHandler:(void (^)(NSArray<NSURL *> *URLs))completionHandler {
    (void)webView;
    (void)parameters;
    (void)frame;
    completionHandler(nil);
}

- (void)webView:(WKWebView *)webView
    requestMediaCapturePermissionForOrigin:(WKSecurityOrigin *)origin
                          initiatedByFrame:(WKFrameInfo *)frame
                                      type:(WKMediaCaptureType)type
                           decisionHandler:(void (^)(WKPermissionDecision decision))decisionHandler {
    (void)webView;
    (void)origin;
    (void)frame;
    (void)type;
    decisionHandler(WKPermissionDecisionDeny);
}

@end
