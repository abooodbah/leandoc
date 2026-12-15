# Kerning in body text and fixed tables

I rescored the Windows reader files from the maintainer and ran main
(`4428222`) and the changes through `f9ea33a` on Linux. These comparisons
use the original 38 files, [seed 802 split and Linux fonts](page-starts-2026-12.md),
and `compare.mjs --detail`. The Word references and scorer are unchanged.

| Version | Scored | Held out | Exact counts, scored and held out |
|---|---:|---:|---:|
| Windows with Calibri, #87 | 612/977 | 253/319 | 18/27 and 5/11 |
| Windows with Calibri, #88 | 618/977 | 253/319 | 18/27 and 5/11 |
| Windows with Calibri, `6159064` before the table fix | **624/977** | **253/319** | 17/27 and 5/11 |
| Linux without Calibri or Carlito, #88 | 621/977 | 249/319 | 19/27 and 5/11 |
| Linux, automatic kerning off where no part sets a threshold | 622/977 | 249/319 | 19/27 and 5/11 |
| Linux, also separate list labels from body text | 627/977 | 249/319 | 19/27 and 5/11 |
| Linux, also preserve kerning in fixed tables | **627/977** | **249/319** | 19/27 and 5/11 |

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

## SAR on Windows

Rescoring the two Windows files from the maintainer confirms all seven
SAP and Core Terms gains. At `6159064`, SAR grew from Word's 35 pages
to 36. It gained start 28 but lost 35. The starts through 26 agree
between the two reader runs. Page 26 itself ends 117 characters earlier.

The Windows files contain page text without line rectangles or glyph
advances. The DOCX requests Arial here. On Linux I compared automatic
and disabled kerning in each paragraph of reader page 26 using
Liberation Sans. The identifiers below are the reader's paragraph indices.

- **482**, the single 11 pt italic run starting “Validate all false
  positives” in table 27, is the likely trigger. Removing kerning on
  “Te” in “Testing” and “T.” in “RET.” widens line two from 453.16 to
  455.18 pt in a 455.26 pt column. That leaves only 0.08 pt on Linux.
- **472** (“Title”) changes width but has ample room. **485** (validated
  false positives) changes line endings and stays at three lines.
  **487** (scanner name) stays at six. In **490**, the workbook link
  and the following italic run change width. The paragraph still has
  five lines. These are the only changed widths I measured on this page.
- In a diagnostic copy I reduced the available width of **482 alone**
  by 0.25 pt. It then needed a third line with kerning disabled. Only
  four lines of 490 could fit. Widow control keeps two together on the
  next page, so page 27 starts at line four, “if the discrepancy…”.
  Every page's text from 26 through 36 matched the Windows regression.
  This experiment isolates a sufficient cause. The actual Windows line
  widths still need checking.
- Preserving automatic kerning in fixed tables kept that same experiment
  at 35 pages. Every page from 26 to 35 matched Windows main. There
  is no width adjustment in the reader. The table exception preserves
  main's behavior where the columns cannot expand. All 38 ordinary
  Linux outputs still have identical page text to `6159064`.

Word starts 27 at “inventory workbook…”, one line **earlier** than the
regressed reader, while main starts at “Delete this…”. Restoring main's
page count leaves this local difference. The start alone cannot tell
us Word's line count for the earlier instruction.

### Verify the table fix on Windows

Repeat the parity comparison against `4428222` with Calibri. Check for
35 pages in fedramp-SAR-template.docx, the same SAP and Core Terms gains
and every one of the 253 held-out starts. For the reader's actual run
widths on the updated branch, run the following in PowerShell from the
repository root. The output compares automatic and disabled kerning
on the same page after layout. An extra line in 482 with kerning off
would confirm the trigger. If its height stays the same, check the
other changed paragraphs for the first height difference.

```powershell
$expr = @'
(()=>{
  const page=document.querySelectorAll('section.docx')[25]
  page.classList.remove('ld-lazy')
  const pt=612/page.getBoundingClientRect().width
  const results=[]
  for(const p of page.querySelectorAll('article p')){
    if(!p.textContent.trim()) continue
    const measure=mode=>{
      const previous=p.style.fontKerning
      p.style.fontKerning=mode
      const r=document.createRange()
      r.selectNodeContents(p)
      const widths=Array.from(r.getClientRects(),b=>+(b.width*pt).toFixed(2))
      const height=+(p.getBoundingClientRect().height*pt).toFixed(2)
      p.style.fontKerning=previous
      return {height,widths:[...new Set(widths)]}
    }
    const auto=measure('auto'),none=measure('none')
    if(JSON.stringify(auto)!==JSON.stringify(none))
      results.push([p.className.match(/ld-pi-\d+/)?.[0],p.textContent.slice(0,28),
        getComputedStyle(p).fontKerning,auto,none])
  }
  return results
})()
'@
node tests/reader/parity/debug-eval.mjs tests/parity-corpus/cache/fedramp-SAR-template.docx $expr
```

For Word pages 26–27, compare `word-page-blocks.ps1 -Page` 26 and 27
and `word-rows.ps1 -Table` 27 and 28 on the same file. Run
`word-paragraph-lines.ps1 -Needle "Validate all false positives (FPs) identified."`
and repeat with `-Needle "The database scans must match"`. If Word
wraps the first instruction like main, compare where the second table
begins. A different wrap with the same table top points to text width.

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
