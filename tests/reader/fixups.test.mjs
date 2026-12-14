// Unit tests for the reader's pure modules, run directly in Node.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { createRequire } from "node:module";
import { mkdtempSync, readdirSync, readFileSync, rmSync } from "node:fs";
import os from "node:os";
import path from "node:path";
import { test } from "node:test";
import { fileURLToPath } from "node:url";

const require = createRequire(import.meta.url);
const repositoryRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const Fixups = require(path.join(repositoryRoot, "assets", "fixups.js"));
const Wording = require(path.join(repositoryRoot, "assets", "fidelity.js"));
const cases = JSON.parse(readFileSync(path.join(repositoryRoot, "tests", "reader", "cases.json"), "utf8"));

test("Symbol table covers its two printable ranges", () => {
  assert.equal(Fixups.SYMBOL[0x20], " ");
  assert.equal(Fixups.SYMBOL[0x61], "α");
  assert.equal(Fixups.SYMBOL[0x7e], "∼");
  assert.equal(Fixups.SYMBOL[0xb7], "•");
  assert.equal(Fixups.SYMBOL[0xa8], "♦");
  assert.equal(Fixups.SYMBOL[0xef], "⎪");
  assert.equal(Fixups.SYMBOL[0xf0], undefined);
  assert.equal(Fixups.SYMBOL[0xfe], "⎭");
});

test("Word's standard bullets map to Unicode", () => {
  const map = (text, font) => Fixups.mapBulletText(text, Fixups.symbolFontKey(font));
  assert.equal(map("", "Symbol"), "•");
  assert.equal(map("", "Wingdings"), "▪");
  assert.equal(map("", "Wingdings"), "➢");
  assert.equal(map("", "Wingdings"), "✓");
  assert.equal(map("", "Wingdings"), "❖");
  assert.equal(map("", "Wingdings"), "◻");
  assert.equal(map("", "Wingdings"), "●");
  assert.equal(map("§", "Wingdings"), "▪");
  assert.equal(map("l", "Wingdings"), "●");
  assert.equal(map("·", "Symbol"), "•");
  assert.equal(map("o", "Courier New"), "o");
  assert.equal(map("-", "Arial"), "-");
});

test("Unknown symbol characters in bullets fall back to a bullet", () => {
  assert.equal(Fixups.mapBulletText("", "webdings"), "•");
  assert.equal(Fixups.mapBulletText("", ""), "•");
  assert.equal(Fixups.mapBulletText("", ""), "•");
  assert.equal(Fixups.mapBulletText("x", "wingdings-other"), "•");
});

test("Numbering placeholders are kept", () => {
  assert.equal(Fixups.mapBulletText("%1.%2.", "wingdings"), "%1.%2.");
  assert.equal(Fixups.mapBulletText("%1", "wingdings"), "%1✓");
});

test("Font names decide whether a font is symbolic", () => {
  assert.equal(Fixups.symbolFontKey("Symbol"), "symbol");
  assert.equal(Fixups.symbolFontKey("'Symbol', Symbol"), "symbol");
  assert.equal(Fixups.symbolFontKey("Wingdings"), "wingdings");
  assert.equal(Fixups.symbolFontKey("Wingdings 2"), "wingdings-other");
  assert.equal(Fixups.symbolFontKey("Webdings"), "webdings");
  assert.equal(Fixups.symbolFontKey("Segoe UI Symbol"), "");
  assert.equal(Fixups.symbolFontKey(undefined), "");
});

test("Inline symbol text maps completely or reports what is missing", () => {
  assert.deepEqual(Fixups.mapSymbolText("", "wingdings"), { text: "✓", complete: true, changed: true });
  assert.equal(Fixups.mapSymbolText("abc", "symbol").text, "αβχ");
  const partial = Fixups.mapSymbolText("", "webdings");
  assert.equal(partial.complete, false);
  assert.equal(Fixups.mapSymbolText("plain", "").changed, false);
});

test("A nonbreaking hyphen stays in the text of a compound word", () => {
  const children = [{ type: "text", text: "north" }, { type: "noBreakHyphen" }, { type: "text", text: "bound" }];
  const paragraph = { type: "paragraph", children: [{ type: "run", children }] };
  Fixups.prepareModel({ documentPart: { body: { children: [paragraph] } }, parts: [] });
  assert.deepEqual(children[1], { type: "text", text: "\u2011" });
});

test("Missing fonts get fallbacks after the document's family", () => {
  assert.equal(Fixups.withFontFallback("Calibri"), "Calibri, Carlito, sans-serif");
  assert.equal(Fixups.withFontFallback("'Times New Roman'"), "'Times New Roman', \"Liberation Serif\", Tinos, Times, serif");
  assert.equal(Fixups.withFontFallback("Unknown Font"), "Unknown Font");
  assert.equal(Fixups.withFontFallback("var(--docx-minorHAnsi-font)"), "var(--docx-minorHAnsi-font)");
  assert.equal(Fixups.withFontFallback("Calibri, Carlito, sans-serif"), "Calibri, Carlito, sans-serif");
});

test("Paragraph alignment becomes logical", () => {
  assert.equal(Fixups.logicalTextAlign("left"), "start");
  assert.equal(Fixups.logicalTextAlign("right"), "end");
  assert.equal(Fixups.logicalTextAlign("center"), "center");
  assert.equal(Fixups.logicalTextAlign("justify"), "justify");
});

test("Arabic number formats get counter styles", () => {
  assert.equal(Fixups.mapNumberFormat("hindiNumbers"), "arabic-indic");
  assert.equal(Fixups.mapNumberFormat("arabicAlpha"), "ld-arabic-alpha");
  assert.equal(Fixups.mapNumberFormat("decimal"), "decimal");
});

test("Only http, https, and mailto links stay links", () => {
  assert.deepEqual(Fixups.classifyHref("https://example.com/a"), { kind: "external", href: "https://example.com/a" });
  assert.deepEqual(Fixups.classifyHref(" http://example.com "), { kind: "external", href: "http://example.com/" });
  assert.deepEqual(Fixups.classifyHref("mailto:reader@example.com"), { kind: "external", href: "mailto:reader@example.com" });
  assert.deepEqual(Fixups.classifyHref("#_Toc123"), { kind: "internal", anchor: "_Toc123" });
  for (const blocked of ["javascript:alert(1)", "JaVaScRiPt:alert(1)", "java\tscript:alert(1)", "file:///etc/passwd",
    "data:text/html,hi", "vbscript:x", "relative/path.docx", "", "#", "https://", "mailto:", "ms-word:ofe|u|x", "\\\\server\\share"]) {
    assert.equal(Fixups.classifyHref(blocked).kind, "blocked", blocked);
  }
});

test("mailto links keep only their addresses and allowed parameters", () => {
  const href = (raw) => Fixups.classifyHref(raw).href;
  assert.equal(href("MAILTO:a@example.com"), "mailto:a@example.com");
  assert.equal(href("mailto:a@example.com?subject=Hi&attach=/home/u/.ssh/id_rsa&body=x"),
    "mailto:a@example.com?subject=Hi&body=x");
  assert.equal(href("mailto:a@example.com?ATTACHMENT=%2Fetc%2Fpasswd&CC=b@example.com"),
    "mailto:a@example.com?CC=b@example.com");
  assert.equal(href("mailto:a b@example.com?subject=two words"),
    "mailto:a%20b@example.com?subject=two%20words");
  assert.equal(href("mailto:a@example.com#frag"), "mailto:a@example.com");
  assert.equal(href("mailto:?cc=b@example.com"), "mailto:?cc=b@example.com");
  for (const blocked of ["mailto:?attach=/etc/passwd", "mailto:?subject=x", "mailto:?cc="]) {
    assert.equal(Fixups.classifyHref(blocked).kind, "blocked", blocked);
  }
});

test("PAGE and NUMPAGES results become markers that each page fills in", () => {
  const text = (value) => ({ type: "text", text: value });
  const field = (charType) => ({ type: "run", fieldRun: true, children: [{ type: "complexField", charType }] });
  const paragraph = {
    type: "paragraph",
    children: [
      { type: "run", children: [text("Page ")] },
      field("begin"),
      { type: "run", fieldRun: true, children: [{ type: "instruction", text: " page \\* MERGEFORMAT " }] },
      field("separate"),
      { type: "run", children: [text("1")] },
      field("end"),
      { type: "run", children: [text(" of ")] },
      field("begin"),
      { type: "run", fieldRun: true, children: [{ type: "instruction", text: "NUMPAGES" }] },
      field("separate"),
      { type: "run", children: [text("9"), text("9")] },
      field("end"),
      field("begin"),
      { type: "run", fieldRun: true, children: [{ type: "instruction", text: " DATE " }] },
      field("separate"),
      { type: "run", children: [text("1 May")] },
      field("end")
    ]
  };
  const doc = { documentPart: { body: { type: "body", children: [] } }, parts: [{ rootElement: { type: "footer", children: [paragraph] } }] };
  const stats = Fixups.prepareModel(doc);
  assert.equal(stats.pageFields, 2);
  const rendered = paragraph.children.filter((run) => !run.fieldRun)
    .flatMap((run) => run.children.map((child) => child.text)).join("");
  assert.equal(Fixups.fillPageFields(rendered, 3, 12), "Page 3 of 121 May");
  assert.equal(Fixups.fillPageFields(rendered, 0, 0), "Page 1 of 91 May", "cached values when unknown");
});

// Minimal element objects in the shape of an XML DOM: localName, children,
// attributes.
function el(localName, children = [], attributes = {}) {
  return {
    localName,
    children,
    attributes: Object.entries(attributes).map(([name, value]) => ({ localName: name, value }))
  };
}

