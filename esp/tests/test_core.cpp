// Runs the switch's own file on a computer: tests/run.sh
#include <cassert>
#include <cstdio>
#include "../wifi_switch/readings.h"
#include "../wifi_switch/switch_core.h"

static const Limits BULB{2, 75, true, false}, SOCKET{10, 75, false, true};
static JsonDocument out;
static bool ask(SwitchCore& c, const char* m, const char* p) { JsonDocument in; assert(!deserializeJson(in, p)); return c.rpc(m, in, out); }
static Look L(float t, float a = NAN) { Look l; l.tempC = t; l.amps = a; return l; }
static time_t at(const char* s) { struct tm t{}; assert(strptime(s, "%Y-%m-%d %H:%M:%S", &t)); t.tm_isdst = -1; return mktime(&t); }
static std::string job(const char* spec, bool on) { return std::string("{\"enable\":true,\"timespec\":\"") + spec + "\",\"calls\":[{\"method\":\"Switch.Set\",\"params\":{\"id\":0,\"on\":" + (on ? "true" : "false") + "}}]}"; }
struct Rig {
  SwitchCore c; uint64_t ms = 1000; time_t clock = 0; Look look;
  Rig(const Limits& l, Look k) : c(l), look(k) { c.begin(ms, look); }
  void run(int s) { while (s--) { ms += 1000; if (clock) clock++; c.tick(ms, clock, look); } }
};

