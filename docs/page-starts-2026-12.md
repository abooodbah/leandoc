# Word page starts, December 2026

Measured main `4245d92` with the Release inspector, `probe.mjs` and
`compare.mjs`. All 38 files matched the SHA-256 values from `parity-contest`
(`e5a932b`). Use its fetch script too. The only pagination reference was its
`word-public.json`. No test documents or Word results are included here.

November recorded totals but no split list or seed. Before measuring I
sorted the 38 basenames (including extension, original case) by ascending
SHA-256 of UTF-8 `802:<basename>`. Hold out the first 11. Starting at 0,
802 was the first seed with 319 held-out pages. Compare changes within this
run only. The same totals do not imply the same documents.

| Revision | Set | Matched starts | Exact counts | Sum of absolute count errors |
|---|---|---:|---:|---:|
| main | Scored | 527/977 (53.9%) | 12/27 | 83 |
| main | Held out | 242/319 (75.9%) | 5/11 | 21 |
| Calibri fallback | Scored | 570/977 (58.3%) | 15/27 | 67 |
| Calibri fallback | Held out | 244/319 (76.5%) | 5/11 | 17 |
| Both fixes | Scored | 572/977 (58.5%) | 16/27 | 26 |
| Both fixes | Held out | 244/319 (76.5%) | 5/11 | 17 |

Debian 13 x86-64 VM, Xeon Platinum 8573C, two CPU quota, 8 GiB.
Node 24.22.3, Playwright Chrome Headless Shell 156.0.8078.4, scale 1.
The staged fonts are IBM Plex Sans, Sans Arabic, Serif and Mono.
System families include Liberation Sans, Serif and Mono, DejaVu, Noto
(including Sans and Serif CJK), Nimbus, Open Sans and OpenAI Sans.
No Microsoft Office fonts, Carlito or Caladea. Fontconfig resolves Arial
and Times New Roman to Liberation Sans and Serif, Calibri and Aptos to
OpenAI Sans, Cambria to Noto Serif and Consolas to DejaVu Sans Mono.

## What changed

1. **Fallback width** (d99e852, 75ba72a, 3bd8414). With neither Calibri nor Carlito,
   Chromium drew the reader's Calibri stack at 410.26 pt for the 12 pt
   sample in `word-widths.ps1`. The existing Word 365 result is 372 pt.
   The reader now measures the actual stack once per pass and spreads the
   difference over the sample. It applies that spacing to runs with Latin
   letters and normal spacing. This recovers 54 scored starts and loses 11,
   plus 3 gains and 1 loss held out. It matches an average width. Individual
   words, styles and other font substitutes can still wrap differently.
2. **Vertical merges** (f2f539b, 2356dd7). Only a saved row break restored
   the merged cell on the next page. On automatic breaks a 528 px cell
   slid into a 96 px column in both failing tests. The continuation now
   gets its own span, including when a row itself splits. A merge taller
   than the page can split even if Chromium gives its first row a
   zero-height fragment past the edge. Shorter groups can move together.
   This gained 3 scored starts and lost 1, with no held-out changes.
   `govuk-MSC-Front-Sheet-EW` went from 42 pages to Word's 16. It regained
   starts 9 and 10 but lost 6. `govuk-BDUK-ITT-Part2` went from 73 to 59
   (Word 58), regaining 46.

Ignoring every empty row fragment cost three scored starts overall.
Ignoring them only at the top of a fresh page tied on starts. Neither
version is in the branch.

## Where the misses are

Each Word start counts once. Counts below combine the two sets. The two
fix effects above are measured by changing one thing at a time. Below,
the location or stage is observable. The underlying cause is a hypothesis
unless the evidence says otherwise. One early wrap can move many starts.

