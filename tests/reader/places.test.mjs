// "Reopen a file where you stopped" (SPEC 5.4) in Chromium with a fake host:
// what the page saves, where it opens again, and what it never does.
import assert from "node:assert/strict";
import { mkdirSync, rmSync } from "node:fs";
import path from "node:path";
import { after, before, test } from "node:test";
import { FakeHost, launchBrowser, stageAssets } from "./fake-host.mjs";
import { makeBigDocx } from "./make-big-docx.mjs";
import { makeBodyDocx } from "./make-body-docx.mjs";

let browser;
let assets;

before(async () => {
  assets = stageAssets();
  browser = await launchBrowser();
});

after(async () => {
  await browser?.close();
  if (assets) {
    rmSync(assets, { recursive: true, force: true });
  }
});

// Notes, frame by frame, where the document is while it can be seen.
const WATCH_FRAMES = `(() => {
  window.__frames = [];
  const look = () => {
    const pane = document.getElementById("readerPane");
    const body = document.getElementById("docBody");
    if (pane && !pane.hidden && getComputedStyle(body).visibility === "visible" && body.firstChild) {
      window.__frames.push(document.getElementById("docScroller").scrollTop);
    }
    requestAnimationFrame(look);
  };
  requestAnimationFrame(look);
})();`;

async function withHost(options, body) {
  const host = await FakeHost.open(browser, assets, { places: true, initScript: WATCH_FRAMES, ...options });
  try {
    await body(host);
    assert.deepEqual(host.consoleErrors, [], "no console errors");
    assert.deepEqual(await host.cspViolations(), [], "no Content Security Policy violations");
  } finally {
    await host.close();
  }
}

// The text of the first whole line in the window, and how far below the
// window's top it is.
function topLine(host) {
  return host.page.evaluate(() => {
    const top = document.getElementById("docScroller").getBoundingClientRect().top;
    const range = document.createRange();
    let line = null;
    const walker = document.createTreeWalker(document.getElementById("docBody"), NodeFilter.SHOW_TEXT);
    while (walker.nextNode()) {
      const node = walker.currentNode;
      if (!node.parentElement.closest("p.ld-p") || node.parentElement.closest("p.ld-p").getBoundingClientRect().bottom < top) {
        continue;
      }
      for (let index = 0; index < node.length; index += 1) {
        range.setStart(node, index);
        range.setEnd(node, index + 1);
        const box = range.getClientRects()[0];
        if (box && box.top >= top - 1.6) {
          line = { text: (node.data.slice(index) + (walker.nextNode() ? walker.currentNode.data : "")).slice(0, 30), top: box.top - top };
          return line;
        }
      }
    }
    return line;
  });
}

const frame = (host) => host.page.evaluate(() => new Promise((resolve) => requestAnimationFrame(() => requestAnimationFrame(resolve))));
const pause = (milliseconds) => new Promise((resolve) => setTimeout(resolve, milliseconds));
const scrollTop = (host) => host.page.$eval("#docScroller", (node) => node.scrollTop);

// Scrolls as a person does (a wheel turn first) and resolves with the place.
async function scrollTo(host, top) {
  const saved = host.waitFor((message) => message.type === "place");
  await host.page.locator("#docScroller").dispatchEvent("wheel");
  await host.page.$eval("#docScroller", (node, value) => { node.scrollTop = value; }, top);
  return saved;
}

async function scrollToText(host, text, below = 0) {
  const top = await host.page.evaluate(([wanted, extra]) => {
    const scroller = document.getElementById("docScroller");
    const paragraph = [...document.querySelectorAll("#docBody p.ld-p")].find((node) => node.textContent.startsWith(wanted));
    return scroller.scrollTop + paragraph.getBoundingClientRect().top - scroller.getBoundingClientRect().top + extra;
  }, [text, below]);
  return scrollTo(host, top);
}

async function switchView(host, view) {
  const rendered = host.waitFor((message) => message.type === "rendered");
  await host.page.click(view === "reading" ? "#viewReading" : "#viewPage");
  await rendered;
  await frame(host);
}

