#include "LinuxApp.h"

#include <gio/gdesktopappinfo.h>
#include <gio/gio.h>
#include <libsoup/soup.h>
#include <sys/stat.h>
#if defined(__GLIBC__)
#include <malloc.h>
#endif

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <ctime>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

#include "Timing.h"
#include "core/Links.h"

namespace leandoc::linux_host {
namespace {

constexpr char kScheme[] = "leandoc";
constexpr char kAppHost[] = "app";
constexpr char kAppOrigin[] = "leandoc://app";
constexpr char kReaderUrl[] = "leandoc://app/reader.html";
constexpr char kPackagePrefix[] = "leandoc://app/pkg/";
constexpr char kSelfDesktopId[] = "io.github.abooodbah.leandoc.desktop";
constexpr char kDocxContentType[] =
    "application/vnd.openxmlformats-officedocument.wordprocessingml.document";
constexpr std::uint64_t kMaximumAssetBytes = 64ull * 1024ull * 1024ull;
constexpr std::size_t kMaximumMessageBytes = 65536;
constexpr std::size_t kMaximumRecent = 10;
constexpr std::size_t kMaximumTabs = 64;
// Memory pressure for the web process: release at a third of this limit
// (conservative) and collect harder at half (strict), WebKit's default
// shares. See Initialize().
constexpr guint kWebProcessMemoryLimitMiB = 300;
constexpr double kMemoryPressurePollSeconds = 5.0;
constexpr guint kHeapTrimDelaySeconds = 3;

#ifndef LEANDOC_INSTALL_ASSETS_DIR
#define LEANDOC_INSTALL_ASSETS_DIR "/usr/share/leandoc/assets"
#endif

#ifndef LEANDOC_VERSION
#define LEANDOC_VERSION "0.0.0"
#endif

std::string LowercaseAscii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](char character) {
        return character >= 'A' && character <= 'Z'
                   ? static_cast<char>(character - 'A' + 'a')
                   : character;
    });
    return value;
}

bool ParseUnsigned(std::string_view text, unsigned& value) {
    if (text.empty() || text.size() > 9 || text.front() == '0') {
        return false;
    }
    unsigned parsed = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), parsed);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size()) {
        return false;
    }
    value = parsed;
    return true;
}

std::filesystem::path ResolveAssetRoot() {
    const char* overridePath = g_getenv("LEANDOC_ASSETS_DIR");
    if (overridePath != nullptr && overridePath[0] != '\0') {
        return std::filesystem::path(overridePath);
    }
    const std::filesystem::path installed(LEANDOC_INSTALL_ASSETS_DIR);
    std::error_code error;
    if (std::filesystem::is_regular_file(installed / "reader.html", error)) {
        return installed;
    }
    error.clear();
    const auto executable = std::filesystem::read_symlink("/proc/self/exe", error);
    if (!error) {
        const auto adjacent =
            executable.parent_path().parent_path() / "share" / "leandoc" / "assets";
        if (std::filesystem::is_regular_file(adjacent / "reader.html", error)) {
            return adjacent;
        }
    }
    return installed;
}

std::string DisplayName(const std::filesystem::path& path) {
    if (path.empty()) {
        return {};
    }
    char* display = g_filename_display_name(path.c_str());
    if (display == nullptr) {
        return path.string();
    }
    std::string result(display);
    g_free(display);
    return result;
}

std::filesystem::path CanonicalPath(const std::filesystem::path& path) {
    std::error_code error;
    const auto absolute = std::filesystem::absolute(path, error);
    if (error) {
        return path;
    }
    const auto canonical = std::filesystem::weakly_canonical(absolute, error);
    return error ? absolute.lexically_normal() : canonical;
}

std::filesystem::path SettingsFilePath() {
    return std::filesystem::path(g_get_user_config_dir()) / "leandoc" / "settings.ini";
}

// $XDG_STATE_HOME/leandoc/places.txt. A test run never reads or writes the
// user's own: it keeps places in $LEANDOC_TEST_DATA_DIR or not at all.
places::File PlacesFile(bool testRun) {
    if (testRun) {
        const char* folder = g_getenv("LEANDOC_TEST_DATA_DIR");
        return folder == nullptr || folder[0] == '\0'
                   ? places::File()
                   : places::File(std::filesystem::path(folder) / "places.txt");
    }
    return places::File(std::filesystem::path(g_get_user_state_dir()) / "leandoc" / "places.txt");
}

}  // namespace

// A test store must never be the user's own settings file
// (core/UpdateCheck.h): not by its path, a symbolic link, or a hard link.
bool IsUserSettingsFile(const std::string& path) {
    std::error_code error;
    const auto store = std::filesystem::weakly_canonical(std::filesystem::path(path), error);
    std::error_code settingsError;
    const auto settings = std::filesystem::weakly_canonical(SettingsFilePath(), settingsError);
    if (!error && !settingsError && store == settings) {
        return true;
    }
    std::error_code sameError;
    return std::filesystem::equivalent(std::filesystem::path(path), SettingsFilePath(), sameError) && !sameError;
}

