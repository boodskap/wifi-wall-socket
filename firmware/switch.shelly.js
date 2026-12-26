// Wi-Fi switch: the program that runs on a Shelly Gen3 relay module (1PM Mini Gen3 or 1PM Gen3).
// tools/setup.py puts it there. MIT license.
//
// The module itself does the switching, the timers, the countdown and the current limit, so those go
// on if this script stops. The script adds the phone page, a second look at heat and current, and
// the connection to Boodskap. Shelly's scripts have about 25 KB of memory, so keep it short.

// setup.py replaces the next two lines. No secrets but the Boodskap token are in here.
let S = { name: "Wi-Fi switch", max_a: 2, heat_c: 85, url: "", token: "", every_s: 300 };
let PAGE = "";

let hot = false;       // switched off because of heat, until it has cooled down
let over = 0;          // how many looks in a row the current was too high
let note = "";         // why it switched off by itself, for the page and Boodskap

// ---- Protection -------------------------------------------------------------------------------

function off(why) {
  note = why;
  print("Off: " + why);
  Shelly.call("Switch.Set", { id: 0, on: false });
}

function look() {
  let st = Shelly.getComponentStatus("switch:0");
  if (!st) return;
  let t = st.temperature ? st.temperature.tC : null;
  if (typeof t !== "number") {
    // Without its thermometer it can't notice heat, so it stays off
    if (st.output) off("no temperature");
    return;
  }
  if (t >= S.heat_c) hot = true;
  else if (t < S.heat_c - 15) hot = false;
  if (!st.output) {
    over = 0;
    return;
  }
  if (hot) {
    off("too hot");
    return;
  }
  // The module's own limit is set to the same current and is faster. This one is the spare.
  over = st.current > S.max_a * 1.1 ? over + 1 : 0;
  if (over >= 2) {
    over = 0;
    off("too much current");
  }
}

// ---- Boodskap ----------------------------------------------------------------------------------

let busy = false;      // one request at a time
let reportNow = true;
let reportedAt = 0;
let lastId = "";       // the last command that was seen
let askedAt = 0;       // when the last good answer came, 0: never
let waitUntil = 0;
let done = [];         // commands to confirm
let count = 0;
let boot = "";         // makes the keys of the messages differ after each restart

function seconds() { return Shelly.getComponentStatus("sys").uptime; }

function ask(method, path, body, then) {
  busy = true;
  let headers = { Authorization: "Bearer " + S.token };
  if (body !== null) headers["Content-Type"] = "application/json";
  if (path === "/messages") {
    if (boot === "") boot = JSON.stringify(Math.floor(Math.random() * 1000000000));
    count = count + 1;
    headers["Idempotency-Key"] = "sw-" + boot + "-" + JSON.stringify(count);
  }
  let request = { method: method, url: S.url + path, headers: headers, timeout: 10, ssl_ca: "ca.pem" };
  if (body !== null) request.body = body;
  Shelly.call("HTTP.Request", request, function (res, err) {
    busy = false;
    let ok = err === 0 && res && res.code >= 200 && res.code < 300;
    // Away or refused: leave it alone for a minute
    if (!ok) waitUntil = seconds() + 60;
    then(ok, res);
  });
}

function report() {
  let st = Shelly.getComponentStatus("switch:0");
  let m = { switched_on: st.output, power: st.apower, current: st.current, voltage: st.voltage };
  if (st.aenergy) m.energy = st.aenergy.total / 1000;
  if (st.temperature) m.module_temperature = st.temperature.tC;
  m.alarm = note !== "";
  reportNow = false;
  reportedAt = seconds();
  ask("POST", "/messages", JSON.stringify(m), function (ok) {
    if (!ok) reportNow = true;
  });
}

function obey(c) {
  let v = typeof c.value === "undefined" || c.value === null ? "" : c.value;
  if (typeof v !== "string") v = JSON.stringify(v);
  let p = null;
  if (c.name === "switch" && (v === "true" || v === "false")) p = { id: 0, on: v === "true" };
  if (c.name === "on_for_min") {
    let min = Number(v);
    if (min > 0 && min <= 1440) p = { id: 0, on: true, toggle_after: min * 60 };
  }
  if (p === null) return;
  if (p.on && hot) return;
  if (p.on) note = "";
  Shelly.call("Switch.Set", p, function (r, err) {
    if (err === 0) done.push(c.id);
  });
}

function commands() {
  let path = "/commands" + (lastId === "" ? "" : "?after=" + lastId);
  let sentAt = seconds();
  ask("GET", path, null, function (ok, res) {
    if (!ok) return;
    // Boodskap keeps an order for an hour. After a restart or a gap nobody knows how old one is, and
    // a lamp or a load must not come on long after somebody asked. So those are passed over.
    let fresh = askedAt > 0 && sentAt - askedAt < 30;
    askedAt = seconds();
    let answer = null;
    try { answer = JSON.parse(res.body); } catch (e) { print("Boodskap's answer can't be read"); }
    if (!answer || !answer.data) return;
    for (let i = 0; i < answer.data.length; i++) {
      lastId = answer.data[i].id;
      if (fresh) obey(answer.data[i]);
      else print("Old order passed over");
    }
  });
}

function cloud() {
  if (S.url === "" || S.token === "" || busy) return;
  let now = seconds();
  if (now < waitUntil) return;
  if (done.length > 0) {
    let id = done[0];
    done.splice(0, 1);
    ask("POST", "/commands/" + id + "/ack", "{}", function () {});
  } else if (reportNow || now - reportedAt >= S.every_s) {
    report();
  } else {
    commands();
  }
}

// ---- Page and start ----------------------------------------------------------------------------

Shelly.addStatusHandler(function (e) {
  if (e.component !== "switch:0" || typeof e.delta.output === "undefined") return;
  // Somebody switched it on again, by the push switch too. If it is still hot, not for long.
  // Otherwise the old reason is history.
  if (e.delta.output && !hot) note = "";
  if (e.delta.output && hot) off("too hot");
  reportNow = true;
});

HTTPServer.registerEndpoint("ui", function (req, res) {
  res.code = 200;
  res.headers = [["Content-Type", "text/html; charset=utf-8"]];
  res.body = PAGE;
  res.send();
});

HTTPServer.registerEndpoint("state", function (req, res) {
  res.code = 200;
  res.headers = [["Content-Type", "application/json"]];
  res.body = JSON.stringify({ name: S.name, max_a: S.max_a, heat_c: S.heat_c, note: note, hot: hot });
  res.send();
});

Timer.set(3000, true, function () {
  look();
  cloud();
});
