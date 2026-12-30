# Changelog

All notable LeanDoc changes are recorded here. The project follows semantic
versioning.

## [Unreleased]

## [0.8.0] - 2026-12-30

### Added

- LeanDoc opens a document where you stopped reading it, in the page view and
  the reading view, also after a restart or when the file was edited or moved
  since. It remembers the last 1,000 documents on your computer only, without
  their names or text. **Forget all reading positions** in Settings removes
  them.

### Changed

- Pages with numbered lists are laid out when they come near the window, as
  other pages are, and a long document's text is read and checked in fewer
  passes. All pages of a long document are ready sooner: on the Linux test
  machine a 300-page report was complete on the screen after 1.12 seconds
  instead of 1.21. Short documents open as before.
- Find highlights matches when their page comes near the window. A word that is
  on every page of a long document no longer slows each frame after a search.
- Switching between the page view and the reading view, reloading, and going
  back to a tab keep the line at the top of the window. Before, they kept the
  share of the document's height, which could be another section.

### Fixed

- Switching back to the page view from the middle of a document without saved
  page breaks could put the text of several pages on one page and hide most of
  it.

## [0.7.1] - 2026-12-23

### Changed

- Documents with many pictures are read faster, with less memory: LeanDoc no
  longer copies the pictures while it checks the file (#97), and it checks
  large parts eight bytes at a time (#98).
- Very long documents open faster: element names are compared by their first
  letter first (#99), and pages are added for up to 40 ms before each frame
  (#102).
- Linux: the first document is read while the window starts (#101), and the
  program no longer carries code that nothing calls (#100).

## [0.7.0] - 2026-12-21

### Added

- A **Web editor** setting (#93, requested in #92): when no desktop editor is found, the editor button
  opens Word for the web (the default) or Google Docs, as you choose. LeanDoc
  only opens the page in your browser; you upload the file there. It does not
  sign in to Google. The setting is in English, Simplified Chinese,
  Japanese, and Russian.

- A Russian interface (#94). LeanDoc follows a Russian system language, and Settings
  has a Language choice for Русский. Buttons, menus, file dialogs, messages
  and the notes about what a document contains are in Russian, with the
  correct plural forms for page counts and the items counted in those notes.
  Cyrillic letters are drawn with the system font, because the bundled font
  holds Latin letters only.

## [0.6.2] - 2026-12-15

### Changed

- Page view follows Word's page breaks more often in long documents:
  headings and tables inside tables (#86), merged table columns (#85),
  contents tabs and dot leaders (#87), standalone page breaks and the space
  around them (#87, #88), minimum row heights on a new page (#88), and
  letter-pair kerning, which stays off unless the document asks for it (#89).
  Without Calibri installed, Calibri text takes about Word's width (#85).
  On 38 public documents on Windows with Calibri, 624 of 977 tuned and 253
  of 319 held-out page starts match Word, up from 583 and 243 in 0.6.1.

## [0.6.1] - 2026-12-09

### Fixed

- macOS: the window opens at the size and position it was left at, on the
  same display (#76). A window saved on a display that is no longer
  connected opens at the default size in the middle of the main display,
  and one larger than its display is made to fit it.

## [0.6.0] - 2026-12-07

### Added

- OpenDocument text (`.odt`) opens in the reading view: headings,
  paragraphs, bold, italic, underline, lists, tables, embedded pictures,
  links, and footnotes. The core turns the file into a Word package that
  goes through the same cleaning as a `.docx`. Macros and scripts never
  run, and nothing the file points to is fetched; the bar above the page
  names what is left out. Page view is for Word files, and the page view
  control says so for an `.odt`.
- Settings link to "Source and issues" (the GitHub repository) and "Other
  Lean apps". Both open in the system browser.
- A Linux AppImage, `LeanDoc-vX-linux-x86_64.AppImage`, with a `.sha256`
  and a build provenance attestation, made from the same build as the
  `.deb`. It holds LeanDoc only and uses the system's GTK 4 and WebKitGTK
  6.0; when they are missing it exits with a message that names the
  packages to install. It needs glibc 2.38 or newer. CI runs it in clean
  Ubuntu 24.04, Fedora 45 and Arch Linux containers. The `.deb` is built
  and packaged as before.

## [0.5.0] - 2026-12-01

### Added

- Settings name the version that is running, as "LeanDoc X.Y.Z".
- An optional update check, off unless you turn it on in Settings. When it
  is on, LeanDoc asks GitHub at most once a day, after the first page is
  shown, for the number of its latest release, with a fixed User-Agent, no
  cookie, and nothing about you or your documents. If a newer version
  exists, a quiet line under the toolbar says so, with a button that opens
  its release page or, for a winget, Scoop, or Chocolatey install, the
  command that updates it. Being offline or rate limited shows nothing.
  Nothing is downloaded or installed. The Microsoft Store edition has no
  update check. [docs/update-check.md](docs/update-check.md) describes it.
- On Windows, Settings has a button, "Make LeanDoc the default for Word
  documents", in the installed copy and the Store edition. It opens the
  Default Apps page of Windows Settings, at LeanDoc where Windows supports
  it; LeanDoc does not change the default itself.
- A first-run panel under the toolbar asks, once, whether to turn on the
  update check (when it is off) and, on Windows for an installed copy that
  is not yet the default for `.docx`, whether to open that Settings page. It
  never covers the document or takes the focus, and it does not appear in
  test runs.
- Equations that showed an "[Equation]" marker are now drawn: accents, a
  subscript and superscript together, limits above, border boxes and
  phantoms, an equation inside a hyperlink, and equations missing a
  property or an argument, such as brackets without their settings or an
  integral with one limit. LeanDoc draws every equation itself, as MathML,
  in page view and reading view, and an equation takes its real height
  when pages are laid out. The equation code loads only for a document
  that has an equation.

### Changed

- The README, the website, SECURITY.md, and the release notes template now
  describe the optional update check instead of saying that LeanDoc's code
  makes no network requests. The privacy policy names it as the one
  exception.
- Equations follow Word more closely: letters in italics, function names
  and numbers upright, limits of an integral beside it and of a sum above
  and below it, and an equation paragraph centred unless it says
  otherwise. Copying a selection that holds an equation copies its
  characters, as find reads them, not one line per symbol.

### Fixed

- An equation in a tracked deletion is no longer counted as not displayed.
  It is removed, like the rest of the deletion. Text or a part of an
  equation deleted as a tracked change inside the equation is removed too;
  it used to show.
- An equation in a text box that the page could not draw, such as brackets
  without their settings, no longer stops the whole document from
  displaying.

## [0.4.1] - 2026-11-28

### Changed

- Page view breaks pages much closer to where Word breaks them in long,
  complex documents. A table row where Word started a page, or the line
  where Word split a row, now starts the page. A style takes only the
  styles it is based on, not the default paragraph style. A paragraph keeps
  with the next only when the document asks for it. Section breaks that are
  not continuous, and column breaks in a section of one column, start a
  page. Charts and SmartArt graphics keep their space as empty frames, and
  rows of exact height keep their height. Tabs, dot leaders, empty
  paragraphs, lines that hold only a picture, list labels, right-to-left
  text, HTML auto spacing and text in a missing Consolas take the space
  Word gives them. In a document of more than 60 pages, a page that holds
  the text of several pages is split after the first screen is shown, so
  the first screen appears as soon as before.

### Fixed

- A document with a drawing whose graphic or picture data is missing now
  opens, without that drawing. Before, the whole document failed to
  display.

## [0.4.0] - 2026-11-25

### Added

- The interface is available in Simplified Chinese and Japanese, as well as
  English. LeanDoc follows the system language: Japanese on a Japanese
  system, Simplified Chinese on a Simplified Chinese system, and English on
  every other, Traditional Chinese included. Settings has a new Language choice (System, English, 简体中文,
  日本語) that is saved with the other settings. The toolbar, settings panel,
  shortcut list, fidelity notes, pages shown for files that cannot be
  displayed, status messages, file dialogs, Windows error messages and the
  macOS menus all follow it. Documents are shown as they were written.

### Fixed

- A document whose pictures keep their image inside a compatibility block,
  as some files saved by older Mac versions of Word do, now opens with its
  pictures. Before, the whole document failed to display.
- A paragraph set to keep its lines together that is taller than a page is
  split across pages, as Word does once the paragraph starts at the top of
  a page. Before, it stayed on one oversized page; in a test document a
  40-line paragraph on a short page now fills three pages instead of one.
- Word's nonbreaking hyphens show as hyphens and keep the word together.
  Before, the hyphen was missing and the word could break across two lines
  with no mark.

## [0.3.3] - 2026-11-19

### Fixed

- Nothing is cut off the bottom of a page at zooms other than 100%. The last
  lines of a column or the last rows of a table could lie past the page's
  edge, hidden; in one test document rows 35 to 60 of a long table never
  showed at 90%. Such a page now grows taller so that all of its text shows.
  At 100% pages are laid out as in 0.3.2.

## [0.3.2] - 2026-11-16

### Changed

- The Microsoft Store now lists the app as LeanDoc Word Viewer. Nothing else
  changed.

## [0.3.1] - 2026-11-15

### Fixed

- Fewer near-empty extra pages: when a line or two runs past where Word
  started the next page, it now continues on that page, also across a
  section boundary.

On 57 real-world documents compared with Word, 39 have Word's page count
(0.3.0: 34). 49 of the 57 are laid out exactly as in 0.3.0.

## [0.3.0] - 2026-11-15

### Changed

- Tables, figures, and text boxes that Word floats at the top or foot of a
  page (wrapped top and bottom) are placed there, across the columns, and
  the text no longer runs over them.
- Two-column papers, such as IEEE papers, lay out in two columns. The
  references stay in two columns with a hanging indent.
- LeanDoc sizes tab stops itself, with the hanging indent as a stop, so
  contents pages keep their dot leaders and right-aligned page numbers.
- Numbered headings take Word's indents and stops, and a centred label is
  centred as in Word.
- A section without a header of its own takes the previous one, so page
  numbers continue. A page number takes its field code's size and sits at
  the right margin.
- A footnote with the author's own mark shows that mark, not a number.
- An equation wider than its column is cut after commas and before
  operators, and wraps inside the column.
- A page that starts inside a word ends with a hyphen.
- Small capitals are drawn at Word's size, in the run's own font.
- Files saved in Word's Strict OOXML format keep their styles, lists,
  notes, and tab stops.

On 57 real-world documents compared with Word, 34 have Word's page count
(0.2.0: 30), and 524 of 1,181 pages start on Word's line (0.2.0: 502).

The cost: some documents open more slowly. In headless runs on one laptop,
a two-column paper took 6 to 11 percent longer than in 0.2.0, and Strict
OOXML files about 18 percent longer and 27 to 40 MiB more memory, because
they now get their styles. The 300-page and 1,000-page test reports were
within 3 percent of 0.2.0.

## [0.2.0] - 2026-11-05

### Added

- Two softer dark themes, Dim and Dusk, with LeanMark's colours. The theme
  button and Ctrl+Shift+T step through System, Light, Dark, Dim, and Dusk,
  and every host remembers the choice.
- A dot on the theme button, one colour per theme, and a tooltip that names
  the theme; System says which theme it shows.
- A settings button and panel beside the document with the theme, the view,
  the page colour, the zoom, and every keyboard shortcut. Ctrl+/ or F1 opens
  it, and Escape closes it.
- A page colour setting: white like paper, as before, or the theme's colours.
  On a dark theme the document's own colours are turned to the theme so its
  text stays readable at 4.5:1 or more. Every host remembers the choice.

### Changed

- The toolbar, the tab strip, and the current section in the outline take
  LeanMark 0.6.0's look. The current section no longer changes its weight,
  so scrolling through the 300-page test report lays the page out 725 times
  instead of 1,039.
- Find searches after a short pause in typing; Enter and F3 search at once.
  Typing a six-letter word in the 300-page report held the window for up to
  103 ms after a key instead of 441 ms (Linux build).
- Zoom steps that come together, from Ctrl+wheel or a held key, are laid out
  once: three steps took 314 ms instead of 820 ms.
- After the first switch to each view, a view switch does not parse the
  document again: 551 ms instead of 921 ms to reading view and 837 ms instead
  of 963 ms back, on the 300-page report.

### Fixed

- After a long jump, the outline could mark a section several entries away
  from the one on screen. It now finds the current section again once
  scrolling stops.

## [0.1.4] - 2026-10-28

### Fixed

- Page view breaks pages where Word does in many more documents. On 35
  documents measured against Word 365, 22 now have Word's page count (10 in
  0.1.3) and 30 are within one page; the pages off, summed, fell from 293 to
  19.
- Table rows break across pages between lines, header rows repeat on each
  page, and rows Word keeps whole move whole. A row taller than a page no
  longer holds every row after it on that page.
- Pages after a title page take the section's own header and footer, not the
  first page's.
- A missing font is drawn in the stand-in the document names, as Word does,
  and Aptos is drawn in Calibri spaced to Aptos's width instead of in Arial.
- Superscripts and subscripts no longer make lines taller, an empty paragraph
  is one line of its mark, numbered paragraphs break across pages, and a page
  start Word saved after a continuous section break no longer adds a blank
  page.
- Long documents keep the speed and memory of 0.1.3: a page's lines are
  matched to Word's when it comes near the window.

## [0.1.3] - 2026-10-25

### Added

- A Microsoft Store (MSIX) package, built from each release by the
  `store-msix.yml` workflow, and the listing text for Partner Center in
  `store/`.
- Preparation for code signing through SignPath Foundation, off until the
  project's SignPath account is configured. `leandoc-inspect.exe` now carries
  a version resource with the product name and version.

### Fixed

- Page view showed a 46-page survey saved by Word as 87 pages. Word saves
  where each page started, and the renderer starts a page at each of those
  places, so when LeanDoc's text ran a few lines past a page, those lines
  took a page of their own. Text that runs past such a page start now
  continues on the page that starts there. Explicit page and section breaks
  are unchanged, and a page start Word saved right after an explicit page
  break no longer adds an empty page.
- Text set taller than in Word: runs in the complex-script theme font
  (`majorBidi`, `minorBidi`) printed in the body font instead of the theme's
  font for the document's bidi language; a paragraph whose runs and mark are
  smaller than its style was spaced at the style's size; contextual spacing
  was ignored; and fixed-layout tables were fitted to their content.
- A paragraph whose text and mark were deleted as tracked changes showed as
  an empty line.

A copy of the survey with its letters scrambled showed as 87 pages and now
shows as 49; Word 365 lays it out on 48.

## [0.1.2] - 2026-10-21

### Fixed

- Long documents took seconds to tens of seconds to open in page view, with
  the window frozen the whole time: every page split laid out the whole rest
  of the document again. Pages now take their text from a queue and are split
  in short slices that let the window respond. A 62-page supplement with 52
  tables opens in 2.5 seconds instead of 21, a 4,000-row table in 2.8 instead
  of 27, and no step of splitting holds the window for more than a fraction
  of a second. Page breaks are unchanged.
- Fit and automatic zoom follow a window resize once it settles, instead of
  laying out the whole document again on every frame of a drag.
- Page view laid out two-column documents with about half of what Word puts
  on a page. A column section that runs past a page now fills the left column
  and then the right; a section that ends on the page is balanced, and the
  last section is not, as in Word. A paragraph that reaches the bottom of a
  page continues on the next one instead of moving whole, and a footnote
  prints at the foot of the page that refers to it.
- Headings printed at the size of their linked character style, text in
  unstyled paragraphs at the document default instead of Normal, single
  spacing at the bare font size, and small-text styles with the body's line
  height. Each now follows Word.
- Every document was hyphenated; now only one whose settings ask for it.
- The empty paragraph that carries a continuous section break took a line.
- A table of automatic width kept equal grid columns, drew its outer borders
  under every row, and padded every cell; a table split across pages lost its
  column widths. Each now follows Word.
- A subscript made of several runs printed one letter per line.

A 12-page paper in IEEE two-column layout, written by pandoc, showed as 18
pages in 0.1.1 and shows as 12 pages, as in Word.

## [0.1.1] - 2026-10-20

### Fixed

- Page view showed a document with no page breaks as a single page as tall as
  its text. Documents written by python-docx, pandoc, and other generators carry
  no page break and none of the page markers Word saves, and the renderer
  starts pages only at those. Each page is now measured against its height and
  bottom margin, and what does not fit moves to a new page with the same size,
  margins, header, and footer. Tables split between rows, a heading stays with
  the text after it, and notes go to the last page. A 938-paragraph paper now
  shows as 42 pages instead of one.

## [0.1.0] - 2026-10-20

### Added

- A read-only viewer for Word documents (`.docx`, `.dotx`, `.docm`, `.dotm`).
  A portable C++ core reads the file within fixed size limits, checks the ZIP
  and the XML, counts every feature, and writes a new package that holds only
  allow-listed parts. The reader never receives the original file.
- Page view by default and a reading view one click away, with zoom from 50 to
  300 percent and fit width. The document page stays on paper colours in every
  theme.
- A fidelity bar that names the content LeanDoc does not display (text boxes,
  equations, charts, SmartArt, shapes, OLE objects, ActiveX controls, imported
  content) and the content it handles safely (tracked changes shown as
  accepted, hidden comments, macros that never run, remote templates, images,
  and fields that are never fetched).
- A navigation pane built from the document's headings, find in the document,
  copy all text, and a theme cycle of System, Light, and Dark.
- A fallback page for `.doc`, encrypted documents, `.rtf`, `.odt`, and files
  that are not Word documents, with the open-in-editor action.
- One "Open in ..." button that hands the file to Microsoft Word, then
  LibreOffice, then the system default app when it is not LeanDoc, then Word
  for the web in the browser. macOS also checks Pages after LibreOffice.
- Windows x64 host on Win32 and WebView2: tabs in one window, a later launch
  opens its files as tabs, reload when the file changes, drag and drop, recent
  files, and an optional per-user installer for Open With and Default Apps.
- Linux x86-64 host on GTK 4 and WebKitGTK 6.0, packaged as a `.deb` with a
  desktop entry, AppStream metadata, and an icon. A later launch opens its
  files as tabs of the running window.
- macOS universal preview on AppKit and WKWebView, ad-hoc signed and not
  notarized, with system window tabs.
- `leandoc-inspect`, a command-line tool that prints one JSON report per file.
- Test hooks for measurement: `--smoke-test FILE`, `--trace-timing`, and
  `--exit-after-render=MS` on every host.
- winget manifests for `abooodbah.LeanDoc`.
