# Seven FedRAMP page starts after #87

I repeated main at `782880d` and compared individual Word starts using
`compare.mjs --detail`, the 38 hash-checked files and the
[seed 802 split and Linux fonts](page-starts-2026-12.md). The scorer
looks for the text at the top of **any** reader page. Moving an already
matched start to the right page number improves placement without adding
a match.

| Platform and version | Scored /977 | Held out /319 |
|---|---:|---:|
| Windows with Calibri, #86 | 605 | 244 |
| Windows with Calibri, #87 (maintainer) | 612 | 253 |
| Linux without Calibri or Carlito, #87 | 615 | 249 |
| Linux plus row minimum | 616 | 249 |
| Linux plus standalone break | 616 | 249 |
| Linux plus title spacing, `f49ed57` | **621** | **249** |

On Linux the six gains are Appendix Q 6, Appendix G 7–10 and RAR High
9. No scored or held-out start was lost. Exact counts improved from
18 to 19 of 27 scored and stayed at 5 of 11 held out. The sum of
absolute page count errors fell from 12 to 11 scored and stayed at
16 held out. [PR #88](https://github.com/abooodbah/leandoc/pull/88)
records the alternating 1,000-page timings and memory measurements.

## Which changes moved the starts

I compared the [isolated #87 trials](contents-tabs.md) with both
versions. The triggers below are reproducible on Linux. The positions
are reader measurements in points. The maintainer's Windows results
identify the losses, but do not establish the same layout causes there.

- **SAP 14–16, three starts still missing.** Capping tab size alone
  reproduced all three losses. On main, pages 9–13 now start correctly.
  Table 3-3 fits its header and one blank row on page 12. This leaves
  one fewer 23.2 pt row above “IP Addresses Slated for Testing” on 13.
  “The SSP Appendix M…” now fits at 670.4–685.6, above the 693 limit.
  “Additional roles” and “Security controls” also start a page early.
  A trial that stopped trailing empty runs enlarging body text recovered
  all three but lost nine other SAP starts and reduced 34 pages to 33.
  I discarded it.
- **Appendix Q 6, recovered.** Removing a duplicate line after a
  manual break exposed a split in the Data at Rest table. Ref 4 had
  a 103.9 pt minimum, yet the reader left a 24.1 pt fragment on page
  5 and applied the minimum again on page 6. A minimum that fits on a
  fresh page now moves the row there. Text can still split when the
  minimum exceeds a whole page.
- **Appendix G 9, recovered.** Both the tab cap and stop order lost
  this start independently. Page 7 began one entry early. By page 9
  “Sign Here” came before “Name”. The contents title followed a manual
  break in its own paragraph. Removing its 18 pt top gap lets one more
  entry fit on page 6. This is a heuristic for directly spaced,
  unnumbered titles with both keep settings. Applying it to numbered
  headings too lost other starts. The exact gap in Word is unverified.
- **SSP 13, still missing.** Removing the duplicate line at the
  manual break before Introduction changes the split in the instructions
  for Table 3.1. The continuation now matches Word page 12. Table 3.1
  starts at 580.1 instead of 615.2. Its “FedRAMP Package ID” row ends
  at 688.1 with 3.4 pt left. It no longer starts a page. Its declared
  minimum is only 1.1 pt, so the Appendix Q fix does not apply.
- **Appendix G 38, Windows loss unconfirmed on Linux.** Windows went
  from 42 to 43 pages after #87. Linux went from 43 to 42 and gained
  this start while losing page 40. A Linux trace found an extra page
  35 containing only the break before “Alternate Processing Procedures”.
  The line carrying the break overflowed page 34. Suppressing that line
  while retaining the break brings Linux to Word's 41 pages and moves
  “Post Test Action Items” from 39 to 38. Consecutive breaks still
  produce intentional blank pages. This explains one extra Linux page.
  It does not establish why the Windows table split differently.

## Checks on Windows

Repeat `probe.mjs` and `compare.mjs --detail` with Calibri against #87
on the same split. Check all 253 held-out starts individually. The two
reader JSON files for Appendix G would show whether page 35 was empty
and what came before “Post Test Action Items”. Repeat the alternating
`perf-probe.mjs` check on `report-1000.docx` for Windows performance.

Use the following scripts from `tests/reader/parity` with the named file
as `-File`. Run each page or table number separately.

| Document | Word measurements | How to interpret them |
|---|---|---|
| fedramp-SAP-template.docx | `word-rows.ps1 -Table` 11 and 12, `word-page-blocks.ps1 -Page` 12–14, `word-paragraph-lines.ps1 -Needle "The SSP Appendix M, FedRAMP Integrated Inventory Workbook. is current"` | If both blank rows start on 13, check space left on 12. If only one does, compare the instruction box and body bottom. Two lines for the needle point to wrapping. One points to vertical placement. |
| fedramp-SSP-template.docx | `word-page-blocks.ps1 -Page` 11–13 and `word-rows.ps1 -Table` 10 and 11 | A lower Table 3.1 points to the preceding instructions or caption. With the same table top, compare row pitches and the body bottom to locate the missing 3.4 pt of clearance. |
| fedramp-SSP-AppG-ISCP.docx | `word-page-blocks.ps1 -Page` 6–9 and `word-paragraphs.ps1 -Out appg.json -Count 240` | Compare the title with the body top. A zero gap supports suppression. An 18 pt gap points instead to the steps between entries or their wraps. |
| fedramp-SSP-AppG-ISCP.docx | `word-page-blocks.ps1 -Page` 34–38 and `word-rows.ps1 -Table 44` (Table F.1) | Check the break before Alternate Processing Procedures. If Table F.1 starts at a different height, look upstream. If it starts at the same height, compare the Objectives and Activities and Results rows for a different wrap or split. |
