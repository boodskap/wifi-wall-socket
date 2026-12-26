// Presses the page's buttons in a real browser, against the stand-in: node tests/test_page.js [picture.png]
// Needs Playwright with Chromium.
const assert = require("assert"), path = require("path"), { execFileSync, execFile } = require("child_process");
const Fake = require("./fake_module.js"), { chromium } = require("playwright");
(async () => {
  const m = new Fake(), port = await m.listen();
  await new Promise((r, no) => execFile("python3", [path.join(__dirname, "../tools/setup.py"), "127.0.0.1:" + port, "--product", "bulb", "--name", "Porch lamp"], { env: { ...process.env, SWITCH_PASSWORD: "correct horse" } }, (e) => (e ? no(e) : r())));
  const browser = await chromium.launch(process.env.CHROME ? { executablePath: process.env.CHROME } : {});
  const page = await browser.newPage({ viewport: { width: 390, height: 900 }, deviceScaleFactor: 2, httpCredentials: { username: "admin", password: "correct horse" } });
  const errors = []; page.on("pageerror", (e) => errors.push(e.message));
  await page.goto(`http://127.0.0.1:${port}/script/1/ui`);
  await page.waitForFunction(() => document.getElementById("p").textContent === "Off");
  m.load = 9;
  await page.click("#p"); await page.waitForFunction(() => document.getElementById("p").textContent === "On"); assert(m.output);
  await page.fill("#cn", "45"); await page.click("#cg"); await page.waitForFunction(() => /Countdown started/.test(m.textContent)); assert.strictEqual(m.timer.seconds, 2700);
  await page.click("#tg"); await page.waitForFunction(() => /On at 18:30, every day/.test(l.textContent));
  await page.selectOption("#tk", "sunrise"); await page.selectOption("#to", "0"); await page.click("#d label:nth-child(6)"); await page.click("#d label:nth-child(7)"); await page.click("#tg");
  await page.waitForFunction(() => /Off at sunrise, Mon Tue Wed Thu Fri/.test(l.textContent));
  assert.deepStrictEqual(m.jobs.map((j) => j.timespec), ["0 30 18 * * MON,TUE,WED,THU,FRI,SAT,SUN", "@sunrise+00h00m * * MON,TUE,WED,THU,FRI"]);
  await page.fill("#an", "120"); await page.click("#ag"); await page.waitForFunction(() => /Saved/.test(m.textContent)); assert.strictEqual(m.config.switch.auto_off_delay, 7200);
  await page.waitForTimeout(6500); await page.waitForFunction(() => m.textContent === "");
  assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
  if (process.argv[2]) await page.screenshot({ path: process.argv[2], fullPage: true });
  await page.click("#l button"); await page.waitForFunction(() => l.children.length === 1); assert.strictEqual(m.jobs.length, 1);
  await page.fill("#cn", "0"); await page.click("#cg"); await page.waitForFunction(() => /choose 1 to 1440/.test(m.textContent));
  m.heat = 90; await m.tick(); await page.waitForFunction(() => /switched off: too hot/.test(document.getElementById("m").textContent));
  assert.deepStrictEqual(errors, []);
  await browser.close(); m.server.close(); console.log("ok   the page's buttons, countdown, timers and messages");
})().catch((e) => { console.error(e); process.exit(1); });