namespace {

std::optional<const char*> AssetContentType(const std::filesystem::path& path) {
    const std::string extension = LowercaseAscii(path.extension().string());
    static constexpr std::array<std::pair<std::string_view, const char*>, 10> kTypes = {{
        {".html", "text/html"},
        {".css", "text/css"},
        {".js", "text/javascript"},
        {".mjs", "text/javascript"},
        {".json", "application/json"},
        {".woff2", "font/woff2"},
        {".woff", "font/woff"},
        {".ttf", "font/ttf"},
        {".svg", "image/svg+xml"},
        {".png", "image/png"},
    }};
    for (const auto& [suffix, type] : kTypes) {
        if (extension == suffix) {
            return type;
        }
    }
    return std::nullopt;
}

// Answers a scheme request with a status and an optional body. Every answer
// carries no-store and nosniff, so nothing is cached or reinterpreted. WebKit
// treats fetch() and fonts on a custom scheme as CORS requests, so each answer
// names the app origin itself, never "*", as the one allowed origin.
void FinishResponse(
    WebKitURISchemeRequest* request,
    GInputStream* stream,
    gint64 length,
    guint status,
    const char* contentType) {
    GInputStream* body = stream;
    if (body == nullptr) {
        body = g_memory_input_stream_new();
        length = 0;
    } else {
        g_object_ref(body);
    }
    WebKitURISchemeResponse* response = webkit_uri_scheme_response_new(body, length);
    g_object_unref(body);
    webkit_uri_scheme_response_set_status(response, status, nullptr);
    if (contentType != nullptr) {
        webkit_uri_scheme_response_set_content_type(response, contentType);
    }
    SoupMessageHeaders* headers = soup_message_headers_new(SOUP_MESSAGE_HEADERS_RESPONSE);
    soup_message_headers_append(headers, "Cache-Control", "no-store");
    soup_message_headers_append(headers, "X-Content-Type-Options", "nosniff");
    soup_message_headers_append(headers, "Access-Control-Allow-Origin", kAppOrigin);
    if (contentType != nullptr) {
        // Headers replace the response's own type, so it is repeated here.
        soup_message_headers_append(headers, "Content-Type", contentType);
    }
    webkit_uri_scheme_response_set_http_headers(response, headers);
    webkit_uri_scheme_request_finish_with_response(request, response);
    g_object_unref(response);
}

void FinishNotFound(WebKitURISchemeRequest* request) {
    FinishResponse(request, nullptr, 0, 404, "text/plain");
}

// Splits leandoc://app/<path> into its decoded path, rejecting other origins,
// NUL bytes, backslashes, and dot segments.
bool DecodeAppPath(const char* uri, std::string& decodedPath) {
    if (uri == nullptr || LowercaseAscii(uri).find("%00") != std::string::npos) {
        return false;
    }
    GError* error = nullptr;
    GUri* parsed = g_uri_parse(uri, G_URI_FLAGS_NONE, &error);
    if (parsed == nullptr) {
        g_clear_error(&error);
        return false;
    }
    const char* scheme = g_uri_get_scheme(parsed);
    const char* host = g_uri_get_host(parsed);
    const char* path = g_uri_get_path(parsed);
    const bool originMatches =
        scheme != nullptr && host != nullptr && path != nullptr &&
        g_ascii_strcasecmp(scheme, kScheme) == 0 &&
        g_ascii_strcasecmp(host, kAppHost) == 0 && g_uri_get_port(parsed) == -1;
    if (!originMatches) {
        g_uri_unref(parsed);
        return false;
    }
    char* decoded = g_uri_unescape_string(path, nullptr);
    g_uri_unref(parsed);
    if (decoded == nullptr) {
        return false;
    }
    decodedPath = decoded;
    g_free(decoded);
    if (decodedPath.empty() || decodedPath.front() != '/' ||
        decodedPath.find('\\') != std::string::npos) {
        return false;
    }
    std::size_t start = 1;
    while (start <= decodedPath.size()) {
        const std::size_t end = decodedPath.find('/', start);
        const std::string_view segment = std::string_view(decodedPath).substr(
            start, end == std::string::npos ? std::string::npos : end - start);
        if (segment == "." || segment == "..") {
            return false;
        }
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return true;
}

// Splits a GKeyFile list value on unescaped ';' and undoes "\;" and "\\".
// The [Updates] group, in the user's settings.ini or in a test store. The
// update check is off unless the file says true.
void ReadUpdateValues(GKeyFile* file, bool* enabled, std::int64_t* last, std::string* dismissed) {
    *enabled = g_key_file_get_boolean(file, "Updates", "Check", nullptr) == TRUE;
    *last = g_key_file_get_int64(file, "Updates", "LastCheck", nullptr);
    if (char* value = g_key_file_get_string(file, "Updates", "Dismissed", nullptr)) {
        if (update::ParseVersion(value)) {
            *dismissed = value;
        }
        g_free(value);
    }
}

// Writes a key file whole, creating its folder. False when it could not.
bool WriteKeyFile(GKeyFile* file, const std::filesystem::path& path) {
    if (g_mkdir_with_parents(path.parent_path().c_str(), 0700) != 0) {
        return false;
    }
    gsize length = 0;
    char* data = g_key_file_to_data(file, &length, nullptr);
    if (data == nullptr) {
        return false;
    }
    const bool written =
        g_file_set_contents(path.c_str(), data, static_cast<gssize>(length), nullptr) == TRUE;
    g_free(data);
    return written;
}

// Loads a key file that may not exist yet. False when a file is there but
// is not a key file, so it is neither read nor written over.
bool LoadKeyFile(GKeyFile* file, const std::filesystem::path& path) {
    GError* error = nullptr;
    if (g_key_file_load_from_file(file, path.c_str(), G_KEY_FILE_KEEP_COMMENTS, &error)) {
        return true;
    }
    const bool missing = g_error_matches(error, G_FILE_ERROR, G_FILE_ERROR_NOENT);
    g_clear_error(&error);
    return missing;
}

std::vector<std::string> SplitKeyFileList(std::string_view raw) {
    std::vector<std::string> entries;
    std::string current;
    for (std::size_t index = 0; index < raw.size(); ++index) {
        const char character = raw[index];
        if (character == '\\' && index + 1 < raw.size()) {
            current.push_back(raw[++index]);
        } else if (character == ';') {
            entries.push_back(current);
            current.clear();
        } else {
            current.push_back(character);
        }
    }
    if (!current.empty()) {
        entries.push_back(current);
    }
    return entries;
}

// Reads one string property of a reader message, bounded in length.
std::optional<std::string> StringProperty(JSCValue* object, const char* name) {
    JSCValue* value = jsc_value_object_get_property(object, name);
    std::optional<std::string> result;
    if (value != nullptr && jsc_value_is_string(value)) {
        char* text = jsc_value_to_string(value);
        if (text != nullptr) {
            std::string copied(text);
            if (copied.size() <= 32768) {
                result = std::move(copied);
            }
            g_free(text);
        }
    }
    g_clear_object(&value);
    return result;
}

std::optional<bool> BoolProperty(JSCValue* object, const char* name) {
    JSCValue* value = jsc_value_object_get_property(object, name);
    std::optional<bool> result;
    if (value != nullptr && jsc_value_is_boolean(value)) {
        result = jsc_value_to_boolean(value) == TRUE;
    }
    g_clear_object(&value);
    return result;
}

std::optional<unsigned> UnsignedProperty(JSCValue* object, const char* name) {
    JSCValue* value = jsc_value_object_get_property(object, name);
    std::optional<unsigned> result;
    if (value != nullptr && jsc_value_is_number(value)) {
        const double number = jsc_value_to_double(value);
        if (number >= 0 && number <= 4294967295.0 &&
            number == static_cast<double>(static_cast<unsigned>(number))) {
            result = static_cast<unsigned>(number);
        }
    }
    g_clear_object(&value);
    return result;
}

void AppendJson(std::string& json, std::string_view value) {
    core::AppendJsonString(json, value);
}

// Measured once at the first open: the reader asks for the label in "host".
EditorCandidates DiscoverEditors() {
    EditorCandidates candidates;
    for (const char* program : {"libreoffice", "soffice"}) {
        char* found = g_find_program_in_path(program);
        if (found != nullptr) {
            candidates.libreOffice = found;
            g_free(found);
            break;
        }
    }
    if (candidates.libreOffice.empty()) {
        GDesktopAppInfo* writer = g_desktop_app_info_new("libreoffice-writer.desktop");
        if (writer != nullptr) {
            candidates.libreOffice = "libreoffice-writer.desktop";
            candidates.libreOfficeIsDesktopId = true;
            g_object_unref(writer);
        }
    }
    GAppInfo* fallback = g_app_info_get_default_for_type(kDocxContentType, FALSE);
    if (fallback != nullptr) {
        const char* id = g_app_info_get_id(fallback);
        if (id != nullptr) {
            candidates.defaultApp = id;
            candidates.defaultIsSelf = g_strcmp0(id, kSelfDesktopId) == 0;
            const char* name = g_app_info_get_display_name(fallback);
            candidates.defaultAppName = name == nullptr ? "" : name;
        }
        g_object_unref(fallback);
    }
    return candidates;
}

// The default application for the file's own content type, or nothing when
// there is none or it is LeanDoc itself.
GAppInfo* DefaultAppForFile(const std::filesystem::path& path) {
    GFile* file = g_file_new_for_path(path.c_str());
    GFileInfo* info = g_file_query_info(
        file, G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE, G_FILE_QUERY_INFO_NONE, nullptr, nullptr);
    g_object_unref(file);
    char* contentType = nullptr;
    if (info != nullptr) {
        const char* type = g_file_info_get_content_type(info);
        contentType = type == nullptr ? nullptr : g_strdup(type);
        g_object_unref(info);
    }
    if (contentType == nullptr) {
        contentType = g_content_type_guess(path.c_str(), nullptr, 0, nullptr);
    }
    GAppInfo* app = contentType == nullptr ? nullptr
                                           : g_app_info_get_default_for_type(contentType, FALSE);
    g_free(contentType);
    if (app != nullptr && g_strcmp0(g_app_info_get_id(app), kSelfDesktopId) == 0) {
        g_clear_object(&app);
    }
    return app;
}

}  // namespace

LinuxApp* LinuxApp::Create(
    GtkApplication* application,
    const HostOptions& options,
    int* smokeExitCode) {
    auto* instance = new LinuxApp(application, options, smokeExitCode);
    instance->Initialize();
    return instance;
}

LinuxApp::LinuxApp(
    GtkApplication* application, const HostOptions& options, int* smokeExitCode)
    : application_(application),
      assetRoot_(ResolveAssetRoot()),
      updateStore_(options.updateStore),
      firstRunStore_(options.firstRunStore),
      updateEndpoint_(options.updateEndpoint),
      updateNow_(options.updateNow),
      smokeTest_(options.smokeTest),
      exitAfterRenderMs_(options.exitAfterRenderMs),
      smokeExitCode_(smokeExitCode),
      testScript_(options.testScript) {
    // Test mode: a smoke test or any test hook (core/UpdateCheck.h).
    const bool testHook = TimingEnabled() || exitAfterRenderMs_.has_value() || testScript_.has_value() ||
                          updateEndpoint_.has_value() || updateNow_.has_value() || updateStore_.has_value() ||
                          firstRunStore_.has_value();
    updateRules_ = update::RulesForLaunch(smokeTest_, testHook, updateEndpoint_.has_value(),
                                          updateStore_.has_value());
    places_ = PlacesFile(smokeTest_ || testHook);
}

LinuxApp::~LinuxApp() {
    if (reloadTimer_ != 0) {
        g_source_remove(reloadTimer_);
    }
    if (smokeTimeout_ != 0) {
        g_source_remove(smokeTimeout_);
    }
    if (exitTimer_ != 0) {
        g_source_remove(exitTimer_);
    }
    if (scriptTimer_ != 0) {
        g_source_remove(scriptTimer_);
    }
    if (scriptDeadline_ != 0) {
        g_source_remove(scriptDeadline_);
    }
    if (focusRestore_ != 0) {
        g_source_remove(focusRestore_);
    }
    if (heapTrimTimer_ != 0) {
        g_source_remove(heapTrimTimer_);
    }
    if (firstPageIdle_ != 0) {
        g_source_remove(firstPageIdle_);
    }
    if (scriptCancel_ != nullptr) {
        // Pending script reads and evaluations finish as cancelled and never
        // touch this object again.
        g_cancellable_cancel(scriptCancel_);
        g_clear_object(&scriptCancel_);
    }
    if (updateCancel_ != nullptr) {
        // An update check still in flight finishes as cancelled and never
        // touches this object again.
        g_cancellable_cancel(updateCancel_);
        g_clear_object(&updateCancel_);
    }
    g_clear_object(&scriptStream_);
    ClearPackage();
    g_clear_object(&directoryMonitor_);
    g_clear_object(&contentManager_);
    g_clear_object(&networkSession_);
    g_clear_object(&webContext_);
    g_clear_object(&windowCss_);
}

void LinuxApp::Initialize() {
    LoadSettings();
    ResolveEditor();

    window_ = gtk_application_window_new(application_);
    gtk_window_set_default_size(GTK_WINDOW(window_), 1120, 820);
    gtk_widget_set_size_request(window_, 640, 480);
    g_object_weak_ref(G_OBJECT(window_), OnWindowFinalized, this);
    if (TimingEnabled()) {
        g_signal_connect(window_, "map", G_CALLBACK(OnWindowMapped), this);
    }
    UpdateTitle();

    // Dropped files open as tabs. The capture phase sees the drop before the
    // web view, which would otherwise try to navigate to the file.
    GtkDropTarget* drop = gtk_drop_target_new(GDK_TYPE_FILE_LIST, GDK_ACTION_COPY);
    gtk_event_controller_set_propagation_phase(
        GTK_EVENT_CONTROLLER(drop), GTK_PHASE_CAPTURE);
    g_signal_connect(drop, "drop", G_CALLBACK(OnDrop), this);
    gtk_widget_add_controller(window_, GTK_EVENT_CONTROLLER(drop));

    // The window is shown before the web view exists: creating the web
    // context and starting its processes would otherwise delay the first
    // frame (P-01). Its background matches the reader's until the web view
    // paints.
    ApplyWindowBackground();
    gtk_window_present(GTK_WINDOW(window_));

    // A closed or replaced document leaves its parse and layout garbage in
    // the web process until JavaScriptCore next collects, which an idle
    // reader never triggers: opening and closing a 300-page report thirty
    // times grew the tree by a fifth (M-06). WebKit's memory pressure handler
    // releases caches and collects when the web process passes a share of
    // this limit, checked every few seconds. Nothing is ever killed.
    WebKitMemoryPressureSettings* pressure = webkit_memory_pressure_settings_new();
    webkit_memory_pressure_settings_set_memory_limit(pressure, kWebProcessMemoryLimitMiB);
    webkit_memory_pressure_settings_set_poll_interval(pressure, kMemoryPressurePollSeconds);
    webContext_ = WEBKIT_WEB_CONTEXT(g_object_new(
        WEBKIT_TYPE_WEB_CONTEXT, "memory-pressure-settings", pressure, nullptr));
    webkit_memory_pressure_settings_free(pressure);
    webkit_web_context_set_cache_model(webContext_, WEBKIT_CACHE_MODEL_DOCUMENT_VIEWER);
    webkit_web_context_register_uri_scheme(webContext_, kScheme, OnScheme, this, nullptr);
    WebKitSecurityManager* security = webkit_web_context_get_security_manager(webContext_);
    // Not registered as a local scheme: WebKit refuses to load blob: URLs
    // from a local origin, and docx-preview serves every image as a blob:
    // URL, so each picture showed as an empty frame. A local origin could
    // also read file: URLs, which the reader never needs.
    webkit_security_manager_register_uri_scheme_as_secure(security, kScheme);

    networkSession_ = webkit_network_session_new_ephemeral();
    contentManager_ = webkit_user_content_manager_new();
    g_signal_connect(
        contentManager_, "script-message-received::leandoc",
        G_CALLBACK(OnScriptMessage), this);
    if (!webkit_user_content_manager_register_script_message_handler(
            contentManager_, "leandoc", nullptr)) {
        g_warning("LeanDoc could not register its WebKit message handler.");
    }
    if (smokeTest_) {
        smokeTimeout_ = g_timeout_add_seconds(18, OnSmokeTimeout, this);
        // The smoke check counts Content Security Policy violations from the
        // first script onwards.
        WebKitUserScript* probe = webkit_user_script_new(
            "window.__leandocCspViolations = 0;"
            "document.addEventListener('securitypolicyviolation', function () {"
            "  window.__leandocCspViolations += 1; });",
            WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,
            WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,
            nullptr, nullptr);
        webkit_user_content_manager_add_script(contentManager_, probe);
        webkit_user_script_unref(probe);
    }

    WebKitSettings* settings = webkit_settings_new();
    webkit_settings_set_enable_javascript(settings, TRUE);
    webkit_settings_set_enable_developer_extras(settings, FALSE);
    webkit_settings_set_javascript_can_open_windows_automatically(settings, FALSE);
    webkit_settings_set_allow_file_access_from_file_urls(settings, FALSE);
    webkit_settings_set_allow_universal_access_from_file_urls(settings, FALSE);
    webkit_settings_set_enable_html5_local_storage(settings, FALSE);
    webkit_settings_set_enable_html5_database(settings, FALSE);
    webkit_settings_set_enable_page_cache(settings, FALSE);
    webkit_settings_set_enable_webgl(settings, FALSE);
    webkit_settings_set_enable_webaudio(settings, FALSE);
    webkit_settings_set_enable_media(settings, FALSE);
    // The smoke test prints reader console messages, which CI logs keep.
    webkit_settings_set_enable_write_console_messages_to_stdout(settings, smokeTest_);

    webView_ = WEBKIT_WEB_VIEW(g_object_new(
        WEBKIT_TYPE_WEB_VIEW,
        "web-context", webContext_,
        "network-session", networkSession_,
        "user-content-manager", contentManager_,
        "settings", settings,
        nullptr));
    g_object_unref(settings);

    ConfigureWebView();
    ApplyWindowTheme();
    gtk_window_set_child(GTK_WINDOW(window_), GTK_WIDGET(webView_));
    // The window was shown before the web view existed, so the web view must
    // take the keyboard focus itself.
    gtk_widget_grab_focus(GTK_WIDGET(webView_));
    // The web view is the window's only widget, but GTK's own focus keys can
    // still move the focus off it: Ctrl+Tab moves it to a hidden text view
    // inside the web view, and the keyboard then reaches nothing until a
    // click. The focus goes back to the web view whenever that happens.
    g_signal_connect(window_, "notify::focus-widget", G_CALLBACK(OnFocusWidgetChanged), this);
    NavigateToReader();
}

void LinuxApp::OnFocusWidgetChanged(GObject*, GParamSpec*, gpointer data) {
    auto* self = static_cast<LinuxApp*>(data);
    if (self->webView_ == nullptr || self->focusRestore_ != 0) {
        return;
    }
    GtkWidget* focus = gtk_window_get_focus(GTK_WINDOW(self->window_));
    GtkWidget* view = GTK_WIDGET(self->webView_);
    // A popover (the context menu) may hold the focus. Any other widget
    // inside the web view, such as the hidden text view GTK's Ctrl+Tab
    // moves to, takes the keys away from the page.
    if (focus == view || (focus != nullptr && gtk_widget_get_ancestor(focus, GTK_TYPE_POPOVER) != nullptr)) {
        return;
    }
    self->focusRestore_ = g_idle_add(OnRestoreFocus, self);
}

gboolean LinuxApp::OnRestoreFocus(gpointer data) {
    auto* self = static_cast<LinuxApp*>(data);
    self->focusRestore_ = 0;
    if (self->webView_ != nullptr) {
        gtk_widget_grab_focus(GTK_WIDGET(self->webView_));
    }
    return G_SOURCE_REMOVE;
}

void LinuxApp::ConfigureWebView() {
    g_signal_connect(webView_, "decide-policy", G_CALLBACK(OnDecidePolicy), this);
    g_signal_connect(webView_, "create", G_CALLBACK(OnCreateWebView), this);
    g_signal_connect(webView_, "permission-request", G_CALLBACK(OnPermissionRequest), this);
    g_signal_connect(
        webView_, "query-permission-state", G_CALLBACK(OnQueryPermissionState), this);
    g_signal_connect(
        networkSession_, "download-started", G_CALLBACK(OnDownloadStarted), this);
    g_signal_connect(webView_, "script-dialog", G_CALLBACK(OnScriptDialog), this);
    g_signal_connect(webView_, "run-file-chooser", G_CALLBACK(OnRunFileChooser), this);
    g_signal_connect(webView_, "enter-fullscreen", G_CALLBACK(OnEnterFullscreen), this);
    g_signal_connect(webView_, "print", G_CALLBACK(OnPrint), this);
    g_signal_connect(
        webView_, "web-process-terminated", G_CALLBACK(OnWebProcessTerminated), this);
    g_signal_connect(webView_, "context-menu", G_CALLBACK(OnContextMenu), this);
}

void LinuxApp::NavigateToReader() {
    readerReady_ = false;
    // reader.html?lang=<language>, so the first paint is translated.
    webkit_web_view_load_uri(
        webView_, settings::ReaderUrl(kReaderUrl, language_, systemLanguage_).c_str());
}

const char* LinuxApp::InterfaceLanguage() const {
    return settings::ResolveInterfaceLanguage(language_, systemLanguage_);
}

const char* LinuxApp::Text(const interface_text::NativeText& text) const {
    return interface_text::Localized(text, InterfaceLanguage());
}

void LinuxApp::ResolveEditor() {
    editor_ = ChooseEditor(DiscoverEditors(), webEditor_);
}

void LinuxApp::Present() {
    if (window_ != nullptr) {
        gtk_window_present(GTK_WINDOW(window_));
    }
}

LinuxApp::Tab* LinuxApp::FindTab(unsigned id) {
    const auto found = std::find_if(
        tabs_.begin(), tabs_.end(), [id](const Tab& tab) { return tab.id == id; });
    return found == tabs_.end() ? nullptr : &*found;
}

LinuxApp::Tab* LinuxApp::ActiveTab() {
    return activeTab_ == 0 ? nullptr : FindTab(activeTab_);
}

void LinuxApp::OpenPaths(const std::vector<std::filesystem::path>& paths) {
    // Tabs are created from paths alone. Only the tab that ends up active is
    // read, so opening twenty files costs one render.
    unsigned selected = 0;
    for (const auto& requested : paths) {
        if (requested.empty()) {
            continue;
        }
        const std::filesystem::path path = CanonicalPath(requested);
        const auto existing = std::find_if(
            tabs_.begin(), tabs_.end(), [&path](const Tab& tab) { return tab.path == path; });
        if (existing != tabs_.end()) {
            selected = existing->id;
            continue;
        }
        if (tabs_.size() >= kMaximumTabs) {
            SendStatus("LeanDoc keeps at most 64 tabs. Close one to open more.", "warning");
            break;
        }
        Tab tab;
        tab.id = nextTabId_++;
        tab.path = path;
        tab.name = DisplayName(path.filename());
        tabs_.push_back(std::move(tab));
        selected = tabs_.back().id;
    }
    if (selected != 0) {
        ActivateTab(selected);
    }
}

void LinuxApp::ActivateTab(unsigned id) {
    if (FindTab(id) == nullptr) {
        return;
    }
    activeTab_ = id;
    UpdateTitle();
    if (!readerReady_) {
        StartEarlyOpen(*FindTab(id));
        return;  // The reader's "ready" message shows the active tab.
    }
    SendTabs();
    ShowActiveTab(false);
}

void LinuxApp::CloseTab(unsigned id) {
    const auto found = std::find_if(
        tabs_.begin(), tabs_.end(), [id](const Tab& tab) { return tab.id == id; });
    if (found == tabs_.end()) {
        return;
    }
    const bool wasActive = found->id == activeTab_;
    const auto index = static_cast<std::size_t>(std::distance(tabs_.begin(), found));
    tabs_.erase(found);
    if (!wasActive) {
        SendTabs();
        return;
    }
    // Like a browser, select the tab that slid into the closed one's place.
    activeTab_ = tabs_.empty() ? 0 : tabs_[std::min(index, tabs_.size() - 1)].id;
    UpdateTitle();
    SendTabs();
    ShowActiveTab(false);
}

void LinuxApp::ClearPackage() {
    if (package_ != nullptr) {
        g_bytes_unref(package_);
        package_ = nullptr;
        ScheduleHeapTrim();
    }
    packageTab_ = 0;
    packageGeneration_ = 0;
}

// Reading and sanitizing a document allocates and frees tens of MiB on the
// main heap. glibc keeps freed pages below the top of the heap, so on some
// systems the UI process kept 25 to 35 MiB it no longer used (M-06 to M-08 on
// the CI runner). A few seconds after a document is shown or dropped, the
// free pages go back to the system. One timer, never periodic.
void LinuxApp::ScheduleHeapTrim() {
#if defined(__GLIBC__)
    if (heapTrimTimer_ != 0) {
        g_source_remove(heapTrimTimer_);
    }
    heapTrimTimer_ = g_timeout_add_seconds(kHeapTrimDelaySeconds, OnHeapTrim, this);
#endif
}

gboolean LinuxApp::OnHeapTrim(gpointer data) {
    auto* self = static_cast<LinuxApp*>(data);
    self->heapTrimTimer_ = 0;
#if defined(__GLIBC__)
    malloc_trim(0);
#endif
    return G_SOURCE_REMOVE;
}

// The web view needs a few hundred milliseconds to start and load the
// reader. The first document is read on a thread of its own in that time,
// so the reader's "ready" finds it done, or nearly.
void LinuxApp::StartEarlyOpen(const Tab& tab) {
    if (earlyOpen_) {
        return;  // One at a time; another document is read when it is shown.
    }
    const auto stamp = StampOf(tab.path);
    if (!stamp) {
        return;
    }
    if (TimingEnabled()) {
        TraceTiming(
            "document-requested",
            "tab=" + std::to_string(tab.id) +
                " generation=" + std::to_string(tab.generation + 1));
    }
#if defined(__GLIBC__)
    // The thread gets a heap of its own, and malloc_trim gives back only the
    // end of the main one. glibc also raises both limits below each time a
    // large block is freed, and the thread's heap then kept a 20 MB picture
    // package's memory. Fixed at their defaults, large blocks go back to the
    // system when they are freed, and so does the free end of any heap.
    mallopt(M_MMAP_THRESHOLD, 128 * 1024);
    mallopt(M_TRIM_THRESHOLD, 128 * 1024);
#endif
    try {
        earlyOpen_.emplace(EarlyOpen{
            tab.path, *stamp, std::async(std::launch::async, ReadDocument, tab.path)});
    } catch (const std::system_error&) {
        // No thread to be had: the document is read when it is shown.
    }
}

// The document read early, if it is the one to show and its file has not
// changed since. Anything else read early is dropped.
std::optional<LinuxApp::OpenedDocument> LinuxApp::TakeEarlyOpen(const Tab* tab) {
    if (!earlyOpen_) {
        return std::nullopt;
    }
    EarlyOpen early = std::move(*earlyOpen_);
    earlyOpen_.reset();
    OpenedDocument opened = early.result.get();
    if (tab == nullptr || tab->path != early.path || StampOf(tab->path) != early.stamp) {
        return std::nullopt;
    }
    return opened;
}

void LinuxApp::ShowActiveTab(bool automaticReload) {
    Tab* tab = ActiveTab();
    std::optional<OpenedDocument> early = TakeEarlyOpen(tab);
    if (tab == nullptr) {
        ClearPackage();
        g_clear_object(&directoryMonitor_);
        UpdateTitle();
        SendEmpty();
        return;
    }

    if (tab->rendererStopped) {
        ClearPackage();
        UpdateTitle();
        std::string json = "{\"type\":\"fallback\",\"tab\":";
        json += std::to_string(tab->id);
        json += ",\"generation\":";
        json += std::to_string(tab->generation);
        json += ",\"fileName\":\"";
        AppendJson(json, tab->name);
        json += "\",\"displayPath\":\"";
        AppendJson(json, DisplayName(tab->path));
        json += "\",\"report\":{\"ok\":false,\"kind\":\"docx\",\"errorCode\":"
                "\"renderer-stopped\",\"errorMessage\":\"\",\"features\":[],\"outline\":[]}}";
        SendJson(json);
        return;
    }

    if (!early) {
        if (TimingEnabled()) {
            TraceTiming(
                "document-requested",
                "tab=" + std::to_string(tab->id) +
                    " generation=" + std::to_string(tab->generation + 1));
        }
        early = ReadDocument(tab->path);
    }
    core::OpenResult result = std::move(early->result);
    lastCoreMs_ = early->coreMs;
    if (automaticReload && !result.ok && result.errorCode == "read-failed") {
        SendStatus(
            "The file is still changing or cannot be read. Keeping the last "
            "complete view.",
            "warning");
        return;
    }

    ++tab->generation;
    tab->shown = true;
    if (editor_.kind == EditorKind::Default) {
        SendHost();
    }
    WatchActiveTab();
    UpdateTitle();
    if (!smokeTest_) {
        AddRecent(tab->path);
    }

    const std::string report = core::ReportToJson(result);
    const std::string displayPath = DisplayName(tab->path);
    std::string json;
    json.reserve(report.size() + 512);
    const bool renderable = result.ok && core::IsRenderableKind(result.kind) &&
                            !result.sanitizedPackage.empty();
    if (renderable) {
        ClearPackage();
        auto* owned = new std::string(std::move(result.sanitizedPackage));
        package_ = g_bytes_new_with_free_func(
            owned->data(), owned->size(),
            [](gpointer data) { delete static_cast<std::string*>(data); }, owned);
        packageTab_ = tab->id;
        packageGeneration_ = tab->generation;
        tab->placeKeys = {result.contentKey, places::HashText(tab->path.native())};

        json += "{\"type\":\"document\",\"tab\":";
        json += std::to_string(tab->id);
        json += ",\"generation\":";
        json += std::to_string(tab->generation);
        json += ",\"fileName\":\"";
        AppendJson(json, tab->name);
        json += "\",\"displayPath\":\"";
        AppendJson(json, displayPath);
        json += "\",\"packageUrl\":\"";
        json += kPackagePrefix;
        json += std::to_string(tab->id) + "/" + std::to_string(tab->generation);
        json += "/document.docx\"";
        const auto found = places_.Find(tab->placeKeys);
        if (found && TimingEnabled()) {
            TraceTiming("place-found", std::string("match=") + places::MatchName(found->match));
        }
        json += places::MessageMembers(found);
        json += ",\"report\":";
        json += report;
        json += '}';
    } else {
        ClearPackage();
        tab->placeKeys = {};
        json += "{\"type\":\"fallback\",\"tab\":";
        json += std::to_string(tab->id);
        json += ",\"generation\":";
        json += std::to_string(tab->generation);
        json += ",\"fileName\":\"";
        AppendJson(json, tab->name);
        json += "\",\"displayPath\":\"";
        AppendJson(json, displayPath);
        json += "\",\"report\":";
        json += report;
        json += '}';
        if (smokeTest_) {
            CompleteSmoke(false, "The smoke fixture did not produce a renderable package.");
            return;
        }
    }
    SendJson(json);
}

LinuxApp::OpenedDocument LinuxApp::ReadDocument(const std::filesystem::path& path) {
    const auto start = std::chrono::steady_clock::now();
    OpenedDocument opened;
    opened.result = core::OpenDocumentFile(path);
    opened.coreMs = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start)
            .count());
    return opened;
}