const words = "river survey sample morning water bank current reading level station field note result method".split(" ");
const sentence = (seed, length) => Array.from({ length }, (_, index) => words[(seed * 5 + index * 3) % words.length]).join(" ");
const paragraph = (text) => `<w:p><w:r><w:t xml:space="preserve">${text}</w:t></w:r></w:p>`;
const story = (from, to) => Array.from({ length: to - from }, (_, index) => `Entry ${from + index}. ${sentence(from + index, 90)}`);
const makeStory = (texts) => makeBodyDocx(texts.map(paragraph).join(""));

test("scrolling saves a place, once it stops, and nothing readable", async () => {
  const { bytes, report } = await makeStory(story(0, 60));
  await withHost({}, async (host) => {
    await host.openDocument({ bytes, report });
    await pause(700);
    assert.deepEqual(host.ofType("place"), [], "a document only opened saves nothing");
    const saved = await scrollToText(host, "Entry 30.");
    assert.deepEqual(Object.keys(saved).sort(), ["generation", "place", "tab", "type"]);
    assert.equal(saved.tab, 1);
    assert.equal(saved.generation, 1);
    assert.match(saved.place, /^v1;30;0;[0-9a-f]{8}$/);
    await scrollTo(host, 0);
    assert.equal(host.ofType("place").at(-1).place, "v1;0;0;00000000", "the top is a place too");
    for (let step = 1; step <= 10; step += 1) {
      await host.page.$eval("#docScroller", (node, top) => { node.scrollTop = top; }, step * 100);
      await pause(30);
    }
    await pause(700);
    assert.equal(host.ofType("place").length, 3, "one place for one run of scrolling");
  });
});

test("a host about to be stopped asks for the place before the scrolling has settled", async () => {
  const { bytes, report } = await makeStory(story(0, 60));
  await withHost({}, async (host) => {
    await host.openDocument({ bytes, report });
    await host.send({ type: "savePlace" });
    assert.deepEqual(host.ofType("place"), [], "nothing to save before the reader scrolls");
    await host.page.$eval("#docScroller", (node) => { node.scrollTop = 2000; });
    await host.page.evaluate(() => new Promise(requestAnimationFrame));
    await host.send({ type: "savePlace" });
    await pause(50);
    assert.equal(host.ofType("place").length, 1);
    assert.match(host.ofType("place")[0].place, /^v1;[1-9]\d*;\d+;[0-9a-f]{8}$/);
    await pause(700);
    assert.equal(host.ofType("place").length, 1, "and not again when the pause is over");
  });
});

test("opening saves nothing, also after another document or when nothing moved", async () => {
  const first = await makeStory(story(0, 60));
  const second = await makeStory(story(100, 160));
  await withHost({}, async (host) => {
    await host.openDocument(first);
    // Android's page sends one after a change of zoom.
    await host.page.$eval("#docScroller", (node) => { node.dispatchEvent(new Event("scroll")); });
    await pause(700);
    assert.deepEqual(host.ofType("place"), [], "a scroll event with no scrolling");
    await scrollTo(host, 2000);
    const count = host.ofType("place").length;
    assert.equal(count, 1);
    await host.openDocument({ ...second, tab: 2 });
    await pause(700);
    assert.deepEqual(host.ofType("place").slice(count), [], "the new document's top is not a place");
    await host.openDocument({ ...second, tab: 3, place: "v1;30;0;00000000", placeMatch: "content" });
    await pause(700);
    assert.equal(host.ofType("place").length, count, "nor is the place it was opened at");
    // On a slow device the window's way to the top is heard while a long
    // document is still being put in, before its place is shown.
    await scrollTo(host, 2500);
    const before = host.ofType("place").length;
    await host.page.evaluate(() => {
      const scroller = document.getElementById("docScroller");
      new MutationObserver((_records, observer) => {
        observer.disconnect();
        scroller.dispatchEvent(new Event("scroll"));
      }).observe(document.getElementById("docBody"), { childList: true });
    });
    await host.openDocument({ ...await makeBigDocx(80), tab: 4, place: "v1;400;0;00000000", placeMatch: "content" });
    await pause(900);
    assert.deepEqual(host.ofType("place").slice(before), [], "nor is that of a long document");
  });
});

