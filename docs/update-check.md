# Update check

LeanDoc can check once a day whether a newer release exists. The check is
off unless the user turns it on, and a Microsoft Store install has no check
at all. This page describes what the check does, what it sends, when, and
how it is tested, so that LeanMark, LeanRows and LeanSlides can copy the
design.

## What the user sees

- Settings shows the version, "LeanDoc 0.5.0", from the host's build version
  (`LEANDOC_VERSION_STRING` on Windows and macOS, `LEANDOC_VERSION` on Linux,
  both generated from `package.json` by CMake). There is no second
  hand-kept version.
- Settings has an Updates group with one tick box, "Check for a new version
  once a day", unticked by default, and a note: "LeanDoc asks GitHub for the
  number of its latest release and sends nothing else. Off unless you turn
  it on." The group is not there in a Store install.
- When the check finds a newer release, a quiet line under the toolbar says
  "Version X is available." with a button, "Open the release page", and a
  dismiss button. The line takes no focus and is announced once through the
  polite live region. Nothing is downloaded or installed.
- A copy installed by winget, Scoop or Chocolatey shows the command that
  updates it instead of the button, when the host can tell the source for
  certain (see below). Otherwise it shows the button.
- Dismissing hides that version for good; a later version shows again.
- Being offline, rate limited, or given an answer that is not a newer
  release shows nothing and never blocks the app.

All strings exist in English, Simplified Chinese and Japanese
(`assets/fidelity.js`).

## When the request is made

- Only when the setting is on (`UpdateCheck` = 1 under
  `HKCU\Software\LeanDoc` on Windows; `Check=true` in the `[Updates]` group
  of `$XDG_CONFIG_HOME/leandoc/settings.ini` on Linux; `LeanDocUpdateCheck`
  in the app's defaults on macOS).
- After the first page is shown: the first `rendered` message, or the empty
  page of a launch without a document. Turning the setting on later checks
  at once if a check is due.
- At most once a day: the host saves the time a check starts
  (`UpdateCheckLast`, `LastCheck`, `LeanDocUpdateCheckLast`, seconds since
  1970) before it sends the request, and starts another only 24 hours later.
  A clock set back by more than a day makes a check due again, so a wrong
  date cannot stop the check for good. Each process checks at most once.
- Never in a smoke test (`--smoke-test`), and never in a Store install.

The rule is `update::CheckIsDue` in `src/core/UpdateCheck.h`, shared by the
three hosts.

## What is sent

One HTTPS request:

```text
GET https://api.github.com/repos/abooodbah/leandoc/releases/latest
User-Agent: LeanDoc-update-check
Accept: application/vnd.github+json
```

GitHub requires a User-Agent; this one is fixed and names no version, user,
machine or document. No cookie is sent or kept, nothing is cached, and a
redirect is not followed, so the check is one request and never a second.
The platform's HTTP stack may add its own transport headers (`Host`,
`Connection`, `Accept-Encoding`). Nothing about the documents the user opens
is sent.

The reader page makes no request: it only shows what the host found and posts
the user's choices. Its Content Security Policy is unchanged
(`connect-src 'self'`).

## How each host makes the request

| Host | HTTP stack | Loaded |
| --- | --- | --- |
| Windows | WinHTTP, on a worker thread | `winhttp.dll` is delay-loaded (`/DELAYLOAD:winhttp.dll`), so a launch that does not check never loads it |
| Linux | libsoup 3, the HTTP library WebKitGTK already uses, in a `GTask` worker thread | The session is created only when a check runs |
| macOS | `NSURLSession` with an ephemeral configuration, off the main thread | The session is created only when a check runs |

All three refuse cookies and redirects, send the fixed headers, and give up
after 30 seconds. Windows and Linux stop reading an answer once it passes
1 MiB; macOS reads it and drops one over 1 MiB. Either way such an answer
shows nothing.

## Reading the answer

`update::NewerRelease` parses the JSON (`src/core/HostJson.h`) and returns a
version only when:

- the answer is a JSON object with `"draft": false` and `"prerelease": false`
  (GitHub's latest release excludes both already; the check does not rely on
  it);
- `tag_name` is a version of exactly three whole numbers, with or without a
  leading `v` (`v0.5.0`); a pre-release tag such as `v0.6.0-rc.1` is not one;
- that version is newer than the running one, compared as numbers part by
  part: 0.10.0 is newer than 0.9.0.

