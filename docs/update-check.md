# Update check

LeanDoc can check once a day whether a newer release exists. The check is
off unless the user turns it on, and a Microsoft Store install has no check
at all. This page describes what the check does, what it sends, when, and
how it is tested, so that LeanMark, LeanRows and LeanSlides can copy the
design.

## What the user sees

- Settings shows the version as "LeanDoc X.Y.Z", from the host's build
  version (`LEANDOC_VERSION_STRING` on Windows and macOS, `LEANDOC_VERSION`
  on Linux, both generated from `package.json` by CMake). There is no second
  hand-kept version. The line is there in every install, the Store one
  included.
- Settings has an Updates group with one tick box, "Check for a new version
  once a day", unticked by default, and a note: "LeanDoc asks GitHub
  (api.github.com) for the number of its latest release. GitHub sees your IP
  address. Off unless you turn it on." The group is not there in a Store
  install. The first-run panel ([hosts.md](architecture/hosts.md), "First
  run and the default app") asks the same question once, unticked, unless
  the check is already on; Save with the box ticked turns the check on as
  the setting does.
- When the check finds a newer release, a quiet line under the toolbar says
  "Version X is available." with a button, "Open the release page", and a
  dismiss button. The line takes no focus and is announced once through the
  polite live region. Nothing is downloaded or installed.
- A copy installed by winget, Scoop or Chocolatey shows the command that
  updates it instead of the button, when the host can tell the source for
  certain (see below), with the note "The package manager may not have the
  new version yet.": the notice follows GitHub, and a package manager can
  lag behind it for days or weeks (`docs/VALIDATION_STATUS.md` records
  Chocolatey moderation still pending nine days after a push). Otherwise it
  shows the button.
- Dismissing hides that version for good; a later version shows again.
- Turning the check off hides the notice. A check still in flight when the
  user turns it off shows nothing and keeps nothing, even if the user turns
  it on again before the answer arrives: each host counts the times the
  check was turned off and drops an answer to a request started before the
  last of them.
- Being offline, rate limited, or given an answer that is not a newer
  release shows nothing and never blocks the app.

All strings exist in English, Simplified Chinese, Japanese and Russian
(`assets/fidelity.js`).

## When the request is made

- Only when the setting is on (`UpdateCheck` = 1 under
  `HKCU\Software\LeanDoc` on Windows; `Check=true` in the `[Updates]` group
  of `$XDG_CONFIG_HOME/leandoc/settings.ini` on Linux; `LeanDocUpdateCheck`
  in the app's preferences on macOS, read from the stored preferences only,
  so a launch argument such as `-LeanDocUpdateCheck YES` cannot turn it on).
- After the first page is shown: the first `rendered` message, or the empty
  page of a launch without a document. Turning the setting on later checks
  at once if a check is due.
- At most once a day: the host saves the time a check starts
  (`UpdateCheckLast`, `LastCheck`, `LeanDocUpdateCheckLast`, seconds since
  1970) before it sends the request, and starts another only 24 hours later.
  If the time cannot be saved (the store is read-only, or a Linux store is
  not a key file), there is no request at all, since otherwise every launch
  would make one. A clock set back by more than a day makes a check due
  again, so a wrong date cannot stop the check for good.
- Each process checks at most once: a LeanDoc left open for days does not
  check again until it is started again. That stays within "at most once a
  day".
- Just before a check, the host reads the setting and the time again from
  where they are saved, so a check another LeanDoc process made, or a
  setting it turned off, counts.
- Never in a smoke test (`--smoke-test`), and never in a Store install.
- Never in test mode (below) unless `--update-check-url` points the launch
  at a test server on 127.0.0.1, and never in a smoke test.

The rules are `update::CheckIsDue` and `update::RulesForLaunch` in
`src/core/UpdateCheck.h`, shared by the three hosts.

## Where the values are saved

Two LeanDoc processes can share the settings: on Linux without a session
bus, on Windows with copies at two paths, or for one user in two sessions.
So each change writes only its own value: the setting when the user ticks
or unticks it, the time when a check starts, the version when the user
dismisses it. Saving the other settings (theme, view, recent files) never
writes the update values, so a process cannot write its older copy of them
over a newer choice made in another. On Linux, saving the settings loads
`settings.ini` first and sets only LeanDoc's own keys, so the `[Updates]`
group stays as it was. Before a check, and before a notice is shown, the
values are read again.

The tick box always shows what the next launch will do. After the user
ticks or unticks it, the host reads the stored choice back and sends it to
the page, so a choice that could not be saved (a read-only store, or a
Linux settings file that is not a key file, which reads as off) does not
stay shown. When the values read again before a check find the check off
(turned off in another process, or the store deleted), the page is told
too.

Known gaps, left as they are: there is no lock across processes, so
LeanDoc processes started at the same moment can each make a request (four
processes started together made one request each, in each of four rounds;
single instance on Linux, and on Windows for one path, makes this rarer).
On Windows, WinHTTP's limits are for each step: name resolution,
connecting, sending and the wait for the response each get the time left
when the request is sent, so the request's thread can outlive the 30 s
deadline; no answer read after it is used.

## Test mode

A launch is in test mode when it is a smoke test or has any test hook:
`--smoke-test`, `--trace-timing`, `--exit-after-render`, `--test-script`
(Linux), or any `--update-check-*` flag, alone or with any value, even one
the host cannot read (`--exit-after-render=3s`, or `--smoke-test` with no
file, which Windows and macOS would otherwise ignore):
`update::IsTestHookArgument`. In test mode:

- the update values (the setting, the time of the last check, the
  dismissed version) are never read from or written to the user's own
  settings. They come from and go to the test store named by
  `--update-check-store`, or stay in memory, starting with the check off,
  when no store is given;
- a check runs only when `--update-check-url` names
  `http://127.0.0.1:PORT/PATH`; a smoke test never checks.

On Linux the test store may not be the user's own `settings.ini`, whether
named by its path, a symbolic link or a hard link (the host refuses to
start), and a store file that exists but is not a key file is never written
over, so no check is made with it.

So a test harness never reaches GitHub and never changes a user's saved
check time or dismissed version, even on the machine of a user who turned
the check on. `update::RulesForLaunch(smokeTest, testHook, testAddress,
testStore)` decides both, and `tests/hosts/HostLogicTests.cpp` tests it.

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
`Connection`, `Accept-Encoding`). On macOS the request also carries a fixed
`Accept-Language: en`, because NSURLSession would otherwise add the user's
preferred languages. Nothing about the user or the documents is sent; GitHub
sees the IP address the request comes from, as any server does.

