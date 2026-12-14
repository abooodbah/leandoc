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
