"""The first-run panel on the real Linux host.

Every launch here has test hooks (this harness's --trace-timing and
--test-script), so it is in test mode: the panel appears only with
--first-run-store, which keeps the "shown" record in a test key file, and
the update choice goes to --update-check-store. Checks
(docs/architecture/hosts.md, First run):

- the panel appears once, after the first page, with the update check part
  only (Linux has no default app part), unticked, without taking the focus
  or covering the document;
- it is recorded as shown when it appears, so the next launch has none;
- Save with the box ticked turns the update check on; the panel closes;
- a launch without a document shows it after its empty page;
- it appears only when its record was saved: a store that cannot be
  written (a 250-character name, which fails even as root; a read-only
  folder when not root) or is not a key file shows no panel on any launch;
- the record is read again just before deciding, so one written by another
  process after start-up shows none;
- with the update check already on, Linux has nothing to ask: no panel,
  and the first run is recorded;
- a launch with test hooks and no first-run store, and a smoke test, never
  show it or record anything;
- the user's own settings.ini gets no [FirstRun] group, and the settings
  panel has no default app button on Linux.

Run under a display and a D-Bus session bus:
  bash tests/usage/run-linux.sh python3 tests/hosts/linux_first_run.py BUILD_DIR
(CTest runs it as leandoc-linux-first-run.)
"""

from __future__ import annotations

import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "usage"))
from leandoc_driver import RUN_TAG, Build, Session, wait_for_no_leftovers  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
SMOKE = ROOT / "tests" / "hosts" / "fixtures" / "smoke.docx"
SLOW = ROOT / "tests" / "fixtures" / "features" / "long-300-pages.docx"
USER_SETTINGS = "[Reader]\nTheme=dusk\n"
failures: list[str] = []


def check(condition: bool, message: str) -> None:
    print(("PASS " if condition else "FAIL ") + message, flush=True)
    if not condition:
        failures.append(message)


def launch(build, config, first_store=None, update_store=None, documents=(SMOKE,)):
    extra = []
    if first_store is not None:
        extra.append(f"--first-run-store={first_store}")
    if update_store is not None:
        extra.append(f"--update-check-store={update_store}")
    return Session(build, documents, config_dir=config, extra_args=extra)


def panel(app):
    return app.js("""
      const panel = document.getElementById('firstRunPanel');
      const box = panel.getBoundingClientRect();
      const view = document.getElementById('docScroller').getBoundingClientRect();
      return { shown: !panel.hidden,
               update: !document.getElementById('firstRunUpdate').hidden,
               defaultApp: !document.getElementById('firstRunDefault').hidden,
               ticked: document.getElementById('firstRunUpdateCheck').checked,
               focusInside: panel.contains(document.activeElement),
               covers: !panel.hidden && box.bottom > view.top + 0.5,
               state: document.documentElement.dataset.renderState,
               defaultButton: !document.getElementById('settingsDefaultApp').hidden };
    """)


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8") if path.exists() else ""


def settle(app, seconds=1.5):
    time.sleep(seconds)