The reader page makes no request: it only shows what the host found and posts
the user's choices. Its Content Security Policy is unchanged
(`connect-src 'self'`).

## How each host makes the request

| Host | HTTP stack | Loaded |
| --- | --- | --- |
| Windows | WinHTTP, on a worker thread | `winhttp.dll` is delay-loaded (`/DELAYLOAD:winhttp.dll`): a launch that does not check never loads it, which `Observe-WindowsNetwork.ps1` checks. Before its first WinHTTP call the worker loads it with `LoadLibraryExW(L"winhttp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)`, so a `winhttp.dll` beside `LeanDoc.exe` is never used, and a failure is no answer instead of the delay-load helper's exception ending the app; `tests/Test-LeanDoc.ps1` checks the order |
| Linux | libsoup 3, in a `GTask` worker thread | WebKitGTK already links and loads libsoup 3 in every launch (it was a dependency of `leandoc` before the check existed), so the check adds no library; its `SoupSession` is created only when a check runs |
| macOS | `NSURLSession` (Foundation, always loaded) with an ephemeral configuration, off the main thread | The session is created only when a check runs |

All three:

- send only the fixed `User-Agent` and `Accept` headers, plus the transport
  headers their stack adds;
- keep no cookie jar and send no cookie (`WINHTTP_DISABLE_COOKIES`; a
  `SoupSession` without a cookie jar; no cookie storage and
  `HTTPShouldHandleCookies = NO`), and use no cache;
- follow no redirect (`WINHTTP_DISABLE_REDIRECTS`;
  `SOUP_MESSAGE_NO_REDIRECT`; the session delegate answers a redirect with
  `nil`), so a check is one request and never a second;
- use no answer after a 30 s deadline (`update::kTimeoutSeconds`), not only
  after 30 seconds without data: Linux cancels the request from a 30 s timer
  on the main loop; macOS sets `timeoutIntervalForResource`; Windows gives
  name resolution, connecting, sending and the wait for the response
  (`WINHTTP_OPTION_RECEIVE_RESPONSE_TIMEOUT`) each the time left when the
  request is sent, checks the clock while it reads, and drops an answer
  read after the deadline (its thread can run on past it);