// Which file a path names and when it last changed: replaced, rewritten, or
// removed, it no longer matches.
std::optional<LinuxApp::FileStamp> LinuxApp::StampOf(const std::filesystem::path& path) {
    struct stat status = {};
    if (stat(path.c_str(), &status) != 0) {
        return std::nullopt;
    }
    return FileStamp{
        static_cast<std::int64_t>(status.st_dev), static_cast<std::int64_t>(status.st_ino),
        status.st_size,
        status.st_mtim.tv_sec, status.st_mtim.tv_nsec,
        status.st_ctim.tv_sec, status.st_ctim.tv_nsec};
}

void LinuxApp::WatchActiveTab() {
    if (reloadTimer_ != 0) {
        g_source_remove(reloadTimer_);
        reloadTimer_ = 0;
    }
    g_clear_object(&directoryMonitor_);
    const Tab* tab = ActiveTab();
    if (tab == nullptr || smokeTest_) {
        return;
    }
    GFile* directory = g_file_new_for_path(tab->path.parent_path().c_str());
    GError* error = nullptr;
    directoryMonitor_ =
        g_file_monitor_directory(directory, G_FILE_MONITOR_WATCH_MOVES, nullptr, &error);
    g_object_unref(directory);
    if (directoryMonitor_ == nullptr) {
        g_clear_error(&error);
        return;
    }
    g_signal_connect(directoryMonitor_, "changed", G_CALLBACK(OnDirectoryChanged), this);
}

void LinuxApp::ScheduleReload() {
    if (reloadTimer_ != 0) {
        g_source_remove(reloadTimer_);
    }
    reloadTimer_ = g_timeout_add(350, OnReloadTimer, this);
}

void LinuxApp::OpenDocumentDialog() {
    GtkFileDialog* dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, Text(interface_text::kOpenTitle));

    GtkFileFilter* documents = gtk_file_filter_new();
    gtk_file_filter_set_name(documents, Text(interface_text::kWordDocuments));
    for (const char* pattern :
         {"*.docx", "*.dotx", "*.docm", "*.dotm", "*.doc", "*.rtf", "*.odt",
          "*.DOCX", "*.DOTX", "*.DOCM", "*.DOTM", "*.DOC", "*.RTF", "*.ODT"}) {
        gtk_file_filter_add_pattern(documents, pattern);
    }
    GtkFileFilter* allFiles = gtk_file_filter_new();
    gtk_file_filter_set_name(allFiles, Text(interface_text::kAllFiles));
    gtk_file_filter_add_pattern(allFiles, "*");

    GListStore* filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
    g_list_store_append(filters, documents);
    g_list_store_append(filters, allFiles);
    gtk_file_dialog_set_filters(dialog, G_LIST_MODEL(filters));
    gtk_file_dialog_set_default_filter(dialog, documents);
    g_object_unref(documents);
    g_object_unref(allFiles);
    g_object_unref(filters);

    g_object_set_data(G_OBJECT(window_), "leandoc-app", this);
    gtk_file_dialog_open_multiple(
        dialog, GTK_WINDOW(window_), nullptr, OnOpenDialogFinished, g_object_ref(window_));
}

void LinuxApp::OpenInEditor(unsigned tabId) {
    const Tab* tab = FindTab(tabId);
    if (tab == nullptr) {
        tab = ActiveTab();
    }
    if (tab == nullptr) {
        return;
    }
    LaunchEditor(tab->path);
}

