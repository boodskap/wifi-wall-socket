// A stand-in for the relay module: its RPC over HTTP with a password, its switch, timers and script.
// It answers as the module's documents and recorded answers say. It is not the real thing.
const http = require("http"), vm = require("vm"), crypto = require("crypto");
const sha = (t) => crypto.createHash("sha256").update(t).digest("hex");

class FakeModule {
  constructor() {
    this.id = "shelly1pmminig3-000000000000";
    this.ha1 = null;
    this.uptime = 100;
    this.load = 0;          // watts, when on
    this.heat = 45;
    this.boodskap = null;   // function (request) returning {code, body} or null when away
    this.http = [];         // what the script sent
    this.config = {
      switch: { id: 0, name: null, in_mode: "follow", initial_state: "match_input", auto_off: false, auto_off_delay: 60, power_limit: 2240, voltage_limit: 280, current_limit: 8 },
      input: { id: 0, name: null, type: "switch", enable: true, invert: false },
      sys: { device: { name: null }, location: null },
      wifi: { ap: { enable: true, is_open: true }, sta: { ssid: "home", enable: true } },
    };
    this.output = false;
    this.timer = null;
    this.jobs = [];
    this.scripts = [];
    this.log = [];
    this.limitWorks = true;
  }
  status(c) {
    if (c === "sys") return { uptime: this.uptime, unixtime: Math.floor(Date.now() / 1000) };
    if (c !== "switch:0") return null;
    const w = this.output ? this.load : 0;
    const s = { id: 0, output: this.output, apower: w, voltage: 230, current: w / 230, aenergy: { total: 1234 }, temperature: { tC: this.heat, tF: 0 } };
    if (this.timer) Object.assign(s, { timer_started_at: this.timer.at, timer_duration: this.timer.seconds });
    return s;
  }
  set(on, after) {
    if (typeof on !== "boolean") throw Error("Missing or bad argument 'on'!");
    this.timer = after ? { at: Math.floor(Date.now() / 1000), seconds: after } : null;
    const changed = this.output !== on;
    this.output = on;
    if (changed && this.run) for (const f of this.run.watchers) f({ component: "switch:0", delta: { id: 0, output: on } });
  }
  // Somebody presses the push switch on the module's SW terminal
  press() {
    if (this.config.input.type === "button" && this.config.switch.in_mode === "momentary") this.set(!this.output);
  }
  rpc(method, p) {
    const merge = (to, from) => { for (const k in from) if (from[k] && typeof from[k] === "object") to[k] = merge(to[k] || {}, from[k]); else to[k] = from[k]; return to; };
    const script = () => { const s = this.scripts.find((x) => x.id === p.id); if (!s) throw Error("No such script"); return s; };
    switch (method.toLowerCase()) {
      case "shelly.getdeviceinfo": return { id: this.id, model: "S3SW-001P8EU", gen: 3, ver: "1.7.0", auth_en: !!this.ha1 };
      case "shelly.setauth": if (p.realm !== this.id || p.user !== "admin") throw Error("bad auth"); this.ha1 = p.ha1; return null;
      case "switch.getstatus": return this.status("switch:0");
      case "switch.set": this.set(p.on, p.toggle_after); return { was_on: false };
      case "switch.getconfig": return this.config.switch;
      case "input.getconfig": return this.config.input;
      case "input.setconfig": merge(this.config.input, p.config); return { restart_required: false };
      case "switch.setconfig":
        if (p.config.in_mode === "momentary" && this.config.input.type !== "button") throw Error("Invalid in_mode");
        if (!this.limitWorks) { delete p.config.current_limit; } merge(this.config.switch, p.config); return { restart_required: false };
      case "sys.getconfig": return this.config.sys;
      case "sys.setconfig": merge(this.config.sys, p.config); return {};
      case "wifi.getconfig": return this.config.wifi;
      case "wifi.setconfig": merge(this.config.wifi, p.config); return {};
      case "wifi.getstatus": return { sta_ip: "192.168.1.50" };
      case "schedule.list": return { jobs: this.jobs, rev: 1 };
      case "schedule.create": {
        if (!/^(\d+ \d+ \d+|@(sunset|sunrise)\+\d\dh\d\dm) \* \* ((SUN|MON|TUE|WED|THU|FRI|SAT),?)+$/.test(p.timespec)) throw Error("Invalid timespec");
        const job = Object.assign({ id: (this.jobs.at(-1)?.id || 0) + 1 }, p); this.jobs.push(job); return { id: job.id, rev: 2 };
      }
      case "schedule.delete": this.jobs = this.jobs.filter((j) => j.id !== p.id); return {};
      case "script.list": return { scripts: this.scripts.map((s) => ({ id: s.id, name: s.name, enable: s.enable, running: s.running })) };
      case "script.create": { const s = { id: this.scripts.length + 1, name: p.name, enable: false, running: false, code: "" }; this.scripts.push(s); return { id: s.id }; }
      case "script.putcode": if (!/^[\x00-\x7e]*$/.test(p.code) || p.code.length > 2048) throw Error("Missing or bad argument 'code'!"); script().code = (p.append ? script().code : "") + p.code; return { len: script().code.length };
      case "script.setconfig": Object.assign(script(), p.config); return {};
      case "script.stop": script().running = false; this.run = null; return { was_running: true };
      case "script.start": this.start(script()); return { was_running: false };
      case "script.getstatus": return { id: p.id, running: script().running, errors: script().error ? [script().error] : [] };
    }
    throw Error("No handler for " + method);
  }
  start(s) {
    const me = this, run = { watchers: [], ends: {}, timers: [], calls: 0 };
    const Shelly = {
      getComponentStatus: (c) => me.status(c),
      addStatusHandler: (f) => run.watchers.push(f),
      call(method, params, then) {
        if (++run.calls > 5) throw Error("Too many calls in progress");
        const p = JSON.parse(JSON.stringify(params || {}));
        setImmediate(() => {
          run.calls--;
          if (me.run !== run) return;
          let res = null, err = 0, msg = "";
          try {
            if (method === "HTTP.Request") {
              me.http.push(p);
              res = me.boodskap ? me.boodskap(p) : null;
              if (!res) { err = -104; msg = "Deadline exceeded"; }
            } else res = me.rpc(method, p);
          } catch (e) { err = -1; msg = e.message; }
          if (then) then(res, err, msg);
        });
      },
    };
    const context = {
      Shelly, JSON, Math, Number, print: (...a) => me.log.push(a.join(" ")),
      Timer: { set(ms, again, f) { if (run.timers.length >= 5) throw Error("Too many timers"); run.timers.push({ ms, again, f }); return run.timers.length; } },
      HTTPServer: { registerEndpoint: (name, f) => { run.ends[name] = f; } },
    };
    this.run = run;
    try { vm.runInNewContext(s.code, context); s.running = true; s.error = null; } catch (e) { s.running = false; s.error = String(e); }
  }
  // Lets the script's clock tick once: 3 seconds
  async tick(n = 1) {
    for (let i = 0; i < n; i++) {
      this.uptime += 3;
      for (const t of this.run.timers) t.f();
      for (let j = 0; j < 4; j++) await new Promise((r) => setImmediate(r));
    }
  }
  allowed(req) {
    if (!this.ha1) return true;
    const a = req.headers.authorization || "";
    const f = Object.fromEntries([...a.matchAll(/(\w+)=(?:"([^"]*)"|([^\s,]+))/g)].map((m) => [m[1], m[2] ?? m[3]]));
    if (!f.response || f.uri !== req.url || f.nonce !== "abc123") return false;
    return f.response === sha([this.ha1, f.nonce, f.nc, f.cnonce, f.qop, sha(req.method + ":" + f.uri)].join(":"));
  }
  listen(port = 0) {
    this.server = http.createServer((req, res) => {
      let body = "";
      req.on("data", (d) => (body += d)).on("end", () => {
        const send = (code, text, type) => { res.writeHead(code, { "Content-Type": type || "application/json" }); res.end(text); };
        const rpc = /^\/rpc\/([\w.]+)$/.exec(req.url), page = /^\/script\/\d+\/(\w+)$/.exec(req.url);
        if (!this.allowed(req) && !/GetDeviceInfo/.test(req.url)) {
          res.writeHead(401, { "WWW-Authenticate": `Digest qop="auth", realm="${this.id}", nonce="abc123", algorithm=SHA-256` });
          return res.end();
        }
        if (rpc) {
          try { return send(200, JSON.stringify(this.rpc(rpc[1], JSON.parse(body || "{}")))); } catch (e) { return send(500, JSON.stringify({ code: -103, message: e.message })); }
        }
        if (page && this.run && this.run.ends[page[1]]) {
          const out = { send() { send(this.code, this.body, this.headers[0][1]); } };
          return this.run.ends[page[1]]({ method: req.method, query: "" }, out);
        }
        send(404, "{}");
      });
    });
    return new Promise((r) => this.server.listen(port, "127.0.0.1", () => r(this.server.address().port)));
  }
}
module.exports = FakeModule;
