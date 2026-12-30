#!/usr/bin/env python3
"""Pictures of a long document opened again after it was left in the middle.

    bash tests/usage/run-linux.sh python3 tests/usage/reopen_shots.py \\
        --before BUILD --after BUILD --out artifacts/reopen

For each build, in light and dark: the 300-page report where it was left, and
the window after it was closed and opened again. For the build after, also
left in page view and opened again in reading view. And the settings panel,
where the reading positions are. It checks nothing.
"""

from __future__ import annotations

import argparse
import shutil
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parents[1] / "tests" / "perf")]

from leandoc_driver import Build, Session, wait_for_no_leftovers  # noqa: E402
import make_report  # noqa: E402


def take(build, report, out, name, theme):
    work = Path(tempfile.mkdtemp(prefix="leandoc-reopen-"))

    def opened(scene, view="page", leave=False, settings=False):
        wait_for_no_leftovers()
        with Session(build, [report], config_dir=work / "config", settings=f"[Reader]\nTheme={theme}\nView={view}\n",
                     env={"LEANDOC_TEST_DATA_DIR": str(work / "data")}) as app:
            app.wait_render(timeout=60)
            if leave:
                app.js("document.querySelectorAll('#docBody section.docx')[149].scrollIntoView({block: 'start'}); return 1")
            if settings:
                app.js("document.getElementById('settingsButton').click();"
                       "(document.getElementById('settingsPlaces') || document.getElementById('settingsLanguage'))"
                       ".scrollIntoView({block: 'center'}); return 1")
            time.sleep(2)
            app.screenshot(out / f"{name}-{scene}-{theme}.png")
            app.quit()

    try:
        opened("left", leave=True)
        opened("reopened")
        opened("settings", settings=True)
        if name == "after" and theme == "light":
            opened("reopened-reading", view="reading")
    finally:
        shutil.rmtree(work, ignore_errors=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--before", required=True, type=Path)
    parser.add_argument("--after", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="leandoc-reopen-doc-") as folder:
        report = make_report.make_report(Path(folder) / "report-300.docx", 300)
        for name, build in (("before", args.before), ("after", args.after)):
            for theme in ("light", "dark"):
                take(Build.find(build.resolve()), report, out, name, theme)
    return 0


if __name__ == "__main__":
    sys.exit(main())
