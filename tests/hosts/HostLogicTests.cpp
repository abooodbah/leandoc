// Portable checks of the host logic that does not need a window: the
// open-in-editor order on Windows and Linux, Windows command-line quoting, and
// the reader message parser. CTest runs this on every operating system.

#include "core/InterfaceText.h"
#include "core/ReaderSettings.h"
#include "linux/EditorChoice.h"
#include "linux/TestHooks.h"
#include "windows/ContextMenu.h"
#include "windows/EditorChoice.h"
#include "core/HostJson.h"
#include "core/FirstRun.h"
#include "core/UpdateCheck.h"
#include "core/WindowFrame.h"
#include "windows/TestHooks.h"

#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool condition, const char* description) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL  " << description << '\n';
    }
}

std::string Narrow(const std::wstring& value) {
    std::string output;
    for (const wchar_t character : value) {
        output.push_back(character < 0x80 ? static_cast<char>(character) : '?');
    }
    return output;
}

// The reverse of QuoteArgument, following CommandLineToArgvW for arguments
// after the first: 2n backslashes and a quote give n backslashes and toggle
// quoting; 2n+1 give n backslashes and a literal quote.
std::vector<std::wstring> SplitCommandLine(const std::wstring& line) {
    std::vector<std::wstring> arguments;
    std::wstring current;
    bool quoted = false;
    bool any = false;
    for (std::size_t index = 0; index < line.size();) {
        const wchar_t character = line[index];
        if (character == L'\\') {
            std::size_t count = 0;
            while (index < line.size() && line[index] == L'\\') {
                ++count;
                ++index;
            }
            if (index < line.size() && line[index] == L'"') {
                current.append(count / 2, L'\\');
                if (count % 2 == 1) {
                    current.push_back(L'"');
                    ++index;
                }
            } else {
                current.append(count, L'\\');
            }
            any = true;
            continue;
        }
        if (character == L'"') {
            quoted = !quoted;
            any = true;
            ++index;
            continue;
        }
        if ((character == L' ' || character == L'\t') && !quoted) {
            if (any) {
                arguments.push_back(current);
                current.clear();
                any = false;
            }
            ++index;
            continue;
        }
        current.push_back(character);
        any = true;
        ++index;
    }
    if (any) {
        arguments.push_back(current);
    }
    return arguments;
}

void TestWindowsEditorOrder() {
    using namespace leandoc::windows_host;
    const auto toUtf8 = [](const std::wstring& value) { return Narrow(value); };

    EditorCandidates all;
    all.word = L"C:\\Office\\WINWORD.EXE";
    all.libreOffice = L"C:\\LibreOffice\\program\\soffice.exe";
    all.defaultApp = L"C:\\Apps\\Writer.exe";
    all.defaultAppName = L"Writer";
    auto choice = ChooseEditor(all, toUtf8);
    Check(choice.kind == EditorKind::Word && choice.label == "Open in Word",
          "Windows prefers Word when it is installed");

    all.word.clear();
    choice = ChooseEditor(all, toUtf8);
    Check(choice.kind == EditorKind::LibreOffice && choice.label == "Open in LibreOffice",
          "Windows falls back to LibreOffice");

    all.libreOffice.clear();
    choice = ChooseEditor(all, toUtf8);
    Check(choice.kind == EditorKind::Default && choice.label == "Open in Writer",
          "Windows falls back to the named default app");

    all.defaultAppName.clear();
    choice = ChooseEditor(all, toUtf8);
    Check(choice.label == "Open with default app", "an unnamed default app has a generic label");

    all.defaultIsSelf = true;
    choice = ChooseEditor(all, toUtf8);
    Check(choice.kind == EditorKind::Web && choice.label == "Open Word for the web" &&
              choice.target == L"https://www.office.com/launch/word",
          "LeanDoc never offers itself; the last resort is Word for the web");
    Check(std::string(EditorKindName(EditorKind::Web)) == "web" &&
              std::string(EditorKindName(EditorKind::Default)) == "default" &&
              std::string(EditorKindName(EditorKind::LibreOffice)) == "libreoffice" &&
              std::string(EditorKindName(EditorKind::Word)) == "word",
          "Windows editor kinds use the protocol names");
}

void TestLinuxEditorOrder() {
    using namespace leandoc::linux_host;
    EditorCandidates candidates;
    candidates.libreOffice = "/usr/bin/libreoffice";
    candidates.defaultApp = "org.example.Writer.desktop";
    candidates.defaultAppName = "Writer";
    auto choice = ChooseEditor(candidates);
    Check(choice.kind == EditorKind::LibreOffice && !choice.targetIsDesktopId,
          "Linux prefers LibreOffice on PATH");

    candidates.libreOffice = "libreoffice-writer.desktop";
    candidates.libreOfficeIsDesktopId = true;
    choice = ChooseEditor(candidates);
    Check(choice.kind == EditorKind::LibreOffice && choice.targetIsDesktopId,
          "Linux accepts LibreOffice Writer's desktop entry");

    candidates.libreOffice.clear();
    choice = ChooseEditor(candidates);
    Check(choice.kind == EditorKind::Default && choice.label == "Open in Writer" &&
              choice.targetIsDesktopId,
          "Linux falls back to the default application for Word documents");

    candidates.defaultIsSelf = true;
    choice = ChooseEditor(candidates);
    Check(choice.kind == EditorKind::Web && choice.target == "https://www.office.com/launch/word",
          "Linux never offers LeanDoc itself and ends with Word for the web");
}

// The web editor: the web page the editor button opens when no desktop
// editor is found. Word for the web is the default; Google Docs is the other.
void TestWebEditorSetting() {
    namespace rs = leandoc::settings;
    using rs::WebEditor;
    Check(std::string(rs::WebEditorName(WebEditor::Word)) == "word" &&
              std::string(rs::WebEditorName(WebEditor::Google)) == "google",
          "the web editor saves as word or google");
    for (const WebEditor value : {WebEditor::Word, WebEditor::Google}) {
        Check(rs::ParseWebEditor(rs::WebEditorName(value)) == value,
              "a saved web editor reads back as it was saved");
    }
    Check(rs::ParseWebEditor("Google") == WebEditor::Google && rs::ParseWebEditor("GOOGLE") == WebEditor::Google,
          "saved web editors read back, ignoring ASCII case");
    Check(rs::ParseWebEditor("") == WebEditor::Word && rs::ParseWebEditor("bing") == WebEditor::Word &&
              rs::ParseWebEditor("google ") == WebEditor::Word,
          "a missing or unknown web editor reads as Word for the web");
    Check(rs::IsWebEditorName("word") && rs::IsWebEditorName("google") && rs::IsWebEditorName("Google") &&
              !rs::IsWebEditorName("") && !rs::IsWebEditorName("bing"),
          "only word and google are web editors");
    Check(std::string(rs::WebEditorUrl(WebEditor::Word)) == "https://www.office.com/launch/word",
          "Word for the web keeps its address");
    Check(std::string(rs::WebEditorUrl(WebEditor::Google)) == "https://docs.google.com/document/u/0/",
          "Google Docs opens its document list");
    Check(std::string(rs::WebEditorLabel(WebEditor::Word)) == "Open Word for the web" &&
              std::string(rs::WebEditorLabel(WebEditor::Google)) == "Open Google Docs",
          "each web editor has its button label");
    Check(std::string(rs::WebEditorOpenedMessage(WebEditor::Word)) ==
              "Word for the web opened in your browser. Upload the file there to read or edit it.",
          "the Word for the web message is unchanged");
    Check(std::string(rs::WebEditorOpenedMessage(WebEditor::Google)) ==
              "Google Docs opened in your browser. Upload the file there to read or edit it.",
          "the Google Docs message says to upload the file");
}

