# LeanDoc: a free, read-only Word (.docx) viewer for Windows, Linux and macOS

Open a .docx without Microsoft Office. LeanDoc shows the document as pages, never runs macros, and never fetches anything the document points to. MIT licensed, no telemetry. The 0.8.0 Windows download is a 1,237 KiB ZIP.

[简体中文](#简体中文) · [日本語](#日本語) · [Русский](#русский) · [Website](https://abooodbah.github.io/leandoc/) · [Microsoft Store](https://apps.microsoft.com/detail/9NSM04BJL6F6) · `winget install abooodbah.LeanDoc` · `choco install leandoc` · [Open a .docx without Word](https://abooodbah.github.io/leandoc/open-docx-without-word/) · [Releases feed (Atom)](https://github.com/abooodbah/leandoc/releases.atom) · [All Lean apps](https://abooodbah.github.io/)

[![Android: join the test](https://img.shields.io/badge/Android-join%20the%20test-1a7f37?logo=android&logoColor=white)](#android-closed-test) [![Latest release](https://img.shields.io/github/v/release/abooodbah/leandoc)](https://github.com/abooodbah/leandoc/releases/latest) [![winget package version](https://img.shields.io/winget/v/abooodbah.LeanDoc)](https://github.com/microsoft/winget-pkgs/tree/master/manifests/a/abooodbah/LeanDoc) [![Microsoft Store](https://img.shields.io/badge/Microsoft%20Store-9NSM04BJL6F6-0078D4)](https://apps.microsoft.com/detail/9NSM04BJL6F6) [![MIT license](https://img.shields.io/github/license/abooodbah/leandoc)](LICENSE) [![GitHub downloads](https://img.shields.io/github/downloads/abooodbah/leandoc/total)](https://github.com/abooodbah/leandoc/releases)

<a href="https://apps.microsoft.com/detail/9NSM04BJL6F6"><img src="site/assets/microsoft-store-badge.svg" width="201" height="55" alt="Download LeanDoc from the Microsoft Store"></a> <a href="https://alternativeto.net/software/leandoc/about/?utm_source=badge&utm_medium=referral"><img src="site/assets/alternativeto-badge.svg" width="171" height="55" alt="LeanDoc is listed on AlternativeTo"></a>

Listed in [awesome-mac](https://github.com/jaywcjlove/awesome-mac) and [awesome-linux-apps](https://github.com/cuongtk8/awesome-linux-apps)

**Read the document, not the office suite.**

LeanDoc is a read-only desktop viewer for Word documents. It opens a `.docx`
as pages, never runs anything inside it, never fetches anything the document
points to, and has one button that hands the file to a real editor.

![LeanDoc on Linux showing a library renovation report with a heading outline, a bulleted list, a cost table, and an Arabic summary](docs/images/leandoc-linux-report.png)

*The Linux build (GTK 4 and WebKitGTK 6.0) showing a sample report with
headings, a list, a table, a footnote, and an Arabic paragraph. The document
and the capture script are in [docs/images/screenshot-source/](docs/images/screenshot-source/).*

<a href="https://www.youtube.com/watch?v=qHmxqHwQBMQ"><img src="site/assets/leandoc-video.jpg" width="480" alt="Watch the one-minute video: open a Word document without Word"></a>

[Watch the one-minute video: open a Word document without Word](https://www.youtube.com/watch?v=qHmxqHwQBMQ)

Windows 11 24H2 removed WordPad, and the Explorer preview for `.docx` files
needs Microsoft Office. A Windows PC without Office now has no built-in way to
read the document someone just emailed.

People who do have Word often only want to read. Word takes seconds to start
and is built for writing. LeanDoc is built for reading: it opens the file,
shows it, and gets out of the way. It is MIT licensed, like its siblings
[LeanMark](https://github.com/abooodbah/leanmark), a Markdown viewer with
offline Mermaid diagrams, and [LeanRows](https://github.com/abooodbah/leanrows),
a large CSV viewer for files too big for Excel.

## Install

On Windows:

```powershell
winget install abooodbah.LeanDoc
```

Windows, Linux (`.deb`), and macOS builds are all on the
[Releases](https://github.com/abooodbah/leandoc/releases) page.

### Microsoft Store

<a href="https://apps.microsoft.com/detail/9NSM04BJL6F6"><img src="https://get.microsoft.com/images/en-us%20dark.svg" width="200" alt="Download from the Microsoft Store"></a>

LeanDoc is also in the [Microsoft Store](https://apps.microsoft.com/detail/9NSM04BJL6F6). The Store build is
signed by Microsoft, so Windows installs it without the SmartScreen warning
that the unsigned GitHub ZIP can show. It can also be installed from the Store
with winget:

```powershell
winget install --id 9NSM04BJL6F6 --source msstore
```

### Scoop

```powershell
scoop bucket add lean https://github.com/abooodbah/scoop-bucket
scoop install lean/leandoc
```

### Chocolatey

From an administrator PowerShell:

```powershell
choco install leandoc -y
```

The [LeanDoc package](https://community.chocolatey.org/packages/leandoc) installs
the portable Windows ZIP from the GitHub release, checks its SHA-256, and adds a
Start menu shortcut and a command-line shim. To move an existing Chocolatey
installation to the newest release:

```powershell
choco upgrade leandoc -y
```

A new version reaches Chocolatey once its moderators have approved the package,
which can take a few days after the GitHub release.

### Homebrew (macOS)

```bash
brew install --cask abooodbah/tap/leandoc
```

The macOS build is not notarized by Apple, so macOS blocks the first launch.
Open LeanDoc once, then choose **Open Anyway** under System Settings > Privacy &
Security. Later launches open normally.

### Arch Linux (AUR)

[leandoc-bin](https://aur.archlinux.org/packages/leandoc-bin) is a community
package that installs the Linux `.deb` from each GitHub release. It is
maintained outside this repository, so it can lag a release by a few days.

```bash
yay -S leandoc-bin
```

### Android (closed test)

LeanDoc for Android is in a closed test on Google Play before its public release.
Google requires at least 12 testers for 14 days in a row before the app can be
released, so every tester helps. To join:

1. Join the [Lean Apps testers group](https://groups.google.com/g/lean-apps-testers) with the Google account you use
   on your phone.
2. On your phone, open the [LeanDoc tester page](https://play.google.com/apps/testing/io.github.abooodbah.leandoc), tap
   **Become a tester**, then install LeanDoc from Google Play.

If the tester page says the app is not available yet, Google is still reviewing
the test; try again a day later. Google asks testers to keep the app installed
for 14 days. The APK is also attached to each
[Android release](https://github.com/abooodbah/leandoc-android/releases).

## Platform releases

| Operating system | Architecture | v0.8.0 artifact | Runtime |
| --- | --- | --- | --- |
| Windows 10 / 11 | x64 | [LeanDoc-v0.8.0-windows-x64.zip](https://github.com/abooodbah/leandoc/releases/download/v0.8.0/LeanDoc-v0.8.0-windows-x64.zip), 1.3 MB | Microsoft Edge WebView2 Runtime |
| Ubuntu 24.04 and compatible | x86-64 | [LeanDoc-v0.8.0-linux-x86_64.deb](https://github.com/abooodbah/leandoc/releases/download/v0.8.0/LeanDoc-v0.8.0-linux-x86_64.deb), 0.8 MB | GTK 4 and WebKitGTK 6.0 |
| Other Linux with glibc 2.38 or newer | x86-64 | [LeanDoc-v0.8.0-linux-x86_64.AppImage](https://github.com/abooodbah/leandoc/releases/download/v0.8.0/LeanDoc-v0.8.0-linux-x86_64.AppImage), 1.7 MB | System GTK 4 and WebKitGTK 6.0 |
| macOS 12 or later | Intel and Apple silicon | [LeanDoc-v0.8.0-macos-universal-preview.zip](https://github.com/abooodbah/leandoc/releases/download/v0.8.0/LeanDoc-v0.8.0-macos-universal-preview.zip), 1.1 MB | Preview, system WKWebView |

Each artifact has an adjacent `.sha256` sidecar on the
[v0.8.0 release](https://github.com/abooodbah/leandoc/releases/tag/v0.8.0).
The macOS preview also has a `.metadata.json` file that records how it was
signed. Windows ARM64 and Linux ARM64 are not part of this release.

> [!IMPORTANT]
> The Windows executable is unsigned. The macOS preview bundle is ad-hoc
> signed with the hardened-runtime flag but is not Developer ID signed or
> notarized. Windows SmartScreen or macOS Gatekeeper may therefore ask for an
> explicit trust decision. Official project binaries are limited to assets
> attached to this repository's GitHub Releases. The published checksum proves
> byte identity with the release asset; it does not replace platform code
> signing.

Check a download against its sidecar before you run it:

```powershell
Get-FileHash .\LeanDoc-v0.8.0-windows-x64.zip -Algorithm SHA256
```

```sh
sha256sum -c LeanDoc-v0.8.0-linux-x86_64.deb.sha256
```

Releases after 0.3.2 also carry a build provenance attestation: a record,
signed through GitHub, that the file was built by this repository's release
workflow from the tagged source. To check one with the GitHub CLI:

```sh
gh attestation verify <downloaded file> --repo abooodbah/leandoc
```

This shows where a file was built. It is not code signing and does not change
the SmartScreen or Gatekeeper prompt.

## Package use

### Windows x64

The extracted ZIP is portable. `LeanDoc.exe`, `WebView2Loader.dll`, and the
`assets` folder must stay together. Open documents from the app, drop them on
the window, or pass them on the command line. Documents open as tabs in one
window, and a later launch hands its files to that window.

The optional per-user installer adds LeanDoc to the Start menu, to Open With,
and to Default Apps for `.docx`, `.dotx`, `.docm`, `.dotm`, `.doc`, `.rtf`, and
`.odt`. LeanDoc shows the first four as pages and `.odt` in the reading view;
`.doc` and `.rtf` open to a page with the button to your editor. It makes
LeanDoc the default only for a type that has no default app yet. It never
changes a default you or your organisation already chose. In the installed copy (and the Store edition),
Settings holds a button, "Make LeanDoc the default for Word documents", that
opens the Default Apps page of Windows Settings at LeanDoc, where you choose;
LeanDoc does not change the default itself. A portable, Scoop, or Chocolatey
copy, which Windows does not list there, has no such button.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\installer\install.ps1 -ValidateOnly
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\installer\install.ps1
```

It copies LeanDoc to `%LOCALAPPDATA%\Programs\LeanDoc`. Uninstalling removes
LeanDoc's files, its Start menu and Open With entries, its WebView2 data folder
and reading positions under `%LOCALAPPDATA%\LeanDoc`, and restores any default it set. Uninstall in
Settings or with:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$env:LOCALAPPDATA\Programs\LeanDoc\uninstall.ps1"
```

The [installer notes](installer/README.md) list exactly what it writes.
`tools\leandoc-inspect.exe` in the ZIP prints the core's report for a file; it
is not put on `PATH`.

### Linux x86-64

The Debian package declares its GTK 4 and WebKitGTK 6.0 dependencies, so APT
resolves them:

```sh
sudo apt install ./LeanDoc-v0.8.0-linux-x86_64.deb
```

It installs `/usr/bin/leandoc`, a desktop entry, AppStream metadata, the icon,
and the reader assets. It offers LeanDoc for Word documents without replacing
your default app. A later launch opens its files as tabs of the running
window.

From 0.6.0 each release also carries `LeanDoc-vX-linux-x86_64.AppImage` for
other x86-64 distributions. It holds LeanDoc only and uses the system's GTK 4 and
WebKitGTK 6.0, so install those first (Fedora: `sudo dnf install gtk4
webkitgtk6.0`; Arch Linux: `sudo pacman -S gtk4 webkitgtk-6.0`), then:

```sh
chmod +x LeanDoc-v0.8.0-linux-x86_64.AppImage
./LeanDoc-v0.8.0-linux-x86_64.AppImage report.docx
```

It needs glibc 2.38 or newer, so it does not run on Ubuntu 22.04 or
Debian 12. If a library is missing it exits with a message that names the
package to install. It does not add a menu entry or file association; a
tool such as Gear Lever or AppImageLauncher can do that. CI runs it in clean
Ubuntu 24.04, Fedora 45 and Arch Linux containers.

### macOS universal preview

The ZIP holds `LeanDoc.app` with Intel and Apple silicon slices. Move it to
`/Applications` or another folder. Finder offers LeanDoc as a viewer for the
same seven extensions, and documents use the system's window tabs.

Because the preview is not notarized, Gatekeeper may block the first launch.
macOS records an explicit approval under **System Settings > Privacy &
Security**. Environments that require a notarized app are not supported by
this release.

## What it renders

- `.docx`, `.dotx`, `.docm`, and `.dotm` files, including Strict OOXML.
- Paragraph and character styles with their inheritance, theme fonts and
  colours, and multi-level numbering.
- Bullets in Symbol and Wingdings fonts, mapped to the characters they show
  in Word.
- Tables with merged cells, borders, and shading.
- Pictures stored as PNG, JPEG, GIF, or BMP.
- Headers and footers, footnotes and endnotes, links, and page and section
  breaks.
- Right-to-left text: Arabic paragraphs, numbered lists, and mirrored tables,
  and Arabic and English in one paragraph.
- Page layout closer to Word's: two-column pages, tables, figures, and text
  boxes that Word floats at the top or foot of a page, tab stops with
  leaders, centred numbered headings, page numbers, and small capitals.
- Equations (Office Math), drawn as MathML by the system web runtime, in
  page view and reading view. Find and copy read their characters.

Page view is the default. Reading view reflows the text to the window and is
one click (or Ctrl+Shift+V) away. Zoom runs from 50 to 300 percent, with fit
width. A navigation pane lists the headings, find searches the whole
document, and five themes (System, Light, Dark, Dim, and Dusk, as in
LeanMark) colour LeanDoc's window. The page stays white like paper, or, with
the page colour setting, takes the theme's colours; on a dark theme the
document's own colours are turned to the theme so its text stays readable.
The settings button (Ctrl+/ or F1) holds the theme, the view, the page
colour, the zoom, the list of every keyboard shortcut, LeanDoc's version
number, and the update check, which is off unless you turn it on
([Privacy](#privacy)).

The first time LeanDoc shows a page, one small panel under the toolbar asks
two things: whether to check for a new version once a day (unticked, and
only while the check is off), and, on Windows, for an installed copy that is
not yet the default for `.docx`, whether to open Windows Settings to make it
the default. Save applies what you ticked; "Not now" and "Don't ask again"
close it and apply nothing. It appears in one launch only, answered or not,
never covers the document or takes the focus, and the Store edition asks
only the second question. With nothing to ask, it does not appear.

OpenDocument text (`.odt`) opens in the reading view: headings, paragraphs,
bold, italic, underline, lists, tables, embedded pictures, links, and
footnotes. Page view is for Word files. Macros and scripts never run, and
nothing the file points to is fetched.

`.doc`, password-protected documents, `.rtf`, and files that are not
Word documents get a plain page that says what the file is, with the
open-in-editor button.

## The fidelity bar

LeanDoc does not pretend. When a document holds content it does not display,
a quiet bar above the page says so, with counts, and offers the editor:

![The fidelity bar above a newsletter draft, naming one text box that LeanDoc does not display and three tracked changes shown as accepted, with the details list open](docs/images/leandoc-linux-fidelity-bar.png)

*The Linux build with a sample draft that holds a text box and tracked
changes. The details list is open.*

- The first sentence names what is not displayed: text boxes, equations,
  charts, SmartArt, shapes, OLE objects, ActiveX controls, and imported
  content.
- The second sentence names what LeanDoc handled for you: tracked changes
  (shown as accepted), comments (hidden), macros (not run), and remote
  templates, images, and fields (not fetched).
- **Details** lists every feature and its count. The bar can be collapsed for
  a tab. It is never a modal, and it never hides itself for good.

How well LeanDoc renders is measured against Word with a fixed list of 30
documents and a five-point rubric in [docs/FIDELITY.md](docs/FIDELITY.md).
The score is not yet recorded.

## What it does not do

- Charts, SmartArt, and most text boxes are not displayed. An equation that
  holds a field, a picture, or an element outside Office Math shows an
  "[Equation]" marker instead. The fidelity bar names everything that is not
  displayed and offers the editor.
- `.doc` (Word 97 to 2003) files are not rendered. They get a fallback page.
- LeanDoc lays out pages itself, starting from the page starts Word saved in
  the file and the document's explicit breaks, so page numbers can differ
  from Word's.
- No printing.
- No comments panel. Comments are hidden and counted.
- Links in headers, footers, footnotes, and endnotes are plain text.
- No editing or saving, ever. The macOS build is a preview and is not
  notarized.

The full list is in the [0.1.0 release notes](docs/releases/v0.1.0.md).

## Languages

LeanDoc shows its own buttons, menus, dialogs and messages in English,
Simplified Chinese, Japanese or Russian. By default it follows the system
language: Japanese on a Japanese system, Russian on a Russian system,
Simplified Chinese on a Simplified Chinese system, and English on every other
system, Traditional Chinese included (there is no Traditional Chinese
interface yet). To choose a language, open Settings (Ctrl+/ or F1, Command+/
on macOS) and pick System, English, 简体中文, 日本語 or Русский under Language. The choice is saved with the other settings. The
document itself is shown as it was written.

### 简体中文

LeanDoc 是一款免费的只读 Word（.docx）文档查看器，支持 Windows、Linux 和
macOS。无需打开办公套件即可阅读 Word 文档。LeanDoc 不会运行宏，也不会获取文档指向的任何内容。

界面支持简体中文：系统语言为简体中文时自动使用中文。也可以在“设置”（Ctrl+/ 或 F1）的“语言”中选择“跟随系统”、English、简体中文或日本語。

### 日本語

LeanDoc は、Windows、Linux、macOS 用の無料の読み取り専用 Word（.docx）ビューアーです。オフィス ソフトを起動せずに Word ドキュメントを読めます。LeanDoc はマクロを実行せず、ドキュメントが参照する外部の内容も取得しません。

画面は日本語に対応しています。システムの言語が日本語のときは自動で日本語になります。「設定」（Ctrl+/ または F1）の「言語」で、「システム」、English、简体中文、日本語から選ぶこともできます。

### Русский

LeanDoc: бесплатная программа для просмотра документов Word (.docx) без возможности правки, для Windows, Linux и macOS. Она позволяет читать документы Word, не открывая офисный пакет. LeanDoc не запускает макросы и не загружает ничего, на что ссылается документ.

Интерфейс есть на русском языке: он включается сам, если язык системы русский. Язык можно выбрать и вручную: в «Настройках» (Ctrl+/ или F1) в разделе «Язык» выберите «Как в системе», English, 简体中文, 日本語 или Русский.

## Keyboard

| Action | Windows / Linux | macOS |
| --- | --- | --- |
| Open a document | Ctrl+O | Command+O |
| Find | Ctrl+F | Command+F |
| Next / previous match | Enter / Shift+Enter or F3 / Shift+F3 | Enter / Shift+Enter or F3 / Shift+F3 |
| Leave find | Escape | Escape |
| Zoom in / out / reset | Ctrl++ / Ctrl+- / Ctrl+0 | Command++ / Command+- / Command+0 |
| Switch page and reading view | Ctrl+Shift+V | Command+Shift+V |
| Cycle the theme | Ctrl+Shift+T | Command+Shift+T |
| Settings and shortcuts | Ctrl+/ or F1 | Command+/ or F1 |
| Close the settings panel | Escape | Escape |
| Open in the editor | Ctrl+Shift+E | Command+Shift+E |
| Copy all text | Ctrl+Shift+C | Command+Shift+C |
| Reload from disk | F5 or Ctrl+R | F5 or Command+R |
| Next / previous tab | Ctrl+Tab / Ctrl+Shift+Tab | Window menu |
| Go to tab 1 to 8 / last tab | Ctrl+1 to Ctrl+8 / Ctrl+9 | Window menu |
| Close tab | Ctrl+W | Window menu |

## Open in an editor

The **Open in ...** button names the editor LeanDoc found when it started, in
this order:

1. Microsoft Word.
2. LibreOffice.
3. Pages (macOS only).
4. The system's default app for the document's file type, when that is not LeanDoc.
5. Word for the web in your browser, or Google Docs if you chose it under
   **Web editor** in Settings. Neither can receive the file, so LeanDoc says
   the file must be uploaded there. LeanDoc does not sign in to either one.

The editor starts with an argument list, never through a shell.

## Untrusted documents

These are facts about what LeanDoc's code does. They are not a guarantee about
the web runtime the operating system provides.

- **No macros run.** LeanDoc has no macro engine, and `vbaProject.bin` never
  reaches the reader.
- **Nothing is fetched.** Remote templates, linked images, and
  `INCLUDEPICTURE`, `INCLUDETEXT`, `LINK`, and `DDE` fields are removed or
  keep only their saved result. The reader's Content Security Policy allows
  fetches only from LeanDoc's own app origin.
- **The reader never sees the original file.** A portable C++ core writes a
  new package that holds only allow-listed parts: the text, styles,
  numbering, notes, headers, footers, and pictures. ActiveX and OLE
  payloads, embedded fonts, imported HTML, and external relationships other
  than web and mail links are left out.
- **DTDs are refused.** Any XML part that declares a document type or an
  entity fails before parsing, so entity expansion and external entities never
  happen.
- **The ZIP is bounded.** At most 256 MiB on disk, 4,096 entries, 64 MiB per
  part, 512 MiB in total, a compression-ratio limit, an XML depth limit, and
  no unsafe or duplicate entry names. Declared sizes are not trusted.
- **Links leave only after a click.** Web and mail links open in your browser
  or mail app only after you click them. Mail links keep only the address,
  subject, body, cc, and bcc. Nothing navigates inside the reader, and new
  windows, downloads, and permission requests are refused. The right-click
  menu inside the document offers no download or open-link items.

Vulnerability reports follow [SECURITY.md](SECURITY.md).

## Privacy

LeanDoc's own code makes no network request unless you turn on the update
check in Settings. It is off by default. When it is on, LeanDoc asks GitHub
at most once a day for the number of its latest release, after the first
page is shown, with a fixed User-Agent and no cookie; nothing about you or
your documents is sent (GitHub sees the IP address the request comes from),
and nothing is downloaded. If a newer version
exists, a line under the toolbar says so and offers its release page, or,
for a winget, Scoop, or Chocolatey install, shows the command that updates
it. [docs/update-check.md](docs/update-check.md) gives the details. The
Microsoft Store edition has no update check: the Store updates it.

LeanDoc has no telemetry and no account. Outside the documents you open, it
writes only its settings: theme, view, page colour, web editor, up to 10 recent files,
and the update check's choice, the time of its last check, and a version you
dismissed, in `HKCU\Software\LeanDoc` on Windows,
`$XDG_CONFIG_HOME/leandoc/settings.ini` on Linux, and the app's defaults on
macOS. Windows also keeps a WebView2 profile folder under
`%LOCALAPPDATA%\LeanDoc`.

LeanDoc remembers where you stopped in each document, on your computer only,
and opens the document there again. The file is
`%LOCALAPPDATA%\LeanDoc\places.txt` on Windows,
`$XDG_STATE_HOME/leandoc/places.txt` on Linux (usually
`~/.local/state/leandoc`), and
`~/Library/Application Support/LeanDoc/places.txt` on macOS. It holds the last
1,000 documents. A document is a hash of its part list and a hash of its path,
and a place is a paragraph number, a character number and a short hash of that
paragraph. No name, path or text is in it. The hashes have no secret in them:
someone who has both this file and a copy of a document can tell that the
document was read. **Forget all reading positions** in Settings removes the
file.

The page is drawn by the system web runtime: WebView2 on Windows, WebKitGTK
on Linux, and WKWebView on macOS. That runtime belongs to the operating system
and may contact its vendor on its own. LeanMark observed this with WebView2 on
Windows; LeanDoc has not been measured on that point yet.

A link you click opens in your browser or mail app, and **Open Word for the
web** opens a web page; those requests are made by those apps after your
click.

## Architecture

```mermaid
flowchart LR
    File[Local .docx] --> Core[Portable C++ core<br>miniz + pugixml]
    Core -->|sanitized package<br>and JSON report| Host{Native host}
    Host -->|Win32| W[WebView2]
    Host -->|GTK 4| L[WebKitGTK 6.0]
    Host -->|AppKit| M[WKWebView]
    W --> Reader[Shared offline reader<br>docx-preview]
    L --> Reader
    M --> Reader
```

The core reads the file within fixed limits, classifies it, checks the ZIP
and the XML, counts every feature for the fidelity bar, builds the outline,
and writes the sanitized package. The native hosts own files, dialogs, tabs,
settings, links, the editor button, and the web runtime's rules. The reader is
one HTML, CSS, and JavaScript page shared by all three hosts; it lays out the
sanitized package with a pinned copy of docx-preview. The decision is recorded
in [ADR 0001](docs/adr/0001-rendering-engine.md), and the hosts are described
in [docs/architecture/hosts.md](docs/architecture/hosts.md).

## Measured footprint

Package sizes of the published v0.1.0 release assets. The system web runtime is
part of the operating system and is not counted; it uses its own memory and
disk.

| Package | Download | Unpacked |
| --- | ---: | ---: |
| Windows ZIP | 907 KiB (928,322 bytes) | 1.76 MiB in 23 files (1,844,954 bytes) |
| Linux `.deb` | 568 KiB (581,680 bytes) | 1.09 MiB installed (1,144,059 bytes) |
| macOS universal ZIP | 750 KiB (767,584 bytes) | 1.64 MiB in 29 files (1,720,373 bytes) |

Sizes are from the v0.1.0 release files, read on 2026-10-20. In 0.1.4 the
reader's two scripts and its style sheet are 106,112 bytes larger than in
0.1.0, and the core changed; in 0.2.0 the reader's page, scripts, and style
sheet are 39,855 bytes larger than in 0.1.4; in 0.3.0 the reader's two
scripts and its style sheet are 80,634 bytes larger than in 0.2.0; in
0.3.1 the reader's main script is 4,862 bytes larger than in 0.3.0. The
0.2.0 release files are
972,464 bytes (Windows ZIP), 625,478 bytes (Linux `.deb`), and 811,831 bytes
(macOS ZIP), as the GitHub release lists them on 2026-11-07. The 0.3.0
release files are 995,150 bytes (Windows ZIP), 646,610 bytes (Linux `.deb`),
and 833,939 bytes (macOS ZIP), as the GitHub release lists them on
2026-11-15. The 0.3.1 release files are 996,611 bytes (Windows ZIP),
648,144 bytes (Linux `.deb`), and 835,352 bytes (macOS ZIP), as the GitHub
release lists them on 2026-11-15. The 0.3.2 release files are 996,665 bytes
(Windows ZIP), 648,214 bytes (Linux `.deb`), and 835,348 bytes (macOS ZIP),
as the GitHub release lists them on 2026-11-16. The 0.3.3 release files are
998,164 bytes (Windows ZIP), 649,710 bytes (Linux `.deb`), and 836,688 bytes
(macOS ZIP), as the GitHub release lists them on 2026-11-19. The 0.4.0
release files are 1,016,836 bytes (Windows ZIP), 670,000 bytes (Linux
`.deb`), and 867,064 bytes (macOS ZIP), as the GitHub release lists them on
2026-11-25. The 0.4.1 release files are 1,033,354 bytes (Windows ZIP),
686,324 bytes (Linux `.deb`), and 883,421 bytes (macOS ZIP), as the GitHub
release lists them on 2026-11-28. The 0.5.0 release files are 1,084,903
bytes (Windows ZIP), 722,876 bytes (Linux `.deb`), and 945,063 bytes (macOS
ZIP), as the GitHub release lists them on 2026-12-01. The 0.6.0 release files
are 1,194,995 bytes (Windows ZIP), 771,170 bytes (Linux `.deb`), 1,694,200
bytes (Linux AppImage), and 1,040,544 bytes (macOS ZIP), as the GitHub release
lists them on 2026-12-07. The 0.6.1 release files are 1,194,992 bytes
(Windows ZIP), 771,228 bytes (Linux `.deb`), 1,694,200 bytes (Linux
AppImage), and 1,044,921 bytes (macOS ZIP), as the GitHub release lists them
on 2026-12-09. The 0.6.2 release files are 1,197,875 bytes (Windows ZIP),
774,138 bytes (Linux `.deb`), 1,698,296 bytes (Linux AppImage), and
1,047,474 bytes (macOS ZIP), as the GitHub release lists them on 2026-12-15.
The 0.7.0 release files are 1,206,286 bytes (Windows ZIP), 780,892 bytes
(Linux `.deb`), 1,706,488 bytes (Linux AppImage), and 1,056,461 bytes (macOS
ZIP), as the GitHub release lists them on 2026-12-21. The 0.7.1 release files
are 1,208,656 bytes (Windows ZIP), 732,412 bytes (Linux `.deb`), 1,657,336 bytes
(Linux AppImage), and 1,061,253 bytes (macOS ZIP), as the GitHub release lists
them on 2026-12-23. The 0.8.0 release files are 1,266,683 bytes (Windows ZIP),
757,288 bytes (Linux `.deb`), 1,681,912 bytes (Linux AppImage), and
1,089,997 bytes (macOS ZIP), as the GitHub release lists them on 2026-12-30.
Unpacked sizes have not been measured again.

Measured figures will be added after a run on a reference Windows machine; the method is in [tests/owner/README.md](tests/owner/README.md).

## Source builds

Every build needs CMake 3.22 or newer and Node.js 20 or newer. Node.js only
stages the pinned reader packages and fonts at build time; LeanDoc does not
run it. Install them first:

```sh
npm ci --ignore-scripts --no-audit --no-fund
```

### Windows

Requirements: Visual Studio 2022 or newer with the C++ workload, and the
Microsoft Edge WebView2 Runtime. `scripts/build.ps1` downloads the pinned
WebView2 SDK and checks its SHA-256.

```powershell
.\scripts\build.ps1 -Configuration Release -Platform x64
.\tests\Test-LeanDoc.ps1 -DistPath .\dist -Smoke -Runtime
.\scripts\package-release.ps1 -Version 0.8.0 -Platform x64
```

### Linux

Requirements on Ubuntu 24.04:

```sh
sudo apt install build-essential cmake ninja-build pkg-config \
  libgtk-4-dev libwebkitgtk-6.0-dev
cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=ON -DLEANDOC_ENABLE_GUI_TESTS=ON
cmake --build build/linux
dbus-run-session -- ctest --test-dir build/linux --output-on-failure
bash scripts/package-linux.sh --version 0.8.0
```

### macOS

Requirements: macOS 12 or later and Xcode or its command-line tools.

```sh
cmake -S . -B build/macos -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DBUILD_TESTING=ON
cmake --build build/macos --config Release
ctest --test-dir build/macos -C Release --output-on-failure
cmake --build build/macos --config Release --target package_macos
```

Developer ID signing and notarization need credentials and protected release
automation, and the public CI build does not simulate them.

### Project map

- `src/core/`: the portable C++ core. [`src/core/DocCore.h`](src/core/DocCore.h)
  is its contract.
- `tools/inspect/`: `leandoc-inspect`, the core on the command line.
- `assets/`: the shared reader page, styles, and scripts.
- `src/windows/`, `src/linux/`, `macos/`: the Win32 and WebView2, GTK and
  WebKitGTK, and AppKit and WKWebView hosts.
- `installer/`: the optional per-user Windows install and uninstall scripts.
- `packaging/`: Linux desktop metadata and winget manifests.
- `tests/`: core, reader, host, package, corpus, and owner measurement checks.
- `site/`: the dependency-free GitHub Pages site.
- `docs/`: the [specification](docs/SPEC.md), decisions, release notes, and
  the [fidelity list](docs/FIDELITY.md).

## Contributing

Rendering reports are welcome, especially for documents that look different
from Word. Never attach a private document: make a small file that shows the
problem, or describe it with the output of `leandoc-inspect`, which prints
the file's kind, feature counts, and headings. Use the
[issue forms](https://github.com/abooodbah/leandoc/issues/new/choose), and see
[CONTRIBUTING.md](CONTRIBUTING.md), [ROADMAP.md](ROADMAP.md), and
[CHANGELOG.md](CHANGELOG.md).

## The Lean family

LeanDoc is the third of a small family of read-only viewers with the same
look, the same plain words, and the same MIT licence.

- [LeanMark](https://github.com/abooodbah/leanmark): read Markdown and Mermaid
  diagrams offline without opening an IDE, on Windows, Linux, and macOS.
- [LeanRows](https://github.com/abooodbah/leanrows): open very large CSV, log,
  and JSON Lines files on Windows without loading them into memory.

## Privacy policy

This program will not transfer any information to other networked systems unless specifically requested by the user or the person installing or operating it.

LeanDoc's own code makes no network requests, except the update check if you
turn it on in Settings. It has no telemetry and no account, and it never
fetches anything a document points to: remote templates, linked images, and
include fields are removed or keep only their saved result. A link you click
opens in your browser or mail app, and
**Open Word for the web** (or **Open Google Docs**) opens a web page in your browser; those requests
are made by those apps after your click.

The page is drawn by a web runtime that is not part of LeanDoc: on Windows,
the Microsoft Edge WebView2 Runtime, a Microsoft component that is installed
and updated separately; WebKitGTK on Linux; and WKWebView on macOS. That
runtime may contact its vendor on its own, under its vendor's terms.
[Privacy](#privacy) says what has been observed so far.

## Uninstall

- Windows, installed with `installer\install.ps1`: Settings > Apps >
  Installed apps > LeanDoc, or the installed `uninstall.ps1`, as described in
  [Package use](#windows-x64) and the [installer notes](installer/README.md).
- Windows, portable ZIP: delete the extracted folder. The settings key
  `HKCU\Software\LeanDoc` and the WebView2 folder `%LOCALAPPDATA%\LeanDoc`
  stay until you delete them.
- Windows, through Chocolatey: `choco uninstall leandoc`, from an administrator
  shell.
- Windows, through Scoop: `scoop uninstall leandoc`.
- Linux: `sudo apt remove leandoc`. Your settings file
  `$XDG_CONFIG_HOME/leandoc/settings.ini` stays until you delete it.
- Linux, AppImage: delete the `.AppImage` file. The settings file stays, as
  above.
- macOS: move `LeanDoc.app` to the Trash, or, if Homebrew installed it, run
  `brew uninstall --cask leandoc`.

## License

LeanDoc is free to use, modify, and redistribute under the
[MIT License](LICENSE). Bundled components keep their own licences, listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
