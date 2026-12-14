# Word layout follow-up

PR #86 is rebased on #85's squash merge `614007a`. Throughout the
original comparisons, “main” means the earlier baseline `4245d92`.
The rebase preserved the complete file tree. The final reader code is
`dcbd3b8`. The 38 public files and seed 802 split match
[the December report](page-starts-2026-12.md). We repeated the Linux
baselines before changing the reader. The Windows results are from
the maintainer on Windows 11 build 26300 with Microsoft 365 Word
16.0.20625.20206, Calibri and Carlito installed. Both reader comparisons
use Chromium at scale 1 and the Release inspector.

| System | Revision | Scored | Held out | Absolute page count errors |
|---|---|---:|---:|---:|
| Debian 13, neither Calibri nor Carlito | main | 527/977 | 242/319 | 83 + 21 |
| Debian 13, neither Calibri nor Carlito | #85 | 572/977 | 244/319 | 26 + 17 |
| Windows with Calibri | main | 583/977 | 243/319 | 66 + 17 |
| Windows with Calibri | #85 | 585/977 | 243/319 | 25 + 17 |

The Calibri correction only runs where both Calibri and Carlito are
missing. Keep these comparisons separate. The Linux fonts are unchanged
from the December report.

## What Word showed

- GettingStarted page 7 starts at 72 pt. The heading inherits 24 pt
  before and an outline level, with a saved soft break before its text.
  The November exception for HTML auto spacing concerns a different
  setting. Word retained spacing on headings in the middle of this page.
- FedRAMP Appendix G page 6 puts the final tab and 8 of “1.4 Scope” on
  a second line. The level 1 entries take one line.
- In tika-017097 the first two breaks are inside the same outer cell.
  Page 3 starts inside a paragraph in a fourth-level table.
- Core Terms pages 30 and 31 share a two-line paragraph. The paragraph
  style Numbered111 explicitly disables widow control and the reader
  already marks this paragraph with `ld-widow-off`.
- In poi-bug59058 the measured table line steps agree with the reader.
  Word shows a single unusual step in the body on page 24.
- In poi-bug65649, table 20 starts on page 139. The header and number
  strip agree within about 1 pt using the cell lines. Row 3 splits after
  five lines in column 5. Word draws the next line on page 140. The
  Windows reader took about 40 seconds on both main and #85.

## The first three layout changes

Each comparison uses the original scorer, with no changes to the first
80 characters, comparison keys or document sets.

| Cumulative Linux change after #85 | Scored | Held out | Exact counts, scored and held out |
|---|---:|---:|---:|
| Fixed heading space | 574 | 245 | 17 and 5 |
| Preserve the next saved heading after substantial overflow | 594 | 245 | 17 and 5 |
| Nested cells | 595 | 245 | 18 and 5 |

**Headings.** The measured case has explicit spacing, an outline level,
keep-with-next and a saved break before the first visible character.
A forced page or section break and a paragraph inside the page keep
their margin. HTML auto spacing is handled separately. This is a
conservative distinction. The November exception for auto-spaced
headings came from comparing page starts. We do not have a controlled
Word comparison proving which condition is necessary.

Removing the margin alone reduced GettingStarted from 52 to 51 pages
but also reduced its matches from 24 to 23. A trace showed why.
The opening contents occupied three reader pages before the first
saved start. The reader put the entire overflow in front of the next
saved page, consuming one more break at each step. After gaining the
space on page 6, it pulled the heading for page 7 back there too.

The reader now uses its existing short-tail check at those heading
breaks. It can still put a few lines before the heading. When a longer
piece flows over, it keeps the heading on its saved page. GettingStarted
now matches 44/51, including starts 7 and 8. The 10% cutoff is the
existing reader heuristic. Word did not supply a cutoff.

**Nested tables.** The old splitter could only divide the first block of
a cell if it was a paragraph. A parent row now plans its break through
each overflowing inner table, then moves the inner continuations with
their containing cells. Only top-level tables can queue rows for later.
The regression case checks every line once across three pages.
In tika-017097 the count went from 3 to 16, but starts from just
1 to 2. The file has no saved breaks. Its line wrapping still differs.

## The row measurement

The first character in a centered cell can lie far below the row top.
The updated probe subtracts the vertical offset relative to the text
boundary from the position relative to the page and takes the earliest
boundary across the row. It reports differences only between increasing
tops on the same physical page. No last-row height is inferred from a
following paragraph. Tables with vertical merges that Word refuses to
enumerate through Rows still need a cell-level probe.

`test-word-rows.ps1` runs without Word. Its simulated positions reproduce
the old 159 pt result and give 234.7 pt after the correction. For table 20,
compare rows 1 and 2 with the cell-line estimates of about 234.7 and
15 pt. A materially different
result means the reported text boundary does not track the cell edge.
Do not use that output as a row height in the reader.

In Windows PowerShell 5.1, `Quit(0)` failed to close Word. The probe now
closes the read-only document without saving and calls `Quit()`. The
mock rejects arguments and checks that Word quits exactly once. The
probe sets console output to UTF-8. Use `Out-File -Encoding utf8` for
files, since Windows PowerShell 5.1 chooses its own encoding for `>`.

