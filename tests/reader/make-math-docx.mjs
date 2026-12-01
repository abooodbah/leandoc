// Builds, at test time, documents with equations in the form the core hands
// the reader: each equation moved into a numbered carrier run whose
// mc:Fallback is "[Equation]" and whose mc:Choice holds the Office Math
// (AnalyzeStory in src/core/Word.cpp, pinned there by TestDisplayedFeatures).
// carryEquations() writes that form from plain OMML, so these tests do not
// need leandoc-inspect; the core-fixture cases check the core's own output.
// All text is made up. Each builder returns bytes and a report.
import { createRequire } from "node:module";

const require = createRequire(import.meta.url);
const JSZip = require("jszip");

const W = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
const R = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
const MATH = "http://schemas.openxmlformats.org/officeDocument/2006/math";
const MC = "http://schemas.openxmlformats.org/markup-compatibility/2006";
const FIXED_DATE = new Date(Date.UTC(2026, 0, 2, 3, 4, 6));

// Every top-level m:oMathPara and m:oMath of a part, in document order,
// moved into its carrier run. Returns the part and how many it carried.
export function carryEquations(xml) {
  let output = "";
  let count = 0;
  let at = 0;
  for (;;) {
    const found = [xml.indexOf("<m:oMathPara", at), nextMath(xml, at)].filter((value) => value >= 0);
    if (!found.length) {
      break;
    }
    const start = Math.min(...found);
    const close = xml.startsWith("<m:oMathPara", start) ? "</m:oMathPara>" : "</m:oMath>";
    const end = xml.indexOf(close, start) + close.length;
    output += xml.slice(at, start) + carrier(xml.slice(start, end), count);
    count += 1;
    at = end;
  }
  return { xml: output + xml.slice(at), count };
}

function nextMath(xml, from) {
  const pattern = /<m:oMath[ >]/g;
  pattern.lastIndex = from;
  const found = pattern.exec(xml);
  return found ? found.index : -1;
}

export function carrier(equation, number) {
  return `<w:r xmlns:w="${W}"><w:rPr><w:rStyle w:val="LeanDocEquation${number}"/></w:rPr>` +
    `<mc:AlternateContent xmlns:mc="${MC}" xmlns:ldmath="urn:leandoc:math"><mc:Choice Requires="ldmath">` +
    `${equation}</mc:Choice><mc:Fallback><w:t>[Equation]</w:t></mc:Fallback></mc:AlternateContent></w:r>`;
}

export function mathRun(text, properties = "") {
  return `<m:r>${properties}<m:t xml:space="preserve">${text}</m:t></m:r>`;
}

const x = mathRun("x");

function report(bytes, equations, features = []) {
  return {
    ok: true, errorCode: "", errorMessage: "", kind: "docx", sourceBytes: bytes.length, features, outline: [],
    equations, properties: { title: "", creator: "", rightToLeft: false }
  };
}

const CONTENT_TYPES = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
<Default Extension="xml" ContentType="application/xml"/>
<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>
<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>
<Override PartName="/word/settings.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"/>
<Override PartName="/word/header1.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"/>
</Types>`;

const ROOT_RELS = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>
</Relationships>`;

const DOCUMENT_RELS = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>
<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings" Target="settings.xml"/>
<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/header" Target="header1.xml"/>
</Relationships>`;

const STYLES = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:styles xmlns:w="${W}">
<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii="Times New Roman" w:hAnsi="Times New Roman"/><w:sz w:val="22"/></w:rPr></w:rPrDefault>
<w:pPrDefault><w:pPr><w:spacing w:after="0" w:line="240" w:lineRule="auto"/></w:pPr></w:pPrDefault></w:docDefaults>
<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>
<w:style w:type="paragraph" w:styleId="Filler"><w:name w:val="Filler"/><w:basedOn w:val="Normal"/>
<w:pPr><w:spacing w:after="0" w:line="240" w:lineRule="exact"/></w:pPr></w:style>
</w:styles>`;