void TestWebEditorChoice() {
    namespace rs = leandoc::settings;
    using rs::WebEditor;
    {
        using namespace leandoc::windows_host;
        const auto toUtf8 = [](const std::wstring& value) { return Narrow(value); };
        EditorCandidates none;
        auto choice = ChooseEditor(none, toUtf8);
        Check(choice.kind == EditorKind::Web && choice.label == "Open Word for the web" &&
                  choice.target == L"https://www.office.com/launch/word",
              "Windows: with no web editor given the fallback is Word for the web");
        choice = ChooseEditor(none, toUtf8, WebEditor::Word);
        Check(choice.kind == EditorKind::Web && choice.label == "Open Word for the web",
              "Windows: Word for the web chosen");
        choice = ChooseEditor(none, toUtf8, WebEditor::Google);
        Check(choice.kind == EditorKind::Web && choice.label == "Open Google Docs" &&
                  choice.target == L"https://docs.google.com/document/u/0/",
              "Windows: Google Docs chosen");
        Check(std::string(EditorKindName(choice.kind)) == "web", "Windows: Google Docs is the web kind");

        EditorCandidates self;
        self.defaultApp = L"C:\\LeanDoc\\LeanDoc.exe";
        self.defaultIsSelf = true;
        choice = ChooseEditor(self, toUtf8, WebEditor::Google);
        Check(choice.kind == EditorKind::Web && choice.label == "Open Google Docs",
              "Windows: LeanDoc as the default app still reaches the web editor");

        EditorCandidates installed;
        installed.word = L"C:\\Office\\WINWORD.EXE";
        installed.libreOffice = L"C:\\LibreOffice\\program\\soffice.exe";
        installed.defaultApp = L"C:\\Apps\\Writer.exe";
        installed.defaultAppName = L"Writer";
        choice = ChooseEditor(installed, toUtf8, WebEditor::Google);
        Check(choice.kind == EditorKind::Word && choice.label == "Open in Word",
              "Windows: Word comes before the web editor");
        installed.word.clear();
        choice = ChooseEditor(installed, toUtf8, WebEditor::Google);
        Check(choice.kind == EditorKind::LibreOffice, "Windows: LibreOffice comes before the web editor");
        installed.libreOffice.clear();
        choice = ChooseEditor(installed, toUtf8, WebEditor::Google);
        Check(choice.kind == EditorKind::Default && choice.label == "Open in Writer",
              "Windows: the default app comes before the web editor");
    }
    {
        using namespace leandoc::linux_host;
        EditorCandidates none;
        auto choice = ChooseEditor(none);
        Check(choice.kind == EditorKind::Web && choice.label == "Open Word for the web" &&
                  choice.target == "https://www.office.com/launch/word",
              "Linux: with no web editor given the fallback is Word for the web");
        choice = ChooseEditor(none, WebEditor::Google);
        Check(choice.kind == EditorKind::Web && choice.label == "Open Google Docs" &&
                  choice.target == "https://docs.google.com/document/u/0/" && !choice.targetIsDesktopId,
              "Linux: Google Docs chosen");

        EditorCandidates self;
        self.defaultApp = "io.github.abooodbah.leandoc.desktop";
        self.defaultIsSelf = true;
        choice = ChooseEditor(self, WebEditor::Google);
        Check(choice.kind == EditorKind::Web && choice.label == "Open Google Docs",
              "Linux: LeanDoc as the default app still reaches the web editor");

        EditorCandidates installed;
        installed.libreOffice = "/usr/bin/libreoffice";
        installed.defaultApp = "org.example.Writer.desktop";
        installed.defaultAppName = "Writer";
        choice = ChooseEditor(installed, WebEditor::Google);
        Check(choice.kind == EditorKind::LibreOffice, "Linux: LibreOffice comes before the web editor");
        installed.libreOffice.clear();
        choice = ChooseEditor(installed, WebEditor::Google);
        Check(choice.kind == EditorKind::Default && choice.label == "Open in Writer",
              "Linux: the default app comes before the web editor");
    }
}

void TestQuoting() {
    using leandoc::windows_host::BuildCommandLine;
    const std::vector<std::wstring> cases[] = {
        {L"C:\\Program Files\\LibreOffice\\program\\soffice.exe", L"C:\\Docs\\Plan.docx"},
        {L"C:\\Office\\WINWORD.EXE", L"C:\\My Docs\\Trailing\\"},
        {L"C:\\a.exe", L"C:\\x\\\"quoted\" name.docx"},
        {L"C:\\a.exe", L""},
        {L"C:\\a.exe", L"tab\there"},
        {L"C:\\a.exe", L"back\\\\slashes\\\\"},
    };
    for (const auto& arguments : cases) {
        const std::wstring line = BuildCommandLine(arguments);
        const auto parsed = SplitCommandLine(line);
        Check(parsed == arguments, ("command line round trip: " + Narrow(line)).c_str());
    }
    Check(BuildCommandLine({L"C:\\a.exe", L"plain"}) == L"C:\\a.exe plain",
          "plain arguments are not quoted");
}

