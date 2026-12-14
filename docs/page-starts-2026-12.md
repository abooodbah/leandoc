# Word page starts, December 2026

Measured main `4245d92` with the Release inspector, `probe.mjs` and
`compare.mjs`. All 38 files matched the SHA-256 values from `parity-contest`
(`e5a932b`). Use its fetch script too. The only reference was its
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

Debian 13 x86-64 VM, Xeon Platinum 8573C, two CPU quota, 8 GiB.
Node 24.22.3, Playwright Chrome Headless Shell 156.0.8078.4, scale 1.
The staged fonts are IBM Plex Sans, Sans Arabic, Serif and Mono.
System families include Liberation Sans, Serif and Mono, DejaVu, Noto
(including Sans and Serif CJK), Nimbus, Open Sans and OpenAI Sans.
No Microsoft Office fonts, Carlito or Caladea. Fontconfig resolves Arial
and Times New Roman to Liberation Sans and Serif, Calibri and Aptos to
OpenAI Sans, Cambria to Noto Serif and Consolas to DejaVu Sans Mono.