| Main | Both fixes | Evidence and likely cause, in order of remaining misses |
|---:|---:|---|
| 154 | 109 | A correct start disappears during pagination. Proven by bypassing the split pass in a diagnostic copy. The line, spacing or keep decision that first overflowed still needs checking. |
| 104 | 98 | Body paragraph start without a matching saved break. Check space around paragraphs, keep chains and preceding content. |
| 73 | 76 | Table paragraph start without a matching saved break. Check row height, repeated headers and cell padding. |
| 53 | 53 | Inside a body paragraph without a matching saved break. Check wrapping and line pitch. Core Terms accounts for 23. |
| 35 | 35 | Inside a table paragraph without a matching saved break. Check cell width, line pitch and row splitting. |
| 31 | 32 | Saved table marker at the Word start. A row can run past the foot before the marker, or several markers can share a row. |
| 20 | 20 | A complete reader page starts with the key but the two 80-character samples give unequal keys. Proven comparison effect, including leader dots on GettingStarted pages 2 and 3. Repeated keys cannot establish which page matched. |
| 18 | 17 | Key absent from joined reader text. Check fields, hidden text and reading order before blaming layout. |
| 15 | 15 | Repeated source text gives conflicting locations. Cause unknown. |
| 14 | 14 | Nested tables in `tika-017097`. All 14 starts are inside reader page 2. The row splitter can divide a paragraph but moves a nested table as a block. |
| 5 | 5 | No letters or digits in Word's sample. The scorer cannot match it. |
| 3 | 3 | Other saved body markers. Check section and column boundaries. |
| 2 | 3 | Contents styles without a matching saved break. Check tab wraps and vertical spacing. |
| **527** | **480** | **All misses** |

To reproduce the classification, first score normally. Check empty keys
and full-page prefixes, then compare with a temporary staged reader that
returns `pages` in place of `paginatePages(pages, serial)` in
`paginateMeasurable`. This leaves the long-document path alone. Never use
that copy for scoring. For the other misses, look for the key in joined
reader text, then in joined `w:t` text in document order, normalized as in
`compare.mjs`. Mark conflicting saved/unsaved or table/body hits ambiguous.
Use the first hit otherwise. Check nesting, a `w:lastRenderedPageBreak` at
the same normalized offset, contents style, then paragraph start vs interior.
These are source locations. A marker elsewhere can be stale or missing.

Of the 59 newly matched starts, 50 already matched on main before the
split pass. Of the 12 starts lost, 5 still match before splitting. Of
the 109 that disappear during pagination, 21 are in `poi-bug59058`
and 19 in `docx4j-GettingStarted`. For table drift, begin with
`poi-bug65649` (42 misses without matching markers in tables) and
`fedramp-SSP-template` (17).

In `poi-bug59058`, table 3 row 3 has 16 saved markers. The reader checks
even later markers against the current page, then clears the split flag
on the continuation. Processing one marker per cell at a time fixed a
synthetic three-page row but recovered no starts here. The text already
ran past the first break. That experiment was dropped. No line or row
height was inferred from the scores.

## Measurements to send back from Word

Use Microsoft 365 Word on Windows, with the same verified files. In
PowerShell at the repository root, run the following with the scripts on
this branch. Please send the text and JSON outputs and the Word build.
Keep macros and link updates disabled. Use a new output directory.

```powershell
$p = (Resolve-Path tests/reader/parity).Path
$d = (Resolve-Path tests/parity-corpus/cache).Path
$out = (New-Item -ItemType Directory word-checks).FullName

$f = "$d/poi-bug65649.docx"
& "$p/word-rows.ps1" -File $f -Table 20 > "$out/rows20.txt"
& "$p/word-page-blocks.ps1" -File $f -Page 141 > "$out/blocks141.txt"

$f = "$d/govuk-MSC-Core-Terms-EW.docx"
& "$p/word-paragraph-lines.ps1" -File $f -Needle "direct the Supplier to end the involvement" > "$out/terms31.txt"
& "$p/word-page-blocks.ps1" -File $f -Page 30 > "$out/terms30.txt"

$f = "$d/poi-bug59058.docx"
& "$p/word-paragraph-lines.ps1" -File $f -Needle "Subjects were participants" > "$out/row3.txt"
& "$p/word-paragraph-lines.ps1" -File $f -Needle "are synthetic chlorinated hydrocarbons" > "$out/body25.txt"

$f = "$d/docx4j-GettingStarted.docx"
& "$p/word-paragraphs.ps1" -File $f -First 130 -Count 50 -Out "$out/guide.json"
& "$p/word-page-blocks.ps1" -File $f -Page 7 > "$out/guide7.txt"

$f = "$d/fedramp-SSP-AppG-ISCP.docx"
& "$p/word-paragraphs.ps1" -File $f -First 100 -Count 100 -Out "$out/contents.json"
& "$p/word-page-blocks.ps1" -File $f -Page 6 > "$out/contents6.txt"

$f = "$d/tika-017097.docx"
& "$p/word-page-blocks.ps1" -File $f -Page 2 > "$out/nested2.txt"
& "$p/word-page-blocks.ps1" -File $f -Page 3 > "$out/nested3.txt"
```