void TestJson() {
    using namespace leandoc::host_json;
    auto message = ParseMessage(
        R"("{\"type\":\"rendered\",\"tab\":3,\"generation\":2,\"pages\":12,\"ms\":40.5}")");
    Check(message.has_value(), "a JSON string holding an object parses");
    if (message) {
        Check(GetString(*message, "type") == std::optional<std::string>("rendered"),
              "type is read");
        Check(GetUnsigned(*message, "tab") == std::optional<unsigned>(3u), "tab is read");
        Check(!GetUnsigned(*message, "ms").has_value(), "a fraction is not an unsigned value");
    }
    message = ParseMessage(R"({"type":"link","href":"https://example.com/a?b=\u00e9&c=\ud83d\ude00"})");
    Check(message && GetString(*message, "href") ==
                         std::optional<std::string>("https://example.com/a?b=\xC3\xA9&c=\xF0\x9F\x98\x80"),
          "escapes and surrogate pairs decode to UTF-8");
    message = ParseMessage(R"({"type":"x","nested":{"a":[1,2,{"b":null}]},"flag":true})");
    Check(message && GetString(*message, "type").has_value(), "nested values are skipped");
    Check(!ParseMessage(R"({"type":"x",})").has_value(), "a trailing comma is refused");
    Check(!ParseMessage(R"({"type":"x"} extra)").has_value(), "trailing text is refused");
    Check(!ParseMessage(R"({"type":"\ud800"})").has_value(), "a lone surrogate is refused");
    Check(!ParseMessage("[1,2]").has_value(), "an array is not a message");
    Check(!ParseMessage(R"("not an object")").has_value(), "a plain string is not a message");
    std::string deep;
    for (int index = 0; index < 40; ++index) {
        deep += "{\"a\":";
    }
    deep += "1";
    for (int index = 0; index < 40; ++index) {
        deep += "}";
    }
    Check(!ParseMessage(deep).has_value(), "nesting is bounded");
    Check(!ParseMessage(std::string(70000, ' ')).has_value(), "size is bounded");
    message = ParseMessage(R"({"type":"selectTab","id":-1})");
    Check(message && !GetUnsigned(*message, "id").has_value(), "negative ids are refused");
}

}  // namespace

// SPEC section 5 test hooks: the flag parser rejects anything but plain
// milliseconds, and trace lines have one fixed shape on every host.
void TestHooks() {
    namespace lh = leandoc::linux_host;
    namespace wh = leandoc::windows_host;
    Check(lh::ParseExitAfterRender("--exit-after-render=0") == 0u, "Linux accepts 0 ms");
    Check(lh::ParseExitAfterRender("--exit-after-render=1500") == 1500u,
          "Linux accepts 1500 ms");
    Check(lh::ParseExitAfterRender("--exit-after-render=600000") == 600000u,
          "Linux accepts the 600000 ms ceiling");
    Check(!lh::ParseExitAfterRender("--exit-after-render=600001"),
          "Linux rejects more than 600000 ms");
    Check(!lh::ParseExitAfterRender("--exit-after-render="), "Linux rejects an empty value");
    Check(!lh::ParseExitAfterRender("--exit-after-render=-5"), "Linux rejects a sign");
    Check(!lh::ParseExitAfterRender("--exit-after-render=1e3"), "Linux rejects exponents");
    Check(!lh::ParseExitAfterRender("--exit-after-renders=5"), "Linux rejects other flags");
    Check(lh::FormatTimingLine("rendered", 812, "pages=3 readerMs=140") ==
              "LEANDOC_TIMING rendered 812 pages=3 readerMs=140",
          "Linux trace line shape");
    Check(lh::FormatTimingLine("process-start", 4) == "LEANDOC_TIMING process-start 4",
          "Linux trace line without details");

    Check(wh::ParseExitAfterRender(L"--exit-after-render=250") == 250u,
          "Windows accepts 250 ms");
    Check(!wh::ParseExitAfterRender(L"--exit-after-render=abc"),
          "Windows rejects letters");
    Check(!wh::ParseExitAfterRender(L"--exit-after-render=1234567"),
          "Windows rejects seven digits");
    Check(wh::FormatTimingLine("package-served", 90, "coreMs=3 bytes=10") ==
              "LEANDOC_TIMING package-served 90 coreMs=3 bytes=10\n",
          "Windows trace line shape");
}

// --test-script lines: one command per line, the argument kept as written.
void TestScriptCommands() {
    namespace lh = leandoc::linux_host;
    using Kind = lh::ScriptCommandKind;
    Check(lh::ParseScriptCommand("").kind == Kind::Empty, "a blank script line is empty");
    Check(lh::ParseScriptCommand("  # note").kind == Kind::Empty, "a comment is empty");
    const auto js = lh::ParseScriptCommand("js return {a: 1}\r\n");
    Check(js.kind == Kind::Js && js.argument == "return {a: 1}",
          "js keeps its body and drops the line ending");
    Check(lh::ParseScriptCommand("js").kind == Kind::Invalid, "js needs a body");
    Check(lh::ParseScriptCommand("wait document.body").kind == Kind::Wait, "wait parses");
    Check(lh::ParseScriptCommand("wait-render").kind == Kind::WaitRender, "wait-render parses");
    Check(lh::ParseScriptCommand("wait-render 5").kind == Kind::Invalid,
          "wait-render takes no argument");
    const auto open = lh::ParseScriptCommand("open /tmp/a b.docx");
    Check(open.kind == Kind::Open && open.argument == "/tmp/a b.docx",
          "open keeps spaces in the path");
    const auto sleep = lh::ParseScriptCommand("sleep 250");
    Check(sleep.kind == Kind::Sleep && sleep.number == 250u, "sleep takes milliseconds");
    Check(lh::ParseScriptCommand("sleep -1").kind == Kind::Invalid, "sleep rejects a sign");
    Check(lh::ParseScriptCommand("sleep 99999999").kind == Kind::Invalid,
          "sleep rejects eight digits");
    const auto resize = lh::ParseScriptCommand("resize 800 600");
    Check(resize.kind == Kind::Resize && resize.number == 800u && resize.secondNumber == 600u,
          "resize takes a width and a height");
    Check(lh::ParseScriptCommand("resize 100 100").kind == Kind::Invalid,
          "resize refuses tiny windows");
    Check(lh::ParseScriptCommand("system-theme dark").kind == Kind::SystemTheme,
          "system-theme dark parses");
    Check(lh::ParseScriptCommand("system-theme blue").kind == Kind::Invalid,
          "system-theme accepts light and dark only");
    Check(lh::ParseScriptCommand("quit").kind == Kind::Quit, "quit parses");
    Check(lh::ParseScriptCommand("rm -rf /").kind == Kind::Invalid,
          "unknown commands are invalid");
}

// Context menus keep copy and editing items only; nothing that fetches.
void TestContextMenu() {
    namespace wh = leandoc::windows_host;
    for (const wchar_t* allowed : {L"copy", L"copyLinkLocation", L"selectAll", L"paste"}) {
        Check(wh::IsAllowedContextMenuItem(allowed), "Windows keeps copy and edit items");
    }
    for (const wchar_t* refused :
         {L"saveLinkAs", L"openLinkInNewWindow", L"saveImageAs", L"copyImageLocation",
          L"copyImage", L"saveAs", L"print", L"reload", L"back", L"forward",
          L"inspectElement", L"share", L"webCapture", L"createQrCode", L"", L"Copy"}) {
        Check(!wh::IsAllowedContextMenuItem(refused), "Windows drops every other item");
    }
}

// The five themes, saved and sent under the same names by every host, with
// LeanMark's canvas colours for the window background.
void TestReaderSettings() {
    namespace rs = leandoc::settings;
    using rs::Theme;
    const Theme all[] = {Theme::System, Theme::Light, Theme::Dark, Theme::Dim, Theme::Dusk};
    const char* names[] = {"system", "light", "dark", "dim", "dusk"};
    for (int index = 0; index < 5; ++index) {
        Check(std::string(rs::ThemeName(all[index])) == names[index], "each theme saves under its name");
        Check(rs::ParseTheme(names[index]) == all[index], "each saved name reads back");
        Check(rs::IsThemeName(names[index]), "the five names are themes");
    }
    Check(rs::ParseTheme("DIM") == Theme::Dim && rs::ParseTheme("Dusk") == Theme::Dusk,
          "theme names ignore ASCII case");
    Check(rs::ParseTheme("sepia") == Theme::System && rs::ParseTheme("") == Theme::System,
          "an unknown or empty name reads as System");
    Check(!rs::IsThemeName("sepia") && !rs::IsThemeName(""), "unknown names are refused");
    Check(rs::NextTheme(Theme::System) == Theme::Light && rs::NextTheme(Theme::Light) == Theme::Dark &&
              rs::NextTheme(Theme::Dark) == Theme::Dim && rs::NextTheme(Theme::Dim) == Theme::Dusk &&
              rs::NextTheme(Theme::Dusk) == Theme::System,
          "the theme cycle is System, Light, Dark, Dim, Dusk");
    Check(!rs::IsDarkTheme(Theme::Light, true) && rs::IsDarkTheme(Theme::Dark, false) &&
              rs::IsDarkTheme(Theme::Dim, false) && rs::IsDarkTheme(Theme::Dusk, false),
          "Dark, Dim and Dusk have a dark window frame");
    Check(rs::IsDarkTheme(Theme::System, true) && !rs::IsDarkTheme(Theme::System, false),
          "System follows the platform");
    const auto same = [](rs::Rgb color, int red, int green, int blue) {
        return color.red == red && color.green == green && color.blue == blue;
    };
    Check(same(rs::ThemeCanvas(Theme::Light, true), 0xfa, 0xf9, 0xf7), "the light canvas is #faf9f7");
    Check(same(rs::ThemeCanvas(Theme::Dark, false), 0x0e, 0x0d, 0x0b), "the dark canvas is #0e0d0b");
    Check(same(rs::ThemeCanvas(Theme::Dim, false), 0x1e, 0x20, 0x23), "the dim canvas is #1e2023");
    Check(same(rs::ThemeCanvas(Theme::Dusk, false), 0x22, 0x1e, 0x19), "the dusk canvas is #221e19");
    Check(same(rs::ThemeCanvas(Theme::System, true), 0x0e, 0x0d, 0x0b) &&
              same(rs::ThemeCanvas(Theme::System, false), 0xfa, 0xf9, 0xf7),
          "System paints Dark or Light");

    // The page colour: white like paper (the default) or the theme's colours.
    using rs::PageColor;
    Check(std::string(rs::PageColorName(PageColor::Paper)) == "paper" &&
              std::string(rs::PageColorName(PageColor::Theme)) == "theme",
          "the page colour saves as paper or theme");
    Check(rs::ParsePageColor("theme") == PageColor::Theme && rs::ParsePageColor("Theme") == PageColor::Theme &&
              rs::ParsePageColor("paper") == PageColor::Paper,
          "saved page colours read back, ignoring ASCII case");
    Check(rs::ParsePageColor("sepia") == PageColor::Paper && rs::ParsePageColor("") == PageColor::Paper,
          "an unknown or missing page colour reads as paper");
    Check(rs::IsPageColorName("paper") && rs::IsPageColorName("theme") && !rs::IsPageColorName("sepia") &&
              !rs::IsPageColorName(""),
          "only paper and theme are page colours");
}

// The interface language: saved as system, en, zh-CN, ja or ru by every host,
// resolved against the system language as the reader page does (see
// tests/reader/localization.test.mjs for the page's copy of the rule).
void TestInterfaceLanguages() {
    namespace rs = leandoc::settings;
    using rs::Language;
    const Language all[] = {Language::System, Language::English, Language::ChineseSimplified,
                            Language::Japanese, Language::Russian};
    const char* names[] = {"system", "en", "zh-CN", "ja", "ru"};
    for (int index = 0; index < 5; ++index) {
        Check(std::string(rs::LanguageName(all[index])) == names[index],
              "each language saves under its name");
        Check(rs::ParseLanguage(names[index]) == all[index], "each saved language reads back");
        Check(rs::IsLanguageName(names[index]), "the five names are languages");
    }
    Check(rs::ParseLanguage("JA") == Language::Japanese &&
              rs::ParseLanguage("zh-cn") == Language::ChineseSimplified &&
              rs::ParseLanguage("EN") == Language::English && rs::ParseLanguage("RU") == Language::Russian,
          "saved language names ignore ASCII case");
    Check(rs::ParseLanguage("fr") == Language::System && rs::ParseLanguage("") == Language::System &&
              rs::ParseLanguage("zh-TW") == Language::System,
          "an unknown, empty, or later language reads as System");
    Check(!rs::IsLanguageName("fr") && !rs::IsLanguageName("") && !rs::IsLanguageName("zh"),
          "unknown language names are refused");

    const auto system = [](const char* tag) { return std::string(rs::SystemInterfaceLanguage(tag)); };
    for (const char* tag : {"ru", "ru-RU", "RU-ru", "ru_RU.UTF-8", "ru_RU", "ru-UA", "ru_RU@euro", "ru-Cyrl-RU"}) {
        Check(system(tag) == "ru", "a Russian system language picks Russian");
    }
    for (const char* tag : {"uk-UA", "be-BY", "bg-BG", "kk-KZ", "rus", "ruthenian", "run", "r", "-ru"}) {
        Check(system(tag) == "en", "a related or look-alike system language keeps English");
    }
    for (const char* tag : {"ja", "ja-JP", "JA-jp", "ja_JP.UTF-8", "ja_JP", "ja_JP.eucJP"}) {
        Check(system(tag) == "ja", "a Japanese system language picks Japanese");
    }
    for (const char* tag : {"zh", "zh-CN", "zh-cn", "zh-SG", "ZH-sg", "zh-Hans", "zh-Hans-CN",
                            "zh-Hans-HK", "zh_CN.UTF-8", "zh_CN"}) {
        Check(system(tag) == "zh-CN", "a Simplified Chinese system language picks Simplified Chinese");
    }
    // As in LeanMark: Traditional Chinese keeps English.
    for (const char* tag : {"zh-TW", "zh-HK", "zh-MO", "zh-Hant", "zh-Hant-TW", "zh_TW.UTF-8", "zh_TW"}) {
        Check(system(tag) == "en", "a Traditional Chinese system language keeps English");
    }
    for (const char* tag : {"", "en", "en-US", "fr-FR", "de", "C", "POSIX", "jv-ID", "jax", "zhx",
                            "zu-ZA", "-ja", "jpn"}) {
        Check(system(tag) == "en", "any other system language picks English");
    }
    Check(std::string(rs::ResolveInterfaceLanguage(Language::System, "ja-JP")) == "ja" &&
              std::string(rs::ResolveInterfaceLanguage(Language::System, "zh-SG")) == "zh-CN" &&
              std::string(rs::ResolveInterfaceLanguage(Language::System, "zh-TW")) == "en" &&
              std::string(rs::ResolveInterfaceLanguage(Language::System, "ru-RU")) == "ru",
          "System follows the system language");
    Check(std::string(rs::ResolveInterfaceLanguage(Language::English, "ja-JP")) == "en" &&
              std::string(rs::ResolveInterfaceLanguage(Language::Japanese, "en-US")) == "ja" &&
              std::string(rs::ResolveInterfaceLanguage(Language::ChineseSimplified, "ja-JP")) == "zh-CN" &&
              std::string(rs::ResolveInterfaceLanguage(Language::ChineseSimplified, "zh-TW")) == "zh-CN" &&
              std::string(rs::ResolveInterfaceLanguage(Language::Russian, "en-US")) == "ru" &&
              std::string(rs::ResolveInterfaceLanguage(Language::English, "ru-RU")) == "en",
          "a chosen language overrides the system language");

    const char* base = "leandoc://app/reader.html";
    Check(rs::ReaderUrl(base, Language::System, "ja-JP") == "leandoc://app/reader.html?lang=ja" &&
              rs::ReaderUrl(base, Language::English, "zh-CN") == "leandoc://app/reader.html?lang=en" &&
              rs::ReaderUrl(base, Language::System, "zh-Hans") == "leandoc://app/reader.html?lang=zh-CN" &&
              rs::ReaderUrl(base, Language::System, "zh-Hant") == "leandoc://app/reader.html?lang=en" &&
              rs::ReaderUrl(base, Language::System, "ru-RU") == "leandoc://app/reader.html?lang=ru",
          "the reader opens with the resolved language in its query");
    Check(rs::IsReaderUrl(base, base) && rs::IsReaderUrl("leandoc://app/reader.html?lang=ja", base) &&
              rs::IsReaderUrl("leandoc://app/reader.html?lang=zh-CN", base) &&
              rs::IsReaderUrl("leandoc://app/reader.html?lang=en", base) &&
              rs::IsReaderUrl("leandoc://app/reader.html?lang=ru", base) &&
              rs::IsReaderUrl("LEANDOC://APP/READER.HTML?lang=en", base),
          "the reader page is the reader with or without a language");
    Check(!rs::IsReaderUrl("leandoc://app/reader.html?lang=fr", base) &&
              !rs::IsReaderUrl("leandoc://app/reader.html?lang=ja&x=1", base) &&
              !rs::IsReaderUrl("leandoc://app/reader.html#lang=ja", base) &&
              !rs::IsReaderUrl("leandoc://app/reader.html?lang=JA", base) &&
              !rs::IsReaderUrl("leandoc://app/reader.html?lang=RU", base) &&
              !rs::IsReaderUrl("leandoc://app/other.html?lang=ja", base) &&
              !rs::IsReaderUrl("leandoc://app/reader.htmlx", base) && !rs::IsReaderUrl("", base),
          "anything else is not the reader page");

    namespace text = leandoc::interface_text;
    Check(std::string(text::Localized(text::kOpenTitle, "en")) == "Open documents",
          "native strings are English for English");
    Check(std::string(text::Localized(text::kOpenTitle, "ja")) == text::kOpenTitle.japanese &&
              std::string(text::Localized(text::kOpenTitle, "zh-CN")) == text::kOpenTitle.chinese,
          "native strings follow the interface language");
    Check(std::string(text::Localized(text::kOpenTitle, "ru")) == text::kOpenTitle.russian &&
              std::string(text::kOpenTitle.russian) == "Открыть документы",
          "native strings come in Russian");
    Check(std::string(text::Localized(text::kOpenTitle, "fr")) == "Open documents",
          "an unknown language gives English");
    Check(std::string(text::kOpenTitle.japanese).find_first_not_of(
              "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ ") != std::string::npos &&
              std::string(text::kOpenTitle.chinese).find_first_not_of(
                  "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ ") != std::string::npos,
          "the dialog title is translated");
}

void TestUpdateCheck() {
    namespace up = leandoc::update;
    const auto version = [](const char* text) { return up::ParseVersion(text); };
    const auto same = [](const std::optional<up::Version>& value, unsigned major, unsigned minor,
                         unsigned patch) {
        return value && value->major == major && value->minor == minor && value->patch == patch;
    };
    Check(same(version("0.9.0"), 0, 9, 0), "a plain version parses");
    Check(same(version("v0.10.2"), 0, 10, 2), "a tag with a v parses");
    Check(same(version("12345.0.99999"), 12345, 0, 99999), "five digits per part");
    for (const char* bad : {"", "v", "0.9", "0.9.0.1", "0.9.0-beta.1", "0.09.0", "123456.0.0",
                            " 0.9.0", "0.9.0 ", "0..9", "0.9.x", "vv0.9.0", "+0.9.0", "0.9.0\n"}) {
        Check(!version(bad), "not a version: a pre-release, a leading zero, or junk");
    }
    const up::Version current{0, 9, 0};
    Check(up::IsNewer({0, 10, 0}, current), "0.10.0 is newer than 0.9.0 (numbers, not text)");
    Check(up::IsNewer({1, 0, 0}, {0, 99, 99}), "a major version wins");
    Check(up::IsNewer({0, 9, 1}, current), "a patch is newer");
    Check(!up::IsNewer({0, 9, 0}, current), "the same version is not newer");
    Check(!up::IsNewer({0, 8, 12}, current), "an older version is not newer");
    Check(up::ReleaseUrl({0, 10, 2}) == "https://github.com/abooodbah/leandoc/releases/tag/v0.10.2",
          "the release page is built from the numbers");

    const auto release = [](const std::string& tag, const char* draft, const char* prerelease) {
        return "{\"url\":\"https://evil.invalid/\",\"html_url\":\"https://evil.invalid/x\","
               "\"tag_name\":\"" + tag + "\",\"draft\":" + draft + ",\"prerelease\":" +
               prerelease + ",\"assets\":[{\"name\":\"a.zip\",\"size\":3}],\"body\":\"Notes\"}";
    };
    Check(same(up::NewerRelease(release("v0.10.0", "false", "false"), current), 0, 10, 0),
          "a newer release is found");
    Check(!up::NewerRelease(release("v0.9.0", "false", "false"), current), "the same release is not");
    Check(!up::NewerRelease(release("v0.8.0", "false", "false"), current), "an older release is not");
    Check(!up::NewerRelease(release("v0.10.0", "true", "false"), current), "a draft is ignored");
    Check(!up::NewerRelease(release("v0.10.0", "false", "true"), current), "a pre-release is ignored");
    Check(!up::NewerRelease(release("v0.10.0-rc.1", "false", "false"), current),
          "a pre-release tag is ignored");
    Check(!up::NewerRelease(release("https://evil.invalid/v9.0.0", "false", "false"), current),
          "a tag that is not a version is ignored");
    Check(!up::NewerRelease("{\"tag_name\":\"v2.3.0\"}", current),
          "an answer without draft and prerelease is ignored");
    for (const char* bad : {"", "null", "[]", "{", "<html>rate limited</html>",
                            "{\"message\":\"API rate limit exceeded\"}",
                            "{\"tag_name\":1,\"draft\":false,\"prerelease\":false}"}) {
        Check(!up::NewerRelease(bad, current), "bad JSON or an error answer shows nothing");
    }
    Check(!up::NewerRelease(std::string(up::kMaximumResponseBytes + 1, ' '), current),
          "an answer over the size limit is not read");

    // At most one request a day, with the clock injected.
    const std::int64_t day = up::kIntervalSeconds;
    const std::int64_t start = 1764547200;  // 2025-12-01 00:00 UTC
    Check(up::CheckIsDue(start, 0), "never checked: due");
    Check(!up::CheckIsDue(start + 1, start), "a second later: not due");
    Check(!up::CheckIsDue(start + day - 1, start), "a second short of a day: not due");
    Check(up::CheckIsDue(start + day, start), "a day later: due");
    Check(!up::CheckIsDue(start - 60, start), "a clock set back a minute: not due");
    Check(up::CheckIsDue(start - day, start), "a clock set back a day: due again");
    int requests = 0;
    std::int64_t last = 0;
    for (std::int64_t now = start; now < start + 3 * day; now += 3600) {
        if (up::CheckIsDue(now, last)) {
            ++requests;
            last = now;
        }
    }
    Check(requests == 3, "hourly launches over three days make three requests");

    // Test mode: a smoke test or any test hook. The update values never come
    // from or go to the user's settings then, and a check runs only against a
    // test address, never in a smoke test.
    using up::UpdateValues;
    const auto rules = [](bool smoke, bool hook, bool address, bool store) {
        return up::RulesForLaunch(smoke, hook, address, store);
    };
    Check(rules(false, false, false, false).mayCheck &&
              rules(false, false, false, false).values == UpdateValues::UserSettings,
          "a normal launch may check and uses the user's settings");
    Check(!rules(true, false, false, false).mayCheck, "a smoke test never checks");
    Check(!rules(true, true, true, true).mayCheck, "a smoke test never checks, even with a test address");
    Check(rules(true, false, false, false).values == UpdateValues::Memory,
          "a smoke test never uses the user's settings");
    Check(!rules(false, true, false, false).mayCheck, "a test hook without a test address does not check");
    Check(rules(false, true, false, false).values == UpdateValues::Memory,
          "a test hook keeps the update values in memory");
    Check(!rules(false, true, false, true).mayCheck &&
              rules(false, true, false, true).values == UpdateValues::TestStore,
          "a test store alone does not check, and holds the values");
    Check(rules(false, true, true, false).mayCheck &&
              rules(false, true, true, false).values == UpdateValues::Memory,
          "a test address checks, with the values in memory");
    Check(rules(false, true, true, true).mayCheck &&
              rules(false, true, true, true).values == UpdateValues::TestStore,
          "a test address with a test store");
    Check(rules(false, false, true, false).values != UpdateValues::UserSettings &&
              rules(false, false, false, true).values != UpdateValues::UserSettings,
          "the update check's own hooks are test mode too");

    // Every argument that names a test hook puts a launch in test mode, even
    // with a value the host cannot read.
    for (const char* hook : {"--smoke-test", "--trace-timing", "--trace-timing=1", "--exit-after-render",
                             "--exit-after-render=3s", "--exit-after-render=500", "--test-script",
                             "--update-check-url=x", "--update-check-store=a b", "--update-check-whatever"}) {
        Check(up::IsTestHookArgument(hook), "a test hook argument, read or not, is test mode");
    }
    for (const char* other : {"--", "-psn_0_42", "report.docx", "--smoke", "--other", "-NSDocumentRevisionsDebugMode"}) {
        Check(!up::IsTestHookArgument(other), "other arguments are not test hooks");
    }

    // --update-check-store: a name on Windows and macOS, an absolute path on Linux.
    using up::TestStoreKind;
    Check(up::ParseTestStoreFlag("--update-check-store=s02.run_1-A", TestStoreKind::Name) ==
              std::optional<std::string>("s02.run_1-A"),
          "a test store name");
    Check(up::ParseTestStoreFlag("--update-check-store=" + std::string(64, 'a'), TestStoreKind::Name).has_value() &&
              !up::ParseTestStoreFlag("--update-check-store=" + std::string(65, 'a'), TestStoreKind::Name),
          "a test store name has 1 to 64 characters");
    for (const char* bad : {"--update-check-store=", "--update-check-store=a\\b", "--update-check-store=a/b",
                            "--update-check-store=a b", "--update-check-store=..", "--update-check-store=\xc3\xa9"}) {
        Check(!up::ParseTestStoreFlag(bad, TestStoreKind::Name), "a test store name with other characters is refused");
    }
    Check(!up::ParseTestStoreFlag("--update-check-store=io.github.abooodbah.LeanDoc", TestStoreKind::Name,
                                  "io.github.abooodbah.leandoc"),
          "the app's own defaults are never a test store");
    Check(up::ParseTestStoreFlag("--update-check-store=/tmp/x/store.ini", TestStoreKind::Path) ==
              std::optional<std::string>("/tmp/x/store.ini"),
          "a test store path");
    Check(!up::ParseTestStoreFlag("--update-check-store=store.ini", TestStoreKind::Path) &&
              !up::ParseTestStoreFlag("--update-check-store=", TestStoreKind::Path),
          "a test store path must be absolute");

    // The notice: only while the check is on, for a found version that is
    // not dismissed.
    Check(up::ShowsNotice(true, up::Version{0, 10, 0}, ""), "a found version shows while the check is on");
    Check(!up::ShowsNotice(false, up::Version{0, 10, 0}, ""), "nothing shows once the check is off");
    Check(!up::ShowsNotice(true, std::nullopt, ""), "nothing found, nothing shown");
    Check(!up::ShowsNotice(true, up::Version{0, 10, 0}, "0.10.0"), "a dismissed version is not shown");

    // Where the Windows copy came from.
    using up::InstallSource;
    up::WindowsInstall install;
    install.executable = "C:\\Users\\Ana\\AppData\\Local\\Programs\\LeanDoc\\LeanDoc.exe";
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Unknown, "install.ps1 is not a package manager");
    install.packaged = true;
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Store, "a package identity is the Store");
    Check(!up::CheckAvailable(InstallSource::Store), "the Store install has no update check");
    Check(up::CheckAvailable(InstallSource::Unknown) && up::CheckAvailable(InstallSource::Winget),
          "every other install has one");
    Check(up::IsPackagedResult(0) && up::IsPackagedResult(122), "a package full name means packaged");
    Check(!up::IsPackagedResult(15700) && !up::IsPackagedResult(87),
          "APPMODEL_ERROR_NO_PACKAGE, or an error, means unpackaged");
    install.packaged = false;
    install.executable = "C:\\Users\\Ana\\AppData\\Local\\Microsoft\\WinGet\\Packages\\"
                         "abooodbah.LeanDoc_Microsoft.Winget.Source_8wekyb3d8bbwe\\LeanDoc\\LeanDoc.exe";
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Unknown,
          "winget's folder is told only from %LOCALAPPDATA% or %ProgramFiles%");
    install.localAppData = "C:\\Users\\Ana\\AppData\\Local";
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Winget, "winget's per-user package folder");
    install.executable = "C:\\Program Files\\WinGet\\Packages\\abooodbah.LeanDoc_Microsoft.Winget.Source_8wekyb3d8bbwe\\LeanDoc.exe";
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Unknown, "the machine folder needs %ProgramFiles%");
    install.programFiles = "C:\\Program Files\\";
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Winget, "winget's machine-wide package folder");
    install.executable = "D:\\stuff\\WinGet\\Packages\\abooodbah.LeanDoc_mine\\LeanDoc.exe";
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Unknown,
          "a hand-unzipped copy in a folder that looks like winget's is not winget");
    install.executable = "C:\\Users\\Ana\\AppData\\Local\\Microsoft\\WinGet\\Packages\\"
                         "abooodbah.LeanDocExtra_x\\LeanDoc.exe";
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Unknown, "another package's folder is not ours");
    install = {};
    Check(std::string(up::UpgradeCommand(InstallSource::Winget)) == "winget upgrade abooodbah.LeanDoc",
          "winget's command");
    install.executable = "C:/ProgramData/chocolatey/lib/leandoc/tools/LeanDoc/LeanDoc.exe";
    install.chocolateyRoot = "C:\\ProgramData\\chocolatey";
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Unknown,
          "Chocolatey's folder without its package file is not certain");
    install.chocolateyPackageFile = true;
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Chocolatey, "Chocolatey's lib folder");
    Check(std::string(up::UpgradeCommand(InstallSource::Chocolatey)) == "choco upgrade leandoc -y",
          "Chocolatey's command");
    install = {};
    install.executable = "C:\\Users\\Ana\\scoop\\apps\\leandoc\\0.4.1\\LeanDoc.exe";
    install.scoopRoot = "C:\\Users\\Ana\\scoop\\";
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Unknown,
          "Scoop's folder without its manifest is not certain");
    install.scoopManifestFile = true;
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Scoop, "Scoop's apps folder");
    install.executable = "D:\\Tools\\scoop\\apps\\leandoc\\current\\LeanDoc.exe";
    Check(up::ClassifyWindowsInstall(install) == InstallSource::Unknown, "another Scoop root is not ours");
    install.scoopGlobalRoot = "D:\\Tools\\scoop";
    Check(up::ClassifyWindowsInstall(install) == InstallSource::ScoopGlobal, "Scoop's global root");
    Check(std::string(up::UpgradeCommand(InstallSource::Scoop)) == "scoop update leandoc", "Scoop's command");
    Check(std::string(up::UpgradeCommand(InstallSource::ScoopGlobal)) == "scoop update leandoc --global",
          "a global Scoop install updates with --global");
    Check(std::string(up::UpgradeCommand(InstallSource::Unknown)).empty(), "no command when unsure");
    Check(up::UpdateMessageJson({0, 10, 0}, InstallSource::Unknown) ==
              "{\"type\":\"update\",\"version\":\"0.10.0\"}",
          "the update message without a command");
    Check(up::UpdateMessageJson({0, 10, 0}, InstallSource::Scoop) ==
              "{\"type\":\"update\",\"version\":\"0.10.0\",\"command\":\"scoop update leandoc\"}",
          "the update message with a command");

    // Test hooks: only a local address, and a clock in whole seconds.
    const auto endpoint = up::ParseTestUrlFlag("--update-check-url=http://127.0.0.1:8123/latest");
    Check(endpoint && endpoint->port == 8123 && endpoint->path == "/latest", "a local test address");
    for (const char* bad : {"--update-check-url=https://api.github.com/x", "--update-check-url=http://127.0.0.1/x",
                            "--update-check-url=http://127.0.0.1:0/x", "--update-check-url=http://127.0.0.1:70000/x",
                            "--update-check-url=http://127.0.0.1:80", "--update-check-url=http://localhost:80/x",
                            "--update-check-url=http://127.0.0.1:80/a b", "--update-check-url=http://127.0.0.10:80/x"}) {
        Check(!up::ParseTestUrlFlag(bad), "a test address other than 127.0.0.1 is refused");
    }
    Check(up::ParseTestNowFlag("--update-check-now=1764547200") == std::optional<std::int64_t>(1764547200),
          "an injected clock");
    Check(!up::ParseTestNowFlag("--update-check-now=") && !up::ParseTestNowFlag("--update-check-now=-1") &&
              !up::ParseTestNowFlag("--update-check-now=1e9"),
          "a clock that is not whole seconds is refused");
}