test("Body paragraphs pair with the core's indexes, skipping what docx-preview skips", () => {
  const p = () => el("p");
  const textBoxParagraph = el("p");
  const body = el("body", [
    el("p", [el("r", [el("drawing", [el("txbxContent", [textBoxParagraph])])])]),
    el("customXml", [p()]),
    el("tbl", [el("tblPr", [el("bidiVisual")]), el("tr", [el("tc", [p(), el("tbl", [el("tr", [el("tc", [p()])])])]), el("tc", [p()])])]),
    el("sdt", [el("sdtContent", [p(), el("tbl", [el("tblPr", [el("bidiVisual", [], { val: "0" })]), el("tr", [el("tc", [p()])])])])]),
    p(),
    el("sectPr")
  ]);
  const model = { children: [] };
  const paragraph = () => ({ type: "paragraph", children: [] });
  const cell = (...children) => ({ type: "cell", children });
  const table = (...rows) => ({ type: "table", children: rows });
  const row = (...cells) => ({ type: "row", children: cells });
  model.children = [
    paragraph(),
    table(row(cell(paragraph(), table(row(cell(paragraph())))), cell(paragraph()))),
    paragraph(),
    table(row(cell(paragraph()))),
    paragraph()
  ];
  const result = Fixups.annotateBody(model, body);
  assert.equal(result.paired, true);
  assert.equal(result.paragraphs, 7);
  assert.equal(result.bidiVisualTables, 1);
  const classes = [];
  (function walk(children) {
    for (const child of children) {
      if (child.type === "paragraph") {
        classes.push(child.className);
      }
      walk(child.children || []);
    }
  }(model.children));
  // customXml's paragraph is index 1 for the core but never rendered.
  assert.deepEqual(classes, ["ld-p ld-pi-0", "ld-p ld-pi-2", "ld-p ld-pi-3", "ld-p ld-pi-4", "ld-p ld-pi-5", "ld-p ld-pi-6", "ld-p ld-pi-7"]);
  assert.equal(model.children[1].className, "ld-bidi-visual");
  assert.equal(model.children[3].className, undefined);
  assert.equal(Fixups.coreParagraphIndexes(body).has(textBoxParagraph), false);
});

test("Paragraphs inside mc:Fallback are skipped, as the core skips them", () => {
  const before = el("p");
  const fallbackParagraph = el("p");
  const after = el("p");
  const body = el("body", [
    before,
    el("AlternateContent", [el("Choice", [el("p")]), el("Fallback", [fallbackParagraph])]),
    after
  ]);
  const indexes = Fixups.coreParagraphIndexes(body);
  assert.equal(indexes.has(fallbackParagraph), false);
  assert.equal(indexes.get(before), 0);
});

test("Justified runs shrink their spaces by a quarter, as Word's justification does", () => {
  assert.equal(Fixups.JUSTIFY_SPACE_SHRINK, 0.25);
  // Times New Roman's space at 12 pt (16 px) is 4 px.
  assert.equal(Fixups.justifiedWordSpacing(4), -1);
  assert.equal(Fixups.justifiedWordSpacing(3.3333), -0.833);
  assert.equal(Fixups.justifiedWordSpacing(0), 0);
  assert.equal(Fixups.justifiedWordSpacing(NaN), 0);
});

test("Page-break rules resolve as Word resolves them: paragraph, style chain, defaults, then Word's default", () => {
  const pPr = (...children) => el("pPr", children);
  const flag = (name, value) => el(name, [], value === undefined ? {} : { val: value });
  const style = (id, basedOn, ...properties) => el("style", [
    ...(basedOn ? [el("basedOn", [], { val: basedOn })] : []),
    pPr(...properties)
  ], { type: "paragraph", styleId: id });
  const stylesRoot = el("styles", [
    el("docDefaults", [el("pPrDefault", [pPr()])]),
    style("Normal", null),
    style("NoWidow", "Normal", flag("widowControl", "0")),
    style("Inherits", "NoWidow"),
    style("Heading", "Normal", flag("keepNext"), flag("keepLines", "1"))
  ]);
  const p = (styleId, ...properties) => el("p", [pPr(...(styleId ? [el("pStyle", [], { val: styleId })] : []), ...properties)]);
  const xmlParagraphs = [
    p(null),                                  // nothing set: widow control on
    p(null, flag("widowControl", "0")),       // turned off on the paragraph
    p("NoWidow"),                             // off in its style
    p("Inherits"),                            // off in its base style
    p("NoWidow", flag("widowControl")),       // on again on the paragraph
    p("Heading"),                             // keep with next, keep lines
    p("Heading", flag("keepLines", "false"))  // keep lines turned off
  ];
  const body = el("body", xmlParagraphs);
  const model = { children: xmlParagraphs.map(() => ({ type: "paragraph", children: [] })) };
  const counts = Fixups.markPageBreakRules(model, body, stylesRoot, "Normal");
  assert.deepEqual(counts, { widowOff: 3, keepLines: 1, keepNext: 2 });
  assert.deepEqual(model.children.map((paragraph) => paragraph.className || ""), [
    "", "ld-widow-off", "ld-widow-off", "ld-widow-off", "", "ld-keep-lines ld-keep-next", "ld-keep-next"
  ]);
});

test("Document defaults set a page-break rule for paragraphs whose styles do not", () => {
  const stylesRoot = el("styles", [
    el("docDefaults", [el("pPrDefault", [el("pPr", [el("widowControl", [], { val: "0" })])])]),
    el("style", [el("pPr")], { type: "paragraph", styleId: "Normal" })
  ]);
  const xmlParagraphs = [el("p"), el("p", [el("pPr", [el("widowControl")])])];
  const model = { children: [{ type: "paragraph" }, { type: "paragraph" }] };
  Fixups.markPageBreakRules(model, el("body", xmlParagraphs), stylesRoot, "Normal");
  assert.deepEqual(model.children.map((paragraph) => paragraph.className || ""), ["ld-widow-off", ""]);
});

test("Page-break rules are left alone when the model and the XML do not pair", () => {
  const model = { children: [{ type: "paragraph" }] };
  const counts = Fixups.markPageBreakRules(model, el("body", [el("p"), el("p")]), el("styles"), "Normal");
  assert.deepEqual(counts, { widowOff: 0, keepLines: 0, keepNext: 0 });
  assert.equal(model.children[0].className, undefined);
});

test("Without XML the model order is used", () => {
  const model = { children: [{ type: "paragraph" }, { type: "paragraph", className: "x" }] };
  const result = Fixups.annotateBody(model, null);
  assert.equal(result.paired, false);
  assert.equal(model.children[1].className, "x ld-p ld-pi-1");
});

test("prepareModel fixes numbering, runs, symbols, styles, and theme fonts", () => {
  const doc = {
    numberingPart: {
      domNumberings: [
        { id: "1", level: 0, levelText: "", format: "bullet", rStyle: { "font-family": "Symbol" }, pStyle: { "text-align": "left" } },
        { id: "2", level: 0, levelText: "%1.", format: "hindiNumbers", rStyle: {}, pStyle: {} }
      ]
    },
    stylesPart: {
      styles: [
        { id: null, target: null, styles: [{ target: "span", values: { "font-family": "Calibri", "font-size": "11pt" } }] },
        { id: "Normal", target: "p", styles: [{ target: "p", values: { "text-align": "right" } }] }
      ]
    },
    themePart: { theme: { fontScheme: { majorFont: { latinTypeface: "Calibri Light" }, minorFont: { latinTypeface: "Cambria" } } } },
    documentPart: {
      body: {
        children: [{
          type: "paragraph",
          cssStyle: { "text-align": "left" },
          children: [
            { type: "run", cssStyle: { "font-family": "Wingdings" }, children: [{ type: "text", text: "" }] },
            { type: "run", cssStyle: {}, children: [{ type: "symbol", font: "Wingdings", char: 0xf0fc }] },
            { type: "run", cssStyle: { "font-family": "Arial" }, children: [{ type: "text", text: "plain" }] }
          ]
        }]
      }
    },
    parts: []
  };
  const stats = Fixups.prepareModel(doc);
  const [bullet, numbered] = doc.numberingPart.domNumberings;
  assert.equal(bullet.levelText, "•");
  assert.equal(bullet.rStyle["font-family"], Fixups.SYMBOL_FONT_STACK);
  assert.equal(bullet.pStyle["text-align"], "start");
  assert.equal(numbered.levelText, "%1.");
  assert.equal(numbered.format, "arabic-indic");
  // A level without a font gets none: docx-preview writes every key into CSS.
  assert.deepEqual(Object.keys(numbered.rStyle), []);
  assert.equal(doc.stylesPart.styles[1].styles[0].values["text-align"], "end");
  const defaults = doc.stylesPart.styles[0].styles;
  assert.equal(defaults[0].values["font-family"], "Calibri, Carlito, sans-serif");
  assert.deepEqual(defaults[1], { target: "p", values: { "font-family": "Calibri, Carlito, sans-serif", "font-size": "11pt" } });
  assert.equal(doc.themePart.theme.fontScheme.majorFont.latinTypeface, "Calibri Light, Carlito, sans-serif");
  const paragraph = doc.documentPart.body.children[0];
  assert.equal(paragraph.cssStyle["text-align"], "start");
  assert.equal(paragraph.children[0].children[0].text, "✓");
  assert.equal(paragraph.children[1].children[0].char, 0x2713);
  assert.equal(paragraph.children[2].cssStyle["font-family"], "Arial, \"Liberation Sans\", Arimo, Helvetica, sans-serif");
  assert.equal(paragraph.className, "ld-p ld-pi-0");
  assert.equal(stats.bullets, 1);
  assert.equal(stats.symbols, 2);
});

