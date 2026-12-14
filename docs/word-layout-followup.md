# Word layout follow-up

Based on #85 at `77cb903`. The 38 public files and seed 802 split are the
same as in [the December report](page-starts-2026-12.md). Repeated the
Linux baselines before changing the reader. The Windows results are from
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
the old 159 pt result and give 234.7 pt after the correction. The live COM
coordinates still need checking. For table 20 compare rows 1 and 2 with
the cell-line estimates of about 234.7 and 15 pt. A materially different
result means the reported text boundary does not track the cell edge.
Do not use that output as a row height in the reader.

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

For a controlled Windows check, use the six entries of the supplied
`contents-tab-check.docx` with `word-paragraphs.ps1`. Compare successive
tops through the final End paragraph. Entries 1 and 2 swap stop order.
Entries 3 and 4 repeat that pair with the level 1 hanging indent. Entries
5 and 6 repeat the first pair with an 11 pt tab in place of the 12 pt
tab. Wrapping confined to odd entries supports stop order. A difference
confined to a pair implicates indentation or tab size. If none wrap,
check field and hyperlink positioning in the original document.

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