test("another file in the same tab of a host without paths opens at its own place", async () => {
  await withHost({}, async (host) => {
    await host.openDocument({ ...await makeStory(story(0, 60)), displayPath: "" });
    await scrollTo(host, 2000);
    const second = await makeStory(story(100, 160));
    await host.openDocument({ ...second, displayPath: "", generation: 2 });
    assert.equal(await host.page.$eval("#docScroller", (node) => node.scrollTop), 0);
    await scrollTo(host, 3000);
    const { place } = host.ofType("place").at(-1);
    await host.openDocument({ ...await makeStory(story(0, 60)), displayPath: "", generation: 3 });
    await host.openDocument({ ...second, displayPath: "", generation: 4, place });
    assert.match(place, /^v1;[1-9]/);
    assert.ok(await host.page.$eval("#docScroller", (node) => node.scrollTop) > 2800);
  });
});

test("a host that keeps no places gets none, and no setting", async () => {
  const { bytes, report } = await makeStory(story(0, 40));
  await withHost({ places: undefined }, async (host) => {
    await host.openDocument({ bytes, report });
    await host.page.$eval("#docScroller", (node) => { node.scrollTop = 900; });
    await pause(700);
    assert.deepEqual(host.ofType("place"), []);
    assert.equal(await host.page.$eval("#settingsPlaces", (node) => node.hidden), true);
  });
});

for (const view of ["page", "reading"]) {
  test(`a document opens again at the line it was left at (${view} view)`, async () => {
    const { bytes, report } = await makeStory(story(0, 60));
    let place;
    let line;
    await withHost({ view }, async (host) => {
      await host.openDocument({ bytes, report });
      // 52 px into the paragraph: the line that starts next is in its middle.
      place = (await scrollToText(host, "Entry 30.", 52)).place;
      line = await topLine(host);
      assert.ok(Number(place.split(";")[2]) > 0, `a character inside the paragraph: ${place}`);
    });
    await withHost({ view }, async (host) => {
      await host.openDocument({ bytes, report, place });
      await frame(host);
      const found = await topLine(host);
      assert.equal(found.text, line.text);
      assert.ok(Math.abs(found.top) <= 2, `at the window's top: ${found.top}`);
      const frames = await host.page.evaluate(() => window.__frames);
      assert.ok(frames.length && frames.every((top) => Math.abs(top - frames.at(-1)) <= 2), `never shown elsewhere: ${frames}`);
      await pause(700);
      assert.deepEqual(host.ofType("place"), [], "opening is not scrolling: nothing is saved");
    });
  });
}

test("the place holds in the other view, and going back and forth does not move it", async () => {
  const { bytes, report } = await makeStory(story(0, 80));
  let place;
  let line;
  await withHost({}, async (host) => {
    await host.openDocument({ bytes, report });
    place = (await scrollToText(host, "Entry 40.", 52)).place;
    line = await topLine(host);
    const inWindow = () => host.page.evaluate(() => {
      const box = document.getElementById("docScroller").getBoundingClientRect();
      const node = [...document.querySelectorAll("#docBody p.ld-p")].filter((item) => item.textContent.startsWith("Entry 40."));
      return node.some((item) => item.getBoundingClientRect().bottom > box.top && item.getBoundingClientRect().top < box.top + 40);
    });
    for (let round = 0; round < 3; round += 1) {
      await switchView(host, "reading");
      assert.ok(await inWindow(), "the same paragraph is at the top in the reading view");
      await switchView(host, "page");
    }
    const back = await topLine(host);
    assert.equal(back.text, line.text, "back at the same line");
    assert.ok(Math.abs(back.top - line.top) <= 2, `as far down as before: ${line.top}, ${back.top}`);
    await pause(700);
    assert.equal(host.ofType("place").length, 1, "and no other place was saved");
  });
  await withHost({ view: "reading" }, async (host) => {
    await host.openDocument({ bytes, report, place });
    await frame(host);
    const found = await host.page.evaluate(() => {
      const top = document.getElementById("docScroller").getBoundingClientRect().top;
      const node = [...document.querySelectorAll("#docBody p.ld-p")].find((item) => item.getBoundingClientRect().bottom > top + 1);
      return node.textContent.slice(0, 9);
    });
    assert.equal(found, "Entry 40.", "opened in the other view");
  });
});

