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
        with launch(build, config, empty, updates, documents=()) as app:
            app.wait("!document.getElementById('firstRunPanel').hidden", timeout_ms=15000)
            check(True, "a launch without a document shows it after the empty page")
            app.quit()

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
