# Contents tabs and page tops

The main baseline is the squash merge of #86, `718b9df`. I checked the
38 SHA-256 hashes and the [seed 802 split](page-starts-2026-12.md)
against the public Word results. The same inspector, Chromium, fonts
and scale as in the December Linux run were used. Neither Calibri nor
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
the first tab goes to a hanging indent. The three vertical differences
in Appendix F need separate checks.

- The manual page break before the contents title has a formatting-only
  run after it. The same paragraph index appears on both pages 5 and 6.
- A 12 pt tab raises a line of 11 pt text from 20.28 to 22.11 CSS pixels
  in the synthetic case.
- The first heading after automatic overflow keeps its 36 pt margin
  even without a saved break. First pages and manual breaks are controls.
