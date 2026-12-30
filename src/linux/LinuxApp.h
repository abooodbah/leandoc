#pragma once

#include <gtk/gtk.h>
#include <webkit/webkit.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <future>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "EditorChoice.h"
#include "TestHooks.h"
#include "core/DocCore.h"
#include "core/InterfaceText.h"
#include "core/Places.h"
#include "core/ReaderSettings.h"
#include "core/FirstRun.h"
#include "core/UpdateCheck.h"

namespace leandoc::linux_host {

struct HostOptions {
    bool smokeTest = false;
    // --exit-after-render=MS: quit MS milliseconds after the first rendered.
    std::optional<unsigned> exitAfterRenderMs;
    // --test-script FILE: commands that drive the window (TestHooks.h).
    std::optional<std::filesystem::path> testScript;
    // --update-check-url, --update-check-now and --update-check-store
    // (core/UpdateCheck.h).
    std::optional<update::LocalEndpoint> updateEndpoint;
    std::optional<std::int64_t> updateNow;
    std::optional<std::string> updateStore;
    // --first-run-store (core/FirstRun.h).
    std::optional<std::string> firstRunStore;
};

// Whether `path` is the user's own settings.ini, which no test store may be.
bool IsUserSettingsFile(const std::string& path);

// One LeanDoc window. Every document is a tab of it: GApplication forwards a
// later launch's files here through the "open" signal.
class LinuxApp final {
public:
    static LinuxApp* Create(
        GtkApplication* application,
        const HostOptions& options,
        int* smokeExitCode);

    LinuxApp(const LinuxApp&) = delete;
    LinuxApp& operator=(const LinuxApp&) = delete;

    // Adds each path as a tab (or selects its existing tab) and shows the last.
    void OpenPaths(const std::vector<std::filesystem::path>& paths);
    void Present();

private:
    using ThemeMode = settings::Theme;

    // A tab keeps only its path and generation. The sanitized package of the
    // active tab is the only document data the host holds.
    struct Tab {
        unsigned id = 0;
        std::filesystem::path path;
        std::string name;
        unsigned generation = 0;
        bool shown = false;
        // Set when the web process kept stopping while this tab was shown;
        // the tab then shows an error page until the user reloads it.
        bool rendererStopped = false;
        // By which its reading place is kept (core/Places.h).
        places::Keys placeKeys;
    };

    struct OpenedDocument {
        core::OpenResult result;
        std::uint64_t coreMs = 0;
    };
    // Device, inode, size, and the times of the last write and change.
    using FileStamp = std::array<std::int64_t, 7>;

    LinuxApp(GtkApplication* application, const HostOptions& options, int* smokeExitCode);
    ~LinuxApp();

    void Initialize();
    void ConfigureWebView();
    void NavigateToReader();
    void ResolveEditor();

    Tab* FindTab(unsigned id);
    Tab* ActiveTab();
    void ActivateTab(unsigned id);
    void CloseTab(unsigned id);
    void ShowActiveTab(bool automaticReload);
    static OpenedDocument ReadDocument(const std::filesystem::path& path);
    static std::optional<FileStamp> StampOf(const std::filesystem::path& path);
    void StartEarlyOpen(const Tab& tab);
    std::optional<OpenedDocument> TakeEarlyOpen(const Tab* tab);
    void ClearPackage();
    void ScheduleHeapTrim();
    void WatchActiveTab();
    void ScheduleReload();

    void OpenDocumentDialog();
    void OpenInEditor(unsigned tabId);
    void LaunchEditor(const std::filesystem::path& path);
    void HandleLink(std::string_view href);
    void HandleMessage(JSCValue* message);
    void HandleRendered(JSCValue* message, bool failed);

    void SendJson(const std::string& json);
    void SendHost();
    void SendTheme();
    void SendTabs();
    void SendEmpty();
    void SendStatus(std::string_view message, std::string_view tone = "info");

    // The optional update check (docs/update-check.md).
    void SendUpdate();
    void MaybeCheckForUpdate();
    void FinishUpdateCheck(const std::string* body);
    // The update values live in the user's settings, the test store, or
    // memory (core/UpdateCheck.h). Each change writes only its own value, so
    // a newer value another process wrote is never overwritten with this
    // process's older copy, and the values are read again before a check.
    // Both return false when the store cannot be read or written.
    bool WriteUpdateValue(const char* key) const;
    bool ReloadUpdateValues();
    bool RefreshUpdateValues();
    // The first-run panel (core/FirstRun.h), once, after the first page.
    void OnFirstPageShown();
    void MaybeShowFirstRun();
    std::optional<std::filesystem::path> FirstRunPath() const;
    bool ReadFirstRunRecord() const;
    bool SaveFirstRun() const;
    void OpenRelease(std::string_view version);
    void DismissUpdate(std::string_view version);
    std::int64_t UpdateClock() const;
    static void OnUpdateRequest(GTask* task, gpointer source, gpointer data, GCancellable* cancel);
    static void OnUpdateFinished(GObject* source, GAsyncResult* result, gpointer data);

