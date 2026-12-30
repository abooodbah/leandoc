#!/usr/bin/env python3
"""Compares two builds of LeanDoc on one machine, launch by launch.

    python3 tests/perf/compare_builds.py --before DIR --after DIR --rounds 12

Each round launches the build before, the build after, and a second copy of
the build before, once per document; the order turns round every round. The
second copy gives the noise: two builds of the same code. The figures are
medians with the lowest and highest launch. On Linux DIR is a build tree and
the script runs under run-linux.sh; on Windows it is a dist folder; on macOS
it is LeanDoc.app.

Measures, named before any change:

    A  launch to `rendered`, the 3-page report (P-02)
    B  launch to `rendered`, the 300-page report (P-03)
    C  private memory of the process tree with the 300-page report open (M-03;
       Linux and Windows)

and, on Linux, ones that must not get worse, all with the 300-page report:
launch to the first pages shown, page to reading view (P-08), find (P-09), and
what pages laid out late may cost afterwards: End to its frame, scrolling from
top to bottom, and private memory once every page was in the window.
A build that remembers places runs with a full store.
"""

from __future__ import annotations

import argparse
import json
import os
import random
import re
import shutil
import statistics
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(HERE), str(ROOT / "tests" / "usage")]
import make_report  # noqa: E402

LINUX = sys.platform.startswith("linux")
WINDOWS = sys.platform == "win32"
STORED_PLACES = 1000

# To the document's end, and to a frame that has its last page.
END_JS = """
const scroller = document.getElementById('docScroller');
scroller.scrollTop = 0;
await new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)));
const t0 = performance.now();
for (let turn = 0; turn < 5; turn += 1) {
  scroller.scrollTop = scroller.scrollHeight;
  await new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)));
  if (scroller.scrollTop + scroller.clientHeight >= scroller.scrollHeight - 2) break;
}
return performance.now() - t0;
"""

# Notes when the reader pane first shows a document, in the page's clock.
# It is added to a copy of each build's reader script, the same for both.
SHOWN = """
;(function () {
  var pane = document.getElementById("readerPane");
  var body = document.getElementById("docBody");
  function look() {
    if (!window.__firstShown && !pane.hidden && pane.style.visibility !== "hidden" &&
        body.style.visibility !== "hidden" && body.firstChild) {
      window.requestAnimationFrame(function () {
        window.__firstShown = window.__firstShown || Date.now();
      });
    }
  }
  new MutationObserver(look).observe(pane, { attributes: true });
  new MutationObserver(look).observe(body, { attributes: true, childList: true });
}());
"""


def write_full_store(folder: Path):
    """A places file as full as it gets, none of it for the test documents."""
    folder.mkdir(parents=True, exist_ok=True)
    source = random.Random(7)
    lines = [f"{source.getrandbits(64):016x}\t{source.getrandbits(64):016x}\t"
             f"v1;{source.randrange(9000)};{source.randrange(900)};{source.getrandbits(32):08x}\t"
             f"{1760000000 + index}\n" for index in range(STORED_PLACES)]
    (folder / "places.txt").write_text("".join(lines), encoding="utf-8", newline="\n")


def powershell(script: str) -> str:
    module = str(ROOT / "tests" / "TestSupport.psm1")
    return subprocess.run(["pwsh", "-NoProfile", "-Command", f"Import-Module '{module}'; {script}"],
                          capture_output=True, text=True, check=True).stdout


class LinuxLauncher:
    def __init__(self, folder: Path, work: Path):
        from leandoc_driver import Build
        found = Build.find(folder)
        assets = work / "assets"
        shutil.copytree(found.assets, assets)
        with open(assets / "reader.js", "a", encoding="utf-8") as script:
            script.write(SHOWN)
        self.build = Build(found.binary, assets)

    def launch(self, document: Path, data: Path, memory: bool) -> dict:
        from leandoc_driver import Session, wait_for_no_leftovers
        from run_perf import FIND_JS, SCROLL_JS, settle
        wait_for_no_leftovers()
        started = time.time()
        with Session(self.build, [document], env={"LEANDOC_TEST_DATA_DIR": str(data)}) as app:
            app.wait_timing("rendered", timeout=60)
            record = {"rendered": app.timings["rendered"][0][0],
                      "shown": round(app.js("return window.__firstShown || 0") - started * 1000)}
            if memory:
                record["memory"] = settle(app)[0].private_dirty_mib
            if document.name == "report-300.docx":
                switches = []
                for _ in range(3):
                    app.js("document.getElementById('viewReading').click(); return 1")
                    switches.append(app.wait_render(timeout=60).ms)
                    app.js("document.getElementById('viewPage').click(); return 1")
                    app.wait_render(timeout=60)
                record["reading"] = statistics.median(switches)
                record["find"] = statistics.median(
                    app.js("const QUERY = 'survey';" + FIND_JS)["paintedMs"] for _ in range(3))
                app.js("document.getElementById('findInput').value = ''; "
                       "document.getElementById('findInput').dispatchEvent(new Event('input')); return 1")
                record["end"] = app.js(END_JS)
                if memory:
                    scrolled = time.monotonic()
                    frames = app.js("const STEP = 400;" + SCROLL_JS, timeout=300)
                    record["scroll"] = (time.monotonic() - scrolled) * 1000
                    record["frame"] = frames["p95"]
                    record["scrolled memory"] = settle(app)[0].private_dirty_mib
            app.quit()
        return record