## FedRAMP contents experiment

The tab stops were sorted before layout. Appendix G has 24 paragraphs
with two tabs and a right stop followed in the XML by a nearer left
stop. The same pattern occurs four times in Appendix F and twice in the
SSP template. The level 1 entries put the left stop first. The two
levels also differ in indentation.

A trial that used the first right stop before the nearer left stop
put “Scope” at the right margin and the page number on line two. Word
confirmed the line break, but the horizontal position is unverified.
This recovered two scored starts and lost one. It lost the held-out
Appendix F start “Scope” on page 7. Making tab-only runs inherit the
surrounding size did not recover it. Both trials were discarded.
Appendix G still needs the start of page 7 at “4.1 Sequence of Recovery
Operations” and page 8 at “Appendix H”.

The maintainer confirmed in Word that the order of the stops affects
wrapping. To reproduce the check, use the six entries of the supplied
`contents-tab-check.docx` with `word-paragraphs.ps1`. Compare successive
tops through the final End paragraph. Entries 1 and 2 swap stop order.
Entries 3 and 4 repeat that pair with the level 1 hanging indent. Entries
5 and 6 repeat the first pair with an 11 pt tab in place of the 12 pt
tab. A follow-up after this PR should test stop order separately from
the empty paragraph above the Appendix F contents title, the height
of the larger tab run and the 36 pt before “Scope” at the page top.
No further layout changes for these cases are included here.

## Core Terms

Word's paragraph starts at 763 pt on page 30. Its predecessor starts
at 739 pt. In the reader the equivalent predecessor starts at 739.48 pt
on page 32, with room for one more line. There are two distinct issues
at this boundary.

1. **The first line starts too far left.** A space followed the number
   instead of a tab. The first character was 72.73 pt into the text
   area, while following lines started at 90 pt. With widow control off
   in CSS alone, the word “the” still fitted at the end of the first
   line. The new rule uses the existing label tab for a multi-level label
   with a hanging indent and no explicit stop on its numbering level.
   The broader trial included levels with explicit stops and lost 17
   held-out starts. It was discarded.
2. **The browser moves both lines.** The reader already marked the
   paragraph with widow control off, but Chromium applied its default
   minimum of two lines in the temporary measuring columns. The reader
   never saw the first line fit. Allowing a single line on each side for
   body paragraphs with that flag fixes the synthetic case. Applying
   this to table cells too lost a start in BDUK Part 2. Cells keep the
   existing table splitting policy.

Together the two changes put “the relevant person(s).” at the start
of the next page, as in Word. The page number is still two higher. One
extra page occurs in the version history before the contents. This
local wrap does not explain the earlier count drift.

The first text on that line moved from 72.73 to 89.99 pt, measured
from the left text margin. The numbering change alone matched 50/84
starts in Core Terms, up from 45. In the final GettingStarted check the
page 7 heading measured 72 pt and page 8 began at 72 pt with the JAXB
list item. “There is also” stayed on page 7, at about 689 pt compared
with 692.9 pt in Word.

## Results on the new branch

With the implicit list tab alone on top of the heading and table work,
the change was +5 scored and zero held out. Applying widow control to
the body on top of that gained one more net scored start. The final
run used all 38 files. The following figures are for Debian without
Calibri or Carlito.

| Revision | Scored | Held out | Exact counts | Absolute count errors |
|---|---:|---:|---:|---:|
| Main | 527/977 (53.9%) | 242/319 (75.9%) | 12/27 and 5/11 | 83 and 21 |
| #85 | 572/977 (58.5%) | 244/319 (76.5%) | 16/27 and 5/11 | 26 and 17 |
| #86 at dcbd3b8 | 601/977 (61.5%) | 245/319 (76.8%) | 18/27 and 5/11 | 12 and 17 |

Compared with #85 this gains 37 and loses 8 scored starts. It gains
one held-out start without losing any. The exact count on the scored
set is up 50% over main and 12.5% over #85. Across all documents the
exact counts are 17, 21 and 23 out of 38 respectively. Matched starts
on the scored set are up 14.0% over main and 5.1% over #85. Those
figures do not establish a 50% increase in start matches.

`npm run test:reader` passed with 360 passes, zero failures and one
existing TODO for justified lines. The three portable CTests, release
engineering check and PowerShell regression test passed. The synthetic
nested case retained all 90 lines. Removing whitespace from text joined
across pages gave identical strings before and after the change for
both tika-017097 and GettingStarted.

## Linux speed and memory

Same generated report and environment as in the December report. Each
pair ran main first in `perf-probe.mjs` with `LEANDOC_MEM=1`. First
screen pairs ran the candidate first and timed visibility in the DOM.
All render runs produced 1,000 pages. The intermediate heading and
nested table build passed 358 reader tests and the November performance
check. Across seven pairs each, first screen went from 918 to 906 ms,
render from 1818 to 1837 ms and private memory from 277.4 to 278.8 MiB.
Main maxima for render and private memory were 1981 ms and 279.5 MiB.