def main() -> int:
    build = Build.find(sys.argv[1] if len(sys.argv) > 1 else None)
    with tempfile.TemporaryDirectory(prefix="leandoc-first-run-") as folder:
        root = Path(folder)
        config = root / "config"
        (config / "leandoc").mkdir(parents=True)
        user_settings = config / "leandoc" / "settings.ini"
        user_settings.write_text(USER_SETTINGS, encoding="utf-8")

        # 1. A first launch: the panel, after the first page, once.
        first = root / "first.ini"
        updates = root / "updates.ini"
        with launch(build, config, first, updates) as app:
            app.wait_render()
            app.wait("!document.getElementById('firstRunPanel').hidden", timeout_ms=10000)
            state = panel(app)
            check(state["shown"] and state["update"], "the panel appears with the update check part")
            check(not state["defaultApp"], "Linux has no default app part")
            check(not state["ticked"], "the update check starts unticked")
            check(not state["focusInside"], "the panel takes no focus")
            check(not state["covers"] and state["state"] == "ready", "the panel does not cover the document")
            check(not state["defaultButton"], "the settings panel has no default app button on Linux")
            shown = app.timings.get("first-run-shown", [])
            rendered = app.timings.get("rendered", [])
            check(len(shown) == 1 and bool(rendered) and shown[0][0] >= rendered[0][0],
                  "it appears after the first page is shown")
            app.quit()
        check("Shown=true" in text(first), "it is recorded as shown when it appears")

        # 2. The next launch: none, answered or not.
        with launch(build, config, first, updates) as app:
            app.wait_render()
            settle(app)
            check(not panel(app)["shown"], "it does not come back")
            app.quit()

        # 3. Save with the box ticked turns the update check on.
        second = root / "second.ini"
        with launch(build, config, second, updates) as app:
            app.wait_render()
            app.wait("!document.getElementById('firstRunPanel').hidden", timeout_ms=10000)
            app.js("document.getElementById('firstRunUpdateCheck').click(); "
                   "document.getElementById('firstRunSave').click(); return true;")
            app.wait("document.getElementById('firstRunPanel').hidden")
            app.wait_timing("first-run-answered")
            check(app.timings["first-run-answered"][0][1].get("choice") == "save", "the host hears the answer")
            check(app.js("return document.getElementById('settingsUpdateCheck').checked;"),
                  "the settings panel shows the check turned on")
            app.quit()
        check("Check=true" in text(updates), "Save with the box ticked turns the update check on")

        # 4. Not now applies nothing.
        third = root / "third.ini"
        quiet = root / "quiet-updates.ini"
        with launch(build, config, third, quiet) as app:
            app.wait_render()
            app.wait("!document.getElementById('firstRunPanel').hidden", timeout_ms=10000)
            app.js("document.getElementById('firstRunUpdateCheck').click(); "
                   "document.getElementById('firstRunLater').click(); return true;")
            app.wait("document.getElementById('firstRunPanel').hidden")
            app.wait_timing("first-run-answered")
            app.quit()
        check("Check=true" not in text(quiet), "Not now turns nothing on")
        check("Shown=true" in text(third), "and the panel stays recorded")

        # 5. A launch without a document shows it after its empty page.
        empty = root / "empty.ini"
        # (A fresh update store: launch 3 turned the check on in `updates`,
        # and with the check on Linux has nothing to ask.)
        with launch(build, config, empty, root / "empty-updates.ini", documents=()) as app:
            app.wait("!document.getElementById('firstRunPanel').hidden", timeout_ms=15000)
            check(True, "a launch without a document shows it after the empty page")
            app.quit()

        # 5b. A record that cannot be saved: no panel, or it would come back
        # on every launch. GLib writes through a temporary file named after
        # the store plus ".XXXXXX"; with a 250-character name that name is
        # too long, so the write fails even as root.
        long_store = root / ("f" * 246 + ".ini")
        long_store.write_text("[Other]\nKept=1\n", encoding="utf-8")
        for attempt in (1, 2):
            with launch(build, config, long_store, root / "long-updates.ini") as app:
                app.wait_render()
                settle(app)
                state = panel(app)
                app.quit()
            check(not state["shown"] and "first-run-shown" not in app.timings,
                  f"a first-run record that cannot be saved shows no panel (launch {attempt})")
        check(text(long_store) == "[Other]\nKept=1\n", "and the store is as it was")

        # The same with a store that is not a key file: it is neither
        # written over nor shown from.
        garbage = root / "garbage.ini"
        garbage.write_bytes(b"this is not a key file\n\x00\x01\n")
        for attempt in (1, 2):
            with launch(build, config, garbage, root / "garbage-updates.ini") as app:
                app.wait_render()
                settle(app)
                state = panel(app)
                app.quit()
            check(not state["shown"] and "first-run-shown" not in app.timings,
                  f"a first-run store that is not a key file shows no panel (launch {attempt})")
        check(garbage.read_bytes() == b"this is not a key file\n\x00\x01\n", "and it is not written over")

        # And with a read-only folder, which only binds when not root.
        if os.geteuid() == 0:
            print("SKIP the read-only first-run store case: running as root, which ignores file modes", flush=True)
        else:
            locked = root / "locked"
            locked.mkdir()
            locked_store = locked / "first.ini"
            locked_store.write_text("[Other]\nKept=1\n", encoding="utf-8")
            locked_store.chmod(0o444)
            locked.chmod(0o555)
            try:
                for attempt in (1, 2):
                    with launch(build, config, locked_store, root / "locked-updates.ini") as app:
                        app.wait_render()
                        settle(app)
                        state = panel(app)
                        app.quit()
                    check(not state["shown"] and "first-run-shown" not in app.timings,
                          f"a read-only first-run store shows no panel (launch {attempt})")
            finally:
                locked.chmod(0o755)
                locked_store.chmod(0o644)
            check("Shown" not in text(locked_store), "and it is not written")

        # 5c. Recorded by another process after this one started but before
        # its first page: the record is read again before deciding. The
        # long document holds the first page back.
        raced = root / "raced.ini"
        with launch(build, config, raced, root / "raced-updates.ini", documents=(SLOW,)) as app:
            app.wait_timing("window-visible")
            raced.write_text("[FirstRun]\nShown=true\n", encoding="utf-8")
            written_first = "rendered" not in app.timings
            app.wait_render()
            settle(app)
            state = panel(app)
            app.quit()
        check(written_first, "the other process recorded the first run before the first page")
        check(not state["shown"] and "first-run-shown" not in app.timings,
              "a first run recorded meanwhile by another process shows no panel")

        # 5d. The update check already on: the panel would only ask for it,
        # so it does not appear, and the first run is still recorded.
        checked = root / "checked.ini"
        checked_updates = root / "checked-updates.ini"
        checked_updates.write_text("[Updates]\nCheck=true\nLastCheck=0\n", encoding="utf-8")
        with launch(build, config, checked, checked_updates) as app:
            app.wait_render()
            settle(app)
            state = panel(app)
            ticked = app.js("return document.getElementById('settingsUpdateCheck').checked;")
            app.quit()
        check(ticked, "the update check is on in Settings")
        check(not state["shown"] and "first-run-shown" not in app.timings,
              "with the update check already on, Linux has nothing to ask: no panel")
        check("Shown=true" in text(checked), "and the first run is recorded")

        # 6. Test hooks without a first-run store: never shown, nothing recorded.
        with launch(build, config) as app:
            app.wait_render()
            settle(app)
            check(not panel(app)["shown"], "a launch with test hooks and no first-run store shows no panel")
            check("first-run-shown" not in app.timings, "and records nothing")
            app.quit()

        # 7. A smoke test never shows it, even with a store.
        smoke_store = root / "smoke.ini"
        env = dict(os.environ, XDG_CONFIG_HOME=str(config), LEANDOC_ASSETS_DIR=str(build.assets),
                   LEANDOC_TEST_TAG=RUN_TAG, WEBKIT_DISABLE_COMPOSITING_MODE="1", GTK_A11Y="none")
        smoke = subprocess.run([str(build.binary), f"--first-run-store={smoke_store}", "--smoke-test", str(SMOKE)],
                               env=env, capture_output=True, timeout=60)
        check(smoke.returncode == 0, f"the smoke test passes ({smoke.returncode})")
        check(not smoke_store.exists(), "a smoke test records no first run")

        # 8. The user's own settings were never given a first-run record, and
        # they cannot be named as the first-run store.
        saved = text(user_settings)
        check("[FirstRun]" not in saved, "test launches never write the user's first-run record")
        check("Theme=dusk" in saved, "and the user's other settings are kept")
        refused = subprocess.run([str(build.binary), f"--first-run-store={user_settings}", str(SMOKE)],
                                 env=env, capture_output=True, timeout=30)
        check(refused.returncode == 2 and text(user_settings) == saved,
              f"the user's settings.ini is refused as the first-run store ({refused.returncode})")

        # 9. Without test hooks the first run is recorded in the user's own
        # settings when the first page is shown, beside the other settings.
        plain_config = root / "plain-config"
        (plain_config / "leandoc").mkdir(parents=True)
        plain_ini = plain_config / "leandoc" / "settings.ini"
        plain_ini.write_text(f"[Reader]\nTheme=dusk\n\n[Updates]\nCheck=false\nLastCheck={int(time.time())}\n",
                             encoding="utf-8")
        plain = dict(env, XDG_CONFIG_HOME=str(plain_config))
        first_launch = subprocess.Popen([str(build.binary), "--", str(SMOKE)], env=plain,
                                        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            deadline = time.monotonic() + 20
            while "[FirstRun]" not in text(plain_ini) and time.monotonic() < deadline:
                time.sleep(0.2)
        finally:
            first_launch.terminate()
            try:
                first_launch.wait(timeout=15)
            except subprocess.TimeoutExpired:
                first_launch.kill()
        saved = text(plain_ini)
        check("[FirstRun]" in saved and "Shown=true" in saved,
              "a launch without test hooks records its first run in the user's settings")
        check("Theme=dusk" in saved and "Check=false" in saved, "and leaves the other settings as they were")
    wait_for_no_leftovers()
    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