    void LoadSettings();
    void LoadSavedSettings();
    // The interface language ("en", "zh-CN", "ja", or "ru") and the host's own
    // strings in it.
    const char* InterfaceLanguage() const;
    const char* Text(const interface_text::NativeText& text) const;
    void SaveSettings() const;
    void AddRecent(const std::filesystem::path& path);
    void ApplyWindowTheme();
    void ApplyWindowBackground();
    std::string ThemeName() const;
    void UpdateTitle();

    // --test-script: inert unless testScript_ is set.
    void StartTestScript();
    void ReadNextScriptLine();
    void RunScriptLine(const std::string& line);
    void EvaluateScriptJs(const std::string& body);
    void PollScriptWait();
    void FinishScriptCommand(bool ok, std::string_view result);
    void ArmScriptDeadline();
    std::uint64_t ScriptElapsedMs(std::chrono::steady_clock::time_point since) const;

    void StartSmokeProbe();
    void CompleteSmoke(bool success, std::string_view reason);

    void HandleScheme(WebKitURISchemeRequest* request);
    void ServePackage(WebKitURISchemeRequest* request, std::string_view path);
    void ServeAsset(WebKitURISchemeRequest* request, std::string_view path);

    static void OnWindowFinalized(gpointer data, GObject* object);
    static void OnScheme(WebKitURISchemeRequest* request, gpointer data);
    static void OnScriptMessage(
        WebKitUserContentManager* manager,
        JSCValue* value,
        gpointer data);
    static gboolean OnDecidePolicy(
        WebKitWebView* view,
        WebKitPolicyDecision* decision,
        WebKitPolicyDecisionType type,
        gpointer data);
    static gboolean OnContextMenu(
        WebKitWebView* view,
        WebKitContextMenu* menu,
        WebKitHitTestResult* hitTest,
        gpointer data);
    static GtkWidget* OnCreateWebView(
        WebKitWebView* view,
        WebKitNavigationAction* action,
        gpointer data);
    static gboolean OnPermissionRequest(
        WebKitWebView* view,
        WebKitPermissionRequest* request,
        gpointer data);
    static gboolean OnQueryPermissionState(
        WebKitWebView* view,
        WebKitPermissionStateQuery* query,
        gpointer data);
    static void OnDownloadStarted(
        WebKitNetworkSession* session,
        WebKitDownload* download,
        gpointer data);
    static gboolean OnScriptDialog(
        WebKitWebView* view,
        WebKitScriptDialog* dialog,
        gpointer data);
    static gboolean OnRunFileChooser(
        WebKitWebView* view,
        WebKitFileChooserRequest* request,
        gpointer data);
    static gboolean OnEnterFullscreen(WebKitWebView* view, gpointer data);
    static gboolean OnPrint(
        WebKitWebView* view,
        WebKitPrintOperation* operation,
        gpointer data);
    static void OnWebProcessTerminated(
        WebKitWebView* view,
        WebKitWebProcessTerminationReason reason,
        gpointer data);
    static gboolean OnDrop(
        GtkDropTarget* target,
        const GValue* value,
        double x,
        double y,
        gpointer data);
    static void OnOpenDialogFinished(
        GObject* source,
        GAsyncResult* result,
        gpointer data);
    static void OnDirectoryChanged(
        GFileMonitor* monitor,
        GFile* file,
        GFile* otherFile,
        GFileMonitorEvent event,
        gpointer data);
    static void OnSmokeProbeFinished(
        GObject* source,
        GAsyncResult* result,
        gpointer data);
    static gboolean OnReloadTimer(gpointer data);
    static gboolean OnSmokeTimeout(gpointer data);
    static void OnScriptOpened(GObject* source, GAsyncResult* result, gpointer data);
    static void OnScriptLine(GObject* source, GAsyncResult* result, gpointer data);
    static void OnScriptJsFinished(GObject* source, GAsyncResult* result, gpointer data);
    static gboolean OnScriptTimer(gpointer data);
    static gboolean OnScriptDeadline(gpointer data);
    static gboolean OnExitAfterRender(gpointer data);
    static void OnWindowMapped(GtkWidget* widget, gpointer data);
    static void OnFocusWidgetChanged(GObject* object, GParamSpec* spec, gpointer data);
    static gboolean OnRestoreFocus(gpointer data);
    static gboolean OnHeapTrim(gpointer data);

