#pragma once

#include "core/InterfaceText.h"
#include "core/ReaderSettings.h"
#include "core/FirstRun.h"
#include "core/Places.h"
#include "core/UpdateCheck.h"

#include <windows.h>
#include <wrl.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <WebView2.h>

#include "EditorChoice.h"
#include "core/HostJson.h"

namespace leandoc::windows_host {

struct LaunchOptions {
    std::vector<std::wstring> paths;
    bool smokeTest = false;
    // --exit-after-render=MS: close MS milliseconds after the first rendered.
    std::optional<unsigned> exitAfterRenderMs;
    // --update-check-url, --update-check-now and --update-check-store
    // (core/UpdateCheck.h).
    std::optional<update::LocalEndpoint> updateEndpoint;
    std::optional<std::int64_t> updateNow;
    std::optional<std::string> updateStore;
    // Any test hook argument, valid or not (update::IsTestHookArgument).
    bool testHook = false;
    // --first-run-store (core/FirstRun.h).
    std::optional<std::string> firstRunStore;
};

// The answer of an update check, handed from the request's thread to the
// window. The window message only says that it is ready, so a message from
// another process carries nothing the window would use.
struct UpdateMailbox {
    std::mutex mutex;
    bool ready = false;
    std::optional<std::string> body;
};

class LeanDocApp {
public:
    // Shared with main.cpp, which hands a second launch's documents to the
    // running window instead of starting another browser process.
    static constexpr wchar_t kWindowClassName[] = L"LeanDoc.Reader.Window";
    static constexpr ULONG_PTR kOpenDocumentsCopyData = 0x4C444331;  // "LDC1"
    static constexpr std::size_t kMaximumForwardedPaths = 64;

    explicit LeanDocApp(LaunchOptions options);
    int Run(HINSTANCE instance, int showCommand);

private:
    using ThemeMode = settings::Theme;

    struct FileStamp {
        FILETIME writeTime = {};
        ULONGLONG size = 0;
        bool valid = false;
    };

    // A tab keeps only what the tab strip and the file watcher need. The
    // sanitized package of the active tab is the only document data held, and
    // a background tab is read from disk again when it is selected.
    struct Tab {
        unsigned id = 0;
        std::wstring path;
        std::wstring fileName;
        unsigned generation = 0;
        bool shown = false;
        FileStamp loaded;
        FileStamp pending;
        ULONGLONG pendingSince = 0;
        bool missingReported = false;
        // By which its reading place is kept (core/Places.h).
        places::Keys placeKeys;
    };

    static constexpr UINT_PTR kFilePollTimer = 1;
    static constexpr UINT_PTR kSmokeTimer = 2;
    static constexpr UINT_PTR kExitAfterRenderTimer = 3;
    static constexpr UINT kFilePollIntervalMs = 500;
    static constexpr UINT kSmokeTimeoutMs = 18000;
    static constexpr UINT kOpenPendingMessage = WM_APP + 1;
    static constexpr UINT kRecreateWebViewMessage = WM_APP + 2;
    // An update check finished; the answer waits in updateMailbox_. The
    // message carries nothing, so one posted by another process does no harm.
    static constexpr UINT kUpdateFinishedMessage = WM_APP + 3;
    static constexpr UINT kUpdateCheckMessage = WM_APP + 4;
    static constexpr std::size_t kMaximumTabs = 64;
    static constexpr std::size_t kMaximumRecent = 10;

    static FileStamp ReadStamp(const std::wstring& path);
    static bool SameStamp(const FileStamp& left, const FileStamp& right);

