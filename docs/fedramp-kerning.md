# SAP line breaks and Appendix G's extra Windows page

I rescored the Windows reader files from the maintainer and ran main
(`4428222`) and the changes through `408a9c8` on Linux. These comparisons
use the original 38 files, [seed 802 split and Linux fonts](page-starts-2026-12.md),
and `compare.mjs --detail`. The Word references and scorer are unchanged.

| Version | Scored | Held out | Exact counts, scored and held out |
|---|---:|---:|---:|
| Windows with Calibri, #87 | 612/977 | 253/319 | 18/27 and 5/11 |
| Windows with Calibri, #88 | 618/977 | 253/319 | 18/27 and 5/11 |
| Linux without Calibri or Carlito, #88 | 621/977 | 249/319 | 19/27 and 5/11 |
| Linux, automatic kerning off where no part sets a threshold | 622/977 | 249/319 | 19/27 and 5/11 |
| Linux, also separate list labels from body text | **627/977** | **249/319** | 19/27 and 5/11 |

Windows #88 gained RAR High 9, Appendix G 7–10 and Appendix Q 6 with
no losses. This branch gained seven scored starts on Linux and lost
one. All 249 held-out matches survived individually. [PR #89](https://github.com/abooodbah/leandoc/pull/89)
records the alternating speed and memory checks.

## What changed

**SAP 15 and 16.** The Windows and Linux #88 runs had identical text
on all 34 pages. This document sets no kerning threshold. Chromium
still tightened pairs. A test with 24 pt text measured “AVAVAV” at
118.03 CSS pixels instead of the unkerned 138.66. With automatic kerning
off, “Any components…” on reader page 14 takes three lines instead of
two. “Additional roles…” moves to 15 and “Security controls…” to 16.
This establishes the effect on the reader. Word's line count for
“Any components…” would check whether it wraps for the same reason.

**SAP 34.** The lost match was a repeated passage. The scorer previously
found “role. <Insert IA Name> will access…” at the start of reader page
15. It now falls inside that page. Pages 33 and 34 are textually
unchanged. The second occurrence is still inside page 33.

**Core Terms.** Its only kerning threshold is in the numbering part.
Keeping the browser's positioning for list labels while leaving ordinary
text unkerned recovers 34, 35, 59, 61 and 75. The reader leaves mixed
run and style thresholds alone. It does not resolve them individually.

## Where the remaining differences start

**Appendix G.** Windows #88 now has 42 pages, Linux and Word 41. Two
manual breaks isolate the extra page. From “Notification Instructions”
up to “Key Personnel and Team Member Contact List”, Windows uses
23–30. Word and Linux use 23–29. All eight Windows pages have identical
text in #86 (22–29), #87 and #88. The [blank page removed in #88](fedramp-starts.md)
was later in the document.

On page 23 Windows moves the entire “Recovery” heading and paragraph
to 24. Linux fits the heading and two lines. Word fits more text,
starting 24 with “operational capabilities…”. A trial removing space
above all kept headings after standalone breaks recovered this start
on Linux but lost other starts in Appendix G, RAR and SSP. I discarded
it. The paragraph font here is Arial. The files alone cannot establish
whether the difference is in wrapping, heading space or the header.

After the next hard break, Windows 31–37 have identical page text to
Linux 30–36. The split in Table F.1 is a separate problem. Windows
also fits “Post Test Action Items” at the foot of 38 and starts 39 at
“Lessons Learned”. Word and Linux start 38 at “Post Test Action Items”.

**SAP 14 and SSP 13.** The relevant Windows and Linux #88 page texts
agree. In Linux the SAP inventory sentence ends 7.4 pt above the limit.
The SSP Package ID row fits by 3.4 pt. Applying missing first-row and
alternating table styles moved neither start and lost ten scored starts
across the FedRAMP trials. I discarded it. A fixed allowance at the
bottom would be guesswork.

## Windows checks

Repeat the 38-file comparison with Calibri against #88, checking each
of its 253 held-out starts, and the alternating 1,000-page probe.
The following scripts are in `tests/reader/parity`. Pass the indicated
file with `-File` and run each page or table number separately.

- **fedramp-SAP-template.docx**

  Run `word-paragraph-lines.ps1` with
  `-Needle "Any components that are being added to the inventory"` on
  page 14. Three lines support the new wrap. Two point to compensation
  for earlier vertical drift. Repeat with `-Needle "The SSP Appendix M, FedRAMP Integrated Inventory Workbook. is current"`.
  If that takes one line as in the reader, compare `word-rows.ps1 -Table`
  11 and 12 and `word-page-blocks.ps1 -Page` 12–14. Check whether one
  or both blank rows move to 13 and where the instruction box ends.
  Two lines would point to text width.
- **fedramp-SSP-template.docx**

  Run `word-page-blocks.ps1 -Page` 11–13
  and `word-rows.ps1 -Table` 10 and 11. A lower start for Table 3.1
  than the reader's 580.1 pt points to the instructions or caption.
  Otherwise compare the first three row heights, the Package ID row
  and the body bottom.
- **fedramp-SSP-AppG-ISCP.docx**

  Run `word-page-blocks.ps1 -Page` 23,
  24, 29 and 30, plus `word-paragraphs.ps1 -First 460 -Count 200 -Out appg.json`.
  Compare the top of “Notification Instructions”, lines in both
  instruction boxes, and the gap above “Recovery”. A constant offset
  suggests header or heading space. A step of one line points to the
  first different wrap. Run `word-rows.ps1 -Table 44` for Table F.1
  on pages 37–38 to separate a shifted table top from row height drift.

To compare Windows reader positions directly, run this PowerShell
snippet from the repository root with the usual inspector and assets
configured. It prints paragraph identifiers, top and bottom in points
and a text prefix on the affected US Letter pages.

```powershell
$expr = @'
Array.from(document.querySelectorAll('section.docx')).slice(22,30).map((page,i)=>{
  page.classList.remove('ld-lazy')
  const rect=page.getBoundingClientRect(), pt=612/rect.width
  const y=n=>Math.round((n-rect.top)*pt*10)/10
  return [i+23,...Array.from(page.querySelectorAll('header,article p,footer'),p=>{
    const r=p.getBoundingClientRect()
    return [p.className.match(/ld-pi-\d+/)?.[0]||p.tagName,y(r.top),y(r.bottom),
            p.textContent.trim().slice(0,36)]
  })]
})
'@
node tests/reader/parity/debug-eval.mjs tests/parity-corpus/cache/fedramp-SSP-AppG-ISCP.docx $expr
```

Linux page 23 has a header ending at 112.3 pt. The first heading
starts at 136.3. Paragraphs 495, 500 and 502 take three, four and five
lines respectively. Paragraph 503 ends at 575.7. “Recovery” starts
at 616.5 and the footer starts at 691.7.
