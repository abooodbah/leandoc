// U-16 on Windows: scrolls a document in the real LeanDoc, ends the process,
// opens the document again, and compares the places.
//
//   node tests/usage/reopen-windows.mjs dist/LeanDoc.exe
//
// WebView2 reads WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS itself, so LeanDoc
// needs no hook for this: the test asks for a debugging port and drives the
// page through it. It does not read the variable in a process with
// administrator rights, such as every one on a CI runner; there the test sets
// WebView2's policy for LeanDoc.exe while it runs, and removes it after.
// LEANDOC_BROWSER_PROFILE=plain (a measuring switch) keeps LeanDoc's own
// arguments from taking its place.
import assert from "node:assert/strict";
import { execFileSync, spawn } from "node:child_process";
import { existsSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import os from "node:os";
import path from "node:path";
import { chromium } from "playwright-core";
import { makeBigDocx } from "../reader/make-big-docx.mjs";

const PORT = 9377;
const POLICY = "HKLM\\SOFTWARE\\Policies\\Microsoft\\Edge\\WebView2\\AdditionalBrowserArguments";
const program = path.resolve(process.argv[2]);
const work = mkdtempSync(path.join(os.tmpdir(), "leandoc-u16-"));
const report = path.join(work, "a name to keep private.docx");
const places = path.join(work, "data", "places.txt");
writeFileSync(report, (await makeBigDocx(80)).bytes);

const pause = (milliseconds) => new Promise((resolve) => setTimeout(resolve, milliseconds));

async function withLeanDoc(body) {
  const child = spawn(program, ["--trace-timing", "--", report], {
    env: { ...process.env, LEANDOC_TEST_DATA_DIR: path.dirname(places),
      LEANDOC_BROWSER_PROFILE: "plain", WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS: `--remote-debugging-port=${PORT}` },
    stdio: ["ignore", "pipe", "ignore"]
  });
  let browser;
  try {
    let output = "";
    child.stdout.on("data", (chunk) => { output += chunk; });
    for (let tries = 0; !output.includes("LEANDOC_TIMING rendered"); tries += 1) {
      assert.ok(tries < 300, `the document was never rendered: ${output}`);
      await pause(100);
    }
    for (let tries = 0; !browser; tries += 1) {
      browser = await chromium.connectOverCDP(`http://127.0.0.1:${PORT}`).catch((error) => {
        if (tries < 20) {
          return null;
        }
        const running = execFileSync("powershell", ["-NoProfile", "-Command",
          "(Get-CimInstance Win32_Process -Filter \"name='msedgewebview2.exe'\" | Where-Object CommandLine -notmatch '--type=').CommandLine"], { encoding: "utf8" });
        throw new Error(`no debugging port (${error.message.split("\n")[0]}); the browser runs as: ${running}`);
      });
      await pause(500);
    }
    const page = browser.contexts()[0].pages().find((item) => item.url().includes("reader.html"));
    await body(page);
  } finally {
    await browser?.close().catch(() => {});
    // The whole tree, at once, as when Windows ends it.
    execFileSync("taskkill", ["/F", "/T", "/PID", String(child.pid)], { stdio: "ignore" });
    await pause(1500);
  }
}

const topText = (page) => page.evaluate(() => {
  const top = document.getElementById("docScroller").getBoundingClientRect().top;
  return [...document.querySelectorAll("#docBody p.ld-p")].find((node) =>
    node.textContent.trim() && node.getBoundingClientRect().bottom > top + 1).textContent.slice(0, 40);
});

const policy = (...change) => {
  try {
    execFileSync("reg", change, { stdio: "ignore" });
  } catch {
    // Without administrator rights the variable above does it.
  }
};

try {
  policy("add", POLICY, "/v", path.basename(program), "/t", "REG_SZ", "/d", `--remote-debugging-port=${PORT}`, "/f");
  let left = "";
  await withLeanDoc(async (page) => {
    await page.focus("#docScroller");
    await page.keyboard.press("End");
    await page.keyboard.press("PageUp");
    await pause(1500);
    left = await topText(page);
  });
  assert.match(left, /^Page (79|80), /, "scrolled near the end");
  assert.match(readFileSync(places, "utf8"), /^[0-9a-f]{16}\t[0-9a-f]{16}\tv1;\d+;\d+;[0-9a-f]{8}\t\d+\n$/, "keys and a place only");
  await withLeanDoc(async (page) => {
    assert.equal(await topText(page), left, "opened at the place");
    await page.click("#settingsButton");
    await page.click("#settingsPlacesClear");
    await page.waitForSelector("#statusToast:not([hidden])");
  });
  assert.equal(existsSync(places), false, "forgetting the places removes the file");
  console.log(`left and reopened at '${left}'`);
} finally {
  policy("delete", POLICY, "/v", path.basename(program), "/f");
  rmSync(work, { recursive: true, force: true, maxRetries: 5, retryDelay: 500 });
}