Compare by text since Word can number paragraphs differently from the
XML. The dimensions below are browser measurements in points, taken with
`debug-eval.mjs`. They are reference values for comparison only.

- **poi-bug65649, table 20, pages 140 to 142.** The 141-row goods table
  starts with a five-column heading. The reader's header and number strip
  are 235.63 and 14.57 pt. Ignore row-top differences across pages.
  A header-only difference points to wrapping there. A recurring delta in
  whole rows points to padding or pitch. If heights agree, check the
  available body height and where Word splits the first battery row.
- **Core Terms, pages 30 and 31.** The reader gives the paragraph starting
  “direct the Supplier” two lines at 13.82 pt in a 420.36 pt box. Different
  line endings point to font width, indent or justification. Equal endings
  with different vertical steps point to pitch. If both agree, work back
  from the available room on page 30 and the previous keep chain.
- **poi-bug59058, table 3 row 3 across pages 7 and 8, then body pages
  24 and 25.** Compare “verify cases” and “incidence and PCB accumulation”
  at the breaks. The reader uses 16.85 pt pitch in the cell and 15 pt in
  the body. Different endings only inside the table implicate cell width.
  Different steps isolate line height. If both match, check space before
  the paragraph and how the earlier overflow consumes saved starts.
- **GettingStarted, pages 7 and 8.** The heading “Handling legacy binary
  .doc files” begins at 96 pt with a 72 pt margin. If Word places it at
  72 pt it drops the 24 pt gap. At 96 pt it keeps it. Otherwise compare
  the first body block and header. If the heading agrees, compare the
  lines down to “There is also”, which spills to reader page 8.
- **FedRAMP Appendix G, pages 6 to 8.** Follow the contents from the
  title through “4.1 Sequence of Recovery Operations” to “Appendix H”.
  Extra Word lines indicate a tab or wrap difference. Equal line counts
  but larger or smaller steps indicate pitch or paragraph spacing. Equal
  steps with a constant offset point to the preceding block or top margin.
- **tika-017097, pages 2 and 3.** If both begin inside the same nested
  table, the splitter needs to continue its inner rows. If they begin in
  different tables, split between child tables first. If Word shows
  separate floating blocks, check positioning before changing row logic.

## Opening the 1,000-page report

On the Debian VM above, I generated `report-1000.docx` with
`tests/perf/make_report.py` and alternated staged assets in
`tests/reader/parity/perf-probe.mjs`, a fresh browser each run.
`LEANDOC_MEM=1` sums private clean and dirty memory of the probe's
browser tree after three seconds. November's gate compares each candidate
median to the highest corresponding main run.

I timed the first screen separately by waiting from `openDocument` until
the reader pane was visible and contained a page, as in the reader's
1,000-page test. This is a DOM visibility check. It does not measure paint.

- Calibri alone, seven pairs. Median render 1751 to 1795 ms, private memory
  278.8 to 279.8 MiB. Main maxima were 1880 ms and 281.4 MiB.
- Both fixes with the first font probe, eleven pairs. Median render 1826
  to 1781 ms, private memory 279.1 to 280 MiB. One candidate run took
  4153 ms. More importantly, the first screen in seven separate pairs
  moved from 868 to 952 ms. I replaced the canvas measurement with the
  reader's existing contained font probe. All 38 documents retained
  identical page text.

Final code `3bd8414`, medians with full ranges. Main ran first in each
render pair, the branch first in each visibility pair.

| Measure | Pairs | Main | Both fixes |
|---|---:|---:|---:|
| First pages visible, ms | 9 | 840 (799 to 954) | 833 (822 to 1322) |
| Render, ms | 11 | 1744 (1671 to 2021) | 1757 (1677 to 1931) |
| Private memory, MiB | 11 | 278.8 (277.9 to 324.1) | 279.8 (276.8 to 324.4) |
| JS heap, MiB | 11 | 22 (22 to 22) | 22 (22 to 22) |

Both medians pass November's gate. The full render median rose by 13 ms
and private memory by 1 MiB. The first screen median fell by 7 ms but
the slowest first screen was on the branch. These runs do not establish
a speedup. The report retained 1,000 pages throughout.

`npm run test:reader` passed after each change. The last run had 355
passes, zero failures and the existing TODO on justified lines in the
last section. The Release inspector build, three core CTest checks and
`node scripts/Test-ReleaseEngineering.mjs` passed. No native host was built.