// Word formats the runs of a paragraph from its paragraph style. The linked
// character style ("Heading 1 Char") applies only to a run that names it.
// docx-preview added the linked style's run properties to every paragraph in
// the style; pandoc's reference document links Heading 1 (10 pt) to a 20 pt
// character style, so headings printed at twice Word's size.
test("A paragraph style does not take its linked character style's run properties", () => {
  const doc = {
    stylesPart: {
      styles: [
        { id: "Heading1", target: "p", linked: "Heading1Char", styles: [{ target: "span", values: { "font-size": "10pt" } }] },
        { id: "Heading1Char", target: "span", linked: "Heading1", styles: [{ target: "span", values: { "font-size": "20pt" } }] },
        { id: "Title", target: "p", linked: "TitleChar", styles: [] }
      ]
    },
    documentPart: { body: { children: [] } },
    parts: []
  };
  Fixups.prepareModel(doc);
  const [heading, character, title] = doc.stylesPart.styles;
  assert.equal(heading.linked, null);
  assert.equal(title.linked, null);
  // The character style itself is unchanged; a run that names it still gets 20 pt.
  assert.equal(character.linked, "Heading1");
  assert.equal(character.styles[0].values["font-size"], "20pt");
  assert.equal(heading.styles[0].values["font-size"], "10pt");
});

// Word prints 10 pt Times New Roman single spaced at an 11.52 pt pitch
// (measured on Word's PDF of make-columns-docx). docx-preview wrote
// lineRule="auto" spacing as a bare multiple of the font size.
// lineRule="atLeast" is the larger of a single line and the given height;
// docx-preview wrote it as their sum (calc(100% + Npt)).
test("Automatic line spacing scales Word's single line; at-least spacing takes the larger; exact is unchanged", () => {
  const paragraph = (lineHeight) => ({ type: "paragraph", cssStyle: { "line-height": lineHeight }, children: [] });
  const body = { children: [paragraph("1.00"), paragraph("1.50"), paragraph("2.00"), paragraph("12pt"),
    paragraph("calc(100% + 6pt)"), paragraph("calc(100% + 12.5pt)")] };
  const doc = {
    stylesPart: { styles: [{ id: "Normal", target: "p", styles: [{ target: "p", values: { "line-height": "calc(100% + 12pt)" } }] }] },
    documentPart: { body }, parts: []
  };
  Fixups.prepareModel(doc);
  const single = "var(--ld-line, 1.152)";
  assert.deepEqual(body.children.map((p) => p.cssStyle["line-height"]), [
    `calc(${single} * 1)`, `calc(${single} * 1.5)`, `calc(${single} * 2)`, "12pt",
    `max(calc(${single} * 1em), 6pt)`, `max(calc(${single} * 1em), 12.5pt)`
  ]);
  assert.equal(doc.stylesPart.styles[0].styles[0].values["line-height"], `max(calc(${single} * 1em), 12pt)`);
});

// Word's single line is the font's ascent, descent and line gap, measured in
// Word 365 (tests/reader/parity/word-line-pitch.ps1).
test("A font's single line is Word's for known fonts, the browser's for others", () => {
  assert.equal(Fixups.SINGLE_LINE, 1.152);
  assert.equal(Fixups.wordSingleLine("Times New Roman", 1.149), 1.152);
  assert.equal(Fixups.wordSingleLine("\"Aptos\"", NaN), 1.2212);
  assert.equal(Fixups.wordSingleLine("Calibri", 1.221), 1.2207);
  assert.equal(Fixups.wordSingleLine("segoe ui", 1.33), 1.3304);
  // A font Word was not measured with: the browser's measure when installed.
  assert.equal(Fixups.wordSingleLine("Some Installed Font", 1.18765), 1.1877);
  assert.equal(Fixups.wordSingleLine("Not Installed Font", NaN), 1.152);
  assert.equal(Fixups.wordSingleLine("", 0), 1.152);
});

// docx-preview writes the default paragraph style's run rules as
// ".docx p, p.docx_normal span", which never reaches the text of a paragraph
// that names no style; that text took the docDefaults size instead.
test("A paragraph that names no style is put in the default paragraph style", () => {
  const plain = { type: "paragraph", children: [] };
  const styled = { type: "paragraph", styleName: "Heading1", children: [] };
  const doc = {
    stylesPart: { styles: [
      { id: "Heading1", target: "p", styles: [] },
      { id: "Normal", target: "p", isDefault: true, styles: [] },
      { id: "DefaultParagraphFont", target: "span", isDefault: true, styles: [] }
    ] },
    documentPart: { body: { children: [plain, styled] } }, parts: []
  };
  Fixups.prepareModel(doc);
  assert.equal(plain.styleName, "Normal");
  assert.equal(styled.styleName, "Heading1");
});

test("Without a default paragraph style, unstyled paragraphs stay unstyled", () => {
  const plain = { type: "paragraph", children: [] };
  Fixups.prepareModel({ stylesPart: { styles: [{ id: "Normal", target: "p", styles: [] }] }, documentPart: { body: { children: [plain] } }, parts: [] });
  assert.equal(plain.styleName, undefined);
});

// The strut of a CSS line is the paragraph's own font. A 9 pt abstract style
// in a 10 pt document spaced its lines as 10 pt.
test("A paragraph style's run size becomes its paragraph size too, unless it sets one", () => {
  const doc = {
    stylesPart: { styles: [
      { id: "Abstract", target: "p", styles: [{ target: "span", values: { "font-size": "9pt" } }] },
      { id: "Caption", target: "p", styles: [{ target: "p", values: { "text-align": "center" } }, { target: "span", values: { "font-size": "8pt" } }] },
      { id: "Odd", target: "p", styles: [{ target: "p", values: { "font-size": "11pt" } }, { target: "span", values: { "font-size": "8pt" } }] },
      { id: "Plain", target: "p", styles: [{ target: "p", values: {} }] },
      { id: "Emphasis", target: "span", styles: [{ target: "span", values: { "font-size": "14pt" } }] }
    ] },
    documentPart: { body: { children: [] } }, parts: []
  };
  Fixups.prepareModel(doc);
  const [abstract, caption, odd, plain, emphasis] = doc.stylesPart.styles;
  assert.deepEqual(abstract.styles.find((s) => s.target === "p").values, { "font-size": "9pt" });
  assert.deepEqual(caption.styles.find((s) => s.target === "p").values, { "text-align": "center", "font-size": "8pt" });
  assert.equal(odd.styles.find((s) => s.target === "p").values["font-size"], "11pt");
  assert.deepEqual(plain.styles, [{ target: "p", values: {} }]);
  assert.equal(emphasis.styles.length, 1, "character styles are left alone");
});

// Word hyphenates only when settings.xml turns automatic hyphenation on.
test("Hyphenation follows the document's setting", () => {
  const run = () => {
    const paragraph = { type: "paragraph", cssStyle: { hyphens: "auto" }, children: [] };
    const none = { type: "paragraph", cssStyle: { hyphens: "none" }, children: [] };
    const style = { id: "Body", target: "p", styles: [{ target: "p", values: { hyphens: "auto" } }] };
    return { paragraph, none, style };
  };
  const make = (settings) => {
    const parts = run();
    const doc = { settingsPart: settings === undefined ? undefined : { settings },
      stylesPart: { styles: [parts.style] }, documentPart: { body: { children: [parts.paragraph, parts.none] } }, parts: [] };
    return { stats: Fixups.prepareModel(doc), ...parts };
  };
  const off = make(undefined);
  assert.equal(off.stats.autoHyphenation, false);
  assert.equal(off.paragraph.cssStyle.hyphens, undefined, "suppressAutoHyphens=0 alone does not hyphenate");
  assert.equal(off.style.styles[0].values.hyphens, undefined);
  assert.equal(off.none.cssStyle.hyphens, "none");
  assert.equal(make({}).stats.autoHyphenation, false);
  assert.equal(make({ autoHyphenation: false }).stats.autoHyphenation, false);
  // <w:autoHyphenation/> parses as null and means on.
  const empty = make({ autoHyphenation: null });
  assert.equal(empty.stats.autoHyphenation, true);
  assert.equal(empty.paragraph.cssStyle.hyphens, "auto");
  assert.equal(make({ autoHyphenation: true }).stats.autoHyphenation, true);
});

// Word's PDF of make-columns-docx puts the heading after the title, the table
// after a two-column section, and the text after the table where they would
// be without the empty paragraph that carries each continuous break.
test("An empty paragraph carrying a break into a continuous section takes no height", () => {
  const sectionBreak = (type, children = []) => ({ type: "paragraph", sectionProps: { type }, children });
  const text = (value) => ({ type: "run", children: [{ type: "text", text: value }] });
  const empty = sectionBreak("continuous", [{ type: "bookmarkStart", name: "x" }, { type: "run", children: [{ type: "text", text: "" }] }]);
  const beforeNextPage = sectionBreak("continuous");
  const withText = sectionBreak("continuous", [text("Last line.")]);
  const numbered = { ...sectionBreak("continuous"), numbering: { id: "1", level: 0 } };
  const last = sectionBreak("continuous");
  const body = {
    children: [empty, sectionBreak("nextPage"), beforeNextPage, withText, numbered, last],
    props: { type: "nextPage" }
  };
  // Each break's next section is the type of the following break, or of the body.
  body.children[1] = { type: "paragraph", sectionProps: { type: "continuous" }, children: [] };
  body.children[2] = { type: "paragraph", sectionProps: { type: "nextPage" }, children: [] };
  const stats = Fixups.prepareModel({ documentPart: { body }, parts: [] });
  const hidden = body.children.map((p) => (p.cssStyle && p.cssStyle.display) === "none");
  // empty -> next continuous: hidden. [1] -> next nextPage: shown. [2] -> next
  // continuous: hidden. withText and numbered: shown. last -> body nextPage: shown.
  assert.deepEqual(hidden, [true, false, true, false, false, false]);
  assert.equal(stats.sectionBreakParagraphs, 2);
});