void TestFirstRun() {
    namespace fr = leandoc::first_run;
    const auto decide = [](fr::Situation situation) { return fr::Decide(situation); };
    const auto same = [](const fr::Offer& offer, bool decideNow, bool show, bool update, bool defaultApp) {
        return offer.decide == decideNow && offer.show == show && offer.updateCheck == update &&
               offer.defaultApp == defaultApp;
    };
    fr::Situation installed;
    installed.updateCheckAvailable = true;
    installed.registered = true;
    Check(same(decide(installed), true, true, true, true), "a registered install that is not the default: both parts");
    fr::Situation alreadyDefault = installed;
    alreadyDefault.alreadyDefault = true;
    Check(same(decide(alreadyDefault), true, true, true, false), "already the default: only the update check");
    fr::Situation portable;
    portable.updateCheckAvailable = true;
    Check(same(decide(portable), true, true, true, false),
          "a copy that is not registered (portable, Scoop, Chocolatey, Linux, macOS): only the update check");
    fr::Situation store;
    store.registered = true;
    Check(same(decide(store), true, true, false, true), "a Store install: only the default app part");
    store.alreadyDefault = true;
    Check(same(decide(store), true, false, false, false),
          "a Store install that is already the default: nothing to show, and it is recorded");
    // The panel only asks to turn the update check on; when it is already
    // on, that part is left out rather than shown unticked.
    fr::Situation checkOn = installed;
    checkOn.updateCheckOn = true;
    Check(same(decide(checkOn), true, true, false, true),
          "the update check already on: only the default app part");
    fr::Situation checkOnAlone = portable;
    checkOnAlone.updateCheckOn = true;
    Check(same(decide(checkOnAlone), true, false, false, false),
          "the update check already on and nothing else to ask: nothing to show, and it is recorded");
    fr::Situation decided = installed;
    decided.decided = true;
    Check(same(decide(decided), false, false, false, false), "after the first run, never again");
    fr::Situation smoke = installed;
    smoke.smokeTest = true;
    smoke.testMode = true;
    smoke.testStore = true;
    Check(same(decide(smoke), false, false, false, false), "never in a smoke test");
    fr::Situation hooked = installed;
    hooked.testMode = true;
    Check(same(decide(hooked), false, false, false, false), "never with a test hook and no first-run store");
    hooked.testStore = true;
    Check(same(decide(hooked), true, true, true, true), "a first-run store makes a test launch show it");

    // Windows Settings, on LeanDoc's default apps page. LeanDoc never sets a
    // default itself.
    Check(fr::DefaultAppsUri(false, "") == "ms-settings:defaultapps?registeredAppUser=LeanDoc",
          "the per-user install opens its registered application page");
    Check(fr::DefaultAppsUri(true, "abooodbah.LeanDoc_a1b2c3d4e5f6g!LeanDoc") ==
              "ms-settings:defaultapps?registeredAUMID=abooodbah.LeanDoc_a1b2c3d4e5f6g!LeanDoc",
          "the Store install opens its application user model ID");
    Check(fr::DefaultAppsUri(true, "").empty() && fr::DefaultAppsUri(true, "a&b=c!d").empty() &&
              fr::DefaultAppsUri(true, "a b!c").empty(),
          "an AUMID with other characters opens nothing");
    const std::string capabilities = "Software\\LeanDoc\\Capabilities";
    Check(fr::IsRegisteredInstall(capabilities, "C:\\Users\\Ana\\AppData\\Local\\Programs\\LeanDoc\\LeanDoc.exe",
                                  "c:\\users\\ana\\appdata\\local\\programs\\leandoc\\LeanDoc.exe"),
          "the installed copy is registered");
    Check(!fr::IsRegisteredInstall(capabilities, "C:\\Users\\Ana\\AppData\\Local\\Programs\\LeanDoc\\LeanDoc.exe",
                                   "D:\\Tools\\LeanDoc\\LeanDoc.exe"),
          "a portable copy beside an installed one is not");
    Check(!fr::IsRegisteredInstall("", "", "D:\\Tools\\LeanDoc\\LeanDoc.exe") &&
              !fr::IsRegisteredInstall("Software\\Other\\Capabilities", "D:\\LeanDoc.exe", "D:\\LeanDoc.exe"),
          "no RegisteredApplications entry, or another one, is not registered");
    Check(fr::IsDefaultProgId("LeanDoc.Document", "", "") && fr::IsDefaultProgId("leandoc.document", "", ""),
          "the installer's ProgID is LeanDoc");
    Check(fr::IsDefaultProgId("AppXq0fevzme2pys62n3e0fbqa7peapykr8v", "abooodbah.LeanDoc_x!LeanDoc",
                              "abooodbah.LeanDoc_x!LeanDoc"),
          "a Store ProgID whose application is this package");
    Check(!fr::IsDefaultProgId("Word.Document.12", "", "abooodbah.LeanDoc_x!LeanDoc") &&
              !fr::IsDefaultProgId("AppXother", "Other.App_y!App", "abooodbah.LeanDoc_x!LeanDoc") &&
              !fr::IsDefaultProgId("AppXother", "", ""),
          "another application is not");

    // The reader's answer, and the test hook.
    Check(fr::ParseChoice("save") == fr::Choice::Save && fr::ParseChoice("later") == fr::Choice::Later &&
              fr::ParseChoice("never") == fr::Choice::Never && !fr::ParseChoice("Save") && !fr::ParseChoice(""),
          "the three answers");
    Check(fr::ParseTestStoreFlag("--first-run-store=d3.run-1", leandoc::update::TestStoreKind::Name) ==
              std::optional<std::string>("d3.run-1") &&
              !fr::ParseTestStoreFlag("--first-run-store=a b", leandoc::update::TestStoreKind::Name) &&
              fr::ParseTestStoreFlag("--first-run-store=/tmp/first.ini", leandoc::update::TestStoreKind::Path) ==
                  std::optional<std::string>("/tmp/first.ini") &&
              !fr::ParseTestStoreFlag("--update-check-store=x", leandoc::update::TestStoreKind::Name),
          "--first-run-store takes the same values as --update-check-store");
    Check(leandoc::update::IsTestHookArgument("--first-run-store=d3") &&
              leandoc::update::IsTestHookArgument("--first-run-store=not valid"),
          "--first-run-store, valid or not, is a test hook");
}