const SETTINGS = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:settings xmlns:w="${W}" xmlns:m="${MATH}"><w:defaultTabStop w:val="720"/>
<m:mathPr><m:mathFont m:val="Cambria Math"/></m:mathPr></w:settings>`;

const SECTION = `<w:sectPr><w:headerReference w:type="default" r:id="rId3"/><w:pgSz w:w="12240" w:h="15840"/>` +
  `<w:pgMar w:top="1440" w:right="1440" w:bottom="1440" w:left="1440" w:header="720" w:footer="720" w:gutter="0"/></w:sectPr>`;

function paragraph(content, properties = "") {
  const runs = content.startsWith("<") ? content : `<w:r><w:t xml:space="preserve">${content}</w:t></w:r>`;
  return `<w:p>${properties ? `<w:pPr>${properties}</w:pPr>` : ""}${runs}</w:p>`;
}

function inline(id, math) {
  return paragraph(`<w:r><w:t xml:space="preserve">${id}: </w:t></w:r><m:oMath>${math}</m:oMath>`);
}

// With raw, the equations stay plain Office Math, as a file on disk holds
// them, for a host's own core to carry.
async function packageDocx(body, header = "", raw = false) {
  const carry = raw ? (xml) => ({ xml, count: 0 }) : carryEquations;
  const document = carry(`<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:document xmlns:w="${W}" xmlns:r="${R}" xmlns:m="${MATH}"><w:body>${body}${SECTION}</w:body></w:document>`);
  const headerPart = carry(`<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:hdr xmlns:w="${W}" xmlns:r="${R}" xmlns:m="${MATH}">${header || paragraph("Header")}</w:hdr>`);
  const zip = new JSZip();
  const options = { date: FIXED_DATE };
  zip.file("[Content_Types].xml", CONTENT_TYPES, options);
  zip.file("_rels/.rels", ROOT_RELS, options);
  zip.file("word/document.xml", document.xml, options);
  zip.file("word/_rels/document.xml.rels", DOCUMENT_RELS, options);
  zip.file("word/styles.xml", STYLES, options);
  zip.file("word/settings.xml", SETTINGS, options);
  zip.file("word/header1.xml", headerPart.xml, options);
  const bytes = await zip.generateAsync({ type: "nodebuffer", compression: "DEFLATE" });
  return { bytes, report: report(bytes, document.count + headerPart.count) };
}

// One inline equation per Office Math object, each in a paragraph that
// starts with its id, and a display equation, an equation in a hyperlink,
// one in the header, one with a colour, and a carrier with no equation in
// it (as a broken package might hold), which keeps its "[Equation]".
export function makeMathDocx({ raw = false } = {}) {
  const sub = mathRun("i");
  const two = mathRun("2");
  const equations = [
    ["acc", `<m:acc><m:accPr><m:chr m:val="⃗"/></m:accPr><m:e>${mathRun("v")}</m:e></m:acc>`],
    ["accDefault", `<m:acc><m:e>${x}</m:e></m:acc>`],
    ["barTop", `<m:bar><m:barPr><m:pos m:val="top"/></m:barPr><m:e>${x}</m:e></m:bar>`],
    ["barBottom", `<m:bar><m:e>${x}</m:e></m:bar>`],
    ["borderBox", `<m:borderBox><m:borderBoxPr><m:hideLeft/><m:strikeH/></m:borderBoxPr><m:e>${x}</m:e></m:borderBox>`],
    ["box", `<m:box><m:e>${x}</m:e></m:box>`],
    ["dDefault", `<m:d><m:e>${mathRun("a+b")}</m:e></m:d>`],
    ["dSet", `<m:d><m:dPr><m:begChr m:val="{"/><m:sepChr m:val=","/><m:endChr m:val=""/></m:dPr><m:e>${mathRun("a")}</m:e><m:e>${mathRun("b")}</m:e></m:d>`],
    ["eqArr", `<m:eqArr><m:e>${mathRun("a&amp;=b")}</m:e><m:e>${mathRun("cc&amp;=d")}</m:e></m:eqArr>`],
    ["fBar", `<m:f><m:num>${mathRun("1")}</m:num><m:den>${two}</m:den></m:f>`],
    ["fNoBar", `<m:f><m:fPr><m:type m:val="noBar"/></m:fPr><m:num>${mathRun("n")}</m:num><m:den>${mathRun("k")}</m:den></m:f>`],
    ["fLin", `<m:f><m:fPr><m:type m:val="lin"/></m:fPr><m:num>${mathRun("a")}</m:num><m:den>${mathRun("b")}</m:den></m:f>`],
    ["func", `<m:func><m:fName>${mathRun("sin", "<m:rPr><m:sty m:val=\"p\"/></m:rPr>")}</m:fName><m:e>${x}</m:e></m:func>`],
    ["groupChr", `<m:groupChr><m:e>${mathRun("a+b")}</m:e></m:groupChr>`],
    ["limLow", `<m:limLow><m:e>${mathRun("lim", "<m:rPr><m:sty m:val=\"p\"/></m:rPr>")}</m:e><m:lim>${mathRun("n→∞")}</m:lim></m:limLow>`],
    ["limUpp", `<m:limUpp><m:e>${mathRun("=")}</m:e><m:lim>${mathRun("def")}</m:lim></m:limUpp>`],
    ["matrix", `<m:m><m:mPr><m:mcs><m:mc><m:mcPr><m:count m:val="1"/><m:mcJc m:val="left"/></m:mcPr></m:mc><m:mc><m:mcPr><m:count m:val="1"/><m:mcJc m:val="right"/></m:mcPr></m:mc></m:mcs></m:mPr><m:mr><m:e>${mathRun("1")}</m:e><m:e>${mathRun("0")}</m:e></m:mr><m:mr><m:e>${mathRun("0")}</m:e><m:e>${mathRun("1")}</m:e></m:mr></m:m>`],
    ["naryIntegral", `<m:nary><m:sub>${mathRun("0")}</m:sub><m:sup>${mathRun("1")}</m:sup><m:e>${x}</m:e></m:nary>`],
    ["narySum", `<m:nary><m:naryPr><m:chr m:val="∑"/></m:naryPr><m:sub>${sub}</m:sub><m:sup>${mathRun("n")}</m:sup><m:e>${x}</m:e></m:nary>`],
    ["naryHidden", `<m:nary><m:naryPr><m:chr m:val="∑"/><m:limLoc m:val="subSup"/><m:supHide m:val="1"/></m:naryPr><m:sub>${sub}</m:sub><m:sup/><m:e>${x}</m:e></m:nary>`],
    ["naryOneLimit", `<m:nary><m:sub>${sub}</m:sub><m:e>${x}</m:e></m:nary>`],
    ["phantHidden", `<m:phant><m:phantPr><m:show m:val="0"/></m:phantPr><m:e>${mathRun("wide")}</m:e></m:phant>`],
    ["phantZero", `<m:phant><m:phantPr><m:zeroWid m:val="1"/></m:phantPr><m:e>${x}</m:e></m:phant>`],
    ["radDegree", `<m:rad><m:deg>${mathRun("3")}</m:deg><m:e>${x}</m:e></m:rad>`],
    ["radSquare", `<m:rad><m:radPr><m:degHide m:val="1"/></m:radPr><m:deg/><m:e>${x}</m:e></m:rad>`],
    ["sPre", `<m:sPre><m:sub>${sub}</m:sub><m:sup>${two}</m:sup><m:e>${x}</m:e></m:sPre>`],
    ["sSub", `<m:sSub><m:e>${x}</m:e><m:sub>${sub}</m:sub></m:sSub>`],
    ["sSup", `<m:sSup><m:e>${x}</m:e><m:sup>${two}</m:sup></m:sSup>`],
    ["sSubSup", `<m:sSubSup><m:e>${x}</m:e><m:sub>${sub}</m:sub><m:sup>${two}</m:sup></m:sSubSup>`],
    ["runs", `${mathRun("ab12.5+Γ")}${mathRun("R", "<m:rPr><m:scr m:val=\"double-struck\"/><m:sty m:val=\"p\"/></m:rPr>")}${mathRun("if", "<m:rPr><m:nor/></m:rPr>")}<w:r><w:t xml:space="preserve"> text</w:t></w:r>`],
    ["color", mathRun("y", '<w:rPr><w:color w:val="C00000"/></w:rPr>')]
  ];
  const display = `<w:p><m:oMathPara><m:oMath>${mathRun("E=m")}<m:sSup><m:e>${mathRun("c")}</m:e><m:sup>${two}</m:sup></m:sSup></m:oMath><m:oMath>${mathRun("F=ma")}</m:oMath></m:oMathPara></w:p>`;
  const linked = paragraph(`<w:hyperlink w:anchor="target"><w:r><w:t xml:space="preserve">linked: </w:t></w:r><m:oMath>${mathRun("k=1")}</m:oMath></w:hyperlink>`);
  const broken = paragraph(`<w:r><w:t xml:space="preserve">broken: </w:t></w:r>` +
    `<w:r><w:rPr><w:rStyle w:val="LeanDocEquation999"/></w:rPr><mc:AlternateContent xmlns:mc="${MC}" xmlns:ldmath="urn:leandoc:math">` +
    `<mc:Choice Requires="ldmath"><w:r><w:t>not an equation</w:t></w:r></mc:Choice><mc:Fallback><w:t>[Equation]</w:t></mc:Fallback>` +
    "</mc:AlternateContent></w:r>");
  const body = equations.map(([id, math]) => inline(id, math)).join("") + display + linked + broken +
    paragraph('<w:bookmarkStart w:id="1" w:name="target"/><w:r><w:t>Target.</w:t></w:r><w:bookmarkEnd w:id="1"/>');
  return packageDocx(body, paragraph(`<w:r><w:t xml:space="preserve">header: </w:t></w:r><m:oMath>${mathRun("h=1")}</m:oMath>`), raw);
}

// A page of single-spaced filler lines that leaves room for about one more
// line, then a display equation five matrix rows tall, then a line. Word
// moves the equation to the next page. With a marker of one line in its
// place, the page view kept it on the first page.
export function makeTallEquationDocx({ fillerLines = 50, raw = false } = {}) {
  const filler = Array.from({ length: fillerLines }, (_, index) =>
    paragraph(`Filler line ${index + 1}.`, '<w:pStyle w:val="Filler"/>')).join("");
  const rows = Array.from({ length: 5 }, (_, row) =>
    `<m:mr>${Array.from({ length: 3 }, (_, column) => `<m:e><m:f><m:num>${mathRun(String(row + column + 1))}</m:num><m:den>${mathRun("n")}</m:den></m:f></m:e>`).join("")}</m:mr>`).join("");
  const tall = `<w:p><m:oMathPara><m:oMath>${mathRun("A=")}<m:d><m:dPr><m:begChr m:val="["/><m:endChr m:val="]"/></m:dPr><m:e><m:m>${rows}</m:m></m:e></m:d></m:oMath></m:oMathPara></w:p>`;
  return packageDocx(filler + tall + paragraph("The line after the tall equation."), "", raw);
}

// Equations the page cannot draw: a carrier with no equation in it, and one
// whose single run holds 300,000 characters, beside one it draws. Each of
// the first two keeps its "[Equation]" marker.
export async function makeUndrawableDocx() {
  const huge = mathRun("x".repeat(300000));
  const body = `<w:p><w:r><w:t xml:space="preserve">drawn: </w:t></w:r>${carrier(`<m:oMath>${mathRun("y=1")}</m:oMath>`, 0)}</w:p>` +
    `<w:p><w:r><w:t xml:space="preserve">empty: </w:t></w:r><w:r><w:rPr><w:rStyle w:val="LeanDocEquation1"/></w:rPr>` +
    `<mc:AlternateContent xmlns:mc="${MC}" xmlns:ldmath="urn:leandoc:math"><mc:Choice Requires="ldmath"><w:r><w:t>none</w:t></w:r>` +
    `</mc:Choice><mc:Fallback><w:t>[Equation]</w:t></mc:Fallback></mc:AlternateContent></w:r></w:p>` +
    `<w:p><w:r><w:t xml:space="preserve">huge: </w:t></w:r>${carrier(`<m:oMath>${huge}</m:oMath>`, 2)}</w:p>`;
  return rawPackage(body, 2);
}

// Carrier numbers written where the core never writes them: inside the
// equation (a run's and an object's properties, one of them naming the
// next carrier's number), and a second carrier with the same number. The
// reader draws each carrier's own equation.
export async function makeHijackedDocx() {
  const forgedStyle = (number) => `<w:rPr><w:rStyle w:val="LeanDocEquation${number}"/></w:rPr>`;
  const own = `<m:oMath><m:sSup><m:e>${x}</m:e><m:sup>${mathRun("2")}</m:sup></m:sSup>` +
    `<m:r>${forgedStyle(1)}<m:t>y</m:t></m:r><m:f><m:fPr><m:ctrlPr>${forgedStyle(0)}</m:ctrlPr></m:fPr>` +
    `<m:num>${mathRun("1")}</m:num><m:den>${mathRun("z")}</m:den></m:f></m:oMath>`;
  const body = `<w:p><w:r><w:t xml:space="preserve">own: </w:t></w:r>${carrier(own, 0)}</w:p>` +
    `<w:p><w:r><w:t xml:space="preserve">second: </w:t></w:r>${carrier(`<m:oMath>${mathRun("HIDDEN")}</m:oMath>`, 0)}</w:p>` +
    `<w:p><w:r><w:t xml:space="preserve">next: </w:t></w:r>${carrier(`<m:oMath>${mathRun("w=3")}</m:oMath>`, 1)}</w:p>`;
  return rawPackage(body, 3);
}

// Two sections, each with a header of its own that holds a carrier the
// page cannot draw (no equation in it), both numbered 0, as the core numbers
// each part from 0. The first section has two pages, so its header repeats.
// Each header counts once in the fidelity bar.
export async function makeTwoHeadersDocx() {
  const broken = `<w:r><w:rPr><w:rStyle w:val="LeanDocEquation0"/></w:rPr><mc:AlternateContent xmlns:mc="${MC}" ` +
    `xmlns:ldmath="urn:leandoc:math"><mc:Choice Requires="ldmath"><w:r><w:t>none</w:t></w:r></mc:Choice>` +
    "<mc:Fallback><w:t>[Equation]</w:t></mc:Fallback></mc:AlternateContent></w:r>";
  const header = (text) => `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:hdr xmlns:w="${W}" xmlns:r="${R}"><w:p><w:r><w:t xml:space="preserve">${text} </w:t></w:r>${broken}</w:p></w:hdr>`;
  const section = (id) => `<w:sectPr><w:headerReference w:type="default" r:id="${id}"/><w:pgSz w:w="12240" w:h="15840"/>` +
    `<w:pgMar w:top="1440" w:right="1440" w:bottom="1440" w:left="1440" w:header="720" w:footer="720" w:gutter="0"/></w:sectPr>`;
  const zip = new JSZip();
  const options = { date: FIXED_DATE };
  zip.file("[Content_Types].xml", CONTENT_TYPES.replace("</Types>",
    '<Override PartName="/word/header2.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"/>\n</Types>'), options);
  zip.file("_rels/.rels", ROOT_RELS, options);
  zip.file("word/document.xml", `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:document xmlns:w="${W}" xmlns:r="${R}"><w:body><w:p><w:r><w:t>First section.</w:t></w:r><w:r><w:br w:type="page"/></w:r>` +
    `<w:r><w:t>Its second page.</w:t></w:r></w:p><w:p><w:pPr>${section("rId3")}</w:pPr></w:p>` +
    `<w:p><w:r><w:t>Second section.</w:t></w:r></w:p>${section("rId4")}</w:body></w:document>`, options);
  zip.file("word/_rels/document.xml.rels", DOCUMENT_RELS.replace("</Relationships>",
    '<Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/header" Target="header2.xml"/>\n</Relationships>'), options);
  zip.file("word/styles.xml", STYLES, options);
  zip.file("word/settings.xml", SETTINGS, options);
  zip.file("word/header1.xml", header("first header"), options);
  zip.file("word/header2.xml", header("second header"), options);
  const bytes = await zip.generateAsync({ type: "nodebuffer", compression: "DEFLATE" });
  return { bytes, report: report(bytes, 2) };
}

async function rawPackage(body, equations) {
  const zip = new JSZip();
  const options = { date: FIXED_DATE };
  zip.file("[Content_Types].xml", CONTENT_TYPES.replace(/<Override PartName="\/word\/header1\.xml"[^>]*\/>\n?/, ""), options);
  zip.file("_rels/.rels", ROOT_RELS, options);
  zip.file("word/document.xml", `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:document xmlns:w="${W}" xmlns:r="${R}" xmlns:m="${MATH}"><w:body>${body}<w:sectPr><w:pgSz w:w="12240" w:h="15840"/>` +
    `<w:pgMar w:top="1440" w:right="1440" w:bottom="1440" w:left="1440" w:header="720" w:footer="720" w:gutter="0"/></w:sectPr></w:body></w:document>`, options);
  zip.file("word/_rels/document.xml.rels", DOCUMENT_RELS.replace(/<Relationship Id="rId3"[^>]*\/>\n?/, ""), options);
  zip.file("word/styles.xml", STYLES, options);
  zip.file("word/settings.xml", SETTINGS, options);
  const bytes = await zip.generateAsync({ type: "nodebuffer", compression: "DEFLATE" });
  return { bytes, report: report(bytes, equations) };
}

// Plain paragraphs only, for the check that a document without equations
// never loads the equation code.
export function makePlainDocx() {
  return packageDocx(paragraph("A document without equations.") + paragraph("A second paragraph."));
}