    static LRESULT CALLBACK WindowProcedure(
        HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT HandleWindowMessage(UINT message, WPARAM wParam, LPARAM lParam);

    bool CreateMainWindow(int showCommand);
    void InitializeWebView();
    void ConfigureWebView();
    void ResizeWebView();
    void NavigateToReader();
    void OpenDroppedFile(const std::wstring& path);
    void RecreateWebView();
    void HandleProcessFailed(COREWEBVIEW2_PROCESS_FAILED_KIND kind);
    void SetMinimized(bool minimized);
    void Fail(const interface_text::NativeText& message);

    bool ReceiveOpenRequest(const COPYDATASTRUCT* data);
    void OpenDocuments(const std::vector<std::wstring>& paths);
    void ActivateTab(unsigned id);
    void CloseTab(unsigned id);
    void ShowActiveTab(bool automaticReload);
    void ClearPackage();
    Tab* FindTab(unsigned id);
    Tab* ActiveTab();
    void HandleAppRequest(ICoreWebView2WebResourceRequestedEventArgs* arguments);
    template <typename Respond>
    void ServeAsset(
        const std::string& uri, const Respond& respond, const std::wstring& commonHeaders);

    void OpenDocumentDialog();
    void PollActiveTab();
    void UpdateTitle();

    void PostJson(const std::string& json);
    void SendHost();
    void SendTheme();
    void SendTabs();
    void SendEmpty();
    void SendStatus(std::string_view message, const char* tone = "info");

    // The optional update check (docs/update-check.md).
    void DetectInstallSource();
    // Whether this copy is registered for Word documents and already their
    // default (core/FirstRun.h), and the first-run panel.
    void DetectDefaultApp();
    void OpenDefaultApps();
    void OnFirstPageShown();
    void MaybeShowFirstRun();
    std::wstring FirstRunKey() const;
    bool ReadFirstRunRecord() const;
    bool SaveFirstRun() const;
    void SendUpdate();
    void MaybeCheckForUpdate();
    void FinishUpdateCheck(const std::string* body);
    // The update values live in the user's settings, the test store key, or
    // memory (core/UpdateCheck.h). Each change writes only its own value,
    // and the values are read again before a check, so a newer value another
    // process wrote is never overwritten. WriteUpdateValue is false when the
    // value could not be saved.
    bool WriteUpdateValue(const wchar_t* name) const;
    void ReloadUpdateValues();
    void RefreshUpdateValues();
    void ReadUpdateValues(const std::wstring& keyPath);
    // The install source beyond the Store, told only when a notice is about
    // to be shown, so start-up probes no package manager folder.
    void EnsureInstallClassified();
    void ReceiveUpdateAnswer();
    void OpenRelease(const std::string& version);
    void DismissUpdate(const std::string& version);
    void HandleWebMessage(ICoreWebView2WebMessageReceivedEventArgs* arguments);
    void HandleRendered(const host_json::Object& message, bool failed);
    void HandleLink(const std::string& href);
    void OpenInEditor(unsigned tabId);

    void StartSmokeProbe();
    void CompleteSmoke(bool success, const std::string& detail);

    void LoadSettings();
    void SaveSettings() const;
    void AddRecent(const std::wstring& path);
    void ApplyWindowTheme();
    bool EffectiveDarkTheme() const;
    settings::Rgb WindowCanvas() const;
    const char* ThemeName() const;
    // The interface language ("en", "zh-CN", "ja", or "ru") and the host's own
    // strings in it.
    const char* InterfaceLanguage() const;
    std::wstring Text(const interface_text::NativeText& text) const;
    std::wstring ReaderUrl() const;

    HINSTANCE instance_ = nullptr;
    HWND window_ = nullptr;
    std::wstring assetDirectory_;
    std::vector<std::wstring> pendingPaths_;
    bool smokeTest_ = false;
    bool smokeComplete_ = false;
    bool smokeProbeStarted_ = false;
    int exitCode_ = 0;
    unsigned smokeRenderMs_ = 0;
    bool firstRenderSeen_ = false;
    std::optional<unsigned> exitAfterRenderMs_;
    std::uint64_t lastCoreMs_ = 0;

    Microsoft::WRL::ComPtr<ICoreWebView2Environment> environment_;
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller_;
    Microsoft::WRL::ComPtr<ICoreWebView2> webView_;

    std::vector<Tab> tabs_;
    unsigned activeTab_ = 0;
    unsigned nextTabId_ = 1;

    // The sanitized package of the active tab, answered from memory at
    // https://app.leandoc.invalid/pkg/<tab>/<generation>/document.docx.
    std::string package_;
    unsigned packageTab_ = 0;
    unsigned packageGeneration_ = 0;

    bool readerReady_ = false;
    bool minimized_ = false;
    bool themeChangedWhileMinimized_ = false;
    ULONGLONG recoveryWindowStart_ = 0;
    unsigned recoveriesInWindow_ = 0;

    ThemeMode theme_ = ThemeMode::System;
    settings::PageColor pageColor_ = settings::PageColor::Paper;
    std::string view_ = "page";
    settings::Language language_ = settings::Language::System;
    std::string systemLanguage_;
    std::vector<std::wstring> recent_;
    // Where the user stopped in each document.
    places::File places_;
    EditorChoice editor_;
    settings::WebEditor webEditor_ = settings::WebEditor::Word;

    // Update check: where this copy came from (the Store has no check), the
    // saved choice (off unless the user turns it on), when the last check
    // started, the version the user dismissed, and what this session found.
    update::InstallSource installSource_ = update::InstallSource::Unknown;
    bool updateEnabled_ = false;
    std::int64_t updateLastCheck_ = 0;
    std::string updateDismissed_;
    std::optional<update::Version> updateFound_;
    bool firstPageShown_ = false;
    bool updateStarted_ = false;
    std::optional<update::LocalEndpoint> updateEndpoint_;
    std::optional<std::int64_t> updateNow_;
    // In test mode the update values never come from or go to
    // HKCU\Software\LeanDoc: they use HKCU\Software\LeanDoc-tests\<store>
    // (updateStoreKey_) or stay in memory.
    update::LaunchRules updateRules_;
    std::wstring updateStoreKey_;
    bool installClassified_ = false;
    std::shared_ptr<UpdateMailbox> updateMailbox_ = std::make_shared<UpdateMailbox>();
    // Bumped each time the user turns the check off; an answer to a request
    // started before is dropped, even if the check is on again.
    std::uint64_t updateGeneration_ = 0;
    std::uint64_t updateRequestGeneration_ = 0;
    // The default app: registered per-user install or Store package, its
    // application user model ID (Store), and whether .docx opens LeanDoc.
    bool defaultAppRegistered_ = false;
    bool defaultAppPackaged_ = false;
    std::string appUserModelId_;
    bool alreadyDefault_ = false;
    // The first run, recorded once in the user's settings, or in test mode
    // only in HKCU\Software\LeanDoc-tests\<--first-run-store>. The record
    // is read after the first page, once a launch.
    std::wstring firstRunStoreKey_;
    bool firstRunHandled_ = false;
};

}  // namespace leandoc::windows_host