int main() {
  setenv("TZ", "IST-5:30", 1); tzset();
  { // start
    assert(Rig(BULB, L(30)).c.on()); assert(!Rig(SOCKET, L(30, 0)).c.on());
    Rig r(BULB, L(NAN)); assert(!r.c.on() && r.c.note() == "no temperature");
    puts("ok   start: bulb on, socket off, broken heat sensor stays off");
  }
  { // heat
    Rig r(BULB, L(40)); r.look = L(74.9f); r.run(5); assert(r.c.on());
    r.look = L(75); r.run(1); assert(!r.c.on() && r.c.note() == "too hot");
    assert(!ask(r.c, "Switch.Set", "{\"on\":true}") && out["message"] == "too hot"); assert(!r.c.on());
    r.look = L(62); r.run(1); r.c.toggle(); assert(!r.c.on());
    r.look = L(59); r.run(1); assert(!r.c.on()); r.c.toggle(); assert(r.c.on() && r.c.note().empty());
    r.look = L(NAN); r.run(1); assert(!r.c.on() && r.c.note() == "no temperature");
    puts("ok   heat: off at the limit, stays off until cooler, off when the sensor breaks");
  }
  { // current
    Rig r(SOCKET, L(30, 0)); r.c.set(true); r.look.amps = 10.9f; r.run(20); assert(r.c.on());
    r.look.amps = 30; r.run(2); assert(r.c.on()); r.look.amps = 5; r.run(1); r.look.amps = 12; r.run(2); assert(r.c.on()); r.run(1); assert(!r.c.on() && r.c.note() == "too much current");
    r.look.amps = 0; r.c.set(true); assert(r.c.on()); r.look.amps = NAN; r.run(1); assert(!r.c.on() && r.c.note() == "current sensor failed");
    Rig b(BULB, L(30)); b.look.amps = 50; b.run(9); assert(b.c.on());
    puts("ok   current: 3 looks over the limit, a short start current is allowed, off when the sensor breaks");
  }
  { // countdown and auto off
    Rig r(BULB, L(30)); assert(ask(r.c, "Switch.Set", "{\"on\":true,\"toggle_after\":600}")); r.run(599); assert(r.c.on());
    ask(r.c, "Switch.GetStatus", "{}"); assert(out["timer_left"] == 1 && out["timer_duration"].isNull()); r.run(1); assert(!r.c.on());
    assert(ask(r.c, "Switch.Set", "{\"on\":false,\"toggle_after\":60}")); r.run(60); assert(r.c.on()); r.run(9000); assert(r.c.on());
    for (const char* bad : {"{\"on\":true,\"toggle_after\":0}", "{\"on\":true,\"toggle_after\":86401}", "{\"on\":true,\"toggle_after\":\"9\"}", "{\"on\":1}", "{}"}) assert(!ask(r.c, "Switch.Set", bad));
    assert(ask(r.c, "Switch.SetConfig", "{\"config\":{\"auto_off\":true,\"auto_off_delay\":120}}")); assert(r.c.mustSave()); r.run(120); assert(!r.c.on());
    r.c.toggle(); r.run(119); assert(r.c.on()); r.run(1); assert(!r.c.on());
    assert(!ask(r.c, "Switch.SetConfig", "{\"config\":{\"auto_off\":true,\"auto_off_delay\":90000}}"));
    // Too hot when the countdown wants it on
    assert(ask(r.c, "Switch.Set", "{\"on\":false,\"toggle_after\":60}")); r.look = L(80); r.run(61); assert(!r.c.on());
    puts("ok   countdown, always off after, wrong numbers refused");
  }
  { // clock timers. 2026-12-28 is a Monday
    Rig r(BULB, L(30)); r.c.set(false);
    assert(ask(r.c, "Schedule.Create", job("0 30 18 * * MON,TUE", true).c_str())); assert(ask(r.c, "Schedule.Create", job("0 0 23 * * MON,TUE,WED,THU,FRI,SAT,SUN", false).c_str()));
    r.run(100); assert(!r.c.on());                                      // no clock, no timers
    r.clock = at("2026-12-28 18:29:50"); r.run(9); assert(!r.c.on()); r.run(2); assert(r.c.on());
    r.c.set(false); r.run(50); assert(!r.c.on());                       // once, not every second
    r.clock = at("2026-12-30 18:29:50"); r.run(60); assert(!r.c.on());  // Wednesday
    r.clock = at("2026-12-29 18:29:00"); r.run(2); r.clock += 110; r.run(1); assert(r.c.on());   // a held-up minute is caught
    r.clock = at("2026-12-29 22:00:00"); r.run(2); r.clock = at("2026-12-30 03:00:00"); r.run(2); assert(r.c.on());  // a jump is not
    r.clock = at("2026-12-30 22:59:59"); r.run(2); assert(!r.c.on());
    r.clock = at("2026-12-29 18:30:20"); r.run(1); assert(r.c.on());
    puts("ok   timers: right day and minute, once, nothing old after a gap");
  }
  { // sun, against published times: Chennai 2026-06-21 about 05:43 and 18:37, 2026-12-21 about 06:26 and 17:47; London 2026-06-21 04:43 and 21:21
    struct { double la, lo; long off; int day, up, down; } s[] = {{13.08, 80.27, 19800, 172, 343, 1117}, {13.08, 80.27, 19800, 355, 386, 1067}, {51.5, -0.13, 3600, 172, 283, 1281}};
    for (auto& x : s) { const int u = SwitchCore::sun(true, x.day, x.la, x.lo, x.off), d = SwitchCore::sun(false, x.day, x.la, x.lo, x.off); printf("     sunrise %02d:%02d, sunset %02d:%02d\n", u / 60, u % 60, d / 60, d % 60); assert(abs(u - x.up) <= 4 && abs(d - x.down) <= 4); }
    assert(SwitchCore::sun(true, 172, 80, 0, 0) == -1);
    Rig r(BULB, L(30)); r.c.set(false); assert(!ask(r.c, "Schedule.Create", job("@sunset+00h00m * * MON", true).c_str()));
    r.c.hasPlace = true; r.c.lat = 13.08; r.c.lon = 80.27; assert(ask(r.c, "Schedule.Create", job("@sunset+00h00m * * MON", true).c_str()));
    r.clock = at("2026-12-28 17:30:00"); r.run(600); assert(!r.c.on()); r.run(1800); assert(r.c.on());
    // Early morning in India is still the day before in UTC
    r.c.set(false); assert(ask(r.c, "Schedule.Create", job("@sunrise+00h00m * * TUE", true).c_str())); r.clock = at("2026-12-29 05:20:00"); r.run(3000); assert(!r.c.on()); r.run(1500); assert(r.c.on());
    puts("ok   sunrise and sunset");
  }
  { // summer time in London
    setenv("TZ", "GMT0BST,M3.5.0/1,M10.5.0", 1); tzset();
    Rig r(BULB, L(30)); r.c.set(false); assert(ask(r.c, "Schedule.Create", job("0 0 7 * * SUN", true).c_str())); r.clock = 1774767590;  // 2026-03-29 06:59:50 UTC is 07:59:50 there
    r.clock -= 3600; r.run(5); assert(!r.c.on()); r.run(10); assert(r.c.on()); setenv("TZ", "IST-5:30", 1); tzset();
    puts("ok   summer time");
  }
  { // kept, listed, removed, bad ones refused
    Rig r(BULB, L(30)); for (int i = 0; i < 20; i++) assert(ask(r.c, "Schedule.Create", job("0 5 6 * * SAT,SUN", true).c_str())); assert(!ask(r.c, "Schedule.Create", job("0 5 6 * * SAT", true).c_str()));
    ask(r.c, "Switch.SetConfig", "{\"config\":{\"auto_off\":true,\"auto_off_delay\":60}}");
    JsonDocument kept, again; r.c.save(kept); Rig q(BULB, L(30)); q.c.load(kept); q.c.save(again); assert(again["jobs"].size() == 20 && again["auto_off_s"] == 60 && again["jobs"][0]["timespec"] == "0 5 6 * * SAT,SUN");
    assert(ask(q.c, "Schedule.Delete", "{\"id\":7}")); assert(!ask(q.c, "Schedule.Delete", "{\"id\":7}")); ask(q.c, "Schedule.List", "{}"); assert(out["jobs"].size() == 19);
    for (const char* bad : {"", "0 60 6 * * SAT", "0 5 24 * * SAT", "0 5 6 * * ", "0 5 6 * * FOO", "0 5 6 1 * SAT", "* * * * * *", "0 5 6 * * SAT x", "@noon * * SAT"}) assert(!ask(q.c, "Schedule.Create", job(bad, true).c_str()));
    JsonDocument junk; deserializeJson(junk, "{\"auto_off_s\":-5,\"jobs\":[1,{},{\"timespec\":7}]}"); q.c.load(junk); ask(q.c, "Schedule.List", "{}"); assert(out["jobs"].size() == 0);
    assert(!ask(q.c, "Sys.Reboot", "{}")); puts("ok   timers are kept, listed and removed, bad ones refused");
  }
  { // sums
    assert(fabs(tempFromMilliVolts(1650) - 25) < .1); assert(fabs(tempFromMilliVolts(3300 * 1480.0f / 11480) - 75) < 1.5); assert(isnan(tempFromMilliVolts(0)) && isnan(tempFromMilliVolts(3300)) && isnan(tempFromMilliVolts(NAN)));
    WaveMeter w; for (int i = 0; i < 2000; i++) w.add(1650 + 1414.2f * sinf(i * 2 * M_PI * 5 / 2000)); assert(fabs(w.amps(10) - 10) < .05); WaveMeter z; for (int i = 0; i < 2000; i++) z.add(1650 + (i % 3)); assert(z.amps(10) == 0); WaveMeter b; for (int i = 0; i < 2000; i++) b.add(5); assert(isnan(b.amps(10)));
    puts("ok   temperature and current from the voltages");
  }
  puts("all fine");
}