    GtkApplication* application_ = nullptr;
    GtkWidget* window_ = nullptr;
    GtkCssProvider* windowCss_ = nullptr;
    guint focusRestore_ = 0;
    guint heapTrimTimer_ = 0;
    WebKitWebView* webView_ = nullptr;
    WebKitWebContext* webContext_ = nullptr;
    WebKitNetworkSession* networkSession_ = nullptr;
    WebKitUserContentManager* contentManager_ = nullptr;

    std::filesystem::path assetRoot_;
    std::vector<Tab> tabs_;
    unsigned activeTab_ = 0;
    unsigned nextTabId_ = 1;

    // The sanitized package of the active tab, served from memory at
    // leandoc://app/pkg/<tab>/<generation>/document.docx.
    GBytes* package_ = nullptr;
    unsigned packageTab_ = 0;
    unsigned packageGeneration_ = 0;

    // The document being read while the reader starts (StartEarlyOpen).
    struct EarlyOpen {
        std::filesystem::path path;
        FileStamp stamp;
        std::future<OpenedDocument> result;
    };
    std::optional<EarlyOpen> earlyOpen_;

    GFileMonitor* directoryMonitor_ = nullptr;
    guint reloadTimer_ = 0;

    // Web process recoveries in the current minute (at most three reloads,
    // as on Windows; then the active tab shows an error page).
    std::chrono::steady_clock::time_point recoveryWindowStart_;
    unsigned recoveriesInWindow_ = 0;

    ThemeMode theme_ = ThemeMode::System;
    settings::PageColor pageColor_ = settings::PageColor::Paper;
    std::string view_ = "page";
    // The saved interface language and the system's (first of
    // g_get_language_names, which reads LANGUAGE, LC_ALL, LC_MESSAGES, LANG).
    settings::Language language_ = settings::Language::System;
    std::string systemLanguage_;
    std::vector<std::string> recent_;
    // Where the user stopped in each document.
    places::File places_;
    EditorChoice editor_;
    settings::WebEditor webEditor_ = settings::WebEditor::Word;

    // Update check: the saved choice (off unless the user turns it on), when
    // the last check started, the version the user dismissed, and what this
    // session found. The request runs once per session at most, after the
    // first page is shown. In test mode these values never come from or go
    // to the user's settings (updateRules_).
    update::LaunchRules updateRules_;
    std::optional<std::string> updateStore_;
    // The first run: recorded once, in the user's settings or, in test mode,
    // only in --first-run-store. Decided is the record read or saved;
    // handled is this launch's one decision, after its first page.
    std::optional<std::string> firstRunStore_;
    bool firstRunDecided_ = false;
    bool firstRunHandled_ = false;
    bool updateEnabled_ = false;
    // Bumped each time the user turns the check off; an answer to a request
    // started before is dropped, even if the check is on again.
    std::uint64_t updateGeneration_ = 0;
    std::uint64_t updateRequestGeneration_ = 0;
    guint firstPageIdle_ = 0;
    std::int64_t updateLastCheck_ = 0;
    std::string updateDismissed_;
    std::optional<update::Version> updateFound_;
    bool firstPageShown_ = false;
    bool updateStarted_ = false;
    GCancellable* updateCancel_ = nullptr;
    std::optional<update::LocalEndpoint> updateEndpoint_;
    std::optional<std::int64_t> updateNow_;

    bool readerReady_ = false;
    bool smokeTest_ = false;
    std::optional<unsigned> exitAfterRenderMs_;
    guint exitTimer_ = 0;
    bool firstRenderSeen_ = false;
    std::uint64_t lastCoreMs_ = 0;
    bool smokeComplete_ = false;
    bool smokeProbeStarted_ = false;
    int* smokeExitCode_ = nullptr;
    guint smokeTimeout_ = 0;
    std::uint64_t smokeRenderMs_ = 0;

    // --test-script state.
    std::optional<std::filesystem::path> testScript_;
    GCancellable* scriptCancel_ = nullptr;
    GDataInputStream* scriptStream_ = nullptr;
    bool scriptStarted_ = false;
    bool scriptFailed_ = false;
    bool scriptWaitingRender_ = false;
    unsigned scriptLine_ = 0;
    unsigned scriptTimeoutMs_ = 30000;
    ScriptCommand scriptCommand_;
    std::chrono::steady_clock::time_point scriptCommandStart_;
    std::chrono::steady_clock::time_point renderMarkStart_;
    unsigned renderedCount_ = 0;
    unsigned renderMark_ = 0;
    bool lastRenderFailed_ = false;
    std::string lastRenderDetails_;
    guint scriptTimer_ = 0;
    guint scriptDeadline_ = 0;
};

}  // namespace leandoc::linux_host
