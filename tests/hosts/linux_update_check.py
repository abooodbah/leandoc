"""The update check on the real Linux host, against a local fake server.

Never contacts GitHub: every launch passes --update-check-url with an
address on 127.0.0.1 and --update-check-now with an injected clock. Checks
(docs/update-check.md):

- off by default: no request, and the setting shows unticked;
- on: exactly one request a day, after the first page is shown, with only
  a fixed User-Agent and Accept header and no cookie;
- a newer release shows the notice; the same or an older one, a draft, a
  pre-release, bad JSON, a rate limit (403, 429), an answer over 1 MiB,
  and no server at all show nothing, and the window keeps working;
- the release page button opens nothing the answer names (the host builds
  the address), and a dismissed version stays dismissed;
- a launch with test hooks keeps the update values in the test store given
  by --update-check-store (or in memory), never in the user's settings,
  and checks only a test address on 127.0.0.1;
- turning the check off while its request is in flight drops the answer,
  and turning it off forgets a version found (its release page no longer
  opens);
- a choice is written alone, never with older copies of the other values,
  the time is read again before a check, a check whose time cannot be saved
  is not made, and the user's settings.ini is refused as a test store;
- the 30 s limit covers the whole request, and turning the check off and on
  again while it is in flight still drops its answer;
- the check starts after the first page, a redirect is not followed, the
  time is saved before the request, a smoke test never checks, and the
  host stops reading a 64 MiB answer soon after its first MiB.

Run under a display and a D-Bus session bus:
  bash tests/usage/run-linux.sh python3 tests/hosts/linux_update_check.py BUILD_DIR
(CTest runs it as leandoc-linux-update-check.)
"""

from __future__ import annotations

import http.server
import json
import os
import socket
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "usage"))
from leandoc_driver import RUN_TAG, Build, Session, wait_for_no_leftovers  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
SMOKE = ROOT / "tests" / "hosts" / "fixtures" / "smoke.docx"
# A document whose first page takes long enough to tick the box before it.
SLOW = ROOT / "tests" / "fixtures" / "features" / "long-300-pages.docx"
DAY = 24 * 60 * 60
START = 1764547200  # 2025-12-01 00:00 UTC
failures: list[str] = []


def check(condition: bool, message: str) -> None:
    print(("PASS " if condition else "FAIL ") + message, flush=True)
    if not condition:
        failures.append(message)


class FakeGitHub:
    """Answers GET /latest with whatever the test sets, and records each request."""

    def __init__(self):
        self.status = 200
        self.body = b"{}"
        self.redirect = ""
        self.stream_bytes = 0
        self.delay = 0.0
        self.drip = False
        self.sent = 0
        self.aborted = False
        self.requests: list[dict] = []
        server = self

        class Handler(http.server.BaseHTTPRequestHandler):
            def do_GET(self):  # noqa: N802
                server.requests.append({"path": self.path, "headers": {k.lower(): v for k, v in self.headers.items()}})
                if server.delay:
                    time.sleep(server.delay)
                if server.redirect and self.path == "/latest":
                    self.send_response(302)
                    self.send_header("Location", server.redirect)
                    self.send_header("Content-Length", "0")
                    self.end_headers()
                    return
                if server.stream_bytes:
                    self.stream(server.stream_bytes)
                    return
                if server.drip:
                    self.drip_slowly()
                    return
                self.send_response(server.status)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(server.body)))
                self.send_header("Set-Cookie", "tracker=1; Path=/")
                self.end_headers()
                self.wfile.write(server.body)

            def stream(self, size):
                """Sends `size` bytes, counting how many the client took."""
                self.send_response(200)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(size))
                self.end_headers()
                chunk = b" " * 65536
                server.sent = 0
                server.aborted = False
                try:
                    while server.sent < size:
                        self.wfile.write(chunk)
                        server.sent += len(chunk)
                    self.wfile.flush()
                except OSError:
                    server.aborted = True

            def drip_slowly(self):
                """A body of 1000 bytes, one byte every 2 s, for as long as the client reads."""
                self.send_response(200)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", "1000")
                self.end_headers()
                try:
                    for _ in range(1000):
                        self.wfile.write(b" ")
                        self.wfile.flush()
                        time.sleep(2)
                except OSError:
                    pass

            def log_message(self, *args):
                pass

        self.httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        self.port = self.httpd.server_address[1]
        threading.Thread(target=self.httpd.serve_forever, daemon=True).start()

    def release(self, tag: str, draft=False, prerelease=False):
        self.status = 200
        self.redirect = ""
        self.stream_bytes = 0
        self.delay = 0.0
        self.drip = False
        self.body = json.dumps({
            "tag_name": tag, "draft": draft, "prerelease": prerelease,
            "html_url": "https://evil.invalid/release", "body": "Notes",
            "assets": [{"name": "LeanDoc.zip", "browser_download_url": "https://evil.invalid/a.zip"}]
        }).encode()

    def close(self):
        self.httpd.shutdown()