test("A table of automatic width with no cell widths is fitted to its content", () => {
  const cell = (cssStyle) => ({ type: "cell", cssStyle, children: [] });
  const table = (cssStyle, cells) => ({ type: "table", cssStyle, columns: [{ width: "79.2pt" }, { width: "79.2pt" }], children: [{ type: "row", children: cells }] });
  const fitted = table({ width: "auto" }, [cell({}), cell(undefined)]);
  const unset = table({}, [cell({})]);
  const sized = table({ width: "auto" }, [cell({ width: "40pt" }), cell({})]);
  const fixed = table({ width: "auto", "table-layout": "fixed" }, [cell({})]);
  const wide = table({ width: "100%" }, [cell({})]);
  const stats = Fixups.prepareModel({ documentPart: { body: { children: [fitted, unset, sized, fixed, wide] } }, parts: [] });
  assert.equal(fitted.columns, undefined);
  assert.equal(unset.columns, undefined);
  assert.equal(sized.columns.length, 2);
  assert.equal(fixed.columns.length, 2);
  assert.equal(wide.columns.length, 2);
  assert.equal(stats.fittedTables, 2);
});

// docx-preview copied w:tblBorders to every cell: a three-line table got a
// rule under every row.
test("Table borders go on the table's edges, inside borders between cells", () => {
  const border = (val, sz = "8", color = "000000") => ({ val, sz, color });
  const tbl = (borders) => el("tbl", [
    el("tblPr", [el("tblBorders", Object.entries(borders).map(([name, attributes]) => el(name, [], attributes)))]),
    el("tr", [el("tc", [el("p")]), el("tc", [el("p")])]),
    el("tr", [el("tc", [el("p")]), el("tc", [el("p")])]),
    el("tr", [el("tc", [el("p")]), el("tc", [el("p")])])
  ]);
  const xml = el("body", [
    tbl({ top: border("single"), bottom: border("single") }),
    tbl({ top: border("single", "4"), left: border("single", "4"), bottom: border("single", "4"), right: border("single", "4"), insideH: border("dashed", "4", "FF0000"), insideV: border("nil") })
  ]);
  const cell = (cssStyle = {}) => ({ type: "cell", cssStyle, children: [{ type: "paragraph", children: [] }] });
  const modelTable = (header) => ({
    type: "table", cssStyle: {},
    cellStyle: { "border-top": "1pt solid black", "border-bottom": "1pt solid black", "padding-left": "5pt" },
    children: [
      { type: "row", children: [cell(header), cell(header)] },
      { type: "row", children: [cell(), cell()] },
      { type: "row", children: [cell(), cell()] }
    ]
  });
  const threeLine = modelTable({ "border-bottom": "0.5pt solid black" });
  const grid = modelTable();
  const result = Fixups.annotateBody({ children: [threeLine, grid] }, xml);
  assert.equal(result.borderedTables, 2);
  const sides = (table) => table.children.map((row) => row.children.map((c) =>
    ["border-top", "border-bottom", "border-left", "border-right"].map((name) => c.cssStyle[name] || "-").join(" | ")));
  assert.deepEqual(sides(threeLine), [
    ["1pt solid #000000 | 0.5pt solid black | - | -", "1pt solid #000000 | 0.5pt solid black | - | -"],
    ["- | - | - | -", "- | - | - | -"],
    ["- | 1pt solid #000000 | - | -", "- | 1pt solid #000000 | - | -"]
  ]);
  assert.deepEqual(sides(grid)[1], [
    "0.5pt dashed #FF0000 | 0.5pt dashed #FF0000 | 0.5pt solid #000000 | none",
    "0.5pt dashed #FF0000 | 0.5pt dashed #FF0000 | none | 0.5pt solid #000000"
  ]);
  // The table's own borders no longer reach every cell; padding still does.
  assert.equal(threeLine.cellStyle["border-top"], undefined);
  assert.equal(threeLine.cellStyle["padding-left"], "5pt");
});

test("A right-to-left table keeps docx-preview's borders", () => {
  const xml = el("body", [el("tbl", [
    el("tblPr", [el("bidiVisual"), el("tblBorders", [el("left", [], { val: "single", sz: "8" })])]),
    el("tr", [el("tc", [el("p")]), el("tc", [el("p")])])
  ])]);
  const cell = () => ({ type: "cell", cssStyle: {}, children: [{ type: "paragraph", children: [] }] });
  const table = { type: "table", cssStyle: {}, cellStyle: { "border-left": "1pt solid black" }, children: [{ type: "row", children: [cell(), cell()] }] };
  const result = Fixups.annotateBody({ children: [table] }, xml);
  assert.equal(result.bidiVisualTables, 1);
  assert.equal(result.borderedTables, 0);
  assert.equal(table.cellStyle["border-left"], "1pt solid black");
  assert.equal(table.children[0].children[1].cssStyle["border-left"], undefined);
});

test("A vertically merged cell takes the bottom border of the last row it covers", () => {
  const xml = el("body", [el("tbl", [
    el("tblPr", [el("tblBorders", [el("bottom", [], { val: "single", sz: "8" }), el("insideH", [], { val: "single", sz: "4" })])]),
    el("tr", [el("tc", [el("p")]), el("tc", [el("p")])]),
    el("tr", [el("tc", [el("p")]), el("tc", [el("p")])])
  ])]);
  const cell = (verticalMerge) => ({ type: "cell", verticalMerge, cssStyle: {}, children: [{ type: "paragraph", children: [] }] });
  const table = { type: "table", cssStyle: {}, cellStyle: {}, children: [
    { type: "row", children: [cell("restart"), cell()] },
    { type: "row", children: [cell("continue"), cell()] }
  ] };
  Fixups.annotateBody({ children: [table] }, xml);
  assert.equal(table.children[0].children[0].cssStyle["border-bottom"], "1pt solid black");
  assert.equal(table.children[0].children[1].cssStyle["border-bottom"], "0.5pt solid black");
});

// The page view puts each footnote on the page of its reference
// (reader.js placeNotes); both carry a bookmark it can find.
test("Footnote references and footnotes carry the reader's anchors", () => {
  const reference = { type: "footnoteReference", id: "3" };
  const run = { type: "run", children: [{ type: "text", text: "Text" }, reference] };
  const note = { type: "footnote", id: "3", children: [{ type: "paragraph", children: [] }] };
  const endnoteReference = { type: "endnoteReference", id: "4" };
  const doc = {
    documentPart: { body: { children: [{ type: "paragraph", children: [run, { type: "run", children: [endnoteReference] }] }] } },
    footnotesPart: { notes: [note] }, endnotesPart: { notes: [{ type: "endnote", id: "4", children: [] }] }, parts: []
  };
  Fixups.prepareModel(doc);
  assert.deepEqual(run.children[1], { type: "bookmarkStart", name: Fixups.NOTE_REFERENCE_ANCHOR + "3" });
  assert.equal(run.children[2], reference);
  assert.deepEqual(note.children[0], { type: "bookmarkStart", name: Fixups.NOTE_ANCHOR + "3" });
  assert.equal(doc.endnotesPart.notes[0].children.length, 0, "endnotes stay at the end, unanchored");
  assert.equal(doc.documentPart.body.children[0].children[1].children.length, 1);
});

test("Images resolve only to blob or data URLs", async () => {
  const doc = {
    loadDocumentImage: async (id) => (id === "ok" ? "blob:https://app.leandoc.invalid/1" : null),
    loadNumberingImage: async () => { throw new Error("missing"); },
    loadFont: async () => "blob:font"
  };
  Fixups.guardResources(doc);
  assert.equal(await doc.loadDocumentImage("ok"), "blob:https://app.leandoc.invalid/1");
  assert.equal(await doc.loadDocumentImage("gone"), Fixups.EMPTY_IMAGE);
  assert.equal(await doc.loadNumberingImage("x"), Fixups.EMPTY_IMAGE);
  assert.equal(await doc.loadFont("x"), null);
  assert.equal(await doc.loadAltChunk("x"), "");
});

test("Lists join with commas and 'and'", () => {
  assert.equal(Wording.joinList([]), "");
  assert.equal(Wording.joinList(["a"]), "a");
  assert.equal(Wording.joinList(["a", "b"]), "a and b");
  assert.equal(Wording.joinList(["a", "b", "c"]), "a, b, and c");
});

test("Fidelity sentences match the fixed wording", () => {
  for (const entry of cases.fidelity) {
    const info = Wording.describeFidelity({ features: entry.features });
    if (entry.text === null) {
      assert.equal(info, null, entry.id);
    } else {
      assert.equal(info.text, entry.text, entry.id);
      assert.equal(info.items.length, entry.features.length, entry.id);
    }
  }
});

test("Fidelity uses singular nouns for one and falls back to known nouns", () => {
  const info = Wording.describeFidelity({ features: [
    { code: "text-box", count: 1, notDisplayed: true },
    { code: "smart-art", count: 3, notDisplayed: true },
    { code: "chart", count: 0, notDisplayed: true }
  ] });
  assert.equal(info.text, "This document contains 1 text box and 3 SmartArt graphics that LeanDoc does not display.");
  assert.deepEqual(info.items.map((item) => [item.label, item.count, item.status]), [
    ["Text box", 1, "Not displayed"], ["SmartArt graphics", 3, "Not displayed"]
  ]);
  const notices = Wording.describeFidelity({ features: [{ code: "comments", count: 4, notDisplayed: false }] });
  assert.equal(notices.text, "This document contains comments (hidden).");
  assert.equal(notices.items[0].status, "Hidden");
});

test("Fallback pages say what the file is", () => {
  for (const entry of cases.fallbacks) {
    const info = Wording.describeFallback({
      ok: entry.ok !== false, kind: entry.kind, errorCode: entry.errorCode || "", errorMessage: entry.errorMessage || ""
    });
    assert.equal(info.message, entry.text, entry.kind);
  }
});