- read only a 200 answer, and stop reading once it passes 1 MiB
  (`update::kMaximumResponseBytes`), dropping it; `update::NewerRelease`
  drops an answer over the limit too.

Windows also never offers the user's Windows credentials
(`WINHTTP_OPTION_AUTOLOGON_POLICY` set to
`WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH`), and uses the system's proxy
settings; where a PAC or WPAD proxy setup is in use, Windows may fetch the
proxy script for that request. The answer passes from the request's thread
to the window through a mutex-guarded mailbox; the window message only says
that it is ready, so a message posted by another process carries nothing
the window would read.

## Reading the answer

`update::NewerRelease` parses the JSON (`src/core/HostJson.h`) and returns a
version only when:

- the answer is a JSON object with `"draft": false` and `"prerelease": false`
  (GitHub's latest release excludes both already; the check does not rely on
  it);
- `tag_name` is a version of exactly three whole numbers, with or without a
  leading `v` (`v0.10.2`); a pre-release tag such as `v0.10.0-rc.1` is not
  one;
- that version is newer than the running one, compared as numbers part by
  part: 0.10.0 is newer than 0.9.0.

Any other answer, an error status, or no answer shows nothing.

The release page is built from the parsed numbers:
`https://github.com/abooodbah/leandoc/releases/tag/v<major>.<minor>.<patch>`.
No URL from the answer is ever opened. The reader page names only the
version (`openRelease {version}`), and the host opens the page only for the
version it found itself.

## Install sources

Only the Windows host tells install sources apart (`update::ClassifyWindowsInstall`).
At start-up it asks only for the package identity; the folders below are
looked at only when a notice is about to be shown, so a launch never probes
a package manager's folder (which may be on a network share) otherwise.

| Source | How it is told | Shown |
| --- | --- | --- |
| Microsoft Store (MSIX) | The process has a package identity (`GetCurrentPackageFullName` answers 0 or `ERROR_INSUFFICIENT_BUFFER`) | No check at all: no setting, no request, and no update values saved; the version line stays |
| winget | The executable is under `%LOCALAPPDATA%\Microsoft\WinGet\Packages\abooodbah.LeanDoc_<source>\` (per user) or `%ProgramFiles%\WinGet\Packages\abooodbah.LeanDoc_<source>\` (machine wide), and nowhere else | `winget upgrade abooodbah.LeanDoc` |
| Scoop | The executable is under `<root>\apps\leandoc\` for `%SCOOP%` (or `%USERPROFILE%\scoop`), and Scoop's `manifest.json` sits beside it | `scoop update leandoc` |
| Scoop, global | The same under `%SCOOP_GLOBAL%` (or `%ProgramData%\scoop`) | `scoop update leandoc --global` (Scoop's `-g, --global`, from an administrator prompt) |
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

Every host accepts three flags, inert unless given; each puts the launch in
test mode:

- `--update-check-url=http://127.0.0.1:PORT/PATH` asks a local address
  instead of GitHub. The Linux host refuses to start with any other address;
  the Windows and macOS hosts ignore it.