def oversized(server, tag: str) -> None:
    """A valid newer release whose answer passes the 1 MiB the host reads."""
    server.status = 200
    server.body = json.dumps({"tag_name": tag, "draft": False, "prerelease": False,
                              "body": "x" * (1024 * 1024)}).encode()


def current_version() -> str:
    return json.loads((ROOT / "package.json").read_text(encoding="utf-8"))["version"]


def bump(version: str, minor: int) -> str:
    major, middle, _patch = (int(part) for part in version.split("."))
    return f"{major}.{middle + minor}.0"


# The test store: every launch keeps its update values here, never in the
# user's settings.ini (core/UpdateCheck.h, test mode).
STORE = Path("/nonexistent")


def launch(build, config, server_port, now, documents=(SMOKE,), env=None, store=None):
    return Session(build, documents, config_dir=config, env=env,
                   extra_args=[f"--update-check-url=http://127.0.0.1:{server_port}/latest",
                               f"--update-check-now={now}",
                               f"--update-check-store={store or STORE}"])


def fake_browser(root: Path, config: Path) -> tuple[dict, Path]:
    """An XDG data folder whose https handler records each address it is given."""
    share = root / "share"
    apps = share / "applications"
    apps.mkdir(parents=True)
    for name in ("mime", "glib-2.0"):
        if os.path.isdir(f"/usr/share/{name}"):
            os.symlink(f"/usr/share/{name}", share / name)
    log = root / "opened.txt"
    recorder = root / "record.sh"
    recorder.write_text(f'#!/bin/sh\nprintf "%s\\n" "$*" >> "{log}"\n')
    recorder.chmod(0o755)
    (apps / "browser.desktop").write_text(
        "[Desktop Entry]\nType=Application\nName=browser\n"
        f"Exec={recorder} %u\nMimeType=x-scheme-handler/https;x-scheme-handler/http;\n")
    config.mkdir(parents=True, exist_ok=True)
    (config / "mimeapps.list").write_text(
        "[Default Applications]\nx-scheme-handler/https=browser.desktop\nx-scheme-handler/http=browser.desktop\n")
    return {"XDG_DATA_DIRS": str(share), "XDG_DATA_HOME": str(root / "home")}, log


def opened_lines(log: Path, wait: float = 10.0) -> list[str]:
    deadline = time.monotonic() + wait
    while not log.exists() and time.monotonic() < deadline:
        time.sleep(0.1)
    time.sleep(1.0)
    return log.read_text().splitlines() if log.exists() else []


def refused_launch(build, env, flag):
    """The exit code of a launch that must refuse its flag, or None if it ran on."""
    try:
        return subprocess.run([str(build.binary), flag, str(SMOKE)], env=env, capture_output=True,
                              timeout=30).returncode
    except subprocess.TimeoutExpired:
        return None


def settled(app, seconds=1.5):
    """Lets a check that started finish before the window is read."""
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        started = len(app.timings.get("update-check-started", []))
        finished = len(app.timings.get("update-check-finished", []))
        if started == finished:
            break
        time.sleep(0.05)
    time.sleep(seconds)


def notice(app):
    return app.js("""
      const bar = document.getElementById('updateBar');
      return { shown: !bar.hidden, text: document.getElementById('updateText').textContent,
               command: document.getElementById('updateCommand').hidden ? '' : document.getElementById('updateCommandText').textContent,
               setting: document.getElementById('settingsUpdateCheck').checked,
               settingShown: !document.getElementById('settingsUpdates').hidden,
               state: document.documentElement.dataset.renderState };
    """)