test("Editor labels read as an action", () => {
  assert.equal(Wording.editorActionLabel("Word"), "Open in Word");
  assert.equal(Wording.editorActionLabel("LibreOffice Writer"), "Open in LibreOffice Writer");
  assert.equal(Wording.editorActionLabel("Open in Pages"), "Open in Pages");
  assert.equal(Wording.editorActionLabel(""), "");
  assert.equal(Wording.editorActionLabel(undefined), "");
});

test("The reader's Content Security Policy is exactly SPEC section 4.4", () => {
  const spec = readFileSync(path.join(repositoryRoot, "docs", "SPEC.md"), "utf8");
  const block = /### 4\.4 Content Security Policy\s+```text\n([\s\S]*?)```/.exec(spec);
  assert.ok(block, "SPEC.md has the policy block");
  const expected = block[1].replace(/\s+/g, " ").trim();
  const html = readFileSync(path.join(repositoryRoot, "assets", "reader.html"), "utf8");
  const meta = /http-equiv="Content-Security-Policy"\s+content="([^"]+)"/.exec(html);
  assert.ok(meta, "reader.html has the policy meta element");
  assert.equal(meta[1], expected);
});

test("The stage script copies the runtime files and refuses source folders", () => {
  const script = path.join(repositoryRoot, "scripts", "stage-runtime-assets.mjs");
  for (const forbidden of [repositoryRoot, path.join(repositoryRoot, "assets"), path.join(repositoryRoot, "node_modules")]) {
    const result = spawnSync(process.execPath, [script, forbidden], { encoding: "utf8" });
    assert.notEqual(result.status, 0, forbidden);
  }
  const destination = mkdtempSync(path.join(os.tmpdir(), "leandoc-stage-"));
  try {
    const result = spawnSync(process.execPath, [script, destination], { encoding: "utf8" });
    assert.equal(result.status, 0, result.stderr);
    const list = (folder) => readdirSync(path.join(destination, folder)).sort();
    assert.deepEqual(readdirSync(destination).sort(), ["fidelity.js", "fixups.js", "fonts", "math.js", "reader.css", "reader.html", "reader.js", "vendor"]);
    assert.deepEqual(list("vendor"), ["docx-preview.min.js", "jszip.min.js"]);
    const css = readFileSync(path.join(repositoryRoot, "assets", "reader.css"), "utf8");
    const referenced = [...css.matchAll(/url\("\/fonts\/([^"]+)"\)/g)].map((match) => match[1]).sort();
    assert.deepEqual(list("fonts"), [...new Set(referenced)]);
  } finally {
    rmSync(destination, { recursive: true, force: true });
  }
});

test("Reader files contain no em dash and no banned wording", () => {
  const banned = /\u2014|ultra-lightweight|blazing fast|zero dependency|completely secure/i;
  const files = [
    ...["reader.html", "reader.css", "reader.js", "fixups.js", "fidelity.js", "math.js"].map((file) => path.join("assets", file)),
    ...readdirSync(path.join(repositoryRoot, "tests", "reader"))
      .filter((file) => /\.(mjs|json|md|py)$/.test(file))
      .map((file) => path.join("tests", "reader", file)),
    path.join("scripts", "stage-runtime-assets.mjs"),
    "THIRD_PARTY_NOTICES.md"
  ];
  for (const file of files) {
    const text = readFileSync(path.join(repositoryRoot, file), "utf8");
    // This file names the banned words in its own pattern.
    const pattern = file.endsWith("fixups.test.mjs") ? /\u2014/ : banned;
    assert.equal(pattern.test(text), false, file);
  }
});

// Word repeats the leading w:tblHeader rows on each page a table runs onto
// and keeps a w:cantSplit row whole; other rows break between lines.
test("Header rows and rows that must not split are marked for the page view", () => {
  const tr = (...properties) => el("tr", [el("trPr", properties), el("tc", [el("p")])]);
  const xml = el("body", [el("tbl", [
    tr(el("tblHeader")),
    tr(el("tblHeader", [], { val: "on" }), el("cantSplit")),
    tr(el("cantSplit", [], { val: "0" })),
    tr(el("tblHeader"))
  ])]);
  const row = () => ({ type: "row", children: [{ type: "cell", children: [{ type: "paragraph", children: [] }] }] });
  const table = { type: "table", children: [row(), row(), row(), row()] };
  const result = Fixups.annotateBody({ children: [table] }, xml);
  const classes = table.children.map((r) => r.className || "");
  assert.deepEqual(classes.map((c) => /ld-header-row/.test(c)), [true, true, false, false], "only leading header rows repeat");
  assert.deepEqual(classes.map((c) => /ld-cant-split/.test(c)), [false, true, false, false]);
  assert.equal(result.headerRows, 2);
  assert.equal(result.cantSplitRows, 1);
});

// docx-preview renders a section's text as one page with the first page's
// header and footer; the reader gives the pages it splits off the others.
test("A section with its own first-page header or footer marks its first block", () => {
  const first = { type: "paragraph", children: [] };
  const ending = { type: "paragraph", children: [], sectionProps: { titlePage: true, footerRefs: [{ type: "first", id: "r1" }, { type: "default", id: "r2" }] } };
  const plain = { type: "paragraph", children: [] };
  const table = { type: "table", children: [] };
  const body = { children: [first, ending, plain, table], props: { titlePage: true, headerRefs: [{ type: "default", id: "r3" }] } };
  const sections = Fixups.markTitleSections(body);
  assert.equal(sections.length, 1, "a title page with no first-page header or footer needs nothing");
  assert.equal(sections[0], ending.sectionProps);
  assert.match(first.className, new RegExp(Fixups.TITLE_SECTION + "0"));
  assert.equal(plain.className, undefined);
});

// Word draws a missing font in the stand-in the document's font table names.
test("A missing font falls back to the font table's stand-in, ahead of other scripts' families", () => {
  const doc = {
    fontTablePart: { fonts: [
      { name: "Linux Libertine O", altName: "Times New Roman" },
      { name: "Odd Sans", altName: "Odd Sans" },
      { name: "Calibri", altName: "Arial" }
    ] },
    stylesPart: { styles: [{ id: "Footer", target: "p", styles: [{ target: "span", values: { "font-family": "'Linux Libertine O', 'MS Mincho'", "font-size": "9pt" } }] }] },
    documentPart: { body: { children: [] } }, parts: []
  };
  const stats = Fixups.prepareModel(doc);
  assert.equal(stats.fontStandIns, 1, "a stand-in that names the font itself, or a known font, adds nothing");
  const footer = doc.stylesPart.styles[0].styles;
  assert.equal(footer.find((s) => s.target === "span").values["font-family"],
    "'Linux Libertine O', \"Times New Roman\", \"Liberation Serif\", Tinos, Times, 'MS Mincho', serif");
  // The style's run font is its paragraphs' too: an empty paragraph is a line of it.
  assert.equal(footer.find((s) => s.target === "p").values["font-family"], footer.find((s) => s.target === "span").values["font-family"]);
  assert.equal(Fixups.withFontFallback("\"Calibri\", \"MS Mincho\""), "\"Calibri\", Carlito, \"MS Mincho\", sans-serif");
  Fixups.prepareModel({ documentPart: { body: { children: [] } }, parts: [] });
  assert.equal(Fixups.withFontFallback("Linux Libertine O"), "Linux Libertine O", "each document reads its own table");
});

// Word 365, a 73-letter line at 12 pt: Aptos 388.5 pt, Aptos Display 366,
// Aptos Narrow 359.25, Calibri 372 (tests/reader/parity/word-widths.ps1).
test("Aptos drawn in Calibri gets the letter spacing that brings it to Aptos's width", () => {
  const spacing = (family, word) => Math.round((372 + 73 * 12 * Fixups.standInSpacing(family)) * 100) / 100 - word;
  assert.ok(Math.abs(spacing("Aptos", 388.5)) < 0.1);
  assert.ok(Math.abs(spacing("'Aptos Display'", 366)) < 0.1);
  assert.ok(Math.abs(spacing("aptos narrow", 359.25)) < 0.1);
  assert.equal(Fixups.standInSpacing("Calibri"), 0);
  assert.equal(Fixups.withFontFallback("Aptos"), "Aptos, Calibri, Carlito, sans-serif");
});

// A saved page start right after a continuous section break is where Word's
// text reached the bottom; after a break that starts a page it adds nothing.
test("A saved page start after a continuous section break is marked", () => {
  const saved = () => ({ type: "paragraph", children: [{ type: "run", children: [{ type: "break", break: "lastRenderedPageBreak" }, { type: "drawing", children: [] }] }] });
  const afterContinuous = saved();
  const afterNextPage = saved();
  const body = {
    children: [
      { type: "paragraph", children: [], sectionProps: { type: "nextPage" } },
      afterContinuous,
      { type: "paragraph", children: [], sectionProps: { type: "continuous" } },
      afterNextPage
    ],
    props: { type: "nextPage" }
  };
  const stats = Fixups.prepareModel({ documentPart: { body }, parts: [] });
  const marked = (p) => p.children[0].children.some((child) => child.type === "bookmarkStart" && child.name.startsWith(Fixups.SAVED_PAGE_START));
  // The first break's next section is the second break's: continuous.
  assert.equal(marked(afterContinuous), true);
  // The second break's next section is the body's: a new page.
  assert.equal(marked(afterNextPage), false);
  assert.equal(stats.savedPageStarts, 1);
});

// Word saves a page start in the first cell of a table row that starts a
// page. One after text in a cell is in a row Word split across pages: that
// row is marked as split, with a mark at the start, and the row after it,
// which carries the start again, is marked as following a split row.
test("Table rows with saved page starts are marked as starts, splits, or rows after a split", () => {
  const saved = () => ({ type: "break", break: "lastRenderedPageBreak" });
  const text = (value) => ({ type: "text", text: value });
  const cell = (...items) => ({ type: "cell", children: [{ type: "paragraph", children: [{ type: "run", children: items }] }] });
  const row = (...cells) => ({ type: "row", children: cells });
  const rows = [
    row(cell(text("1")), cell(text("a"))),
    row(cell(saved(), text("2")), cell(text("b"))),
    row(cell(text("3")), cell(text("c"))),
    row(cell(text("4")), cell(text("d"), saved(), text("e"))),
    row(cell(saved(), text("5")), cell(text("f"))),
    row(cell(text("6")), cell(saved(), text("g"))),
    row(cell(saved(), text("7")), cell(text("h")))
  ];
  const stats = Fixups.prepareModel({ documentPart: { body: { children: [{ type: "table", children: rows }] } }, parts: [] });
  const classes = rows.map((entry) => (entry.className || "").split(" ").filter((name) => /^ld-saved-/.test(name)).join(" "));
  assert.deepEqual(classes, ["", "ld-saved-row", "", "ld-saved-split", "ld-saved-row ld-saved-after", "", ""]);
  assert.equal(stats.savedRows, 2);
  const marks = rows[3].children[1].children[0].children[0].children.filter((element) => element.type === "bookmarkStart");
  assert.equal(marks.length, 1);
  assert.ok(marks[0].name.startsWith(Fixups.SAVED_LINE));
});

// The page colour setting: every colour the document names goes through a
// variable that is unset on paper, so paper pages draw exactly as before.
test("Document colours are routed through variables that fall back to the colour itself", () => {
  const shared = { color: "#1F3763", "font-size": "12pt" };
  const doc = {
    parts: [
      { _package: { color: "#ffffff" }, body: { children: [
        { type: "paragraph", cssStyle: { "background-color": "#D9D9D9", "border-top": "0.5pt solid black" },
          children: [{ type: "run", cssStyle: shared }, { type: "run", cssStyle: { color: "darkYellow" } },
            { type: "run", cssStyle: { color: "inherit", "text-decoration-color": "red" } },
            { type: "run", cssStyle: { "background-color": "transparent", "font-family": "Black Ops" } }] }] } },
      { styles: [{ styles: [{ target: "span", values: { color: "#1f3763", background: "#FFFF00" } }] }] }
    ]
  };
  const palette = Fixups.colorPalette(doc);
  const body = doc.parts[0].body.children[0];
  assert.equal(shared.color, "var(--ldc-2, #1F3763)");
  assert.equal(shared["font-size"], "12pt");
  assert.equal(body.cssStyle["background-color"], "var(--ldc-0, #D9D9D9)");
  assert.equal(body.cssStyle["border-top"], "0.5pt solid var(--ldc-1, black)");
  assert.equal(body.children[1].cssStyle.color, "darkYellow", "names CSS does not know are left alone");
  assert.equal(body.children[2].cssStyle.color, "inherit");
  assert.equal(body.children[2].cssStyle["text-decoration-color"], "var(--ldc-3, red)");
  assert.equal(body.children[3].cssStyle["background-color"], "transparent");
  assert.equal(body.children[3].cssStyle["font-family"], "Black Ops", "only colour properties change");
  const values = doc.parts[1].styles[0].styles[0].values;
  assert.equal(values.color, "var(--ldc-2, #1f3763)", "one variable per colour and role, whatever the case");
  assert.equal(values.background, "var(--ldc-4, #FFFF00)");
  assert.equal(doc.parts[0]._package.color, "#ffffff", "the package is not touched");
  assert.deepEqual(palette, [
    { color: "#d9d9d9", role: "fill" }, { color: "black", role: "line" }, { color: "#1f3763", role: "line" },
    { color: "red", role: "line" }, { color: "#ffff00", role: "fill" }], "in document order");
  assert.deepEqual(Fixups.colorPalette(doc), [], "running it again finds nothing new");
  assert.equal(shared.color, "var(--ldc-2, #1F3763)");
});

test("Theme colours keep text readable and turn light fills dark on a dark page", () => {
  const rgb = (text) => text.match(/\d+/g).map(Number);
  const luminance = (text) => {
    const [r, g, b] = rgb(text).map((v) => v / 255).map((c) => (c <= 0.04045 ? c / 12.92 : ((c + 0.055) / 1.055) ** 2.4));
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
  };
  const contrast = (a, b) => {
    const [x, y] = [luminance(a), luminance(b)].sort((p, q) => q - p);
    return (x + 0.05) / (y + 0.05);
  };
  for (const [paper, ink] of [["#0e0d0b", "#faf9f7"], ["#1e2023", "#c8ccd2"], ["#221e19", "#d4c8b4"]]) {
    const paperRgb = `rgb(${rgb("rgb(" + parseInt(paper.slice(1, 3), 16) + "," + parseInt(paper.slice(3, 5), 16) + "," + parseInt(paper.slice(5, 7), 16) + ")").join(", ")})`;
    assert.equal(Fixups.darkPageColor("white", "fill", paper, ink), paperRgb, "white fills become the page");
    assert.equal(Fixups.darkPageColor("#000000", "line", paper, ink),
      `rgb(${parseInt(ink.slice(1, 3), 16)}, ${parseInt(ink.slice(3, 5), 16)}, ${parseInt(ink.slice(5, 7), 16)})`,
      "black text becomes the theme's text");
    for (const color of ["#1F3763", "#2F5496", "#C00000", "#0563C1", "#00B050", "#7030A0", "#808080", "yellow",
      "#FFC000", "darkBlue", "#F2F2F2"]) {
      const line = Fixups.darkPageColor(color, "line", paper, ink);
      assert.ok(contrast(line, paperRgb) >= 4.5, `${color} as text on ${paper}: ${line}`);
    }
    for (const color of ["#D9D9D9", "#FFFF00", "#DEEAF6", "#FBE4D5", "#F2F2F2"]) {
      const fill = Fixups.darkPageColor(color, "fill", paper, ink);
      assert.ok(luminance(fill) < 0.12, `${color} as a fill turns dark: ${fill}`);
      assert.ok(contrast(Fixups.darkPageColor("#000000", "line", paper, ink), fill) >= 4.5,
        `the theme's text stays readable on ${color} turned ${fill}`);
    }
  }
});

// A VML text box as Word writes one: v:shape with a style, v:textbox, and
// w10:wrap. docx-preview's model of it is a vmlPicture whose foreignObject
// holds the text box paragraphs.
function vmlTextBox({ style, wrap = "topAndBottom", textbox = {}, shape = {} } = {}) {
  const pict = el("pict", [
    el("shapetype", [], { id: "_x0000_t202" }),
    el("shape", [
      el("textbox", [el("txbxContent", [el("p")])], textbox),
      ...(wrap ? [el("wrap", [], { type: wrap })] : [])
    ], { style, ...shape })
  ]);
  const content = [{ type: "paragraph", children: [] }];
  const picture = { type: "vmlPicture", children: [{ type: "vmlElement", tagName: "g", children: [{ type: "vmlElement", tagName: "foreignObject", children: content }] }] };
  return { pict, picture, content };
}

function floatFixture(options) {
  const box = vmlTextBox(options);
  const xmlBody = el("body", [el("p"), el("p", [el("r", [box.pict]), el("r")])]);
  const modelBody = { children: [{ type: "paragraph", children: [] }, { type: "paragraph", children: [{ type: "run", children: [box.picture] }] }] };
  return { ...box, count: Fixups.floatTextBoxes(modelBody, xmlBody) };
}

const FLOAT_STYLE = "position:absolute;margin-left:0;margin-top:0;width:514pt;height:282.35pt;z-index:3;" +
  "mso-wrap-distance-top:0;mso-wrap-distance-bottom:12pt;mso-position-horizontal:center;" +
  "mso-position-horizontal-relative:margin;mso-position-vertical:absolute;mso-position-vertical-relative:margin";

test("A text box Word wraps top and bottom against the margin becomes a block at the top of the page", () => {
  const { picture, content, count } = floatFixture({
    style: FLOAT_STYLE, textbox: { style: "mso-fit-shape-to-text:t", inset: "0,0,0,0" }, shape: { filled: "f", stroked: "f" }
  });
  assert.equal(count, 1);
  assert.equal(picture.children.length, 1);
  const box = picture.children[0];
  assert.equal(box.type, "drawing");
  assert.equal(box.className, `${Fixups.FLOAT_CLASS} ${Fixups.FLOAT_CLASS}-top`);
  assert.equal(box.children, content, "the text box paragraphs move into the block");
  assert.deepEqual(box.cssStyle, {
    width: "514pt",
    "box-sizing": "border-box",
    padding: "0pt 0pt 0pt 0pt",
    "margin-top": "0pt",
    "margin-bottom": "12pt",
    "margin-left": "auto",
    "margin-right": "auto"
  }, "a box that fits its text (mso-fit-shape-to-text) takes its text's height, not the one saved");
});

test("A floated text box that does not fit its text keeps the height Word saved", () => {
  const { picture } = floatFixture({ style: FLOAT_STYLE, textbox: { inset: "0,0,0,0" }, shape: { filled: "f", stroked: "f" } });
  assert.equal(picture.children[0].cssStyle["min-height"], "282.35pt");
});

test("A floated text box keeps VML's default inset, line, and fill, and goes to the foot when placed at the bottom", () => {
  const style = FLOAT_STYLE.replace("mso-position-vertical:absolute", "mso-position-vertical:bottom")
    .replace("mso-position-horizontal:center", "mso-position-horizontal:right");
  const { picture } = floatFixture({ style, shape: { strokeweight: "1pt", fillcolor: "#eeeeee" } });
  const box = picture.children[0];
  assert.equal(box.className, `${Fixups.FLOAT_CLASS} ${Fixups.FLOAT_CLASS}-bottom`);
  assert.equal(box.cssStyle.padding, "3.6pt 7.2pt 3.6pt 7.2pt");
  assert.equal(box.cssStyle.border, "1pt solid black");
  assert.equal(box.cssStyle["background-color"], "#eeeeee");
  assert.equal(box.cssStyle["margin-left"], "auto");
  assert.equal(box.cssStyle["margin-right"], "0pt");
});

test("A text box placed against its paragraph stays where its paragraph is", () => {
  const style = FLOAT_STYLE.replace("mso-position-vertical-relative:margin", "mso-position-vertical-relative:paragraph");
  const { picture } = floatFixture({ style });
  assert.equal(picture.children[0].className, `${Fixups.FLOAT_CLASS} ${Fixups.FLOAT_CLASS}-inline`);
});

test("Text boxes Word does not wrap top and bottom, or that sit in the line, are left to docx-preview", () => {
  for (const options of [
    { style: FLOAT_STYLE, wrap: "square" },
    { style: FLOAT_STYLE, wrap: null },
    { style: FLOAT_STYLE.replace("position:absolute;", "") },
    { style: FLOAT_STYLE.replace("width:514pt;", "") }
  ]) {
    const { picture, count } = floatFixture(options);
    assert.equal(count, 0, JSON.stringify(options));
    assert.equal(picture.children[0].type, "vmlElement", "the picture is unchanged");
  }
});

test("Text boxes are left alone when the model and the XML do not pair", () => {
  const box = vmlTextBox({ style: FLOAT_STYLE });
  const xmlBody = el("body", [el("p", [el("r", [box.pict])])]);
  const modelBody = { children: [{ type: "paragraph", children: [] }, { type: "paragraph", children: [box.picture] }] };
  assert.equal(Fixups.floatTextBoxes(modelBody, xmlBody), 0);
  assert.equal(Fixups.floatTextBoxes(modelBody, null), 0);
});

test("A section that names no header or footer of a kind takes the previous section's", () => {
  const first = { headerRefs: [{ id: "rId7", type: "default" }], footerRefs: [{ id: "rId8", type: "default" }, { id: "rId9", type: "first" }] };
  const middle = { headerRefs: [], footerRefs: [{ id: "rId10", type: "default" }] };
  const last = { headerRefs: [{ id: "rId11", type: "even" }] };
  const body = { children: [{ type: "paragraph", sectionProps: first }, { type: "paragraph" }, { type: "paragraph", sectionProps: middle }], props: last };
  assert.equal(Fixups.inheritHeaderFooters(body), 5);
  assert.deepEqual(middle.headerRefs, [{ id: "rId7", type: "default" }]);
  assert.deepEqual(middle.footerRefs, [{ id: "rId10", type: "default" }, { id: "rId9", type: "first" }]);
  assert.deepEqual(last.headerRefs, [{ id: "rId11", type: "even" }, { id: "rId7", type: "default" }]);
  assert.deepEqual(last.footerRefs, [{ id: "rId10", type: "default" }, { id: "rId9", type: "first" }]);
  assert.equal(Fixups.inheritHeaderFooters(null), 0);
});

test("Tabs become runs the reader sizes, and paragraphs carry their stops from the style chain", () => {
  const styles = [
    { id: "Normal", target: "p", paragraphProps: { tabs: [{ style: "left", position: "36pt" }, { style: "decimal", position: "200pt" }] } },
    { id: "Reference", target: "p", basedOn: "Normal", paragraphProps: { tabs: [{ style: "clear", position: "36pt" }, { style: "right", position: "468pt", leader: "dot" }] } }
  ];
  const tab = () => ({ type: "tab" });
  const reference = { type: "paragraph", styleName: "Reference", tabs: [{ style: "center", position: "100.5pt", leader: "hyphen" }], children: [{ type: "run", children: [{ type: "text", text: "[1]" }, tab()] }] };
  const boxParagraph = { type: "paragraph", children: [{ type: "run", children: [tab()] }] };
  const anchor = { type: "paragraph", children: [{ type: "run", children: [{ type: "vmlPicture", children: [boxParagraph] }] }] };
  const plain = { type: "paragraph", children: [{ type: "run", children: [{ type: "text", text: "no tab" }] }] };
  assert.equal(Fixups.markTabs([reference, anchor, plain], styles), 2);
  const run = reference.children[0].children[1];
  assert.deepEqual(run, { type: "run", className: Fixups.TAB_CLASS, children: [{ type: "text", text: "\u2003" }] });
  assert.match(reference.className, /(^|\s)ld-ts-c2010h_d4000_r9360o(\s|$)/);
  assert.equal(anchor.className, undefined, "a text box's tab is its own paragraph's");
  assert.equal(boxParagraph.className, undefined, "a paragraph with no stops gets no stop class");
  assert.equal(plain.className, undefined);
  assert.deepEqual(Fixups.parseTabStops(reference.className), [
    { kind: "c", position: 100.5, leader: "h" },
    { kind: "d", position: 200, leader: "" },
    { kind: "r", position: 468, leader: "o" }
  ]);
  assert.deepEqual(Fixups.parseTabStops("docx_normal ld-l3"), []);
});

// The IEEE template's heading numbering, as tests/reader/make-numbered-docx.mjs
// writes it: level 0 centres "%1." with a stop at 28.8 pt, level 1 has a stop
// at 18 pt that the Heading 2 style clears for its own at 14.4 pt.
test("A numbered paragraph's label tab is its first tab, its stops rank as Word ranks them, and a numbering style keeps its indents", () => {
  const xml = el("numbering", [
    el("abstractNum", [
      el("lvl", [el("lvlJc", [], { val: "center" }), el("pPr", [el("tabs", [el("tab", [], { val: "num", pos: "576" })]), el("ind", [], { firstLine: "216" })])], { ilvl: "0" }),
      el("lvl", [el("lvlJc", [], { val: "left" }), el("pPr", [el("tabs", [el("tab", [], { val: "num", pos: "360" })])])], { ilvl: "1" })
    ], { abstractNumId: "7" }),
    el("num", [el("abstractNumId", [], { val: "7" })], { numId: "3" })
  ]);
  const levelTabs = Fixups.numberingTabs({ _xmlDocument: xml });
  assert.deepEqual(Array.from(levelTabs["3:0"]), [{ style: "num", leader: "", position: 28.8 }]);
  assert.equal(levelTabs["3:0"].jc, "center");
  assert.equal(levelTabs["3:1"].jc, "left");
  const styles = [
    { id: "Heading1", target: "p", styles: [{ target: "p", values: { "text-indent": "0.00pt" } }],
      paragraphProps: { numbering: { id: "3" }, tabs: [{ style: "left", position: "10.8pt" }] } },
    { id: "Heading2", target: "p", styles: [{ target: "p", values: {} }],
      paragraphProps: { numbering: { id: "3", level: 1 }, tabs: [{ style: "clear", position: "18pt" }, { style: "num", position: "14.4pt" }] } }
  ];
  const numberings = [
    { id: "3", level: 0, levelText: "%1.", pStyleName: "Heading1", suff: "tab" },
    { id: "3", level: 1, levelText: "%2.", pStyleName: "Heading2", suff: "tab" }
  ];
  const heading = (styleName, extra = {}) => ({ type: "paragraph", styleName, ...extra,
    children: [{ type: "run", children: [{ type: "tab" }, { type: "text", text: "Title" }] }] });
  const first = heading("Heading1");
  const second = heading("Heading2");
  const direct = heading("Heading2", { numbering: { id: "3", level: 1 }, cssStyle: { "margin-inline-start": "20pt" } });
  assert.equal(Fixups.markTabs([first, second, direct], styles, numberings, levelTabs), 6, "each label's tab and each heading's own");
  assert.equal(first.children[0].children[0].className, Fixups.TAB_CLASS, "the label's tab comes first");
  assert.deepEqual(numberings.map((num) => num.suff), ["nothing", "nothing"], "the label prints no tab of its own");
  // Heading 1: the level's numbering from the style (no w:ilvl), the style's
  // first line of 0 over the level's 10.8 pt, the label centred.
  assert.match(first.className, /(^|\s)ld-ts-l216_l576(\s|$)/);
  assert.match(first.className, /(^|\s)ld-lj-center(\s|$)/);
  assert.equal(first.cssStyle["text-indent"], "0.00pt");
  // Heading 2: the style clears the level's 18 pt stop.
  assert.match(second.className, /(^|\s)ld-ts-l288(\s|$)/);
  assert.doesNotMatch(second.className, /ld-lj-/);
  // Numbered by the paragraph itself: the level's stop ranks above the
  // style's clear, and no style indent is copied.
  assert.match(direct.className, /(^|\s)ld-ts-l288_l360(\s|$)/);
  assert.equal(direct.cssStyle["text-indent"], undefined);
});

// A list whose items start with their text, as most reports' numbered lists
// do, keeps docx-preview's label and gets no tab run per item: in the
// 300-page perf report the runs cost about 4 MiB, and its 1,000-page
// sibling missed the Windows memory budget (M-04) by 0.8 MiB. A level with
// any item that starts with a tab of its own gets the label's tab on every
// item, as the label's suffix belongs to the level.
test("A numbered level gets its label's tab only where its paragraphs start with a tab of their own", () => {
  const numberings = [
    { id: "5", level: 0, levelText: "%1.", suff: "tab" },
    { id: "5", level: 1, levelText: "%2)", suff: "tab" }
  ];
  const item = (level, ...children) => ({ type: "paragraph", numbering: { id: "5", level },
    children: [{ type: "run", children }] });
  const plain = item(0, { type: "text", text: "First item" });
  const bookmarked = item(1, { type: "bookmarkStart" }, { type: "tab" }, { type: "text", text: "Tabbed item" });
  const sibling = item(1, { type: "text", text: "Plain item at the tabbed level" });
  assert.equal(Fixups.markTabs([plain, bookmarked, sibling], [], numberings, {}), 3, "the tabbed item's own tab and the two label tabs at its level");
  assert.equal(plain.children.length, 1, "no label tab where the level's items start with text");
  // That level keeps docx-preview's label, with a no-break space after it.
  assert.equal(numberings[0].suff, "space");
  assert.equal(bookmarked.children.length, 2);
  assert.equal(sibling.children.length, 2, "every item at a tabbed level gets the label's tab");
  assert.equal(numberings[1].suff, "nothing");
});

test("A PAGE result takes its field code's format unless the code keeps the result's own", () => {
  const field = (charType) => ({ type: "run", fieldRun: true, children: [{ type: "complexField", charType }] });
  const plain = { type: "run", cssStyle: { "font-size": "7pt" }, children: [{ type: "text", text: "3" }] };
  const kept = { type: "run", cssStyle: { "font-size": "7pt" }, children: [{ type: "text", text: "3" }] };
  const paragraph = {
    type: "paragraph",
    children: [
      field("begin"),
      { type: "run", fieldRun: true, cssStyle: { "font-family": "Code Face" }, styleName: "CodeChar", children: [{ type: "instruction", text: " PAGE " }] },
      field("separate"), plain, field("end"),
      field("begin"),
      { type: "run", fieldRun: true, cssStyle: { "font-family": "Code Face" }, children: [{ type: "instruction", text: " PAGE   \\* MERGEFORMAT " }] },
      field("separate"), kept, field("end")
    ]
  };
  const doc = { documentPart: { body: { type: "body", children: [] } }, parts: [{ rootElement: { type: "header", children: [paragraph] } }] };
  assert.equal(Fixups.prepareModel(doc).pageFields, 2);
  assert.deepEqual(plain.cssStyle, { "font-family": "Code Face" });
  assert.equal(plain.styleName, "CodeChar");
  assert.deepEqual(kept.cssStyle, { "font-size": "7pt" });
});

test("Footnotes whose reference has the author's own mark are listed", () => {
  const reference = (id, attributes) => el("r", [el("footnoteReference", [], { id, ...attributes })]);
  const body = el("body", [
    el("p", [reference("1", { customMarkFollows: "1" }), reference("2"), reference("3", { customMarkFollows: "0" })]),
    el("tbl", [el("tr", [el("tc", [el("p", [reference("4", { customMarkFollows: "true" })])])])])
  ]);
  assert.deepEqual(Fixups.customMarkNotes(body), ["1", "4"]);
  assert.deepEqual(Fixups.customMarkNotes(null), []);
});

test("Notes that start with their own reference mark are listed", () => {
  const note = (id, children) => el("footnote", [el("p", children)], { id });
  const root = el("footnotes", [
    note("-1", [el("r", [el("separator")])]),
    note("1", [el("r", [el("footnoteRef")]), el("r", [el("t")])]),
    note("2", [el("r", [el("t")])]),
    note("3", [el("pPr"), el("r", [el("rPr"), el("footnoteRef")])])
  ]);
  assert.deepEqual(Fixups.notesWithReferenceMark(root), ["1", "3"]);
  assert.deepEqual(Fixups.notesWithReferenceMark(null), []);
});

// Strict OOXML parts in the transitional form docx-preview reads. Word saves
// lengths with units; each kind converts to its own transitional unit.
test("Strict OOXML parts are rewritten to the transitional form", () => {
  const strictW = "http://purl.oclc.org/ooxml/wordprocessingml/main";
  const transitionalW = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
  const part = `<w:styles xmlns:w="${strictW}" xmlns:r="http://purl.oclc.org/ooxml/officeDocument/relationships">` +
    `<w:pPr><w:tabs><w:tab w:val="start" w:pos="14.40pt"/></w:tabs><w:ind w:start="0.5in" w:hanging="-18pt"/>` +
    `<w:spacing w:after="6pt" w:line="11.40pt" w:lineRule="auto"/><w:pBdr><w:top w:val="single" w:sz="0.5pt" w:space="1pt"/></w:pBdr></w:pPr>` +
    `<w:cols w:space="36pt"/><w:rPr><w:sz w:val="10pt"/><w:szCs w:val="9.5pt"/><w:w w:val="90%"/></w:rPr>` +
    `<w:tblW w:w="100%" w:type="pct"/><w:pgSz w:w="2.54cm" w:h="25.4mm"/><w:t>12pt="1pt"</w:t></w:styles>`;
  const out = Fixups.transitionalXml(part);
  assert.equal(out, `<w:styles xmlns:w="${transitionalW}" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">` +
    `<w:pPr><w:tabs><w:tab w:val="start" w:pos="288"/></w:tabs><w:ind w:start="720" w:hanging="-360"/>` +
    `<w:spacing w:after="120" w:line="228" w:lineRule="auto"/><w:pBdr><w:top w:val="single" w:sz="4" w:space="1"/></w:pBdr></w:pPr>` +
    `<w:cols w:space="720"/><w:rPr><w:sz w:val="20"/><w:szCs w:val="19"/><w:w w:val="90"/></w:rPr>` +
    `<w:tblW w:w="5000" w:type="pct"/><w:pgSz w:w="1440" w:h="1440"/><w:t>12pt="1pt"</w:t></w:styles>`);
  const rels = `<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">` +
    `<Relationship Id="rId1" Type="http://purl.oclc.org/ooxml/officeDocument/relationships/styles" Target="styles.xml"/>` +
    `<Relationship Id="rId2" Type="http://purl.oclc.org/ooxml/officeDocument/relationships/extendedProperties" Target="docProps/app.xml"/>` +
    `<Relationship Id="rId3" Type="http://purl.oclc.org/ooxml/drawingml/main" Target="x"/></Relationships>`;
  assert.equal(Fixups.transitionalXml(rels),
    `<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">` +
    `<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>` +
    `<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties" Target="docProps/app.xml"/>` +
    `<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/drawingml/2006/main" Target="x"/></Relationships>`);
  // A transitional part is returned as it is, units and all.
  const transitional = `<w:p xmlns:w="${transitionalW}"><w:ind w:left="14.40pt"/></w:p>`;
  assert.equal(Fixups.transitionalXml(transitional), transitional);
});

// Only the namespaces of the markup change: a document's own text that
// spells a Strict namespace, and a link whose target is one, are kept.
test("Strict OOXML text and link targets that spell a Strict namespace are kept", () => {
  const strictW = "http://purl.oclc.org/ooxml/wordprocessingml/main";
  const part = `<w:document xmlns:w="${strictW}"><w:body><w:p><w:r><w:t xml:space="preserve">See ${strictW} and ` +
    `http://purl.oclc.org/ooxml/drawingml/main here.</w:t></w:r></w:p></w:body></w:document>`;
  assert.equal(Fixups.transitionalXml(part),
    `<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t xml:space="preserve">` +
    `See ${strictW} and http://purl.oclc.org/ooxml/drawingml/main here.</w:t></w:r></w:p></w:body></w:document>`);
  const rels = `<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">` +
    `<Relationship Id="rId9" Type="http://purl.oclc.org/ooxml/officeDocument/relationships/hyperlink" ` +
    `Target="${strictW}" TargetMode="External"/></Relationships>`;
  assert.equal(Fixups.transitionalXml(rels),
    `<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">` +
    `<Relationship Id="rId9" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink" ` +
    `Target="${strictW}" TargetMode="External"/></Relationships>`);
});

test("Only a Strict package has its parts rewritten", async () => {
  const JSZip = require(path.join(repositoryRoot, "node_modules", "jszip"));
  const strictRels = `<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" ` +
    `Type="http://purl.oclc.org/ooxml/officeDocument/relationships/officeDocument" Target="word/document.xml"/></Relationships>`;
  const strictDocument = `<w:document xmlns:w="http://purl.oclc.org/ooxml/wordprocessingml/main"><w:ind w:start="14.4pt"/></w:document>`;
  const strict = new JSZip();
  strict.file("_rels/.rels", strictRels);
  strict.file("word/document.xml", strictDocument);
  // Only XML parts are read as text; a picture is left as it is, even one
  // whose bytes happen to spell the Strict namespace.
  strict.file("word/media/image1.png", "http://purl.oclc.org/ooxml/drawingml/main w:start=\"1pt\"");
  const opened = await Fixups.transitionalPackage(strict);
  assert.equal(opened, strict);
  assert.match(await opened.file("_rels/.rels").async("string"), /2006\/relationships\/officeDocument/);
  assert.equal(await opened.file("word/document.xml").async("string"),
    `<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:ind w:start="288"/></w:document>`);
  assert.equal(await opened.file("word/media/image1.png").async("string"), "http://purl.oclc.org/ooxml/drawingml/main w:start=\"1pt\"");

  // A transitional package whose text mentions the Strict namespace is
  // left alone: only the package relationships decide.
  const plain = new JSZip();
  plain.file("_rels/.rels", strictRels.replace("http://purl.oclc.org/ooxml/officeDocument/relationships",
    "http://schemas.openxmlformats.org/officeDocument/2006/relationships"));
  plain.file("word/document.xml", strictDocument);
  await Fixups.transitionalPackage(plain);
  assert.equal(await plain.file("word/document.xml").async("string"), strictDocument);
  assert.equal(await Fixups.transitionalPackage(new JSZip()).then((zip) => Object.keys(zip.files).length), 0);
});

test("a compound list label leaves a tab to reach the hanging indent", () => {
  const level = { id: "2", level: 2, levelText: "%1.%2.%3", pStyle: { "text-indent": "-54pt" } };
  const clause = { type: "paragraph", numbering: { id: "2", level: 2 },
    children: [{ type: "run", children: [{ type: "text", text: "First clause" }] }] };
  assert.equal(Fixups.markTabs([clause], [], [level], {}), 1);
  assert.equal(level.suff, "nothing");
  assert.equal(clause.children[0].children[0].className, Fixups.TAB_CLASS);
});