// Where a macOS document window opens (issue #76). Frames are in AppKit
// points, origin at the bottom left. The main display is 1440 x 900 with a
// 25 point menu bar; a second display of 1920 x 1080 sits to its right and
// 180 points lower, its own menu bar included.
void TestWindowFrame() {
    namespace wf = leandoc::window_frame;
    const wf::Rect main{0, 0, 1440, 875};
    const wf::Rect second{1440, -180, 1920, 1055};
    const std::vector<wf::Rect> both{main, second};
    const std::vector<wf::Rect> mainOnly{main};
    // 1120 x 820 content plus a 28 point title bar.
    const wf::Rect fallback{0, 0, 1120, 848};
    const wf::Rect centered{160, 13.5, 1120, 848};

    Check(wf::ChooseFrame(wf::Rect{200, 100, 900, 700}, both, fallback) ==
              wf::Rect{200, 100, 900, 700},
          "a saved frame on the main display is restored as it was");
    Check(wf::ChooseFrame(wf::Rect{1700, 50, 1200, 800}, both, fallback) ==
              wf::Rect{1700, 50, 1200, 800},
          "a saved frame on the second display stays on that display");
    Check(wf::ChooseFrame(wf::Rect{1700, 50, 1200, 800}, mainOnly, fallback) == centered,
          "a frame on a display that is gone falls back to the default, centred on the main display");
    Check(wf::ChooseFrame(wf::Rect{1440, 100, 400, 400}, mainOnly, fallback) == centered,
          "a frame that only touches the main display's edge counts as off screen");
    Check(wf::ChooseFrame(wf::Rect{2000, 1000, 400, 300}, mainOnly, fallback) == centered,
          "a frame above and to the right of every display counts as off screen");
    Check(wf::ChooseFrame(wf::Rect{1439, 100, 400, 400}, mainOnly, fallback) ==
              wf::Rect{1040, 100, 400, 400},
          "a frame one point inside the edge is kept and moved fully onto that display");
    Check(wf::ChooseFrame(wf::Rect{-300, 100, 900, 600}, mainOnly, fallback) ==
              wf::Rect{0, 100, 900, 600},
          "a frame hanging off the left edge is moved fully onto the display");
    Check(wf::ChooseFrame(wf::Rect{-50, -20, 3000, 2000}, mainOnly, fallback) == main,
          "a frame larger than the display is clamped to the display's visible frame");
    Check(wf::ChooseFrame(wf::Rect{1400, -200, 2500, 1300}, both, fallback) == second,
          "an oversized frame is clamped to the display it mostly covers");
    Check(wf::ChooseFrame(std::nullopt, both, fallback) == centered,
          "with nothing saved the default frame is centred on the main display");
    Check(wf::ChooseFrame(wf::Rect{100, 100, 0, 0}, both, fallback) == centered,
          "an empty saved frame is ignored");
    Check(wf::ChooseFrame(std::nullopt, std::vector<wf::Rect>{wf::Rect{0, 0, 1024, 743}}, fallback) ==
              wf::Rect{0, 0, 1024, 743},
          "the default frame is clamped to a main display smaller than it");
    Check(wf::ChooseFrame(wf::Rect{200, 100, 900, 700}, std::vector<wf::Rect>{}, fallback) ==
              wf::Rect{200, 100, 900, 700} &&
              wf::ChooseFrame(std::nullopt, std::vector<wf::Rect>{}, fallback) == fallback,
          "with no display reported the frame is left as it is");
}

int main() {
    TestWindowFrame();
    TestUpdateCheck();
    TestFirstRun();
    TestReaderSettings();
    TestInterfaceLanguages();
    TestHooks();
    TestContextMenu();
    TestScriptCommands();
    TestWindowsEditorOrder();
    TestLinuxEditorOrder();
    TestWebEditorSetting();
    TestWebEditorChoice();
    TestQuoting();
    TestJson();
    if (failures != 0) {
        std::cerr << failures << " host logic check(s) failed.\n";
        return EXIT_FAILURE;
    }
    std::cout << "LeanDoc host logic checks passed.\n";
    return EXIT_SUCCESS;
}
