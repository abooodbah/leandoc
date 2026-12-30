# Reader tests

These tests load the staged reader (`assets/` plus vendor files and fonts, as
`scripts/stage-runtime-assets.mjs` copies them) in Chromium with a fake host,
and check rendering, the fidelity bar, the chrome, and the host protocol.

```sh
npm ci --ignore-scripts
npm run test:reader
```

- `fixups.test.mjs`: unit tests for `assets/fixups.js` and
  `assets/fidelity.js` in plain Node.
- `localization.test.mjs`: the English, Simplified Chinese, Japanese, and Russian
  string tables in `assets/fidelity.js` in plain Node: the same keys,
  placeholders, and key names, nothing left in English, the language rules
  (`ja-JP`, `zh-Hans-CN`, `zh-TW`, `fr-FR`, empty, and others; Traditional
  Chinese keeps English, as in LeanMark), every string in
  `reader.html`, every host and core message, and the hosts' own strings in
  `src/core/InterfaceText.h`.
- `run-reader-tests.mjs`: browser tests with the fake host in `fake-host.mjs`.
- `languages.test.mjs`: the interface in Japanese, Chinese, and Russian in the browser:
  the system language, `reader.html?lang=`, the settings panel's Language
  choice, and the layout with each language's strings at 1280, 1024, and 760
  px. With a CJK font installed (`fonts-noto-cjk` in CI) it also checks that
  CJK text is drawn with a CJK font.
- `cases.json`: the fixture directory, the static reports file, each case's
  expectations, the fidelity wording cases, and the fallback cases. Repoint
  `fixtureDir` and `reportsFile` here and nowhere else.
- `make-dev-fixtures.py`: writes `dev-fixtures/*.docx` and
  `dev-fixtures/reports.json` (python-docx 1.2 and Pillow). The output is
  deterministic: fixed ZIP timestamps and core properties.
- `make-big-docx.mjs`: builds the 300-page document at test time with JSZip.
- `make-math-docx.mjs`: builds, at test time, documents with equations in
  the form the core hands the reader (each one in a numbered carrier run;
  see `AnalyzeStory` in `src/core/Word.cpp` and `assets/math.js`), so the
  equation tests do not need `leandoc-inspect`. `carryEquations()` writes
  that form from plain Office Math for the other builders too.
- `make-saved-pages-docx.mjs`: builds, at test time, documents with the page
  starts Word saves (`w:lastRenderedPageBreak`) and lines of a fixed height,
  and one page of the theme font, paragraph mark, contextual spacing, and fixed
  table settings that Word lays out differently from docx-preview.

Screenshots of key states go to `artifacts/reader-screenshots/`, which git
ignores.

## Browser

The tests use `playwright-core` (pinned in `package.json`) with an existing
Chromium. They look in this order:

1. `LEANDOC_CHROMIUM`, a path to a Chromium or Chrome binary;
2. Playwright's Chromium headless shell in `PLAYWRIGHT_BROWSERS_PATH`,
   `/opt/pw-browsers`, or `~/.cache/ms-playwright`, newest first
   (`npm exec --ignore-scripts --package=playwright-core@1.56.1 -- playwright-core install --only-shell chromium`
   installs Chromium 141, the build the pixel baselines in
   `tests/visual/baselines/chromium-141` come from, as CI does; another
   build skips the pixel comparison and writes candidates instead);
3. a full Chromium in the same folders;
4. `google-chrome`, `google-chrome-stable`, `chromium`, or `chromium-browser`
   on `PATH`.

The browser runs with every request, loopback included, sent to a local
proxy that refuses and records it, and every test asserts that the record is
empty. Page requests never reach it: the fake host answers them through page
routing. A full Chrome fails this check, because it contacts Google services
and preconnects to `app.leandoc.invalid` outside page routing; the headless
shell makes no request of its own. This is why the earlier runs saw
connection attempts to `app.leandoc.invalid:443` through the session proxy.

## Reports and packages

Without configuration the fake host serves each fixture file unchanged and
uses the static report from `reports.json`, merged over a default report.
The core-fixture cases (`coreCases` in `cases.json`, every
`tests/fixtures/features/*.docx` checked against `tests/fixtures/expected.json`)
run only with `LEANDOC_INSPECT`; CI runs the suite once in each mode.

With `LEANDOC_INSPECT` set to the `leandoc-inspect` binary, the fake host runs
`leandoc-inspect FILE` and uses the last JSON line as the report, and runs
`leandoc-inspect --write-sanitized OUT FILE` to get the sanitized package it
serves. The fidelity wording tests always use their own synthetic reports.

## What the fake host does

- Serves the staged assets at `https://app.leandoc.invalid/`, the reader at
  `/reader.html`.