for (const [pages, target] of [[300, 299], [300, 150], [1000, 1000]]) {
  test(`page ${target} of ${pages}: shown at the place, never at the top first`, async () => {
    const big = await makeBigDocx(pages);
    // Each page has 7 paragraphs and a page break; each tenth a heading more.
    const start = `Page ${target}, paragraph 1.`;
    let place;
    await withHost({}, async (host) => {
      await host.openDocument({ bytes: big.bytes, report: big.report });
      place = (await scrollToText(host, start)).place;
    });
    await withHost({}, async (host) => {
      const rendered = await host.openDocument({ bytes: big.bytes, report: big.report, place });
      assert.equal(rendered.pages, pages);
      await frame(host);
      await pause(300);
      const found = await host.page.evaluate((text) => {
        const box = document.getElementById("docScroller").getBoundingClientRect();
        const node = [...document.querySelectorAll("#docBody p.ld-p")].find((item) => item.textContent.startsWith(text));
        const scroller = document.getElementById("docScroller");
        return { top: node.getBoundingClientRect().top - box.top, end: scroller.scrollHeight - scroller.clientHeight - scroller.scrollTop };
      }, start);
      assert.ok(Math.abs(found.top) <= 2 || (found.top > 0 && found.top < 860 && found.end < 2),
        `the line is at the top, or as near as the end allows: ${JSON.stringify(found)}`);
      const frames = await host.page.evaluate(() => window.__frames);
      assert.ok(Math.min(...frames) > 5000, `no frame shows the first pages: ${frames.slice(0, 5)}`);
      const numbers = await host.page.evaluate(() => [...document.querySelectorAll("#docBody section.docx")]
        .map((page) => (page.textContent.match(/Page (\d+), paragraph 1\./) || [])[1]).filter(Boolean).map(Number));
      assert.deepEqual(numbers, Array.from({ length: pages }, (_, index) => index + 1), "every page is there, in order");
    });
  });
}

test("pages laid out late do not move the place", async () => {
  const { bytes, report } = await makeStory(story(0, 80));
  await withHost({}, async (host) => {
    await host.openDocument({ bytes, report, place: "v1;50;0;00000000" });
    await frame(host);
    assert.match((await topLine(host)).text, /^Entry 50\./);
    // Something above grows, as a picture or a page drawn late does.
    await host.page.evaluate(() => {
      document.querySelector("#docBody section.docx").style.marginBottom = "777px";
    });
    await frame(host);
    let found = await topLine(host);
    assert.match(found.text, /^Entry 50\./);
    assert.ok(Math.abs(found.top) <= 2, `${found.top}`);
    await host.page.setViewportSize({ width: 900, height: 600 });
    await frame(host);
    found = await topLine(host);
    assert.match(found.text, /^Entry 50\./, "nor does another window size");
    // Once the reader scrolls, the page leaves the position alone.
    await scrollTo(host, 200);
    await host.page.evaluate(() => {
      document.querySelector("#docBody section.docx:last-child").style.marginBottom = "300px";
    });
    await frame(host);
    assert.equal(await scrollTop(host), 200);
  });
});