void LinuxApp::LaunchEditor(const std::filesystem::path& path) {
    GError* error = nullptr;
    bool launched = false;
    EditorKind kind = editor_.kind;
    GAppInfo* defaultApp = nullptr;
    if (kind == EditorKind::Default) {
        // The default handler is looked up for this file's own type (an
        // .odt or .rtf may have another default than .docx), never LeanDoc.
        defaultApp = DefaultAppForFile(path);
        if (defaultApp == nullptr) {
            kind = EditorKind::Web;
        }
    }
    if (kind == EditorKind::Web) {
        launched = g_app_info_launch_default_for_uri(
            settings::WebEditorUrl(webEditor_), nullptr, &error);
        g_clear_error(&error);
        if (launched) {
            SendStatus(settings::WebEditorOpenedMessage(webEditor_), "info");
        } else {
            SendStatus("Linux could not open the browser.", "error");
        }
        return;
    }

    if (defaultApp != nullptr) {
        GFile* file = g_file_new_for_path(path.c_str());
        GList* files = g_list_append(nullptr, file);
        GdkAppLaunchContext* context =
            gdk_display_get_app_launch_context(gtk_widget_get_display(window_));
        launched = g_app_info_launch(defaultApp, files, G_APP_LAUNCH_CONTEXT(context), &error);
        g_object_unref(context);
        g_list_free(files);
        g_object_unref(file);
        g_object_unref(defaultApp);
    } else if (editor_.targetIsDesktopId) {
        GDesktopAppInfo* info = g_desktop_app_info_new(editor_.target.c_str());
        if (info != nullptr) {
            GFile* file = g_file_new_for_path(path.c_str());
            GList* files = g_list_append(nullptr, file);
            GdkAppLaunchContext* context =
                gdk_display_get_app_launch_context(gtk_widget_get_display(window_));
            launched = g_app_info_launch(
                G_APP_INFO(info), files, G_APP_LAUNCH_CONTEXT(context), &error);
            g_object_unref(context);
            g_list_free(files);
            g_object_unref(file);
            g_object_unref(info);
        }
    } else {
        // An argument vector, never a shell string. The path is absolute, so
        // it can never be read as an option.
        const char* argv[] = {editor_.target.c_str(), path.c_str(), nullptr};
        GSubprocess* process = g_subprocess_newv(argv, G_SUBPROCESS_FLAGS_NONE, &error);
        launched = process != nullptr;
        g_clear_object(&process);
    }
    g_clear_error(&error);
    if (!launched) {
        SendStatus("LeanDoc could not start the editor.", "error");
    }
}

void LinuxApp::HandleLink(std::string_view hrefView) {
    // The same rule as every host (src/core/Links.h): http and https with a
    // host, and mailto with only its addresses, subject, body, cc, and bcc.
    const auto href = core::NormalizeExternalLink(hrefView);
    if (!href) {
        SendStatus("LeanDoc opens web and email links only.", "warning");
        return;
    }
    GError* error = nullptr;
    if (!g_app_info_launch_default_for_uri(href->c_str(), nullptr, &error)) {
        g_clear_error(&error);
        SendStatus("Linux could not open that link.", "error");
    }
}

void LinuxApp::HandleMessage(JSCValue* message) {
    const auto type = StringProperty(message, "type");
    if (!type) {
        return;
    }
    if (*type == "ready") {
        TraceTiming("webview-ready");
        readerReady_ = true;
        SendHost();
        SendTheme();
        SendTabs();
        SendUpdate();
        ShowActiveTab(false);
        if (testScript_ && !scriptStarted_) {
            StartTestScript();
        }
        return;
    }
    if (!readerReady_) {
        return;
    }
    if (*type == "rendered" || *type == "renderFailed") {
        HandleRendered(message, *type == "renderFailed");
        ScheduleHeapTrim();
    } else if (*type == "open") {
        OpenDocumentDialog();
    } else if (*type == "openRecent") {
        // The reader names a recent file by the opaque id it was given, so
        // a path that is not valid UTF-8 still opens. Only paths in the
        // recent list can be opened this way.
        const auto id = StringProperty(message, "id");
        unsigned index = 0;
        if (id && (*id == "0" || ParseUnsigned(*id, index)) && index < recent_.size()) {
            OpenPaths({std::filesystem::path(recent_[index])});
        }
    } else if (*type == "clearRecent") {
        recent_.clear();
        SaveSettings();
        if (ActiveTab() == nullptr) {
            SendEmpty();
        }
    } else if (*type == "openInEditor") {
        OpenInEditor(UnsignedProperty(message, "tab").value_or(activeTab_));
    } else if (*type == "link") {
        if (const auto href = StringProperty(message, "href")) {
            HandleLink(*href);
        }
    } else if (*type == "setTheme") {
        const auto theme = StringProperty(message, "theme");
        if (theme && settings::IsThemeName(*theme)) {
            theme_ = settings::ParseTheme(*theme);
            SaveSettings();
            ApplyWindowTheme();
            SendTheme();
        }
    } else if (*type == "setWebEditor") {
        // Only the web page changes; LibreOffice and the default app still
        // come first. The reader gets the new label back.
        const auto webEditor = StringProperty(message, "webEditor");
        if (webEditor && settings::IsWebEditorName(*webEditor)) {
            webEditor_ = settings::ParseWebEditor(*webEditor);
            ResolveEditor();
            SaveSettings();
            SendHost();
        }
    } else if (*type == "setPageColor") {
        const auto pageColor = StringProperty(message, "pageColor");
        if (pageColor && settings::IsPageColorName(*pageColor)) {
            pageColor_ = settings::ParsePageColor(*pageColor);
            SaveSettings();
            SendTheme();
        }
    } else if (*type == "setLanguage") {
        // The page has already switched; the host saves the choice and uses
        // it for its own dialogs and the next time it opens the reader.
        const auto language = StringProperty(message, "language");
        if (language && settings::IsLanguageName(*language)) {
            language_ = settings::ParseLanguage(*language);
            SaveSettings();
        }
    } else if (*type == "setView") {
        const auto view = StringProperty(message, "view");
        if (view && (*view == "page" || *view == "reading")) {
            view_ = *view;
            SaveSettings();
        }
    } else if (*type == "place") {
        const auto place = StringProperty(message, "place");
        const Tab* tab = FindTab(UnsignedProperty(message, "tab").value_or(0));
        // One for an older generation is for a file that changed since.
        if (place && tab != nullptr && UnsignedProperty(message, "generation") == tab->generation) {
            places_.Remember(tab->placeKeys, *place, static_cast<std::uint64_t>(std::time(nullptr)));
        }
    } else if (*type == "clearPlaces") {
        SendJson(std::string("{\"type\":\"placesCleared\",\"ok\":") + (places_.Clear() ? "true" : "false") + "}");
    } else if (*type == "selectTab") {
        if (const auto id = UnsignedProperty(message, "id"); id && *id != activeTab_) {
            ActivateTab(*id);
        }
    } else if (*type == "closeTab") {
        if (const auto id = UnsignedProperty(message, "id")) {
            CloseTab(*id);
        }
    } else if (*type == "setUpdateCheck") {
        if (const auto enabled = BoolProperty(message, "enabled")) {
            updateEnabled_ = *enabled;
            if (!updateEnabled_) {
                // Turned off: nothing found earlier is kept or shown, and an
                // answer still on its way is dropped.
                updateFound_.reset();
                ++updateGeneration_;
            }
            WriteUpdateValue("Check");
            // The box shows what was saved: a choice that could not be
            // written does not stay shown.
            RefreshUpdateValues();
            MaybeCheckForUpdate();
        }
    } else if (*type == "openRelease") {
        if (const auto version = StringProperty(message, "version")) {
            OpenRelease(*version);
        }
    } else if (*type == "dismissUpdate") {
        if (const auto version = StringProperty(message, "version")) {
            DismissUpdate(*version);
        }
    } else if (*type == "firstRunAnswer") {
        // The first run is recorded when the panel appears; only the trace
        // hears which button closed it. Save's choices arrive as their own
        // messages (setUpdateCheck).
        if (const auto choice = StringProperty(message, "choice")) {
            if (const auto parsed = first_run::ParseChoice(*choice); parsed && TimingEnabled()) {
                TraceTiming("first-run-answered", std::string("choice=") + first_run::ChoiceName(*parsed));
            }
        }
    } else if (*type == "reload") {
        if (Tab* tab = ActiveTab()) {
            // A reload asks for the document again, even after the renderer
            // stopped on it.
            tab->rendererStopped = false;
            ShowActiveTab(false);
        }
    }
}

void LinuxApp::HandleRendered(JSCValue* message, bool failed) {
    const auto tab = UnsignedProperty(message, "tab");
    const auto generation = UnsignedProperty(message, "generation");
    const Tab* active = ActiveTab();
    // A message for an older generation describes a view that is gone.
    if (!tab || !generation || active == nullptr || *tab != active->id ||
        *generation != active->generation) {
        return;
    }
    if (testScript_) {
        ++renderedCount_;
        lastRenderFailed_ = failed;
        lastRenderDetails_ =
            "{\"tab\":" + std::to_string(*tab) + ",\"generation\":" +
            std::to_string(*generation) + ",\"pages\":" +
            std::to_string(UnsignedProperty(message, "pages").value_or(0)) +
            ",\"readerMs\":" + std::to_string(UnsignedProperty(message, "ms").value_or(0)) +
            ",\"failed\":" + (failed ? "true" : "false") + "}";
        if (scriptWaitingRender_) {
            scriptWaitingRender_ = false;
            FinishScriptCommand(!failed, lastRenderDetails_);
        }
    }
    if (!failed) {
        if (TimingEnabled()) {
            TraceTiming(
                "rendered",
                "tab=" + std::to_string(*tab) + " generation=" + std::to_string(*generation) +
                    " pages=" + std::to_string(UnsignedProperty(message, "pages").value_or(0)) +
                    " readerMs=" + std::to_string(UnsignedProperty(message, "ms").value_or(0)));
        }
        if (exitAfterRenderMs_ && !firstRenderSeen_) {
            exitTimer_ = g_timeout_add(*exitAfterRenderMs_, OnExitAfterRender, this);
        }
        firstRenderSeen_ = true;
    }
    firstPageShown_ = true;
    OnFirstPageShown();
    if (!smokeTest_) {
        return;
    }
    if (failed) {
        const auto reason = StringProperty(message, "message");
        CompleteSmoke(false, "The reader reported renderFailed: " + reason.value_or(""));
        return;
    }
    smokeRenderMs_ = UnsignedProperty(message, "ms").value_or(0);
    StartSmokeProbe();
}

void LinuxApp::SendJson(const std::string& json) {
    if (webView_ == nullptr || !readerReady_) {
        return;
    }
    // The JSON is a literal object, never a string that the page evaluates.
    static constexpr std::string_view kPrefix =
        "window.dispatchEvent(new CustomEvent(\"leandoc-message\",{detail:";
    std::string script;
    script.reserve(kPrefix.size() + json.size() + 8);
    script += kPrefix;
    script += json;
    script += "}));";
    // WebKit drops a script that is not valid UTF-8, which would leave the
    // reader without the message. Every name is a display name already;
    // this is the last guard.
    if (!g_utf8_validate(script.data(), static_cast<gssize>(script.size()), nullptr)) {
        char* valid = g_utf8_make_valid(script.data(), static_cast<gssize>(script.size()));
        script = valid;
        g_free(valid);
    }
    webkit_web_view_evaluate_javascript(
        webView_, script.c_str(), static_cast<gssize>(script.size()), nullptr,
        kReaderUrl, nullptr, nullptr, nullptr);
}

void LinuxApp::SendHost() {
    // With no LibreOffice the editor is the default handler, which can
    // differ per file type, so the label follows the active file.
    EditorKind kind = editor_.kind;
    std::string label = editor_.label;
    const Tab* tab = ActiveTab();
    if (kind == EditorKind::Default && tab != nullptr) {
        if (GAppInfo* app = DefaultAppForFile(tab->path)) {
            const char* name = g_app_info_get_display_name(app);
            label = name == nullptr || name[0] == '\0' ? std::string("Open with default app")
                                                        : std::string("Open in ") + name;
            g_object_unref(app);
        } else {
            kind = EditorKind::Web;
            label = settings::WebEditorLabel(webEditor_);
        }
    }
    std::string json = "{\"type\":\"host\",\"platform\":\"linux\",\"version\":\"";
    json += LEANDOC_VERSION;
    json += "\",\"editor\":{\"kind\":\"";
    json += EditorKindName(kind);
    json += "\",\"label\":\"";
    AppendJson(json, label);
    json += "\"},\"webEditor\":\"";
    json += settings::WebEditorName(webEditor_);
    json += "\",\"tabs\":true,\"language\":\"";
    json += settings::LanguageName(language_);
    json += "\",\"systemLanguage\":\"";
    AppendJson(json, systemLanguage_);
    json += "\",\"places\":true,\"updateCheck\":{\"available\":true,\"enabled\":";
    json += updateEnabled_ ? "true" : "false";
    json += "}}";
    SendJson(json);
}

void LinuxApp::SendTheme() {
    SendJson("{\"type\":\"theme\",\"theme\":\"" + ThemeName() + "\",\"view\":\"" + view_ +
             "\",\"pageColor\":\"" + settings::PageColorName(pageColor_) + "\"}");
}

void LinuxApp::SendTabs() {
    std::string json = "{\"type\":\"tabs\",\"active\":";
    json += std::to_string(activeTab_);
    json += ",\"tabs\":[";
    for (std::size_t index = 0; index < tabs_.size(); ++index) {
        json += index == 0 ? "{\"id\":" : ",{\"id\":";
        json += std::to_string(tabs_[index].id);
        json += ",\"name\":\"";
        AppendJson(json, tabs_[index].name);
        json += "\",\"path\":\"";
        AppendJson(json, DisplayName(tabs_[index].path));
        json += "\"}";
    }
    json += "]}";
    SendJson(json);
}

