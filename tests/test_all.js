// Runs the set-up tool and the script against the stand-in for the module: node tests/test_all.js
const assert = require("assert"), path = require("path"), { execFile } = require("child_process");
const Fake = require("./fake_module.js");
const TOOL = path.join(__dirname, "..", "tools", "setup.py");
const setup = (port, args, env = {}) => new Promise((r) => execFile("python3", [TOOL, "127.0.0.1:" + port, ...args], { env: { ...process.env, SWITCH_PASSWORD: "correct horse", ...env } }, (e, out, err) => r({ ok: !e, out, err })));
const tests = {
  async "set-up: limits, start state, script, password, own Wi-Fi off"() {
    const m = new Fake(), port = await m.listen();
    const r = await setup(port, ["--product", "bulb", "--name", "Porch \u00e9\"x"]);
    assert(r.ok, r.err);
    const c = m.config.switch;
    assert.deepStrictEqual([c.current_limit, c.power_limit, c.initial_state, c.in_mode, m.config.wifi.ap.enable], [2, 460, "on", "detached", false]);
    assert(m.scripts[0].running && m.scripts[0].enable && m.ha1);
    console.log("   script on the module: " + m.scripts[0].code.length + " bytes");
    // Again, with the password now set, and as the other product
    const again = await setup(port, ["--product", "socket", "--auto-off-min", "90"]);
    assert(again.ok, again.err);
    assert.deepStrictEqual([c.current_limit, c.initial_state, c.auto_off, c.auto_off_delay, m.scripts.length], [10, "off", true, 5400, 1]);
    const wrong = await setup(port, ["--product", "bulb"], { SWITCH_PASSWORD: "something else" });
    assert(!wrong.ok && /refused the password/.test(wrong.err));
    m.server.close();
  },
  async "set-up: stops when the module does not keep the limit"() {
    const m = new Fake(), port = await m.listen();
    m.limitWorks = false;
    const r = await setup(port, ["--product", "bulb"]);
    assert(!r.ok && /NOT ready/.test(r.err), r.err);
    assert.strictEqual(m.output, false);
    m.server.close();
  },
  async "heat: off, stays off, and may come on again when cool"() {
    const m = await ready();
    m.set(true); m.heat = 84; await m.tick(); assert(m.output);
    m.heat = 85; await m.tick(); assert(!m.output);
    m.heat = 75; m.set(true); await m.tick(); assert(!m.output, "still warm");
    m.heat = 69; await m.tick(); m.set(true); await m.tick(); assert(m.output);
    m.heat = null; await m.tick(); assert(!m.output, "no thermometer");
  },
  async "push switch: the socket has one, the bulb holder does not"() {
    const m = new Fake(), port = await m.listen();
    let r = await setup(port, ["--product", "bulb"]); assert(r.ok, r.err);
    m.press(); assert(!m.output, "the bulb holder has nothing on SW");
    r = await setup(port, ["--product", "socket"]); assert(r.ok, r.err);
    assert.deepStrictEqual([m.config.input.type, m.config.switch.in_mode], ["button", "momentary"]);
    m.press(); await m.tick(); assert(m.output, "press on");
    m.press(); await m.tick(); assert(!m.output, "press off");
    // While it is hot the module itself obeys the press, and the script takes it back at once
    m.heat = 86; await m.tick(); m.press(); await new Promise((r) => setTimeout(r, 20)); assert(!m.output, "press while hot, and before the next look");
    m.load = 2600; m.heat = 45; await m.tick(); m.press(); await m.tick(2); assert(!m.output, "press with too much current");
    m.server.close();
  },
  async "current: off after two looks, a short surge is let through"() {
    const m = await ready();
    m.load = 700; m.set(true); await m.tick(); assert(m.output);
    m.load = 9; await m.tick(); m.load = 700; await m.tick(); assert(m.output);
    await m.tick(); assert(!m.output);
  },
  async "Boodskap: reports, obeys new orders, passes over old ones"() {
    let waiting = [{ id: "c1", name: "switch", value: true }];
    const acks = [], bodies = [];
    const m = await ready({ url: "https://example.test/x", token: "T0KEN" }, (q) => {
      assert.strictEqual(q.headers.Authorization, "Bearer T0KEN");
      if (q.url.endsWith("/messages")) { bodies.push(JSON.parse(q.body)); assert(q.headers["Idempotency-Key"]); return { code: 202, body: "{}" }; }
      if (q.url.endsWith("/ack")) { acks.push(q.url); return { code: 200, body: "{}" }; }
      const after = (q.url.split("after=")[1] || "");
      return { code: 200, body: JSON.stringify({ data: waiting.filter((c) => c.id > after) }) };
    });
    await m.tick(4);
    assert.strictEqual(m.output, false, "an order from before the start");
    assert.strictEqual(bodies.length, 1);
    waiting.push({ id: "c2", name: "switch", value: "true" });
    await m.tick(3);
    assert(m.output); assert.strictEqual(bodies.at(-1).switched_on, true);
    waiting.push({ id: "c3", name: "on_for_min", value: 20 }); await m.tick(5);
    assert.strictEqual(m.timer.seconds, 1200);
    waiting.push({ id: "c4", name: "switch", value: false }); await m.tick(5);
    assert(!m.output); assert.strictEqual(acks.length, 3);
    waiting.push({ id: "c5", name: "switch", value: "maybe" }, { id: "c6", name: "on_for_min", value: "-5" }); await m.tick(4);
    assert(!m.output);
    // The internet is away for a while, and somebody asks meanwhile
    const good = m.boodskap; m.boodskap = null; await m.tick(5);
    waiting.push({ id: "c7", name: "switch", value: true }); await m.tick(20); m.boodskap = good; await m.tick(30);
    assert(!m.output, "an order from the gap");
    waiting.push({ id: "c8", name: "switch", value: true }); await m.tick(4); assert(m.output);
    // Too hot: an order from outside does nothing
    m.heat = 90; await m.tick(2); assert(!m.output); waiting.push({ id: "c9", name: "switch", value: true }); await m.tick(5); assert(!m.output);
    assert.strictEqual(bodies.at(-1).alarm, true);
  },
  async "without Boodskap nothing is sent"() {
    const m = await ready(); await m.tick(200); assert.strictEqual(m.http.length, 0);
  },
};
async function ready(cloud, answer) {
  const m = new Fake(), port = await m.listen();
  const r = await setup(port, ["--product", "bulb", "--no-password", ...(cloud ? ["--boodskap", cloud.url] : [])], { BOODSKAP_TOKEN: cloud ? cloud.token : "" });
  assert(r.ok, r.err); m.server.close(); m.boodskap = answer || null; return m;
}
(async () => {
  let bad = 0;
  for (const [name, f] of Object.entries(tests)) try { await f(); console.log("ok   " + name); } catch (e) { bad++; console.log("FAIL " + name + "\n" + e.stack); }
  process.exit(bad ? 1 : 0);
})();