test("an edited file opens near its old place", async () => {
  const texts = story(0, 60);
  const { bytes, report } = await makeStory(texts);
  let place;
  await withHost({}, async (host) => {
    await host.openDocument({ bytes, report });
    place = (await scrollToText(host, "Entry 30.")).place;
  });
  const opened = async (edited, options) => {
    let line;
    const file = await makeStory(edited);
    await withHost({}, async (host) => {
      await host.openDocument({ ...file, place, ...options });
      await frame(host);
      line = (await scrollTop(host)) <= 1 ? "top" : (await topLine(host)).text;
    });
    return line;
  };
  const more = [...story(100, 112), ...texts];
  assert.match(await opened(more, { placeMatch: "path" }), /^Entry 30\./, "text added before it");
  assert.match(await opened(more, { placeMatch: "name" }), /^Entry 30\./, "the same where the system gives no path");
  assert.match(await opened(texts.slice(10), { placeMatch: "path" }), /^Entry 30\./, "text removed before it");
  const without = texts.filter((_, index) => index !== 30);
  assert.match(await opened(without, { placeMatch: "path" }), /^Entry 31\./, "the paragraph itself removed");
  assert.equal(await opened(without, { placeMatch: "name" }), "top", "under a name alone it may be another document");
  assert.match(await opened(texts.slice(0, 2), { placeMatch: "path" }), /^Entry 1\./, "a file now shorter than its place");
});

test("a place past the end is the end, and a damaged one is the top", async () => {
  const { bytes, report } = await makeStory(story(0, 60));
  await withHost({}, async (host) => {
    await host.openDocument({ bytes, report, place: "v1;99999;99999;00000000", placeMatch: "path" });
    await frame(host);
    const left = await host.page.$eval("#docScroller", (node) => node.scrollHeight - node.clientHeight - node.scrollTop);
    assert.ok(left <= 2, `${left}`);
  });
  for (const place of ["", "v2;30;0;00000000", "v1;-3;0;00000000", "v1;30", 7, null, "v1;30;0;<img>"]) {
    await withHost({}, async (host) => {
      await host.openDocument({ bytes, report, place });
      await frame(host);
      assert.equal(await scrollTop(host), 0, String(place));
    });
  }
});

test("a place in the part of a paragraph that continues on the next page", async () => {
  const { bytes, report } = await makeStory(story(0, 60));
  let place;
  let text;
  await withHost({}, async (host) => {
    await host.openDocument({ bytes, report });
    const top = await host.page.evaluate(() => {
      const scroller = document.getElementById("docScroller");
      const part = document.querySelectorAll("#docBody p[data-ld-continued]")[2];
      return scroller.scrollTop + part.getBoundingClientRect().top - scroller.getBoundingClientRect().top;
    });
    place = (await scrollTo(host, top)).place;
    text = (await topLine(host)).text;
  });
  await withHost({}, async (host) => {
    await host.openDocument({ bytes, report, place });
    await frame(host);
    assert.equal((await topLine(host)).text, text);
  });
});

// Splitting pages while the document was scrolled put three pages' text on one
// page, which hid all but the first part of it.
test("a switch back to the page view splits a scrolled document as the first render did", async () => {
  const { bytes, report } = await makeStory(story(0, 80));
  await withHost({}, async (host) => {
    await host.openDocument({ bytes, report });
    const pages = () => host.page.$$eval("#docBody section.docx", (nodes) => nodes.map((node) => `${node.offsetHeight} ${node.textContent.length}`));
    const first = await pages();
    await scrollToText(host, "Entry 40.");
    await switchView(host, "reading");
    await switchView(host, "page");
    assert.deepEqual(await pages(), first);
  });
});

test("a link, a heading, and a reload win over the saved place", async () => {
  const big = await makeBigDocx(300);
  await withHost({}, async (host) => {
    const place = "v1;1000;0;00000000";
    await host.openDocument({ bytes: big.bytes, report: big.report, place });
    await host.page.locator("#outlineList a").nth(20).click();
    await frame(host);
    await pause(700);
    const heading = await host.page.evaluate(() => {
      const box = document.getElementById("docScroller").getBoundingClientRect();
      return document.querySelector('[data-ld-target="20"]').getBoundingClientRect().top - box.top;
    });
    assert.ok(Math.abs(heading) <= 40, `the heading stays: ${heading}`);
    assert.equal(host.ofType("place").length, 1, "and is the new place");
    const before = await scrollTop(host);
    await host.openDocument({ generation: 2, bytes: big.bytes, report: big.report, place, placeMatch: "path" });
    await frame(host);
    assert.ok(Math.abs(await scrollTop(host) - before) <= 40, "a reload keeps its own position");
  });
});