- Answers `/pkg/<tab>/<generation>/document.docx` from memory. Unknown paths
  answer 404.
- Aborts every request to any other origin and records it. Each test asserts
  that this list is empty, that no `securitypolicyviolation` event fired, and
  that the console has no errors.
- Injects `window.chrome.webview` before the page loads, as WebView2 does.
  The reader's `postMessage` calls reach the test through a Playwright binding.

## Host and reader contract

This is what stream C's hosts must match. SPEC section 4.3 lists the message
types.

### Reader to host

The reader posts every message as a **JSON string** (`JSON.stringify` of an
object with a `type`):

- WebView2: `window.chrome.webview.postMessage(text)`. Read it with
  `ICoreWebView2WebMessageReceivedEventArgs::TryGetWebMessageAsString`.
- WebKitGTK and WKWebView: `window.webkit.messageHandlers.leandoc.postMessage(text)`.
  Register a script message handler named `leandoc`; the body is a string
  (`jsc_value_to_string` on Linux, an `NSString` on macOS).

### Host to reader

A host delivers a message by dispatching a `leandoc-message` event on
`window` whose `detail` is the message object:

```js
window.dispatchEvent(new CustomEvent("leandoc-message", { detail: MESSAGE }));
```

- WebView2: `ExecuteScript(L"window.dispatchEvent(new CustomEvent('leandoc-message',{detail:" + json + L"}))")`.
- WebKitGTK: `webkit_web_view_evaluate_javascript()` with the same script and
  the JSON inlined, as LeanMark's `SendJson` does.
- WKWebView: `callAsyncJavaScript:@"window.dispatchEvent(new CustomEvent('leandoc-message',{detail: payload}))" arguments:@{@"payload": dictionary} ...`.

Two equivalent paths are also accepted, so LeanMark's host code can be kept:

- `window.LeanDocHost.receive(message)`, LeanMark's `LeanMarkHost.receive`
  renamed; and
- WebView2 `PostWebMessageAsJson(json)`, which the reader receives through
  `window.chrome.webview`'s `message` event.

In all three, `detail` or `message` may be the object or its JSON text.
Unknown types and text that is not JSON are ignored.

### Handshake

1. The page loads `reader.html`. Its scripts are deferred; the last one,
   `reader.js`, installs the listeners above and then posts `{"type":"ready"}`.
2. The host sends nothing before `ready`. A host that reloads the page waits
   for the next `ready`.
3. After `ready` the host sends, in this order: `host`, `theme`, `tabs` (hosts
   with tabs), then either `document`, `fallback`, or `empty`.
4. For each `document` the reader fetches `packageUrl` (same origin only,
   `fetch` with `cache: "no-store"`) and answers `rendered` or `renderFailed`
   with the message's `tab` and `generation`. It renders only the newest
   request; a result for an older one is discarded, never posted. A view
   switch renders again from the cached package and posts `rendered` again
   with the same generation; `pages` counts the rendered page sections (one
   or a few in reading view).

`document.documentElement.dataset.renderState` is `empty`, `loading`,
`ready`, `fallback`, or `failed`, and `dataset.pages` holds the page count,
for `--smoke-test` probes.

### Messages the reader relies on

Host to reader: `host` (`platform`: `windows`, `linux`, or `macos`, which
selects Command shortcuts; `editor.label` labels the "Open in ..." buttons,
which stay hidden until it is known; `tabs`), `theme` (`theme`: `system`,
`light`, `dark`, `dim`, or `dusk`; `view`, which switches the view without
posting `setView`; and `pageColor`: `paper` or `theme`), `tabs`, `document`
(`report.outline[].paragraph`, also read as `paragraphIndex`), `fallback`,
`empty` (`recent`), `status`. A host that keeps reading places (SPEC 5.4) sends
`places`: true with `host`, `place` and `placeMatch` with a `document` it has
one for, `placesCleared` (`ok`) once it forgot them, and may ask
for a place not yet saved with `savePlace`.

Reader to host: `ready`, `open`, `openRecent` {`path`, `id` when the host gave one}, `clearRecent`,
`openInEditor` {`tab`}, `link` {`href`} (only `http:`, `https:`, `mailto:`),
`setTheme` {`theme`}, `setView` {`view`}, `setPageColor` {`pageColor`}, `place` {`tab`, `generation`, `place`}, `clearPlaces`, `selectTab` {`id`}, `closeTab`
{`id`}, `reload` (F5, Ctrl+R), `rendered` {`tab`, `generation`, `pages`,
`ms`}, `renderFailed` {`tab`, `generation`, `message`}. Tab ids are posted back
with the type the host sent.

The reader keeps zoom for the session only and posts nothing for it.