def settings_text(config: Path) -> str:
    path = config / "leandoc" / "settings.ini"
    return path.read_text(encoding="utf-8") if path.exists() else ""


def store_text(store: Path | None = None) -> str:
    path = store or STORE
    return path.read_text(encoding="utf-8") if path.exists() else ""


# The user's own settings, which no test launch may change.
USER_SETTINGS = "[Reader]\nTheme=dusk\n\n[Updates]\nCheck=false\nLastCheck=123\nDismissed=0.0.1\n"


def main() -> int:
    global STORE
    build = Build.find(sys.argv[1] if len(sys.argv) > 1 else None)
    server = FakeGitHub()
    version = current_version()
    newer = bump(version, 1)
    try:
        with tempfile.TemporaryDirectory(prefix="leandoc-update-") as folder:
            config = Path(folder) / "config"
            STORE = Path(folder) / "store" / "updates.ini"
            (config / "leandoc").mkdir(parents=True)
            (config / "leandoc" / "settings.ini").write_text(USER_SETTINGS, encoding="utf-8")

            # 1. Off by default: no request at all.
            server.release("v" + newer)
            with launch(build, config, server.port, START) as app:
                app.wait_render()
                settled(app)
                state = notice(app)
                check(state["settingShown"] and not state["setting"], "the setting is shown and off by default")
                check(not state["shown"], "no notice while the check is off")
                app.quit()
            check(len(server.requests) == 0, f"no request while the check is off ({len(server.requests)})")

            # 2. Turned on: one request, after the first page, and the notice.
            with launch(build, config, server.port, START) as app:
                app.wait_render()
                check(len(server.requests) == 0, "nothing before the user turns the check on")
                app.js("const box = document.getElementById('settingsUpdateCheck'); box.checked = true;"
                       " box.dispatchEvent(new Event('change')); return true;")
                app.wait("!document.getElementById('updateBar').hidden", timeout_ms=15000)
                state = notice(app)
                check(state["shown"] and newer in state["text"], f"a newer release shows its notice ({state['text']})")
                check(state["command"] == "", "a .deb install shows the button, not a command")
                app.quit()
            check(len(server.requests) == 1, f"turning the check on makes one request ({len(server.requests)})")
            if server.requests:
                headers = server.requests[0]["headers"]
                check(server.requests[0]["path"] == "/latest", "the request asks for the latest release")
                check(headers.get("user-agent") == "LeanDoc-update-check", f"a fixed User-Agent ({headers.get('user-agent')})")
                check("cookie" not in headers, "no cookie is sent")
                check(set(headers) <= {"host", "user-agent", "accept", "accept-encoding", "connection"},
                      f"no other header ({sorted(headers)})")
            text = store_text()
            check("Check=true" in text and f"LastCheck={START}" in text, "the choice and the time are saved in the test store")

            # 3. Same day, later: no request, even with the setting on.
            with launch(build, config, server.port, START + DAY - 60) as app:
                app.wait_render()
                settled(app)
                app.quit()
            check(len(server.requests) == 1, f"a launch the same day makes no request ({len(server.requests)})")

            # 3b. A launch with test hooks (this harness's --trace-timing and
            # --test-script) but no test address never checks, even with the
            # setting on and a check due, so a harness cannot reach GitHub.
            # Any proxy is pointed at a closed port in case it tried.
            hooks = Path(folder) / "hooks"
            hooks_store = Path(folder) / "hooks-store.ini"
            hooks_store.write_text("[Updates]\nCheck=true\nLastCheck=0\n", encoding="utf-8")
            nowhere = "http://127.0.0.1:9"
            blocked = {name: nowhere for name in ("http_proxy", "https_proxy", "HTTP_PROXY", "HTTPS_PROXY",
                                                  "all_proxy", "ALL_PROXY")}
            blocked.update(no_proxy="", NO_PROXY="")
            with Session(build, (SMOKE,), config_dir=hooks, settings="[Updates]\nCheck=true\n", env=blocked,
                         extra_args=[f"--update-check-now={START}", f"--update-check-store={hooks_store}"]) as app:
                app.wait_render()
                state = notice(app)
                check(state["setting"], "a test store's setting is what the page shows")
                time.sleep(2)
                check("update-check-started" not in app.timings,
                      "a launch with test hooks and no test address does not check")
                app.quit()
            check(f"LastCheck={START}" not in store_text(hooks_store) + settings_text(hooks),
                  "and saves no check time")
            with Session(build, (SMOKE,), config_dir=hooks, env=blocked) as app:
                app.wait_render()
                check(not notice(app)["setting"],
                      "a test launch never reads the user's settings: without a store the check is off")
                time.sleep(2)
                check("update-check-started" not in app.timings, "and does not check")
                app.quit()

            # 4. A day later: one more request. Dismissing hides that version for good.
            with launch(build, config, server.port, START + DAY) as app:
                app.wait_render()
                app.wait("!document.getElementById('updateBar').hidden", timeout_ms=15000)
                started = app.timings.get("update-check-started", [])
                rendered = app.timings.get("rendered", [])
                check(len(started) == 1 and bool(rendered) and started[0][0] >= rendered[0][0],
                      "the check starts after the first page is shown")
                app.js("document.getElementById('updateDismiss').click(); return true;")
                app.wait("document.getElementById('updateBar').hidden")
                app.quit()
            check(len(server.requests) == 2, f"a day later makes one more request ({len(server.requests)})")
            check(f"Dismissed={newer}" in store_text(), "the dismissed version is saved")
            with launch(build, config, server.port, START + 2 * DAY) as app:
                app.wait_render()
                settled(app)
                check(not notice(app)["shown"], "a dismissed version is not shown again")
                app.quit()
            check(len(server.requests) == 3, "the next day checks again")

            # 3c. Ticked before the first page: the check still waits for it.
            early = Path(folder) / "early-store.ini"
            early.write_text("[Updates]\nCheck=false\n", encoding="utf-8")
            with launch(build, config, server.port, START + 3 * DAY // 2, documents=(SLOW,), store=early) as app:
                app.js("const box = document.getElementById('settingsUpdateCheck'); box.checked = true;"
                       " box.dispatchEvent(new Event('change')); return true;")
                ticked_first = "rendered" not in app.timings
                app.wait_render()
                started = app.wait_timing("update-check-started", timeout=15)
                rendered = app.timings["rendered"][0]
                app.quit()
            check(ticked_first, "the box was ticked before the first page")
            check(started[0] >= rendered[0],
                  f"a box ticked before the first page still checks after it ({started[0]} ms, page {rendered[0]} ms)")

            # 3d. Turned off in another process before the first page: no
            # check, and the box shows what is saved.
            server.release("v" + newer)
            elsewhere = Path(folder) / "elsewhere-store.ini"
            elsewhere.write_text("[Updates]\nCheck=true\nLastCheck=0\n", encoding="utf-8")
            before = len(server.requests)
            with launch(build, config, server.port, START + 3 * DAY // 2, documents=(SLOW,), store=elsewhere) as app:
                elsewhere.write_text("[Updates]\nCheck=false\nLastCheck=0\n", encoding="utf-8")
                changed_first = "rendered" not in app.timings
                app.wait_render()
                settled(app)
                ticked = app.js("return document.getElementById('settingsUpdateCheck').checked;")
                app.quit()
            check(changed_first, "the other process turned the check off before the first page")
            check(len(server.requests) == before, "the check read again before deciding makes no request")
            check(not ticked, "and the box shows the check off, as saved")

            # 3e. Turned off in another process while the answer is on its
            # way: no notice, and the box is told.
            server.release("v" + newer)
            server.delay = 3.0
            meanwhile = Path(folder) / "meanwhile-store.ini"
            meanwhile.write_text("[Updates]\nCheck=true\nLastCheck=0\n", encoding="utf-8")
            with launch(build, config, server.port, START + 3 * DAY // 2, store=meanwhile) as app:
                app.wait_render()
                app.wait_timing("update-check-started", timeout=15)
                text = meanwhile.read_text(encoding="utf-8").replace("Check=true", "Check=false")
                meanwhile.write_text(text, encoding="utf-8")
                app.wait_timing("update-check-finished", timeout=15)
                time.sleep(1.5)
                state = notice(app)
                app.quit()
            server.delay = 0.0
            check(not state["shown"], "a check turned off in another process while in flight shows nothing")
            check(not state["setting"], "and the box is told the check is off")

            # 5. Answers that show nothing, each on a new day.
            cases = [
                ("the same version", lambda: server.release("v" + version)),
                ("an older version", lambda: server.release("v0.0.1")),
                ("a draft", lambda: server.release("v" + bump(version, 2), draft=True)),
                ("a pre-release", lambda: server.release("v" + bump(version, 2), prerelease=True)),
                ("a pre-release tag", lambda: server.release("v" + bump(version, 2) + "-rc.1")),
                ("bad JSON", lambda: setattr(server, "body", b"{not json")),
                ("a rate limit (403)", lambda: (setattr(server, "status", 403), setattr(server, "body", b'{"message":"API rate limit exceeded"}'))),
                ("a rate limit (429)", lambda: (setattr(server, "status", 429), setattr(server, "body", b""))),
                ("a newer release in an answer over 1 MiB", lambda: oversized(server, "v" + bump(version, 2))),
                ("a redirect to a newer release", lambda: (server.release("v" + bump(version, 2)),
                                                          setattr(server, "redirect", f"http://127.0.0.1:{server.port}/moved"))),
            ]
            for index, (name, prepare) in enumerate(cases):
                prepare()
                before = len(server.requests)
                with launch(build, config, server.port, START + (3 + index) * DAY) as app:
                    app.wait_render()
                    settled(app)
                    state = notice(app)
                    check(len(server.requests) == before + 1, f"{name}: one request")
                    check(not state["shown"] and state["state"] == "ready", f"{name}: nothing shown, the document stays")
                    app.quit()

            # 5b. A 64 MiB answer: the host stops reading once it passes 1 MiB.
            server.release("v" + bump(version, 2))
            server.stream_bytes = 64 * 1024 * 1024
            with launch(build, config, server.port, START + 15 * DAY) as app:
                app.wait_render()
                settled(app)
                state = notice(app)
                app.quit()
            server.stream_bytes = 0
            check(not state["shown"] and state["state"] == "ready", "a 64 MiB answer: nothing shown, the document stays")
            check(server.aborted and server.sent < 32 * 1024 * 1024,
                  f"the host stops reading a 64 MiB answer ({server.sent} bytes sent)")

            # 6. No server at all (offline): nothing shown, the window works.
            with socket.socket() as probe:
                probe.bind(("127.0.0.1", 0))
                closed_port = probe.getsockname()[1]
            with launch(build, config, closed_port, START + 20 * DAY) as app:
                app.wait_render()
                settled(app)
                state = notice(app)
                check(not state["shown"] and state["state"] == "ready", "offline: nothing shown, the document stays")
                app.quit()
            check(f"LastCheck={START + 20 * DAY}" in store_text(),
                  "the time is saved before the request, so a failed check counts too")

            # 6b. Turned off while its request is in flight: the late answer
            # shows nothing and is not kept.
            server.release("v" + bump(version, 2))
            server.delay = 3.0
            before = len(server.requests)
            late_env, late_opened = fake_browser(Path(folder) / "desktop-late", config)
            with launch(build, config, server.port, START + 22 * DAY, env=late_env) as app:
                app.wait_render()
                app.wait_timing("update-check-started", timeout=15)
                app.js("const box = document.getElementById('settingsUpdateCheck'); box.checked = false;"
                       " box.dispatchEvent(new Event('change')); return true;")
                app.wait_timing("update-check-finished", timeout=15)
                time.sleep(1.5)
                check(not notice(app)["shown"], "a check turned off in flight shows nothing")
                app.js("const box = document.getElementById('settingsUpdateCheck'); box.checked = true;"
                       " box.dispatchEvent(new Event('change')); return true;")
                time.sleep(1.5)
                check(not notice(app)["shown"], "turning it on again does not show the dropped answer")
                app.js("webkit.messageHandlers.leandoc.postMessage("
                       f"JSON.stringify({{type: 'openRelease', version: '{bump(version, 2)}'}})); return true;")
                check(opened_lines(late_opened, wait=2.0) == [],
                      "and keeps nothing: the dropped version's release page does not open")
                app.quit()
            server.delay = 0.0
            check(len(server.requests) == before + 1, "and makes no second request in that launch")

            # 6c. Off and on again while the request is in flight: the answer
            # belongs to a check the user cancelled, so it still shows nothing.
            server.release("v" + bump(version, 2))
            server.delay = 4.0
            with launch(build, config, server.port, START + 24 * DAY, env=late_env) as app:
                app.wait_render()
                app.wait_timing("update-check-started", timeout=15)
                for enabled in ("false", "true"):
                    app.js("const box = document.getElementById('settingsUpdateCheck');"
                           f" box.checked = {enabled}; box.dispatchEvent(new Event('change')); return true;")
                app.wait_timing("update-check-finished", timeout=15)
                time.sleep(1.5)
                check(not notice(app)["shown"], "off and on again while in flight: the old answer shows nothing")
                app.quit()
            server.delay = 0.0

            # 6d. Another process changes the values while this one runs: a
            # choice is written alone, never with this process's older copies,
            # and the time is read again just before a check.
            server.release("v" + bump(version, 2))
            shared = Path(folder) / "shared-store.ini"
            shared.write_text("[Updates]\nCheck=false\nLastCheck=0\nDismissed=\n", encoding="utf-8")
            before = len(server.requests)
            with launch(build, config, server.port, START + 26 * DAY, store=shared) as app:
                app.wait_render()
                time.sleep(1)
                # The other process checked a moment ago and dismissed a version.
                shared.write_text(f"[Updates]\nCheck=false\nLastCheck={START + 26 * DAY - 60}\nDismissed=0.0.7\n",
                                  encoding="utf-8")
                app.js("const box = document.getElementById('settingsUpdateCheck'); box.checked = true;"
                       " box.dispatchEvent(new Event('change')); return true;")
                time.sleep(2)
                app.quit()
            text = store_text(shared)
            check(len(server.requests) == before, "the time is read again before a check: none, as the other process just checked")
            check("Check=true" in text, "the choice made here is saved")
            check(f"LastCheck={START + 26 * DAY - 60}" in text and "Dismissed=0.0.7" in text,
                  f"and the other process's newer values stay ({text.strip()!r})")

            # 6e. A drip-fed answer: the 30 s limit is for the whole request,
            # not for each pause.
            server.release("v" + bump(version, 2))
            server.drip = True
            with launch(build, config, server.port, START + 28 * DAY) as app:
                app.wait_render()
                started = app.wait_timing("update-check-started", timeout=15)
                finished = app.wait_timing("update-check-finished", timeout=60)
                state = notice(app)
                app.quit()
            server.drip = False
            seconds = (finished[0] - started[0]) / 1000
            check(seconds <= 36, f"a drip-fed answer is given up after 30 s in all ({seconds:.0f} s)")
            check(not state["shown"], "and shows nothing")

            # 7. The release page: only for the version found, built by the host.
            server.release("v" + bump(version, 3))
            browser_env, opened = fake_browser(Path(folder) / "desktop", config)
            with launch(build, config, server.port, START + 30 * DAY, documents=(), env=browser_env) as app:
                app.wait("!document.getElementById('updateBar').hidden", timeout_ms=15000)
                check(True, "a launch without a document checks after its empty page")
                app.js("webkit.messageHandlers.leandoc.postMessage("
                       "JSON.stringify({type: 'openRelease', version: '9.9.9'})); return true;")
                app.js("document.getElementById('updateOpen').click(); return true;")
                lines = opened_lines(opened)
                # Turning the check off forgets the version found: turned on
                # again, its release page no longer opens.
                for enabled in ("false", "true"):
                    app.js("const box = document.getElementById('settingsUpdateCheck');"
                           f" box.checked = {enabled}; box.dispatchEvent(new Event('change')); return true;")
                app.js("webkit.messageHandlers.leandoc.postMessage("
                       f"JSON.stringify({{type: 'openRelease', version: '{bump(version, 3)}'}})); return true;")
                after_off = opened_lines(opened, wait=2.0)
                app.quit()
            page = f"https://github.com/abooodbah/leandoc/releases/tag/v{bump(version, 3)}"
            check(lines == [page], f"only the release page the host built opens ({lines})")
            check(after_off == [page], f"turning the check off forgets the version found ({after_off})")

            # 8. A smoke test never checks, even with the setting on and a check due.
            before = len(server.requests)
            env = dict(os.environ, XDG_CONFIG_HOME=str(config), LEANDOC_ASSETS_DIR=str(build.assets),
                       LEANDOC_TEST_TAG=RUN_TAG, WEBKIT_DISABLE_COMPOSITING_MODE="1", GTK_A11Y="none")
            check("Check=true" in store_text(), "the test store has the check on for the smoke test")
            smoke = subprocess.run([str(build.binary), f"--update-check-url=http://127.0.0.1:{server.port}/latest",
                                    f"--update-check-now={START + 40 * DAY}", f"--update-check-store={STORE}",
                                    "--smoke-test", str(SMOKE)],
                                   env=env, capture_output=True, timeout=60)
            time.sleep(1)
            check(smoke.returncode == 0, f"the smoke test passes ({smoke.returncode})")
            check(len(server.requests) == before, f"a smoke test makes no request ({len(server.requests) - before})")
            check(all("cookie" not in request["headers"] for request in server.requests),
                  f"no request carries a cookie ({len(server.requests)} requests)")

            # 8b. A test store must not be the user's own settings file, and a
            # file that is not a key file is never written over.
            user_file = config / "leandoc" / "settings.ini"
            before_user = user_file.read_bytes()
            code = refused_launch(build, env, f"--update-check-store={user_file}")
            check(code == 2 and user_file.read_bytes() == before_user,
                  f"the user's settings.ini is refused as a test store ({code})")
            linked = Path(folder) / "hard-link.ini"
            os.link(user_file, linked)
            code = refused_launch(build, env, f"--update-check-store={linked}")
            check(code == 2 and user_file.read_bytes() == before_user, f"a hard link to it is refused too ({code})")
            garbage = Path(folder) / "not-a-key-file.ini"
            # (A NUL first would end the line for GKeyFile, which would then
            # read an empty key file; this line is no group, key or comment.)
            garbage.write_bytes(b"this is not a key file\n\x00\x01\n")
            before = len(server.requests)
            with launch(build, config, server.port, START + 50 * DAY, store=garbage) as app:
                app.wait_render()
                app.js("const box = document.getElementById('settingsUpdateCheck'); box.checked = true;"
                       " box.dispatchEvent(new Event('change')); return true;")
                time.sleep(2)
                garbage_ticked = app.js("return document.getElementById('settingsUpdateCheck').checked;")
                app.quit()
            check(not garbage_ticked, "a choice that could not be saved does not stay shown: the box is off, as the next launch will be")
            check(garbage.read_bytes() == b"this is not a key file\n\x00\x01\n",
                  "a store file that is not a key file is not written over")
            check(len(server.requests) == before, "and, as the time could not be saved, no check is made")

            # 8c. A store that can be read but not written: the time would not
            # stick, so no check. GLib writes through a temporary file named
            # after the store plus ".XXXXXX"; with a 250-character name that
            # name is too long, so the write fails even as root.
            long_store = Path(folder) / ("s" * 246 + ".ini")
            long_store.write_text(f"[Updates]\nCheck=true\nLastCheck={START}\n", encoding="utf-8")
            before = len(server.requests)
            with launch(build, config, server.port, START + 70 * DAY, store=long_store) as app:
                app.wait_render()
                settled(app)
                long_started = "update-check-started" in app.timings
                app.quit()
            check(not long_started and len(server.requests) == before,
                  f"a store whose time cannot be saved starts no check and makes no request ({len(server.requests) - before})")
            check(f"LastCheck={START}\n" in store_text(long_store), "and it still holds the old time")
            with launch(build, config, server.port, START + 70 * DAY, store=long_store) as app:
                app.wait_render()
                settled(app)
                app.js("const box = document.getElementById('settingsUpdateCheck'); box.checked = false;"
                       " box.dispatchEvent(new Event('change')); return true;")
                time.sleep(2)
                long_ticked = app.js("return document.getElementById('settingsUpdateCheck').checked;")
                app.quit()
            check(long_ticked and "Check=true" in store_text(long_store),
                  "unticking there does not stick, and the box shows the check still on, as the next launch will be")

            # The same with a read-only folder, which only binds when not root.
            if os.geteuid() == 0:
                print("SKIP the read-only store case: running as root, which ignores file modes", flush=True)
            else:
                locked = Path(folder) / "locked"
                locked.mkdir()
                locked_store = locked / "updates.ini"
                locked_store.write_text("[Updates]\nCheck=true\nLastCheck=0\n", encoding="utf-8")
                locked_store.chmod(0o444)
                locked.chmod(0o555)
                before = len(server.requests)
                try:
                    for hour in range(3):
                        with launch(build, config, server.port, START + 60 * DAY + hour * 3600, store=locked_store) as app:
                            app.wait_render()
                            settled(app)
                            app.quit()
                finally:
                    locked.chmod(0o755)
                check(len(server.requests) == before,
                      f"a store that cannot be written makes no request ({len(server.requests) - before})")
                # Unticking there does not stick either: the box shows the
                # saved choice, which the next launch will use.
                locked.chmod(0o555)
                try:
                    with launch(build, config, server.port, START + 60 * DAY, store=locked_store) as app:
                        app.wait_render()
                        app.js("const box = document.getElementById('settingsUpdateCheck'); box.checked = false;"
                               " box.dispatchEvent(new Event('change')); return true;")
                        time.sleep(2)
                        locked_ticked = app.js("return document.getElementById('settingsUpdateCheck').checked;")
                        app.quit()
                finally:
                    locked.chmod(0o755)
                check(locked_ticked and "Check=true" in store_text(locked_store),
                      "unticking a read-only store does not stick, and the box shows it is still on")

            # 8d. No test hook, two processes sharing the user's settings: a
            # running LeanDoc that saves its other settings must not write its
            # old update values over a choice made in another process.
            user_config = Path(folder) / "user-config"
            (user_config / "leandoc").mkdir(parents=True)
            now = int(time.time())
            user_ini = user_config / "leandoc" / "settings.ini"
            user_ini.write_text(f"[Reader]\nTheme=light\n\n[Updates]\nCheck=true\nLastCheck={now}\nDismissed=\n",
                                encoding="utf-8")
            plain = dict(os.environ, XDG_CONFIG_HOME=str(user_config), LEANDOC_ASSETS_DIR=str(build.assets),
                         LEANDOC_TEST_TAG=RUN_TAG, WEBKIT_DISABLE_COMPOSITING_MODE="1", GTK_A11Y="none")
            running = subprocess.Popen([str(build.binary), "--", str(SMOKE)], env=plain,
                                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            try:
                time.sleep(6)
                user_ini.write_text(user_ini.read_text(encoding="utf-8").replace("Check=true", "Check=false"),
                                    encoding="utf-8")
                second = ROOT / "tests" / "hosts" / "fixtures" / "second.docx"
                subprocess.run([str(build.binary), "--", str(second)], env=plain, capture_output=True, timeout=30)
                deadline = time.monotonic() + 15
                while "second.docx" not in user_ini.read_text(encoding="utf-8") and time.monotonic() < deadline:
                    time.sleep(0.2)
            finally:
                running.terminate()
                try:
                    running.wait(timeout=15)
                except subprocess.TimeoutExpired:
                    running.kill()
            text = user_ini.read_text(encoding="utf-8")
            check("second.docx" in text, "the running LeanDoc saved its settings (the second file is recent)")
            check("Check=false" in text and f"LastCheck={now}" in text,
                  f"and kept the choice made in the other process ({text.strip()!r})")

            # 9. None of these launches touched the user's own update values,
            # and saving the other settings kept the [Updates] group.
            text = settings_text(config)
            check("Check=false" in text and "LastCheck=123" in text and "Dismissed=0.0.1" in text,
                  "the user's own update values are unchanged")
            check("Theme=dusk" in text and "Recent=" in text, "and the other settings were saved beside them")
    finally:
        server.close()
    wait_for_no_leftovers()
    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
