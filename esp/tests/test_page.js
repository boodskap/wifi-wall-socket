// Presses the buttons of both pages in a real browser, on top of the switch's own file: tests/run.sh
const assert = require("assert"), http = require("http"), fs = require("fs"), path = require("path"), { spawn } = require("child_process"), { chromium } = require("playwright");
const pages = fs.readFileSync(path.join(__dirname, "../wifi_switch/pages.h"), "utf8"), page_ = (n) => pages.split(`char ${n}[] PROGMEM = R"PAGE(`)[1].split(')PAGE"')[0];
const core = spawn(process.argv[2]), waiting = []; let rest = "";
core.stdout.on("data", (d) => { rest += d; for (let i; (i = rest.indexOf("\n")) >= 0; rest = rest.slice(i + 1)) waiting.shift()(rest.slice(0, i)); });
const ask = (m, p) => new Promise((r) => { waiting.push((l) => r([+l.slice(0, 3), l.slice(4)])); core.stdin.write(m + " " + JSON.stringify(p || {}) + "\n"); });
let saved = null, uploaded = 0, cfg = { name: "Porch lamp", ssid: "", tz: "IST-5:30", url: "", has_token: false, has_password: false, boodskap: 0, address: "wifi-bulb-12ab.local", built: "today" };
const server = http.createServer((q, a) => { const parts = []; q.on("data", (d) => parts.push(d)); q.on("end", async () => { const body = Buffer.concat(parts).toString("latin1"), u = q.url.slice(1);
  const send = (s, t, type = "application/json") => { a.writeHead(s, { "Content-Type": type }); a.end(t); };
  if (u === "" || u === "settings") return send(200, page_(u ? "SETTINGS_PAGE" : "PAGE"), "text/html; charset=utf-8");
  if (u === "state") return send(...(await ask("state")));
  if (u === "config") { if (q.method === "POST") { saved = JSON.parse(body); return saved.name === "bad" ? send(400, '{"message":"the name needs 1 to 40 letters"}') : send(200, '{"address":"wifi-bulb-12ab.local"}'); } return send(200, JSON.stringify(cfg)); }
  if (u === "update") { assert.strictEqual(q.headers["x-switch"], "1"); uploaded = body.length; return send(200, "{}"); }
  if (u.startsWith("rpc/")) { assert(q.method === "POST" && /json/.test(q.headers["content-type"])); return send(...(await ask(u.slice(4), JSON.parse(body)))); }
  send(404, "{}"); }); });
(async () => {
  await new Promise((r) => server.listen(0, "127.0.0.1", r)); const base = `http://127.0.0.1:${server.address().port}/`, b = await chromium.launch();
  const page = await b.newPage({ viewport: { width: 390, height: 900 }, deviceScaleFactor: 2 }), errors = []; page.on("pageerror", (e) => errors.push(e.message));
  const is = (f, x) => page.waitForFunction(f, x, { timeout: 8000 });
  await page.goto(base); await is(() => p.textContent === "On" && /^Limit 2 A, 31/.test(i.textContent));
  await page.click("#p"); await is(() => p.textContent === "Off"); await page.click("#p"); await is(() => p.textContent === "On");
  await page.fill("#cn", "45"); await page.click("#cg"); await is(() => /Off at \d\d:\d\d/.test(i.textContent)); await ask("wait", { s: 2701 }); await is(() => p.textContent === "Off");
  await page.click("#tg"); await is(() => /On at 18:30, every day/.test(l.textContent)); await page.selectOption("#tk", "sunset"); await page.click("#d label:nth-child(7)"); await page.click("#tg"); await is(() => /On at sunset, Mon Tue Wed Thu Fri Sat/.test(l.textContent));
  await page.fill("#an", "120"); await page.click("#ag"); await is(() => /Saved/.test(m.textContent)); if (process.argv[3]) await page.screenshot({ path: process.argv[3] + "_main.png", fullPage: true });
  await page.click("#l button"); await is(() => l.children.length === 1); await page.click("#p"); await is(() => p.textContent === "On"); await ask("heat", { c: 80 }); await is(() => /switched off: too hot/.test(document.getElementById("m").textContent)); await page.click("#p"); await page.waitForTimeout(500); await is(() => p.textContent === "Off" && /too hot/.test(document.getElementById("m").textContent));
  assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
  await page.click("#st"); await is(() => document.getElementById("name").value === "Porch lamp" && document.getElementById("password").required); assert(await page.isHidden("#u"));
  await page.fill("#ssid", "Home"); await page.fill("#key", "secret123"); await page.fill("#password", "correct horse"); await page.fill("#lat", "13.08"); await page.fill("#lon", "80.27"); if (process.argv[3]) await page.screenshot({ path: process.argv[3] + "_settings.png", fullPage: true }); await page.click("#s"); await is(() => /Saved. It restarts/.test(m.textContent));
  assert.deepStrictEqual(saved, { name: "Porch lamp", ssid: "Home", key: "secret123", password: "correct horse", tz: "IST-5:30", url: "", token: "", lat: 13.08, lon: 80.27 });
  cfg = { ...cfg, ssid: "Home", has_password: true, tz: "EET-2", boodskap: 202 }; await page.goto(base + "settings"); await is(() => tz.value === "EET-2" && !u.hidden); await page.fill("#name", "bad"); await page.click("#s"); await is(() => /needs 1 to 40/.test(m.textContent)); assert(!("key" in saved));
  await page.setInputFiles("#bin", { name: "x.bin", mimeType: "application/octet-stream", buffer: Buffer.alloc(5000) }); await page.click("#ub"); await is(() => /Loaded/.test(m.textContent)); assert(uploaded > 5000);
  assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth)); assert.deepStrictEqual(errors, []);
  await b.close(); server.close(); core.kill(); console.log("ok   both pages: buttons, countdown, timers, messages, settings, new program");
})().catch((e) => { console.error(e); process.exit(1); });