Any other answer, an error status, or no answer shows nothing.

The release page is built from the parsed numbers:
`https://github.com/abooodbah/leandoc/releases/tag/v<major>.<minor>.<patch>`.
No URL from the answer is ever opened. The reader page names only the
version (`openRelease {version}`), and the host opens the page only for the
version it found itself.

## Install sources

Only the Windows host tells install sources apart (`update::ClassifyWindowsInstall`):

| Source | How it is told | Shown |
| --- | --- | --- |
| Microsoft Store (MSIX) | The process has a package identity (`GetCurrentPackageFullName` answers 0 or `ERROR_INSUFFICIENT_BUFFER`) | No check at all: no setting and no request |
| winget | The executable is under `...\WinGet\Packages\abooodbah.LeanDoc_<source>\` | `winget upgrade abooodbah.LeanDoc` |
| Scoop | The executable is under `<scoop root>\apps\leandoc\` (`%SCOOP%` or `%USERPROFILE%\scoop`, and `%SCOOP_GLOBAL%` or `%ProgramData%\scoop`) and Scoop's `manifest.json` sits beside it | `scoop update leandoc` |
| Chocolatey | The executable is under `%ChocolateyInstall%\lib\leandoc\` and `leandoc.nupkg` is there | `choco upgrade leandoc -y` |
| Anything else (the ZIP, `install.ps1`) | | The release page button |

Linux (`.deb`, AUR) and macOS (ZIP, Homebrew) always show the button.

## Messages between the host and the reader

| Direction | Message |
| --- | --- |
| Host to reader | `host` gains `updateCheck: {available: true, enabled: bool}`; a Store host leaves it out |
| Host to reader | `update {version, command?}` when the check found a newer release that the user has not dismissed |
| Reader to host | `setUpdateCheck {enabled}`, `openRelease {version}`, `dismissUpdate {version}` |

## Test hooks

Every host accepts two flags, inert unless given:

- `--update-check-url=http://127.0.0.1:PORT/PATH` asks a local address
  instead of GitHub. The Linux host refuses to start with any other address;
  the Windows and macOS hosts ignore it.
- `--update-check-now=SECONDS` reads the clock as this time.

With `--trace-timing`, hosts print `update-check-started` and
`update-check-finished found=<version|none>`.

## How it is tested

No test contacts GitHub.

- `tests/hosts/HostLogicTests.cpp` (every system): version parsing and
  comparison, drafts, pre-releases, bad JSON and error answers, the release
  page, one request a day over three days of hourly launches with the clock
  injected, install sources and their commands, the package identity
  result, and the test hooks.
- `tests/hosts/linux_update_check.py` (Linux CI, the real host and WebKitGTK,
  against a fake server on 127.0.0.1): off by default with no request; on,
  one request after the first page with only the fixed headers and no
  cookie; none the same day; one a day later; a dismissed version stays
  dismissed; the same or an older version, a draft, a pre-release, bad
  JSON, 403, 429, an answer over 1 MiB, a redirect and no server show
  nothing and leave the document shown; a 64 MiB answer is not read past
  the first MiB or so; the release page button opens only the address the
  host built; a smoke test never checks; a launch without a document checks
  after its empty page. CTest runs it as `leandoc-linux-update-check`.
- `tests/hosts/Observe-WindowsNetwork.ps1` (Windows CI): every security
  fixture with the setting off, and LeanDoc.exe has no TCP connection or UDP
  endpoint; then the setting on against a fake server on 127.0.0.1, with the
  clock injected: one request at the first launch, none an hour later, one a
  day later, only the fixed User-Agent and no cookie, and no connection from
  LeanDoc.exe to any other address.
- `tests/reader/run-reader-tests.mjs`: the version line, the setting (off by
  default, posts the choice), no setting and no notice without
  `updateCheck`, the notice and its button (posts a version, never a URL),
  the command instead of the button, dismissing, the three languages, and
  axe on the notice and the setting.

The macOS host shares the logic tests; its request itself has no test on
the CI runner yet and needs a check on a Mac.

## Copying this design

- Keep the decision logic in one header without platform calls, and test it
  on every system.
- Let the native host make the request; keep the page without network
  access.
- Save the time before the request, not after.
- Build the page you open from validated numbers, never from the answer.
- Treat a store install as having no check at all.