test("a tab comes back to its own position, and a waiting place is saved before it goes", async () => {
  const first = await makeStory(story(0, 60));
  const second = await makeStory(story(200, 260));
  await withHost({}, async (host) => {
    const tabs = { type: "tabs", active: 1, tabs: [{ id: 1, name: "a.docx", path: "/a.docx" }, { id: 2, name: "b.docx", path: "/b.docx" }] };
    await host.send(tabs);
    await host.openDocument({ ...first, tab: 1, displayPath: "/a.docx" });
    await host.page.$eval("#docScroller", (node) => { node.scrollTop = 1500; });
    await frame(host);
    await host.page.keyboard.press("Control+Tab");
    const order = host.messages.filter((message) => message.type === "place" || message.type === "selectTab").map((message) => message.type);
    assert.deepEqual(order, ["place", "selectTab"], "the place goes first");
    await host.send({ ...tabs, active: 2 });
    await host.openDocument({ ...second, tab: 2, displayPath: "/b.docx" });
    await frame(host);
    assert.equal(await scrollTop(host), 0);
    await host.send(tabs);
    await host.openDocument({ ...first, tab: 1, generation: 2, displayPath: "/a.docx", place: "v1;50;0;00000000" });
    await frame(host);
    assert.ok(Math.abs(await scrollTop(host) - 1500) <= 2, `its own position, not the host's: ${await scrollTop(host)}`);
    await host.page.$eval("#docScroller", (node) => { node.scrollTop = 900; });
    await frame(host);
    await host.page.keyboard.press("Control+w");
    assert.deepEqual(host.messages.slice(-2).map((message) => message.type), ["place", "closeTab"]);
  });
});

test("the reader can forget every place", async () => {
  const { bytes, report } = await makeStory(story(0, 60));
  await withHost({}, async (host) => {
    await host.openDocument({ bytes, report });
    await host.page.$eval("#docScroller", (node) => { node.scrollTop = 1500; });
    await host.page.click("#settingsButton");
    assert.equal(await host.page.isVisible("#settingsPlaces"), true);
    assert.match(await host.page.textContent("#settingsPlacesNote"), /on this device only/);
    const cleared = host.waitFor((message) => message.type === "clearPlaces");
    await host.page.click("#settingsPlacesClear");
    await cleared;
    const count = host.ofType("place").length;
    await host.send({ type: "placesCleared", ok: true });
    assert.match(await host.page.textContent("#statusToast"), /forgot all reading positions/);
    await pause(700);
    assert.equal(host.ofType("place").length, count, "a place waiting to be saved is dropped");
    await scrollTo(host, 1500 + 400);
    await scrollTo(host, 1500);
    assert.equal(host.ofType("place").length, count + 2, "scrolling on saves again");
    await host.send({ type: "placesCleared", ok: false });
    assert.match(await host.page.textContent("#statusToast"), /could not forget/);
  });
});

test("screenshots of the setting, in light and dark and in each language", async () => {
  const folder = path.resolve(import.meta.dirname, "../../artifacts/reader-screenshots");
  mkdirSync(folder, { recursive: true });
  const { bytes, report } = await makeStory(story(0, 10));
  for (const [theme, language] of [["light", "en"], ["dark", "en"], ["light", "zh-CN"], ["light", "ja"], ["light", "ru"]]) {
    await withHost({ theme, language, query: `?lang=${language}` }, async (host) => {
      await host.openDocument({ bytes, report });
      await host.page.click("#settingsButton");
      await host.page.$eval("#settingsPlaces", (node) => node.scrollIntoView({ block: "center" }));
      const cut = await host.page.$$eval("#settingsPlaces *", (nodes) => nodes.filter((node) => node.scrollWidth > node.clientWidth + 1 && getComputedStyle(node).display !== "inline").map((node) => node.textContent));
      assert.deepEqual(cut, [], `nothing is cut off (${language})`);
      await host.page.evaluate(() => document.fonts.ready);
      await host.page.screenshot({ path: path.join(folder, `settings-places-${language}-${theme}.png`) });
    });
  }
});