The final code ran nine render pairs with main first and seven separate
first-screen pairs with the branch first. Medians were 1825 vs 1826 ms,
278.3 vs 278.8 MiB private, 22 vs 22 MiB JS heap and 924 vs 949 ms
to the first visible page. Highest main render and memory readings
were 1961 ms and 279.8 MiB. Three branch samples reached 321 to
322.9 MiB, prompting a second run in reverse order.

In seven more render pairs, branch first, medians were 1785 vs
1823 ms and 278.0 vs 277.5 MiB. Main reached 321.8 MiB and the branch
peaked at 279.2 MiB. All four readings above 320 MiB occurred in the
second run of a pair. This does not isolate their cause. Seven more
first-screen pairs, main first, gave 949 vs 907 ms.

| All runs, median (range) | Main | #86 |
|---|---:|---:|
| First visible page, 14 pairs, ms | 931 (847–1065) | 922.5 (863–1100) |
| Full render, 16 pairs, ms | 1818 (1680–1961) | 1824.5 (1720–1967) |
| Private memory, 16 pairs, MiB | 278.2 (276–321.8) | 278.3 (275.4–322.9) |
| JS heap, MiB | 22 | 22 |

The final code passes the November gate. The full-render median rose
6.5 ms and private memory rose 0.1 MiB. First-screen results change
direction with run order. There is no reliable evidence of a speedup.

## Why poi-bug65649 is slow

This is a table workload. The 1,000-page speed fixture uses explicit page
breaks and does not exercise the same path. In the original file the
12,583,832-byte document XML has 370,315 elements including 15,935
paragraphs, 13,367 cells, 2,304 rows and 3,687 vertical merge tags. Three
tables have 371, 480 and 948 rows. The reader lays out text and breaks
tables across pages even where Word has left no usable saved break.

With `LEANDOC_PROFILE=1`, the Linux run of dcbd3b8 took 23.94 s.
The CPU profile attributes 10.32 s to splitPage. Inside that time,
4.92 s fell under the final article height adjustment and last-row
check, 2.14 s under initial page layout and 1.60 s under refilling the
page. The last-row check reads geometry after the article height changes,
forcing browser layout. The browser also processes earlier layout
changes during this check.
Outside splitting, docx-preview work took about 5.39 s and matching Word
line metrics took 3.41 s. These are inclusive samples, not separate
timers to add up. A #85 profile similarly spent 8.19 s of 22.08 s in
splitPage, including 4.50 s at the article check.

Two diagnostic copies of the staged assets isolate the cost.

- Bypassing pagination after line measurement took 10.79 s and left
  just 38 initial pages in place of 178. This cannot display the document
  correctly and was never scored.
- Reducing the continuation queue chunk from 80 to 32 rows took 19.93 s.
  The splitPage sample fell to 7.66 s, including 3.01 s at the article
  check. There were 178 pages again, but the reported JS heap was 73.1
  instead of 48.1 MiB. These are single profiled runs. They establish
  a candidate for reducing repeated layout, not a safe new chunk size.
  Neither experiment ships.

The profiling results explain substantial time on Linux. The same
40 seconds on Windows for main and #85 rules out a new slowdown caused
by #85 in that comparison. Only a Windows profile can attribute the
time on that machine. Look for splitPage, isOver and getClientRects
versus docx-preview loading and matchWordLines. If splitting dominates,
measure a smaller live row set next. If loading or text metrics dominate,
a queue change alone cannot address the main cost.

## Reproducing the Windows checks

Use the same Release inspector, Chromium, verified corpus and seed 802
split as for #85. Check out this branch and leave LEANDOC_ASSETS unset.
Use the existing longer fake-host wait on this PC or the supplied Node
preload for the two reader probes. Leave macros and link updates off.
The following uses a fresh output folder at the repository root.

```powershell
$p = (Resolve-Path tests/reader/parity).Path
$d = (Resolve-Path tests/parity-corpus/cache).Path
$out = (New-Item -ItemType Directory word-86-results).FullName
& "$p/word-rows.ps1" -File "$d/poi-bug65649.docx" -Table 20 | Out-File -Encoding utf8 "$out/rows20.txt"
& "$p/word-paragraphs.ps1" -File (Resolve-Path word-followup/contents-tab-check.docx).Path -Out "$out/tabs.json"
$docs = Get-ChildItem tests/parity-corpus/cache/*.docx | ForEach-Object { "tests/parity-corpus/cache/$($_.Name)" }
node --import ./word-followup/long-probe.mjs "$p/probe.mjs" "$out/reader.json" @docs
$env:LEANDOC_PROFILE = '1'
try {
    node --import ./word-followup/long-probe.mjs "$p/perf-probe.mjs" "$d/poi-bug65649.docx" *> "$out/poi-profile.txt"
} finally {
    Remove-Item Env:LEANDOC_PROFILE
}
```

The supplementary kit contains the synthetic document and a preload
that extends just the fake host's 30-second render wait to 120 seconds
in its Node process. For performance measurements, alternate the
two versions on the 1,000-page report with profiling off and
LEANDOC_MEM enabled. Time to the first visible page was not measured
on Windows.
