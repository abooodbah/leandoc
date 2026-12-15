# Contents tabs and page tops

The main baseline is the squash merge of #86, `718b9df`. The final
reader is `592f935`. I verified all 38 file hashes against the manifest
and checked the [seed 802 split](page-starts-2026-12.md) against the
public Word results. I used the same inspector, Chromium, fonts and
scale as in the December Linux run. Neither Calibri nor
Carlito is installed. The maintainer's Windows control for #86 used
both. The maintainer also verified UTF-8 output and a clean Word exit
with the revised row probe in Windows PowerShell 5.1.

| Baseline | Scored starts | Held-out starts | Exact counts, scored and held out |
|---|---:|---:|---:|
| Linux, repeated | 601/977 | 245/319 | 18/27 and 5/11 |
| Windows, #86 | 605/977 | 244/319 | 18/27 and 5/11 |

## Reproduction

Four separate reader tests failed on main. The [Word measurements](word-layout-followup.md)
confirm that putting the right stop first wraps the page number unless
the first tab goes to a hanging indent. I tested the three vertical
differences in Appendix F separately.

- The manual page break before the contents title has a formatting-only
  run after it. The same paragraph index appears on both pages 5 and 6.
- A 12 pt tab raises a line of 11 pt text from 20.28 to 22.11 CSS pixels
  in the synthetic case.
- Without a saved break the heading still keeps its 36 pt margin on
  the overflow page. The test also checked the first page and a manual
  break.

## Which changes helped

Each row uses the same 38 files and `compare.mjs --detail`. Gains and
losses refer to individual Word page numbers within each file, compared
with main. The four single-change trials each started from main.

| Linux trial | Scored /977 | Gained / lost | Held out /319 | Gained / lost |
|---|---:|---:|---:|---:|
| Main | 601 | 0 / 0 | 245 | 0 / 0 |
| Terminal break only | 612 | 14 / 3 | 245 | 0 / 0 |
| Cap tab size only | 605 | 8 / 4 | 249 | 4 / 0 |
| Stop order only | 602 | 2 / 1 | 244 | 0 / 1 |
| Drop space before kept headings on overflow only | 582 | 1 / 20 | 247 | 2 / 0 |
| Terminal break and tab size | 614 | 20 / 7 | 249 | 4 / 0 |
| **Both plus stop order** | **615** | **21 / 7** | **249** | **4 / 0** |
| All four | 596 | 22 / 27 | 251 | 6 / 0 |

The retained set has 18/27 and 5/11 exact page counts. Absolute page
count errors total 12 and 16, compared with 12 and 17 on main. The
four held-out gains are pages 2 through 5 of DHSC conditions for goods
and services. BDUK Part 2 Appendix 2 moves from 36 to 35 pages against
Word's 34. The seven scored losses are Appendix Q page 6, Appendix G
pages 9 and 40, SAP pages 14 to 16 and SSP page 13.

**Manual break.** Only empty runs after a final manual break are
discarded. The test also checks that later text and an intentional
blank paragraph survive. In Appendix F the title moves from 142.2 to
123 pt on page 6. Word reports 115.95 pt. The reader still keeps
18 pt of explicit space before the title.

**Tab size.** Forcing every single-tab run to inherit the surrounding
size gave 606 and 249 in isolation, but also enlarged small tabs.
DigitalSignatures grew from 22 to 23 pages against Word's 21.
Capping the tab at the paragraph's text size avoids that extra page.
The step between the first two level 1 entries in Appendix F drops
from 21.57 to about 20.2 pt. Word reports 19.65 pt. The test covers
a smaller tab and a larger run containing text too.

**Stop order.** Sorting a directly specified right stop followed by a
nearer left one made the first tab stop too early. The reader now uses
the right stop in this pair unless a hanging indent intervenes. When
the next default stop leaves no space for the number, the last tab
moves with it and aligns the number on the new line. All ten entries
from the maintainer's Word fixture match the measured line counts,
including the stop 18 pt inside the margin.

Stop order alone loses “Scope” on Appendix F page 7. After removing
the empty continuation and capping tab size, all four second-level
entries wrap, “Scope” still starts page 7 and stop order adds a scored
start on Appendix G page 31. Appendix G now has 17 matched starts
instead of 11. On pages 7 and 8 the reader still starts one contents
entry early, at “4 Recovery” and “Appendix G” respectively.

**Overflow spacing, discarded.** The trial dropped the top margin of
a paragraph with both keep-lines and keep-next when moved to a new
page by overflow. The synthetic test kept the first page and a manual
break as controls. “Scope” moved from 141 to 105 pt, overshooting
Word's 115.95 pt. Appendix F gained pages 8 and 9. The trial cost 19
net scored starts both alone and on the other three fixes. The loss
spans RAR High, SAP, SAR and SSP. The positions in Appendix F alone
do not establish when Word drops the space.

## Opening cost

The generated 1,000-page report has 999 manual breaks, all at the ends
of their paragraphs. The final reader skips checking for empty runs
when nothing follows the break. The [PR comparison](https://github.com/abooodbah/leandoc/pull/87)
records first visible page, full render, private memory and JS heap.
It uses `perf-probe.mjs` on `report-1000.docx`, swapping run order
each pair. A wrapper times the first visible section in the reader
pane. Measurements use the Debian 13 VM (Xeon Platinum 8573C, two
CPU quota, 8 GiB), Node 24.22.3 and Chrome Headless Shell 156.0.8078.4.

## Windows checks still useful

The Windows numbers above are the control. To measure this revision
with Calibri, repeat `probe.mjs` and `compare.mjs --detail` on the
same split. Compare the individual held-out matches with #86. Repeat
the alternating 1,000-page probe for Windows performance. The #86
Windows run did not time the first visible page.

The scripts for the following measurements are in `tests/reader/parity`.

- Run `word-page-blocks.ps1 -File <path> -Page N` for
  `fedramp-SSP-AppF-RoB.docx` pages 6 and 7,
  `fedramp-RAR-High-template.docx` page 25 (“Capability Readiness”)
  and `fedramp-SSP-template.docx` page 40 (“Information Security
  Policies and Procedures”). Pair with
  `word-paragraphs.ps1 -File <path> -Out <file.json> -Count 1400`
  once per file. Compare the first heading's top with the body
  rectangle, its space before and the top of the next paragraph.
  A shared body top at 115.95 pt in Appendix F would point to header
  or margin geometry. A gap equal to the space before would show Word
  keeps it. A near-zero gap would support suppression. If the other
  files suppress it too, check the content before the next break for
  compensating line or table errors.
- For `fedramp-SSP-AppG-ISCP.docx` pages 6 to 8, run
  `word-paragraphs.ps1 -File <path> -Out appg.json -Count 240`.
  Compare the first entry on each page and the steps between adjacent
  entries. A constant offset suggests page-top spacing. An increasing
  difference suggests line height or paragraph spacing. A jump of one
  line would identify an entry to check for another wrap.