- `--update-check-now=SECONDS` reads the clock as this time.
- `--update-check-store=VALUE` keeps the update values in a test store:
  on Windows the key `HKCU\Software\LeanDoc-tests\VALUE`, and on macOS the
  defaults suite `VALUE`, where VALUE is 1 to 64 characters from
  `A-Z a-z 0-9 . _ -` (on macOS never the app's own bundle identifier); on
  Linux an absolute path to a key file with an `[Updates]` group (`Check`,
  `LastCheck`, `Dismissed`). The values have the same names as in the
  user's settings. The Linux host refuses to start with another value; the
  Windows and macOS hosts ignore it, and the launch keeps the values in
  memory.

With `--trace-timing`, hosts print `update-check-started` and
`update-check-finished found=<version|none>`.

## How it is tested

No test contacts GitHub.

- `tests/hosts/HostLogicTests.cpp` (every system): version parsing and
  comparison, drafts, pre-releases, bad JSON and error answers, the release
  page, one request a day over three days of hourly launches with the clock
  injected, test mode (`RulesForLaunch`), the test store values, when a
  notice shows (`ShowsNotice`), which arguments are test hooks
  (`IsTestHookArgument`), install sources (winget only under its two roots,
  global Scoop apart) and their commands, the package identity result, and
  the test hooks.
- `tests/hosts/linux_update_check.py` (Linux CI, the real host and WebKitGTK,
  against a fake server on 127.0.0.1, every launch with a test store): off
  by default with no request; on, one request after the first page with
  only the fixed headers and no cookie; the time saved in the test store
  before the request; none the same day; one a day later; a dismissed
  version stays dismissed; the same or an older version, a draft, a
  pre-release, bad JSON, 403, 429, an answer over 1 MiB, a redirect and no
  server show nothing and leave the document shown; a 64 MiB answer is not
  read past the first MiB or so; a check turned off while its answer is on
  the way shows nothing, turning it on again brings nothing back, and the
  host then opens no release page for that version; turning the check off
  after a notice forgets the version found too; turning it off and on
  again while the answer is on its way still drops it; a drip-fed answer is
  given up 30 s after the check started; a choice made here is written
  alone, so another process's newer time and dismissed version stay, and
  the time is read again before a check; a store that is not a key file is
  not written over and gives no check, a read-only store gives no check
  (skipped when the test runs as root, which ignores file modes), and the
  user's `settings.ini` is refused as a store; a running LeanDoc without
  test hooks, which saves its recent files when a second launch hands it a
  document, keeps a choice another process made; a launch with test hooks
  but no test address does not check, and without a
  store starts with the check off whatever the user's settings say; the
  release page button opens only the address the host built; a smoke test
  never checks; a launch without a document checks after its empty page;
  and at the end the user's own `[Updates]` values in `settings.ini` are
  exactly as they were, beside the other settings the launches saved.
  CTest runs it as `leandoc-linux-update-check`.
- `tests/hosts/Observe-WindowsNetwork.ps1` (Windows CI): every security
  fixture with an empty test store, so the check is off, and the fake
  server's address, which must receive nothing; LeanDoc.exe has no TCP
  connection or UDP endpoint; then a test store with the check on, against
  the fake server, with the clock injected: one request at the first
  launch, none an hour later, one a day later, each with exactly the
  headers `Host`, `User-Agent: LeanDoc-update-check`,
  `Accept: application/vnd.github+json` and `Connection`, no connection
  from LeanDoc.exe to any other address, `winhttp.dll` loaded only in the
  two launches that checked, and the time saved in the test store. The
  user's own update values under `HKCU\Software\LeanDoc` must be exactly
  as before the run. Every other Windows test launch, through
  `Start-LeanDocProcess` in `tests/TestSupport.psm1` or the perf script,
  carries a test store too, so none reads the user's values.
- `tests/reader/run-reader-tests.mjs`: the version line, the setting (off by
  default, posts the choice), no setting and no notice without
  `updateCheck` while the version line stays, the notice and its button
  (posts a version, never a URL), the command instead of the button,
  dismissing, the package manager note, turning the check off hides the
  notice and ignores a late answer, the three languages, and axe on the
  notice and the setting.

Static guard checks hold the first-page guard and the request's own guards
in place on each host: `tests/hosts/Test-LinuxSource.mjs`,
`tests/Test-LeanDoc.ps1` (Windows) and `macos/tests/test_static.py`. On
Linux the guard is also run: a box ticked before the first page of a slow
document checks only after that page.

The macOS host shares the logic tests and compiles in CI; its request
itself (including its fixed `Accept-Language`), its preferences reads and
writes, and the notice have no test on the CI runner yet and need a check
on a Mac, for example the Linux test's loopback cases.

## Copying this design

- Keep the decision logic in one header without platform calls, and test it
  on every system.
- Let the native host make the request; keep the page without network
  access.
- Save the time before the request, not after, and make no request when it
  could not be saved.
- Write each update value alone when it changes, never with the other
  settings, and read them again before a check.
- Treat a smoke test and every test hook as test mode: keep the update
  values out of the user's settings (a test store or memory), and check
  only against a local test server.
- Drop an answer that arrives after the user turned the check off, even if
  it is on again (count the times it was turned off).
- Give the whole request one deadline, not only each pause.
- Build the page you open from validated numbers, never from the answer.
- Treat a store install as having no check at all.