void LinuxApp::SendEmpty() {
    // The empty page is the first page a launch without a document shows.
    if (readerReady_) {
        firstPageShown_ = true;
        if (firstPageIdle_ == 0) {
            firstPageIdle_ = g_idle_add_once(
                [](gpointer data) {
                    auto* app = static_cast<LinuxApp*>(data);
                    app->firstPageIdle_ = 0;
                    app->OnFirstPageShown();
                },
                this);
        }
    }
    // Paths are shown by their display names (valid UTF-8 whatever the
    // file system bytes) and opened back by index.
    std::string json = "{\"type\":\"empty\",\"recent\":[";
    for (std::size_t index = 0; index < recent_.size(); ++index) {
        json += index == 0 ? "{\"id\":\"" : ",{\"id\":\"";
        json += std::to_string(index);
        json += "\",\"path\":\"";
        AppendJson(json, DisplayName(std::filesystem::path(recent_[index])));
        json += "\",\"name\":\"";
        AppendJson(json, DisplayName(std::filesystem::path(recent_[index]).filename()));
        json += "\"}";
    }
    json += "]}";
    SendJson(json);
}

void LinuxApp::SendStatus(std::string_view message, std::string_view tone) {
    std::string json = "{\"type\":\"status\",\"message\":\"";
    AppendJson(json, message);
    json += "\",\"tone\":\"";
    AppendJson(json, tone);
    json += "\"}";
    SendJson(json);
}

// Update check -----------------------------------------------------------

namespace {

// What the worker thread hands back: the body of a 200 answer, or nothing.
struct UpdateRequest {
    std::string url;
};

}  // namespace

std::int64_t LinuxApp::UpdateClock() const {
    return updateNow_ ? *updateNow_ : static_cast<std::int64_t>(std::time(nullptr));
}

void LinuxApp::SendUpdate() {
    if (update::ShowsNotice(updateEnabled_, updateFound_, updateDismissed_)) {
        SendJson(update::UpdateMessageJson(*updateFound_, update::InstallSource::Unknown));
    }
}

// At most one request a day, and only when the user turned the check on,
// after the first page is shown, never in a smoke test, and with another
// test hook only against a test address. The time is saved before the
// request starts, so a failed or slow check still counts.
void LinuxApp::MaybeCheckForUpdate() {
    if (!updateRules_.mayCheck || !updateEnabled_ || !firstPageShown_ || updateStarted_) {
        return;
    }
    // Another process may have checked, or turned the check off, meanwhile.
    if (!RefreshUpdateValues() || !updateEnabled_) {
        return;
    }
    const std::int64_t now = UpdateClock();
    if (!update::CheckIsDue(now, updateLastCheck_)) {
        return;
    }
    // The time is saved before the request; if it does not stick, there is
    // no request, or every launch would make one.
    const std::int64_t previous = updateLastCheck_;
    updateLastCheck_ = now;
    if (!WriteUpdateValue("LastCheck")) {
        updateLastCheck_ = previous;
        return;
    }
    updateStarted_ = true;
    updateRequestGeneration_ = updateGeneration_;
    if (TimingEnabled()) {
        TraceTiming("update-check-started");
    }
    auto* request = new UpdateRequest;
    request->url = updateEndpoint_ ? "http://127.0.0.1:" + std::to_string(updateEndpoint_->port) +
                                         updateEndpoint_->path
                                   : update::kUrl;
    updateCancel_ = g_cancellable_new();
    GTask* task = g_task_new(nullptr, updateCancel_, OnUpdateFinished, this);
    g_task_set_task_data(task, request, [](gpointer data) {
        delete static_cast<UpdateRequest*>(data);
    });
    g_task_run_in_thread(task, OnUpdateRequest);
    g_object_unref(task);
}

// Runs on a worker thread. libsoup, the HTTP library WebKitGTK uses, sends
// one GET with a fixed User-Agent and Accept header: no cookie jar, no
// cache, no redirect followed. Reading stops once the answer passes
// kMaximumResponseBytes, and such an answer is dropped.
void LinuxApp::OnUpdateRequest(GTask* task, gpointer, gpointer data, GCancellable* taskCancel) {
    const auto* request = static_cast<UpdateRequest*>(data);
    // libsoup's timeout is for each pause; this deadline is for the whole
    // request. A timer on the main loop cancels it after kTimeoutSeconds,
    // and closing LeanDoc (taskCancel) cancels it too.
    GCancellable* cancel = g_cancellable_new();
    const gulong chained =
        taskCancel != nullptr
            ? g_cancellable_connect(taskCancel,
                                    G_CALLBACK(+[](GCancellable*, gpointer deadline) {
                                        g_cancellable_cancel(G_CANCELLABLE(deadline));
                                    }),
                                    cancel, nullptr)
            : 0;
    GSource* timer = g_timeout_source_new_seconds(update::kTimeoutSeconds);
    g_source_set_callback(
        timer,
        [](gpointer deadline) -> gboolean {
            g_cancellable_cancel(G_CANCELLABLE(deadline));
            return G_SOURCE_REMOVE;
        },
        g_object_ref(cancel), g_object_unref);
    g_source_attach(timer, nullptr);
    SoupSession* session = soup_session_new_with_options(
        "user-agent", update::kUserAgent, "timeout", update::kTimeoutSeconds, nullptr);
    SoupMessage* message = soup_message_new("GET", request->url.c_str());
    std::string* body = nullptr;
    if (message != nullptr) {
        soup_message_add_flags(message, SOUP_MESSAGE_NO_REDIRECT);
        soup_message_headers_replace(
            soup_message_get_request_headers(message), "Accept", update::kAccept);
        GError* error = nullptr;
        GInputStream* stream = soup_session_send(session, message, cancel, &error);
        if (stream != nullptr && soup_message_get_status(message) == SOUP_STATUS_OK) {
            auto text = std::make_unique<std::string>();
            char buffer[16384];
            bool complete = false;
            for (;;) {
                const gssize read =
                    g_input_stream_read(stream, buffer, sizeof(buffer), cancel, &error);
                if (read <= 0) {
                    complete = read == 0;
                    break;
                }
                if (text->size() + static_cast<std::size_t>(read) > update::kMaximumResponseBytes) {
                    break;
                }
                text->append(buffer, static_cast<std::size_t>(read));
            }
            if (complete) {
                body = text.release();
            }
        }
        if (stream != nullptr) {
            g_input_stream_close(stream, nullptr, nullptr);
            g_object_unref(stream);
        }
        g_clear_error(&error);
        g_object_unref(message);
    }
    g_object_unref(session);
    g_source_destroy(timer);
    g_source_unref(timer);
    if (chained != 0) {
        g_cancellable_disconnect(taskCancel, chained);
    }
    g_object_unref(cancel);
    g_task_return_pointer(task, body, [](gpointer value) {
        delete static_cast<std::string*>(value);
    });
}

void LinuxApp::OnUpdateFinished(GObject*, GAsyncResult* result, gpointer data) {
    GTask* task = G_TASK(result);
    GCancellable* cancel = g_task_get_cancellable(task);
    std::string* body = static_cast<std::string*>(g_task_propagate_pointer(task, nullptr));
    if (cancel == nullptr || !g_cancellable_is_cancelled(cancel)) {
        static_cast<LinuxApp*>(data)->FinishUpdateCheck(body);
    }
    delete body;
}

// Offline, rate limited, an error status, or JSON that is not a newer
// release: nothing is shown.
void LinuxApp::FinishUpdateCheck(const std::string* body) {
    g_clear_object(&updateCancel_);
    const auto current = update::ParseVersion(LEANDOC_VERSION);
    const auto found =
        body != nullptr && current ? update::NewerRelease(*body, *current) : std::nullopt;
    if (TimingEnabled()) {
        TraceTiming("update-check-finished",
                    "found=" + (found ? update::VersionString(*found) : std::string("none")));
    }
    // A check the user turned off while it was in flight keeps nothing, even
    // if it is on again now.
    if (!found || !updateEnabled_ || updateRequestGeneration_ != updateGeneration_) {
        return;
    }
    updateFound_ = found;
    // A version dismissed, or the check turned off, in another process
    // meanwhile is not shown.
    RefreshUpdateValues();
    SendUpdate();
}

// The release page is built from the version this session found; the page
// only names it.
void LinuxApp::OpenRelease(std::string_view version) {
    const auto asked = update::ParseVersion(version);
    if (!updateFound_ || !asked || update::VersionString(*asked) != update::VersionString(*updateFound_)) {
        return;
    }
    GError* error = nullptr;
    if (!g_app_info_launch_default_for_uri(update::ReleaseUrl(*updateFound_).c_str(), nullptr, &error)) {
        g_clear_error(&error);
        SendStatus("Linux could not open that link.", "error");
    }
}

void LinuxApp::DismissUpdate(std::string_view version) {
    const auto asked = update::ParseVersion(version);
    if (!updateFound_ || !asked || update::VersionString(*asked) != update::VersionString(*updateFound_)) {
        return;
    }
    updateDismissed_ = update::VersionString(*updateFound_);
    updateFound_.reset();
    WriteUpdateValue("Dismissed");
}

void LinuxApp::LoadSettings() {
    const char* const* languages = g_get_language_names();
    systemLanguage_ = languages != nullptr && languages[0] != nullptr ? languages[0] : "";
    LoadSavedSettings();
    if (updateRules_.values == update::UpdateValues::TestStore) {
        GKeyFile* store = g_key_file_new();
        if (g_key_file_load_from_file(store, updateStore_->c_str(), G_KEY_FILE_NONE, nullptr)) {
            ReadUpdateValues(store, &updateEnabled_, &updateLastCheck_, &updateDismissed_);
        }
        g_key_file_unref(store);
    }
    // The smoke tests stand a choice in with LEANDOC_SMOKE_LANGUAGE; it is
    // never saved (SaveSettings does nothing in smoke mode).
    if (smokeTest_) {
        if (const char* smokeLanguage = g_getenv("LEANDOC_SMOKE_LANGUAGE")) {
            language_ = settings::ParseLanguage(smokeLanguage);
        }
    }
}

void LinuxApp::LoadSavedSettings() {
    GKeyFile* settings = g_key_file_new();
    if (!g_key_file_load_from_file(
            settings, SettingsFilePath().c_str(), G_KEY_FILE_NONE, nullptr)) {
        g_key_file_unref(settings);
        return;
    }
    if (char* theme = g_key_file_get_string(settings, "Reader", "Theme", nullptr)) {
        theme_ = settings::ParseTheme(theme);
        g_free(theme);
    }
    if (char* view = g_key_file_get_string(settings, "Reader", "View", nullptr)) {
        view_ = g_strcmp0(view, "reading") == 0 ? "reading" : "page";
        g_free(view);
    }
    if (char* pageColor = g_key_file_get_string(settings, "Reader", "PageColor", nullptr)) {
        pageColor_ = settings::ParsePageColor(pageColor);
        g_free(pageColor);
    }
    if (char* language = g_key_file_get_string(settings, "Reader", "Language", nullptr)) {
        language_ = settings::ParseLanguage(language);
        g_free(language);
    }
    if (char* webEditor = g_key_file_get_string(settings, "Reader", "WebEditor", nullptr)) {
        webEditor_ = settings::ParseWebEditor(webEditor);
        g_free(webEditor);
    }
    if (updateRules_.values == update::UpdateValues::UserSettings) {
        ReadUpdateValues(settings, &updateEnabled_, &updateLastCheck_, &updateDismissed_);
        firstRunDecided_ = g_key_file_get_boolean(settings, "FirstRun", "Shown", nullptr) == TRUE;
    }
    // Recent paths are stored as file URIs, which are ASCII whatever the
    // file name bytes. Older settings stored plain paths; both are read.
    // The raw value is split here because GKeyFile refuses a whole list
    // when one entry is not valid UTF-8.
    if (char* raw = g_key_file_get_value(settings, "Reader", "Recent", nullptr)) {
        for (const std::string& entry : SplitKeyFileList(raw)) {
            if (recent_.size() >= kMaximumRecent) {
                break;
            }
            if (entry.rfind("file://", 0) == 0) {
                if (char* path = g_filename_from_uri(entry.c_str(), nullptr, nullptr)) {
                    if (path[0] == '/') {
                        recent_.emplace_back(path);
                    }
                    g_free(path);
                }
            } else if (!entry.empty() && entry[0] == '/') {
                recent_.emplace_back(entry);
            }
        }
        g_free(raw);
    }
    g_key_file_unref(settings);
}

// Loads the file first and sets only LeanDoc's own keys, so a group this
// launch does not write (the [Updates] group in test mode, or anything
// another version wrote) stays as it was.
void LinuxApp::SaveSettings() const {
    if (smokeTest_) {
        return;
    }
    const auto settingsPath = SettingsFilePath();
    GKeyFile* settings = g_key_file_new();
    g_key_file_load_from_file(settings, settingsPath.c_str(), G_KEY_FILE_KEEP_COMMENTS, nullptr);
    g_key_file_set_string(settings, "Reader", "Theme", ThemeName().c_str());
    g_key_file_set_string(settings, "Reader", "View", view_.c_str());
    g_key_file_set_string(settings, "Reader", "PageColor", settings::PageColorName(pageColor_));
    g_key_file_set_string(settings, "Reader", "Language", settings::LanguageName(language_));
    g_key_file_set_string(settings, "Reader", "WebEditor", settings::WebEditorName(webEditor_));
    std::vector<std::string> uris;
    for (const auto& path : recent_) {
        if (char* uri = g_filename_to_uri(path.c_str(), nullptr, nullptr)) {
            uris.emplace_back(uri);
            g_free(uri);
        }
    }
    std::vector<const char*> recent;
    for (const auto& uri : uris) {
        recent.push_back(uri.c_str());
    }
    g_key_file_set_string_list(settings, "Reader", "Recent", recent.data(), recent.size());
    // The [Updates] group is not written here: each update value is written
    // alone when it changes (WriteUpdateValue). The first-run record, once
    // read or saved, is kept: it only ever becomes true, so writing it here
    // cannot undo another process's.
    if (updateRules_.values == update::UpdateValues::UserSettings && firstRunDecided_) {
        g_key_file_set_boolean(settings, "FirstRun", "Shown", TRUE);
    }
    WriteKeyFile(settings, settingsPath);
    g_key_file_unref(settings);
}

