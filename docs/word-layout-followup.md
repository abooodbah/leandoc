# Word layout follow-up

PR #86 is rebased on #85's squash merge `614007a`. Throughout the
original comparisons, “main” means the earlier baseline `4245d92`.
The rebase preserved the complete file tree. The final reader code is
`dcbd3b8`. The 38 public files and seed 802 split match
[the December report](page-starts-2026-12.md). We repeated both Linux
baselines before changing the reader. The Calibri correction in #85
only runs when neither Calibri nor Carlito is available.

## Windows results with Calibri and Carlito

On December 14, 2026 the maintainer measured the pre-rebase #86 tree
on Windows 11 build 26300 with Microsoft 365 Word, Chromium headless
shell 1255 at scale 1 and a Release inspector. The only local change
extended the fake host's render wait from 30 to 240 seconds. The same
38 hash-checked files, seed 802 split and Word references were used.
Rescoring the supplied reader output reproduced the totals below.
Counts and errors list the scored set first.

| Version | Scored | Held out | Exact page counts | Absolute page count errors |
|---|---:|---:|---:|---:|
| Original main `4245d92` | 583/977 (59.7%) | 243/319 (76.2%) | 14/27 and 5/11 | 66 and 17 |
| #85, rerun as a control | 585/977 (59.9%) | 243/319 (76.2%) | 16/27 and 5/11 | 25 and 17 |
| #86 | **605/977 (61.9%)** | **244/319 (76.5%)** | **18/27 and 5/11** | **11 and 17** |

Compared with #85, #86 gained 27 scored starts and lost 7. It gained one held-out start and lost none.

| Document | Matched starts, #85 to #86 | Gained Word pages | Lost Word pages |
|---|---:|---|---|
| docx4j-DigitalSignatures | 11 to 18 | 9, 10, 14–18 | None |
| docx4j-GettingStarted | 37 to 42 | 8, 14, 15, 28, 29, 34, 37 | 41, 42 |
| docx4j-WordAddIn-walkthrough | 10 to 11 | 5 | None |
| docx4j-w15RepeatingSection (held out) | 7 to 8 | 8 | None |
| govuk-BDUK-ITT-Part2 | 31 to 32 | 8 | None |
| govuk-MSC-Core-Terms-EW | 45 to 51 | 31, 44, 45, 47, 48, 50, 65, 70, 82, 83, 84 | 12, 34, 35, 61, 75 |
| tika-017097 | 1 to 1 | None | None |

GettingStarted went from 52 to Word's 51 pages. Tika went from 3
to Word's 16 even though its matching starts did not increase on
Windows.

Ten alternating pairs on `report-1000.docx` swapped the run order each pair. All runs produced 1,000 pages.

| Windows median (range) | Original main | #86 |
|---|---:|---:|
| Full render, ms | 2886 (1828–3132) | 2865.5 (2766–3161) |
| Private memory, MiB | 293 (264–295) | 292 (264–295) |
| JS heap, MiB | 22 | 22 |

**Time to the first visible page was not measured on Windows.**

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

## The first three layout changes on Linux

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
the old 159 pt result and give 234.7 pt after the correction. The
Windows run returned all 141 rows of table 20. The measured header
was 234.7 pt and the number strip was 14.95 pt. Both agree with the
independent cell-line estimates.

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
confirmed both the line break and the horizontal position.
This recovered two scored starts and lost one. It lost the held-out
Appendix F start “Scope” on page 7. Making tab-only runs inherit the
surrounding size did not recover it. Both trials were discarded.
Appendix G still needs the start of page 7 at “4.1 Sequence of Recovery
Operations” and page 8 at “Appendix H”.

The maintainer rebuilt the test document and measured ten entries in
Word. A right stop followed by a nearer left stop sent the title to
the right stop, leaving the page number for the next line. With a
hanging indent the first tab went to the indent and both orders fit.
Changing the tab size or moving the right stop inside the margin did
not change the wrap. Positions and indents below are in twips.

| Entries | Right and left stops | Indent | Tab size | Lines, right first / left first |
|---|---|---|---:|---:|
| 1 and 2 | 9360 and 960 | Left 360 | 12 pt | 2 / 1 |
| 3 and 4 | 9360 and 960 | Left 450, hanging 450 | 12 pt | 1 / 1 |
| 5 and 6 | 9360 and 960 | Left 360 | 11 pt | 2 / 1 |
| 7 and 8 | 9000 and 960 | Left 360 | 12 pt | 2 / 1 |
| 9 and 10 | 9360 and 360 | Left 450, hanging 450 | 12 pt | 1 / 1 |

Word right-aligns “Scope” on the first line in Appendix G and puts
8 on the second. In Appendix F, entries 4.1 through 4.4 each take two
lines. The extra lines add about 60 pt to a page with other differences.

| Appendix F, pages 6 and 7, pt | Word | #86 on Windows |
|---|---:|---:|
| TABLE OF CONTENTS | 115.95 | 142.2 |
| Step between single-line level 1 entries | 19.65 | 21.57 |
| Introduction | 404.9 | 384.5 |
| Purpose | 552.6 | 532.2 |
| Scope at the start of page 7 | 115.95 | 141.0 |

The reader has an empty paragraph at 109 pt above the title. Its
16.58 pt line height fits the 12 pt tab run even though the text is
10.5 or 11 pt. The measurements suggest Word takes the text size.
The reader keeps 36 pt before “Scope”. This file has no saved breaks,
so the saved-heading rule does not apply. The empty paragraph and
page-top explanations are inferences from positions. Test them and
the tab-run height separately from tab order after this PR merges.

## Core Terms on Linux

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

## Linux results without Calibri or Carlito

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

On Windows, two unprofiled opens took 36.4 and 37.1 seconds for #85
and 36.8 and 36.0 seconds for #86. The #86 profile took 41.3 seconds.
The inclusive samples overlap. Splitting was the largest part on
both platforms.

| Windows profile | Time |
|---|---:|
| splitPage | 17.1 s |
| isOver, mostly getClientRects | 10.6 s |
| matchWordLines | 8.0 s |
| setSingleLines | 6.2 s |
| docx-preview load | 3.3 s |

Together getClientRects and getBoundingClientRect took about 42% of
the Windows run. Performance work on this file is a separate change.