class PlainLauncher:
    """Windows and macOS have no script hook: the timing lines only."""

    def __init__(self, folder: Path, work: Path):
        self.program = folder / "LeanDoc.exe" if WINDOWS else folder / "Contents" / "MacOS" / "LeanDoc"
        if not self.program.is_file():
            raise SystemExit(f"{self.program} was not found.")

    def launch(self, document: Path, data: Path, memory: bool) -> dict:
        if WINDOWS:
            powershell("[void](Wait-WebView2Idle -TimeoutSeconds 30)")
        else:
            time.sleep(1.0)
        process = subprocess.Popen([str(self.program), "--trace-timing", "--", str(document)],
                                   stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True,
                                   env={**os.environ, "LEANDOC_TEST_DATA_DIR": str(data)})
        watchdog = threading.Timer(60, process.kill)
        watchdog.start()
        record = {}
        try:
            for line in process.stdout:
                match = re.match(r"LEANDOC_TIMING rendered (\d+)", line)
                if match:
                    record["rendered"] = int(match.group(1))
                    break
            if "rendered" in record and memory and WINDOWS:
                time.sleep(5)
                record["memory"] = float(powershell(
                    f"(Get-LeanDocProcessSample -RootProcessId {process.pid}).PrivateBytes / 1MB"))
        finally:
            watchdog.cancel()
            if WINDOWS:
                powershell(f"Stop-LeanDocTestProcessTree -RootProcess (Get-Process -Id {process.pid})")
            else:
                process.terminate()
            process.wait(20)
        if "rendered" not in record:
            raise RuntimeError("the document was never rendered")
        return record


def summary(values):
    values = [value for value in values if value is not None]
    return (statistics.median(values), min(values), max(values)) if values else None


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--before", required=True, type=Path)
    parser.add_argument("--after", required=True, type=Path)
    parser.add_argument("--rounds", type=int, default=12)
    parser.add_argument("--memory-rounds", type=int, default=6)
    parser.add_argument("--out", type=Path, default=ROOT / "artifacts" / "compare")
    args = parser.parse_args()
    out = args.out.resolve()
    documents = make_report.make_all(out / "documents")
    work = Path(tempfile.mkdtemp(prefix="leandoc-compare-"))
    launcher = LinuxLauncher if LINUX else PlainLauncher
    builds = {}
    for name, folder in (("before", args.before), ("after", args.after), ("before again", args.before)):
        (work / name).mkdir()
        builds[name] = launcher(folder.resolve(), work / name)

    rows = []
    names = list(builds)
    for index in range(-1, args.rounds):  # one round first that does not count
        order = names if index % 2 == 0 else names[::-1]
        # Turned as well as flipped, so no build always comes second.
        order = order[index // 2 % 3:] + order[:index // 2 % 3]
        for document in ("report-3", "report-300"):
            for name in order:
                data = work / "data"
                shutil.rmtree(data, ignore_errors=True)
                write_full_store(data)
                record = builds[name].launch(documents[document], data,
                                             document == "report-300" and 0 <= index < args.memory_rounds)
                print(f"  round {index + 1} {document} {name}: {record}", flush=True)
                if index >= 0:
                    rows.append({"round": index + 1, "document": document, "build": name, **record})
    shutil.rmtree(work, ignore_errors=True)

    lines = [f"## Before and after, {sys.platform}", "",
             f"{args.rounds} rounds ({args.memory_rounds} for memory and scrolling), the order turned round every round. "
             "Median (lowest to highest). Test figures from this machine, not product claims.", "",
             "| Measure | Before | After | Change | Before again | Noise |",
             "| --- | ---: | ---: | ---: | ---: | ---: |"]
    for label, document, key, unit in (
            ("A. 3-page report rendered", "report-3", "rendered", "ms"),
            ("B. 300-page report rendered", "report-300", "rendered", "ms"),
            ("C. Private memory, 300-page report", "report-300", "memory", "MiB"),
            ("Guard. 300-page report, first pages shown", "report-300", "shown", "ms"),
            ("Guard. Page to reading view, 300-page report", "report-300", "reading", "ms"),
            ("Guard. Find to its frame, 300-page report", "report-300", "find", "ms"),
            ("Guard. End to its frame, 300-page report", "report-300", "end", "ms"),
            ("Guard. Scrolled top to bottom, 300-page report", "report-300", "scroll", "ms"),
            ("Guard. The same, 95th percentile frame", "report-300", "frame", "ms"),
            ("Guard. Private memory after that", "report-300", "scrolled memory", "MiB")):
        found = {name: summary([row.get(key) for row in rows
                                if row["document"] == document and row["build"] == name]) for name in names}
        if not all(found.values()):
            continue
        digits = 1 if unit == "MiB" else 0
        text = {name: f"{m:.{digits}f} {unit} ({low:.{digits}f} to {high:.{digits}f})"
                for name, (m, low, high) in found.items()}
        base = found["before"][0]
        lines.append(f"| {label} | {text['before']} | {text['after']} | "
                     f"{(found['after'][0] / base - 1) * 100:+.1f}% | {text['before again']} | "
                     f"{(found['before again'][0] / base - 1) * 100:+.1f}% |")
    out.mkdir(parents=True, exist_ok=True)
    (out / "compare.json").write_text(json.dumps(rows, indent=1), encoding="utf-8")
    (out / "compare.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))
    return 0


if __name__ == "__main__":
    sys.exit(main())