void LinuxApp::OnFirstPageShown() {
    MaybeShowFirstRun();
    MaybeCheckForUpdate();
}

// Once a launch, after its first page. Linux has no default app part:
// there is no simple, safe page to send the user to, and LeanDoc never
// changes a default itself.
void LinuxApp::MaybeShowFirstRun() {
    if (firstRunHandled_) {
        return;
    }
    firstRunHandled_ = true;
    first_run::Situation situation;
    situation.smokeTest = smokeTest_;
    situation.testMode = updateRules_.values != update::UpdateValues::UserSettings;
    situation.testStore = firstRunStore_.has_value();
    // Read again just before deciding: another process may have recorded
    // the first run since this one started. A record the user's settings
    // already held at start-up needs no second read.
    situation.decided = firstRunDecided_ || ReadFirstRunRecord();
    situation.updateCheckAvailable = true;
    situation.updateCheckOn = updateEnabled_;
    firstRunDecided_ = situation.decided;
    const first_run::Offer offer = first_run::Decide(situation);
    if (!offer.decide) {
        return;
    }
    // The panel appears only when its record was saved; one that could not
    // be saved would bring it back on every launch.
    firstRunDecided_ = SaveFirstRun();
    if (!firstRunDecided_ || !offer.show) {
        return;
    }
    SendJson(std::string("{\"type\":\"firstRun\",\"updateCheck\":") + (offer.updateCheck ? "true" : "false") +
             ",\"defaultApp\":" + (offer.defaultApp ? "true" : "false") + "}");
    if (TimingEnabled()) {
        TraceTiming("first-run-shown");
    }
}

// The record lives in the user's settings or, in test mode, only in
// --first-run-store; a smoke test has none.
std::optional<std::filesystem::path> LinuxApp::FirstRunPath() const {
    if (smokeTest_) {
        return std::nullopt;
    }
    if (updateRules_.values == update::UpdateValues::UserSettings) {
        return SettingsFilePath();
    }
    if (firstRunStore_) {
        return std::filesystem::path(*firstRunStore_);
    }
    return std::nullopt;
}

bool LinuxApp::ReadFirstRunRecord() const {
    const auto path = FirstRunPath();
    if (!path) {
        return false;
    }
    GKeyFile* file = g_key_file_new();
    const bool shown = g_key_file_load_from_file(file, path->c_str(), G_KEY_FILE_NONE, nullptr) &&
                       g_key_file_get_boolean(file, "FirstRun", "Shown", nullptr) == TRUE;
    g_key_file_unref(file);
    return shown;
}

// The record is written alone. False when it was not saved: no store, a
// store that is not a key file (left as it is), or a write that failed.
bool LinuxApp::SaveFirstRun() const {
    const auto path = FirstRunPath();
    if (!path) {
        return false;
    }
    GKeyFile* file = g_key_file_new();
    bool saved = false;
    if (LoadKeyFile(file, *path)) {
        g_key_file_set_boolean(file, "FirstRun", "Shown", TRUE);
        saved = WriteKeyFile(file, *path);
    }
    g_key_file_unref(file);
    return saved;
}

bool LinuxApp::WriteUpdateValue(const char* key) const {
    if (updateRules_.values == update::UpdateValues::Memory || smokeTest_) {
        return true;
    }
    const std::filesystem::path path = updateRules_.values == update::UpdateValues::TestStore
                                           ? std::filesystem::path(*updateStore_)
                                           : SettingsFilePath();
    GKeyFile* file = g_key_file_new();
    bool written = false;
    if (LoadKeyFile(file, path)) {
        if (g_strcmp0(key, "Check") == 0) {
            g_key_file_set_boolean(file, "Updates", "Check", updateEnabled_ ? TRUE : FALSE);
        } else if (g_strcmp0(key, "LastCheck") == 0) {
            g_key_file_set_int64(file, "Updates", "LastCheck", updateLastCheck_);
        } else {
            g_key_file_set_string(file, "Updates", "Dismissed", updateDismissed_.c_str());
        }
        written = WriteKeyFile(file, path);
    }
    g_key_file_unref(file);
    return written;
}

// Reads the saved values again and, when the setting differs from what the
// page shows, tells the page, so the box always shows what the next launch
// will do. A store that cannot be read counts as off, as it would then.
bool LinuxApp::RefreshUpdateValues() {
    const bool shown = updateEnabled_;
    const bool loaded = ReloadUpdateValues();
    if (!loaded) {
        updateEnabled_ = false;
    }
    if (shown && !updateEnabled_) {
        updateFound_.reset();
        ++updateGeneration_;
    }
    if (shown != updateEnabled_ && readerReady_) {
        SendHost();
    }
    return loaded;
}

bool LinuxApp::ReloadUpdateValues() {
    if (updateRules_.values == update::UpdateValues::Memory) {
        return true;
    }
    const std::filesystem::path path = updateRules_.values == update::UpdateValues::TestStore
                                           ? std::filesystem::path(*updateStore_)
                                           : SettingsFilePath();
    GKeyFile* file = g_key_file_new();
    const bool loaded = LoadKeyFile(file, path);
    if (loaded) {
        updateDismissed_.clear();
        ReadUpdateValues(file, &updateEnabled_, &updateLastCheck_, &updateDismissed_);
    }
    g_key_file_unref(file);
    return loaded;
}

void LinuxApp::AddRecent(const std::filesystem::path& path) {
    const std::string value = path.string();
    recent_.erase(std::remove(recent_.begin(), recent_.end(), value), recent_.end());
    recent_.insert(recent_.begin(), value);
    if (recent_.size() > kMaximumRecent) {
        recent_.resize(kMaximumRecent);
    }
    SaveSettings();
}

// The theme's canvas (LeanMark's values), painted before the reader draws.
// System paints the light canvas, as before: the reader follows the desktop's
// colour scheme itself.
void LinuxApp::ApplyWindowBackground() {
    if (windowCss_ == nullptr) {
        windowCss_ = gtk_css_provider_new();
        gtk_style_context_add_provider_for_display(
            gtk_widget_get_display(window_), GTK_STYLE_PROVIDER(windowCss_),
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
        gtk_widget_add_css_class(window_, "leandoc-window");
    }
    const settings::Rgb canvas = settings::ThemeCanvas(theme_, false);
    char css[80];
    std::snprintf(css, sizeof(css), "window.leandoc-window { background: #%02x%02x%02x; }",
                  canvas.red, canvas.green, canvas.blue);
    gtk_css_provider_load_from_string(windowCss_, css);
}

void LinuxApp::ApplyWindowTheme() {
    if (window_ != nullptr) {
        ApplyWindowBackground();
    }
    if (webView_ != nullptr) {
        const settings::Rgb canvas = settings::ThemeCanvas(theme_, false);
        GdkRGBA background = {canvas.red / 255.0f, canvas.green / 255.0f, canvas.blue / 255.0f,
                              1.0f};
        webkit_web_view_set_background_color(webView_, &background);
    }
}

std::string LinuxApp::ThemeName() const {
    return settings::ThemeName(theme_);
}

void LinuxApp::UpdateTitle() {
    if (window_ == nullptr) {
        return;
    }
    const Tab* tab = ActiveTab();
    const std::string title = tab == nullptr ? "LeanDoc" : tab->name + " - LeanDoc";
    gtk_window_set_title(GTK_WINDOW(window_), title.c_str());
}

// --test-script ---------------------------------------------------------------
// Commands run one at a time; each answers with one line on stdout (see
// TestHooks.h and docs/architecture/hosts.md). Nothing here runs unless the
// flag was given.

namespace {

struct ScriptJsCall {
    LinuxApp* app;
    unsigned line;
    bool poll;
};

std::string OneLine(std::string_view text) {
    std::string result(text);
    for (char& character : result) {
        if (character == '\n' || character == '\r') {
            character = ' ';
        }
    }
    return result;
}

}  // namespace

std::uint64_t LinuxApp::ScriptElapsedMs(std::chrono::steady_clock::time_point since) const {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                          std::chrono::steady_clock::now() - since)
                                          .count());
}

void LinuxApp::StartTestScript() {
    scriptStarted_ = true;
    scriptCancel_ = g_cancellable_new();
    renderMarkStart_ = std::chrono::steady_clock::now();
    GFile* file = g_file_new_for_path(testScript_->c_str());
    // Opening a FIFO waits for its writer, so the open is asynchronous too.
    g_file_read_async(file, G_PRIORITY_DEFAULT, scriptCancel_, OnScriptOpened, this);
    g_object_unref(file);
}

void LinuxApp::OnScriptOpened(GObject* source, GAsyncResult* result, gpointer data) {
    GError* error = nullptr;
    GFileInputStream* stream = g_file_read_finish(G_FILE(source), result, &error);
    if (stream == nullptr) {
        const bool cancelled = g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED);
        const std::string message = error != nullptr ? error->message : "unknown error";
        g_clear_error(&error);
        if (cancelled) {
            return;
        }
        auto* app = static_cast<LinuxApp*>(data);
        std::printf("LEANDOC_TEST 0 open-script error 0 %s\n", OneLine(message).c_str());
        std::fflush(stdout);
        app->scriptFailed_ = true;
        if (app->smokeExitCode_ != nullptr) {
            *app->smokeExitCode_ = 1;
        }
        g_application_quit(G_APPLICATION(app->application_));
        return;
    }
    auto* app = static_cast<LinuxApp*>(data);
    app->scriptStream_ = g_data_input_stream_new(G_INPUT_STREAM(stream));
    g_object_unref(stream);
    app->ReadNextScriptLine();
}

void LinuxApp::ReadNextScriptLine() {
    if (scriptStream_ == nullptr) {
        return;
    }
    g_data_input_stream_read_line_async(
        scriptStream_, G_PRIORITY_DEFAULT, scriptCancel_, OnScriptLine, this);
}

void LinuxApp::OnScriptLine(GObject* source, GAsyncResult* result, gpointer data) {
    GError* error = nullptr;
    gsize length = 0;
    char* line = g_data_input_stream_read_line_finish(
        G_DATA_INPUT_STREAM(source), result, &length, &error);
    if (error != nullptr) {
        const bool cancelled = g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED);
        g_clear_error(&error);
        g_free(line);
        if (!cancelled) {
            auto* app = static_cast<LinuxApp*>(data);
            std::printf("LEANDOC_TEST %u read error 0\n", app->scriptLine_ + 1);
            std::fflush(stdout);
            app->scriptFailed_ = true;
        }
        return;
    }
    auto* app = static_cast<LinuxApp*>(data);
    if (line == nullptr) {
        // End of the script: the window stays as it is.
        std::printf("LEANDOC_TEST %u eof ok 0\n", app->scriptLine_ + 1);
        std::fflush(stdout);
        return;
    }
    const std::string text(line, length);
    g_free(line);
    app->RunScriptLine(text);
}

void LinuxApp::RunScriptLine(const std::string& line) {
    ++scriptLine_;
    scriptCommand_ = ParseScriptCommand(line);
    scriptCommandStart_ = std::chrono::steady_clock::now();
    const ScriptCommandKind kind = scriptCommand_.kind;
    const bool action = kind == ScriptCommandKind::Js || kind == ScriptCommandKind::Open ||
                        kind == ScriptCommandKind::Drop ||
                        kind == ScriptCommandKind::SystemTheme ||
                        kind == ScriptCommandKind::Resize;
    if (action) {
        // wait-render waits for a render that this action started.
        renderMark_ = renderedCount_;
        renderMarkStart_ = scriptCommandStart_;
    }
    switch (kind) {
        case ScriptCommandKind::Empty:
            --scriptLine_;
            ReadNextScriptLine();
            return;
        case ScriptCommandKind::Invalid:
            FinishScriptCommand(false, "unknown command or bad argument");
            return;
        case ScriptCommandKind::Js:
            EvaluateScriptJs(scriptCommand_.argument);
            return;
        case ScriptCommandKind::Wait:
            ArmScriptDeadline();
            PollScriptWait();
            return;
        case ScriptCommandKind::WaitRender:
            if (renderedCount_ > renderMark_) {
                renderMark_ = renderedCount_;
                FinishScriptCommand(!lastRenderFailed_, lastRenderDetails_);
                return;
            }
            scriptWaitingRender_ = true;
            ArmScriptDeadline();
            return;
        case ScriptCommandKind::Open:
            OpenPaths({std::filesystem::path(scriptCommand_.argument)});
            FinishScriptCommand(true, "");
            return;
        case ScriptCommandKind::Drop: {
            GFile* file = g_file_new_for_path(scriptCommand_.argument.c_str());
            GSList* files = g_slist_append(nullptr, file);
            GdkFileList* list = gdk_file_list_new_from_list(files);
            g_slist_free(files);
            g_object_unref(file);
            GValue value = G_VALUE_INIT;
            g_value_init(&value, GDK_TYPE_FILE_LIST);
            g_value_take_boxed(&value, list);
            const gboolean accepted = OnDrop(nullptr, &value, 0, 0, this);
            g_value_unset(&value);
            FinishScriptCommand(true, accepted ? "accepted" : "refused");
            return;
        }
        case ScriptCommandKind::Sleep:
            scriptTimer_ = g_timeout_add(scriptCommand_.number, OnScriptTimer, this);
            return;
        case ScriptCommandKind::Mark:
            FinishScriptCommand(true, scriptCommand_.argument);
            return;
        case ScriptCommandKind::Timeout:
            scriptTimeoutMs_ = std::max(1u, scriptCommand_.number);
            FinishScriptCommand(true, "");
            return;
        case ScriptCommandKind::SystemTheme:
            // Stands in for the desktop switching its colour scheme.
            g_object_set(
                gtk_settings_get_default(), "gtk-application-prefer-dark-theme",
                scriptCommand_.argument == "dark" ? TRUE : FALSE, nullptr);
            FinishScriptCommand(true, scriptCommand_.argument);
            return;
        case ScriptCommandKind::Resize:
            gtk_window_set_default_size(
                GTK_WINDOW(window_), static_cast<int>(scriptCommand_.number),
                static_cast<int>(scriptCommand_.secondNumber));
            FinishScriptCommand(true, "");
            return;
        case ScriptCommandKind::Quit:
            if (smokeExitCode_ != nullptr) {
                *smokeExitCode_ = scriptFailed_ ? 1 : 0;
            }
            std::printf("LEANDOC_TEST %u quit %s 0\n", scriptLine_, scriptFailed_ ? "error" : "ok");
            std::fflush(stdout);
            g_application_quit(G_APPLICATION(application_));
            return;
    }
}

void LinuxApp::EvaluateScriptJs(const std::string& body) {
    // The body runs as an async function in the reader page, so it can await
    // and return any JSON value.
    const std::string wrapped =
        "const __leandocResult = await (async () => {\n" + body +
        "\n})();\nreturn __leandocResult === undefined ? 'null' : "
        "JSON.stringify(__leandocResult);";
    auto* call = new ScriptJsCall{this, scriptLine_, false};
    webkit_web_view_call_async_javascript_function(
        webView_, wrapped.c_str(), static_cast<gssize>(wrapped.size()), nullptr, nullptr,
        nullptr, scriptCancel_, OnScriptJsFinished, call);
}

void LinuxApp::PollScriptWait() {
    const std::string body =
        "return (await (async () => (" + scriptCommand_.argument + "))()) ? 'true' : 'false';";
    auto* call = new ScriptJsCall{this, scriptLine_, true};
    webkit_web_view_call_async_javascript_function(
        webView_, body.c_str(), static_cast<gssize>(body.size()), nullptr, nullptr, nullptr,
        scriptCancel_, OnScriptJsFinished, call);
}

void LinuxApp::OnScriptJsFinished(GObject* source, GAsyncResult* result, gpointer data) {
    auto* call = static_cast<ScriptJsCall*>(data);
    GError* error = nullptr;
    JSCValue* value = webkit_web_view_call_async_javascript_function_finish(
        WEBKIT_WEB_VIEW(source), result, &error);
    const bool cancelled = g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED);
    LinuxApp* app = cancelled ? nullptr : call->app;
    const unsigned line = call->line;
    const bool poll = call->poll;
    delete call;
    std::string text;
    if (value != nullptr && jsc_value_is_string(value)) {
        char* raw = jsc_value_to_string(value);
        text = raw == nullptr ? "" : raw;
        g_free(raw);
    }
    const std::string message = error != nullptr ? error->message : "";
    g_clear_object(&value);
    g_clear_error(&error);
    // A late answer for a command that already timed out is dropped.
    if (app == nullptr || line != app->scriptLine_ || app->scriptCommand_.kind ==
                                                          ScriptCommandKind::Empty) {
        return;
    }
    if (!poll) {
        if (!message.empty()) {
            app->FinishScriptCommand(false, message);
        } else {
            app->FinishScriptCommand(true, text);
        }
        return;
    }
    if (app->scriptDeadline_ == 0) {
        return;  // The wait already ended.
    }
    if (text == "true") {
        app->FinishScriptCommand(true, "");
        return;
    }
    // Not yet (or the page is reloading): ask again shortly.
    app->scriptTimer_ = g_timeout_add(25, OnScriptTimer, app);
}

gboolean LinuxApp::OnScriptTimer(gpointer data) {
    auto* app = static_cast<LinuxApp*>(data);
    app->scriptTimer_ = 0;
    if (app->scriptCommand_.kind == ScriptCommandKind::Sleep) {
        app->FinishScriptCommand(true, "");
    } else if (app->scriptCommand_.kind == ScriptCommandKind::Wait) {
        app->PollScriptWait();
    }
    return G_SOURCE_REMOVE;
}

void LinuxApp::ArmScriptDeadline() {
    if (scriptDeadline_ != 0) {
        g_source_remove(scriptDeadline_);
    }
    scriptDeadline_ = g_timeout_add(scriptTimeoutMs_, OnScriptDeadline, this);
}

gboolean LinuxApp::OnScriptDeadline(gpointer data) {
    auto* app = static_cast<LinuxApp*>(data);
    app->scriptDeadline_ = 0;
    app->scriptWaitingRender_ = false;
    if (app->scriptTimer_ != 0) {
        g_source_remove(app->scriptTimer_);
        app->scriptTimer_ = 0;
    }
    app->FinishScriptCommand(false, "timed out");
    return G_SOURCE_REMOVE;
}

void LinuxApp::FinishScriptCommand(bool ok, std::string_view result) {
    if (scriptDeadline_ != 0) {
        g_source_remove(scriptDeadline_);
        scriptDeadline_ = 0;
    }
    if (scriptTimer_ != 0) {
        g_source_remove(scriptTimer_);
        scriptTimer_ = 0;
    }
    const auto since = scriptCommand_.kind == ScriptCommandKind::WaitRender
                           ? renderMarkStart_
                           : scriptCommandStart_;
    if (scriptCommand_.kind == ScriptCommandKind::WaitRender) {
        renderMark_ = renderedCount_;
    }
    if (!ok) {
        scriptFailed_ = true;
    }
    const std::string name = scriptCommand_.name.empty() ? "-" : scriptCommand_.name;
    std::printf("LEANDOC_TEST %u %s %s %llu%s%s\n", scriptLine_, name.c_str(),
                ok ? "ok" : "error", static_cast<unsigned long long>(ScriptElapsedMs(since)),
                result.empty() ? "" : " ", OneLine(result).c_str());
    std::fflush(stdout);
    scriptCommand_ = ScriptCommand{};
    ReadNextScriptLine();
}

void LinuxApp::StartSmokeProbe() {
    if (smokeComplete_ || smokeProbeStarted_) {
        return;
    }
    smokeProbeStarted_ = true;
    // The probe checks that a page exists in the DOM, that it has text, that no
    // resource was loaded from outside the app origin, and that the Content
    // Security Policy reported nothing.
    static constexpr char kProbe[] = R"JS(
(function () {
  var origin = location.protocol + "//" + location.host + "/";
  var root = document.documentElement;
  var pages = Math.min(
    document.querySelectorAll("section.docx").length,
    parseInt(root.dataset.pages || "0", 10) || 0);
  var text = (document.body ? document.body.innerText : "").trim().length;
  var offOrigin = performance.getEntriesByType("resource").filter(function (entry) {
    return entry.name.indexOf(origin) !== 0 && !/^(blob|data):/i.test(entry.name);
  }).map(function (entry) { return entry.name; });
  return JSON.stringify({
    state: root.dataset.renderState || "",
    pages: pages,
    text: text,
    offOrigin: offOrigin.length,
    firstOffOrigin: offOrigin[0] || "",
    csp: window.__leandocCspViolations || 0,
    lang: root.lang,
    open: (document.getElementById("openButton") || {}).textContent || ""
  });
}())
)JS";
    webkit_web_view_evaluate_javascript(
        webView_, kProbe, -1, nullptr, kReaderUrl, nullptr, OnSmokeProbeFinished, this);
}

void LinuxApp::CompleteSmoke(bool success, std::string_view reason) {
    if (smokeComplete_) {
        return;
    }
    smokeComplete_ = true;
    if (smokeTimeout_ != 0) {
        g_source_remove(smokeTimeout_);
        smokeTimeout_ = 0;
    }
    if (smokeExitCode_ != nullptr) {
        *smokeExitCode_ = success ? 0 : 1;
    }
    g_print("LeanDoc Linux smoke: %s: %.*s\n", success ? "PASS" : "FAIL",
            static_cast<int>(reason.size()), reason.data());
    g_application_quit(G_APPLICATION(application_));
}

void LinuxApp::HandleScheme(WebKitURISchemeRequest* request) {
    if (webkit_uri_scheme_request_get_web_view(request) != webView_) {
        FinishNotFound(request);
        return;
    }
    const char* method = webkit_uri_scheme_request_get_http_method(request);
    std::string path;
    if ((method != nullptr && g_strcmp0(method, "GET") != 0) ||
        !DecodeAppPath(webkit_uri_scheme_request_get_uri(request), path)) {
        FinishNotFound(request);
        return;
    }
    if (path.rfind("/pkg/", 0) == 0) {
        ServePackage(request, std::string_view(path).substr(5));
        return;
    }
    ServeAsset(request, std::string_view(path).substr(1));
}

void LinuxApp::ServePackage(WebKitURISchemeRequest* request, std::string_view path) {
    // <tab>/<generation>/document.docx, for the active tab's current package
    // only. Anything else, including an older generation, is not found.
    const std::size_t first = path.find('/');
    const std::size_t second = first == std::string_view::npos
                                   ? std::string_view::npos
                                   : path.find('/', first + 1);
    unsigned tab = 0;
    unsigned generation = 0;
    if (second == std::string_view::npos ||
        !ParseUnsigned(path.substr(0, first), tab) ||
        !ParseUnsigned(path.substr(first + 1, second - first - 1), generation) ||
        path.substr(second + 1) != "document.docx" || package_ == nullptr ||
        tab != packageTab_ || generation != packageGeneration_ || tab != activeTab_) {
        FinishNotFound(request);
        return;
    }
    if (TimingEnabled()) {
        TraceTiming(
            "package-served",
            "tab=" + std::to_string(tab) + " generation=" + std::to_string(generation) +
                " coreMs=" + std::to_string(lastCoreMs_) +
                " bytes=" + std::to_string(g_bytes_get_size(package_)));
    }
    GInputStream* stream = g_memory_input_stream_new_from_bytes(package_);
    FinishResponse(
        request, stream, static_cast<gint64>(g_bytes_get_size(package_)), 200,
        kDocxContentType);
    g_object_unref(stream);
}

void LinuxApp::ServeAsset(WebKitURISchemeRequest* request, std::string_view relativePath) {
    const std::filesystem::path relative{std::string(relativePath)};
    const auto contentType = AssetContentType(relative);
    const std::filesystem::path candidate = assetRoot_ / relative;
    std::error_code error;
    if (relativePath.empty() || relative.is_absolute() || !contentType ||
        !core::IsPathWithin(assetRoot_, candidate) ||
        !std::filesystem::is_regular_file(candidate, error) || error) {
        FinishNotFound(request);
        return;
    }
    const auto size = std::filesystem::file_size(candidate, error);
    if (error || size > kMaximumAssetBytes) {
        FinishNotFound(request);
        return;
    }
    GFile* file = g_file_new_for_path(candidate.c_str());
    GFileInputStream* stream = g_file_read(file, nullptr, nullptr);
    g_object_unref(file);
    if (stream == nullptr) {
        FinishNotFound(request);
        return;
    }
    FinishResponse(request, G_INPUT_STREAM(stream), static_cast<gint64>(size), 200, *contentType);
    g_object_unref(stream);
}

void LinuxApp::OnWindowFinalized(gpointer data, GObject*) {
    auto* app = static_cast<LinuxApp*>(data);
    app->window_ = nullptr;
    app->webView_ = nullptr;
    delete app;
}

void LinuxApp::OnScheme(WebKitURISchemeRequest* request, gpointer data) {
    static_cast<LinuxApp*>(data)->HandleScheme(request);
}

void LinuxApp::OnScriptMessage(WebKitUserContentManager*, JSCValue* value, gpointer data) {
    auto* app = static_cast<LinuxApp*>(data);
    const char* loaded = app->webView_ == nullptr ? nullptr : webkit_web_view_get_uri(app->webView_);
    if (loaded == nullptr || !settings::IsReaderUrl(loaded, kReaderUrl)) {
        return;
    }
    // The reader posts JSON text. An object is accepted too.
    JSCValue* message = nullptr;
    if (jsc_value_is_string(value)) {
        char* text = jsc_value_to_string(value);
        if (text != nullptr && std::strlen(text) <= kMaximumMessageBytes) {
            message = jsc_value_new_from_json(jsc_value_get_context(value), text);
        }
        g_free(text);
    } else if (jsc_value_is_object(value)) {
        message = JSC_VALUE(g_object_ref(value));
    }
    if (message != nullptr && jsc_value_is_object(message)) {
        app->HandleMessage(message);
    }
    g_clear_object(&message);
}

gboolean LinuxApp::OnDecidePolicy(
    WebKitWebView*,
    WebKitPolicyDecision* decision,
    WebKitPolicyDecisionType type,
    gpointer data) {
    auto* app = static_cast<LinuxApp*>(data);
    if (type == WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION) {
        webkit_policy_decision_ignore(decision);
        return TRUE;
    }
    if (type == WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION) {
        auto* navigation = WEBKIT_NAVIGATION_POLICY_DECISION(decision);
        WebKitNavigationAction* action =
            webkit_navigation_policy_decision_get_navigation_action(navigation);
        const char* uri = webkit_uri_request_get_uri(webkit_navigation_action_get_request(action));
        if (uri != nullptr &&
            (settings::IsReaderUrl(uri, kReaderUrl) || g_strcmp0(uri, "about:blank") == 0)) {
            webkit_policy_decision_use(decision);
            return TRUE;
        }
        webkit_policy_decision_ignore(decision);
        // A file dropped on the page arrives as a navigation to its file URI.
        // It is opened as a tab instead; the page itself never navigates.
        if (uri != nullptr && g_ascii_strncasecmp(uri, "file:", 5) == 0) {
            char* path = g_filename_from_uri(uri, nullptr, nullptr);
            if (path != nullptr) {
                if (core::IsSupportedDocumentPath(path)) {
                    app->OpenPaths({std::filesystem::path(path)});
                } else {
                    app->SendStatus(
                        "LeanDoc opens .docx, .dotx, .docm, .dotm, .doc, .rtf, and .odt files.",
                        "warning");
                }
                g_free(path);
            }
        }
        return TRUE;
    }
    if (type == WEBKIT_POLICY_DECISION_TYPE_RESPONSE) {
        auto* response = WEBKIT_RESPONSE_POLICY_DECISION(decision);
        if (webkit_response_policy_decision_is_main_frame_main_resource(response) &&
            !webkit_response_policy_decision_is_mime_type_supported(response)) {
            webkit_policy_decision_ignore(decision);
        } else {
            webkit_policy_decision_use(decision);
        }
        return TRUE;
    }
    return FALSE;
}

// The page's context menu keeps only copy and text-editing actions. WebKit's
// own items such as "Download Linked File", "Open Link", and "Open Image in
// New Window" would fetch what the document points to.
static bool IsAllowedContextMenuAction(WebKitContextMenuAction action) {
    switch (action) {
        case WEBKIT_CONTEXT_MENU_ACTION_NO_ACTION:  // separators
        case WEBKIT_CONTEXT_MENU_ACTION_COPY:
        case WEBKIT_CONTEXT_MENU_ACTION_COPY_LINK_TO_CLIPBOARD:
        case WEBKIT_CONTEXT_MENU_ACTION_CUT:
        case WEBKIT_CONTEXT_MENU_ACTION_PASTE:
        case WEBKIT_CONTEXT_MENU_ACTION_PASTE_AS_PLAIN_TEXT:
        case WEBKIT_CONTEXT_MENU_ACTION_DELETE:
        case WEBKIT_CONTEXT_MENU_ACTION_SELECT_ALL:
            return true;
        default:
            return false;
    }
}

gboolean LinuxApp::OnContextMenu(
    WebKitWebView*, WebKitContextMenu* menu, WebKitHitTestResult*, gpointer data) {
    std::vector<WebKitContextMenuItem*> removed;
    for (GList* item = webkit_context_menu_get_items(menu); item != nullptr; item = item->next) {
        auto* entry = WEBKIT_CONTEXT_MENU_ITEM(item->data);
        if (!IsAllowedContextMenuAction(webkit_context_menu_item_get_stock_action(entry)) ||
            webkit_context_menu_item_get_submenu(entry) != nullptr) {
            removed.push_back(entry);
        }
    }
    for (WebKitContextMenuItem* entry : removed) {
        webkit_context_menu_remove(menu, entry);
    }
    // Drop separators left at either end or doubled up.
    removed.clear();
    WebKitContextMenuItem* lastKept = nullptr;
    for (GList* item = webkit_context_menu_get_items(menu); item != nullptr; item = item->next) {
        auto* entry = WEBKIT_CONTEXT_MENU_ITEM(item->data);
        const bool separator = webkit_context_menu_item_is_separator(entry);
        if (separator && (lastKept == nullptr || webkit_context_menu_item_is_separator(lastKept))) {
            removed.push_back(entry);
        } else {
            lastKept = entry;
        }
    }
    if (lastKept != nullptr && webkit_context_menu_item_is_separator(lastKept)) {
        removed.push_back(lastKept);
    }
    for (WebKitContextMenuItem* entry : removed) {
        webkit_context_menu_remove(menu, entry);
    }
    const guint remaining = webkit_context_menu_get_n_items(menu);
    auto* app = static_cast<LinuxApp*>(data);
    if (app->testScript_) {
        std::string actions;
        for (GList* item = webkit_context_menu_get_items(menu); item != nullptr; item = item->next) {
            actions += actions.empty() ? "" : ",";
            actions += std::to_string(static_cast<int>(webkit_context_menu_item_get_stock_action(
                WEBKIT_CONTEXT_MENU_ITEM(item->data))));
        }
        std::printf("LEANDOC_EVENT context-menu actions=%s\n", actions.c_str());
        std::fflush(stdout);
    }
    // TRUE suppresses the menu when nothing is left.
    return remaining == 0 ? TRUE : FALSE;
}

GtkWidget* LinuxApp::OnCreateWebView(WebKitWebView*, WebKitNavigationAction*, gpointer) {
    return nullptr;
}

gboolean LinuxApp::OnPermissionRequest(
    WebKitWebView*, WebKitPermissionRequest* request, gpointer) {
    webkit_permission_request_deny(request);
    return TRUE;
}

gboolean LinuxApp::OnQueryPermissionState(
    WebKitWebView*, WebKitPermissionStateQuery* query, gpointer) {
    webkit_permission_state_query_finish(query, WEBKIT_PERMISSION_STATE_DENIED);
    return TRUE;
}

void LinuxApp::OnDownloadStarted(WebKitNetworkSession*, WebKitDownload* download, gpointer) {
    webkit_download_cancel(download);
}

gboolean LinuxApp::OnScriptDialog(WebKitWebView*, WebKitScriptDialog* dialog, gpointer) {
    webkit_script_dialog_close(dialog);
    return TRUE;
}

gboolean LinuxApp::OnRunFileChooser(
    WebKitWebView*, WebKitFileChooserRequest* request, gpointer) {
    webkit_file_chooser_request_cancel(request);
    return TRUE;
}

gboolean LinuxApp::OnEnterFullscreen(WebKitWebView*, gpointer) {
    return TRUE;
}

gboolean LinuxApp::OnPrint(WebKitWebView*, WebKitPrintOperation*, gpointer) {
    return TRUE;
}

void LinuxApp::OnWebProcessTerminated(
    WebKitWebView*, WebKitWebProcessTerminationReason, gpointer data) {
    auto* app = static_cast<LinuxApp*>(data);
    if (app->smokeTest_) {
        app->CompleteSmoke(false, "The WebKit web process exited.");
        return;
    }
    // One window holds every tab, so the reader is reloaded, but only a few
    // times a minute: a document that keeps crashing the renderer must not
    // trap the window in a reload loop. After three recoveries the active
    // tab shows an error page instead of the document; after one more the
    // window stays as it is.
    const auto now = std::chrono::steady_clock::now();
    if (app->recoveriesInWindow_ == 0 || now - app->recoveryWindowStart_ > std::chrono::minutes(1)) {
        app->recoveryWindowStart_ = now;
        app->recoveriesInWindow_ = 0;
    }
    ++app->recoveriesInWindow_;
    if (app->testScript_) {
        std::printf("LEANDOC_EVENT web-process-terminated recoveries=%u\n",
                    app->recoveriesInWindow_);
        std::fflush(stdout);
    }
    if (app->recoveriesInWindow_ > 4) {
        return;
    }
    if (app->recoveriesInWindow_ == 4) {
        if (Tab* tab = app->ActiveTab()) {
            tab->rendererStopped = true;
        }
    }
    app->NavigateToReader();
}

gboolean LinuxApp::OnDrop(GtkDropTarget*, const GValue* value, double, double, gpointer data) {
    auto* app = static_cast<LinuxApp*>(data);
    if (!G_VALUE_HOLDS(value, GDK_TYPE_FILE_LIST)) {
        return FALSE;
    }
    auto* list = static_cast<GdkFileList*>(g_value_get_boxed(value));
    GSList* files = gdk_file_list_get_files(list);
    std::vector<std::filesystem::path> paths;
    for (GSList* item = files; item != nullptr; item = item->next) {
        char* path = g_file_get_path(G_FILE(item->data));
        if (path != nullptr) {
            if (core::IsSupportedDocumentPath(path)) {
                paths.emplace_back(path);
            }
            g_free(path);
        }
    }
    g_slist_free(files);
    if (paths.empty()) {
        app->SendStatus(
            "LeanDoc opens .docx, .dotx, .docm, .dotm, .doc, .rtf, and .odt files.", "warning");
        return FALSE;
    }
    app->OpenPaths(paths);
    return TRUE;
}

void LinuxApp::OnOpenDialogFinished(GObject* source, GAsyncResult* result, gpointer data) {
    auto* window = GTK_WIDGET(data);
    auto* app = static_cast<LinuxApp*>(g_object_get_data(G_OBJECT(window), "leandoc-app"));
    GError* error = nullptr;
    GListModel* files =
        gtk_file_dialog_open_multiple_finish(GTK_FILE_DIALOG(source), result, &error);
    if (files != nullptr && app != nullptr) {
        std::vector<std::filesystem::path> paths;
        const guint count = g_list_model_get_n_items(files);
        for (guint index = 0; index < count; ++index) {
            auto* file = G_FILE(g_list_model_get_item(files, index));
            char* path = g_file_get_path(file);
            if (path != nullptr) {
                paths.emplace_back(path);
                g_free(path);
            }
            g_object_unref(file);
        }
        if (paths.empty()) {
            app->SendStatus("LeanDoc can open local files only.", "warning");
        } else {
            app->OpenPaths(paths);
        }
    }
    g_clear_object(&files);
    g_clear_error(&error);
    g_object_unref(source);
    g_object_unref(window);
}

void LinuxApp::OnDirectoryChanged(
    GFileMonitor*, GFile* file, GFile* otherFile, GFileMonitorEvent, gpointer data) {
    auto* app = static_cast<LinuxApp*>(data);
    const Tab* tab = app->ActiveTab();
    if (tab == nullptr) {
        return;
    }
    const std::string expected = tab->path.filename().string();
    bool matches = false;
    for (GFile* candidate : {file, otherFile}) {
        if (candidate == nullptr) {
            continue;
        }
        char* basename = g_file_get_basename(candidate);
        if (basename != nullptr && expected == basename) {
            matches = true;
        }
        g_free(basename);
    }
    if (matches) {
        app->ScheduleReload();
    }
}

void LinuxApp::OnSmokeProbeFinished(GObject* source, GAsyncResult* result, gpointer data) {
    auto* app = static_cast<LinuxApp*>(data);
    GError* error = nullptr;
    JSCValue* value =
        webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(source), result, &error);
    if (value == nullptr || !jsc_value_is_string(value)) {
        const std::string reason =
            error != nullptr ? error->message : "The DOM probe returned no result.";
        g_clear_error(&error);
        g_clear_object(&value);
        app->CompleteSmoke(false, reason);
        return;
    }
    char* text = jsc_value_to_string(value);
    JSCValue* parsed = jsc_value_new_from_json(jsc_value_get_context(value), text);
    const std::string summary = text == nullptr ? "" : text;
    g_free(text);
    g_object_unref(value);

    const auto pages = parsed == nullptr ? std::nullopt : UnsignedProperty(parsed, "pages");
    const auto offOrigin =
        parsed == nullptr ? std::nullopt : UnsignedProperty(parsed, "offOrigin");
    const auto csp = parsed == nullptr ? std::nullopt : UnsignedProperty(parsed, "csp");
    const auto textLength = parsed == nullptr ? std::nullopt : UnsignedProperty(parsed, "text");
    const auto state = parsed == nullptr ? std::nullopt : StringProperty(parsed, "state");
    const auto lang = parsed == nullptr ? std::nullopt : StringProperty(parsed, "lang");
    const auto open = parsed == nullptr ? std::nullopt : StringProperty(parsed, "open");
    g_clear_object(&parsed);
    // The page shows the interface language the host resolved, and a
    // language other than English is translated.
    const std::string shown = lang.value_or("");
    const bool translated = shown == app->InterfaceLanguage() &&
                            (shown == "en" || open.value_or("Open") != "Open");
    const bool success = translated && state.value_or("") == "ready" && pages.value_or(0) >= 1 &&
                         textLength.value_or(0) > 0 &&
                         offOrigin.value_or(1) == 0 && csp.value_or(1) == 0;
    app->CompleteSmoke(
        success, summary + " renderMs=" + std::to_string(app->smokeRenderMs_));
}

gboolean LinuxApp::OnReloadTimer(gpointer data) {
    auto* app = static_cast<LinuxApp*>(data);
    app->reloadTimer_ = 0;
    if (app->ActiveTab() != nullptr && app->readerReady_) {
        app->ShowActiveTab(true);
    }
    return G_SOURCE_REMOVE;
}

gboolean LinuxApp::OnExitAfterRender(gpointer data) {
    auto* app = static_cast<LinuxApp*>(data);
    app->exitTimer_ = 0;
    g_application_quit(G_APPLICATION(app->application_));
    return G_SOURCE_REMOVE;
}

void LinuxApp::OnWindowMapped(GtkWidget* widget, gpointer) {
    // Only the first map counts; later maps follow a minimize.
    g_signal_handlers_disconnect_by_func(
        widget, reinterpret_cast<gpointer>(OnWindowMapped), nullptr);
    TraceTiming("window-visible");
}

gboolean LinuxApp::OnSmokeTimeout(gpointer data) {
    auto* app = static_cast<LinuxApp*>(data);
    app->smokeTimeout_ = 0;
    app->CompleteSmoke(false, "Timed out before the reader reported a rendered document.");
    return G_SOURCE_REMOVE;
}

}  // namespace leandoc::linux_host
