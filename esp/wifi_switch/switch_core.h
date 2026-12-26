// The switch itself: on and off, timers, countdown, and when to switch off by itself.
// Plain C++ without any Arduino parts, so that the computer tests run this very file.
#pragma once
#include <ArduinoJson.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <string>
#include <vector>

struct Limits {
  float maxAmps;
  float heatC;       // the board switches off at this temperature
  bool startOn;      // what it does when the power comes (back)
  bool hasCurrent;   // a current transformer is fitted
};

struct Look {        // what the sensors say now
  float tempC = NAN;
  float amps = NAN;
};

class SwitchCore {
 public:
  static constexpr size_t MAX_TIMERS = 20;
  static constexpr uint32_t MAX_SECONDS = 24UL * 3600;

  explicit SwitchCore(const Limits& limits) : limits_(limits), on_(false) {}

  // ---- Things to set ----
  std::string name = "Wi-Fi switch";
  double lat = 0, lon = 0;
  bool hasPlace = false;

  bool on() const { return on_; }
  bool hot() const { return hot_; }
  const std::string& note() const { return note_; }
  const Look& look() const { return look_; }
  bool changed() { const bool c = changed_; changed_ = false; return c; }        // on or off since last asked
  bool mustSave() { const bool c = mustSave_; mustSave_ = false; return c; }     // timers or settings changed

  // The first look decides: without a good temperature it stays off.
  void begin(uint64_t nowMs, const Look& look) {
    nowMs_ = nowMs;
    look_ = look;
    if (limits_.startOn) set(true);
  }

  // Switches. False: it may not go on now. afterS: go back after so many seconds, 0 is never.
  bool set(bool on, uint32_t afterS = 0) {
    if (on) {
      const char* why = whyNot();
      if (why) {
        go(false);
        note_ = why;
        return false;
      }
      note_.clear();
    }
    if (!afterS && on && autoOffS_) afterS = autoOffS_;
    go(on);
    backS_ = afterS;
    backFromMs_ = nowMs_;
    return true;
  }
  void toggle() { set(!on_); }

  // Call this about once a second. epoch: seconds since 1970, or 0 while the time is not known.
  void tick(uint64_t nowMs, time_t epoch, const Look& look) {
    nowMs_ = nowMs;
    epoch_ = epoch;
    look_ = look;
    protect();
    if (backS_ && nowMs_ - backFromMs_ >= backS_ * 1000ULL) {
      backS_ = 0;
      set(!on_);
    }
    if (epoch > 0) timers(epoch);
  }

  // ---- What the phone page asks. The same words as Shelly's modules use, so one page fits both ----
  // True: out is the answer. False: out has a "message" that says what is wrong.
  bool rpc(const std::string& method, JsonVariantConst p, JsonDocument& out) {
    out.clear();
    if (method == "Switch.GetStatus") return status(out);
    if (method == "Switch.Set") {
      if (!p["on"].is<bool>()) return wrong(out, "on is missing");
      uint32_t after = 0;
      if (!p["toggle_after"].isNull() && !seconds(p["toggle_after"], after)) return wrong(out, "choose 1 to 1440 minutes");
      const bool was = on_;
      if (!set(p["on"].as<bool>(), after)) return wrong(out, note_.c_str());
      out["was_on"] = was;
      return true;
    }
    if (method == "Switch.GetConfig") {
      out["auto_off"] = autoOffS_ > 0;
      out["auto_off_delay"] = autoOffS_;
      out["current_limit"] = limits_.maxAmps;
      out["initial_state"] = limits_.startOn ? "on" : "off";
      return true;
    }
    if (method == "Switch.SetConfig") {
      JsonVariantConst c = p["config"];
      if (!c["auto_off"].is<bool>()) return wrong(out, "auto_off is missing");
      uint32_t s = 0;
      if (c["auto_off"].as<bool>() && !seconds(c["auto_off_delay"], s)) return wrong(out, "choose 0 to 1440 minutes");
      autoOffS_ = s;
      if (on_ && s && !backS_) { backS_ = s; backFromMs_ = nowMs_; }   // it counts for the lamp that is on already
      mustSave_ = true;
      out["restart_required"] = false;
      return true;
    }
    if (method == "Schedule.List") { list(out["jobs"].to<JsonArray>()); return true; }
    if (method == "Schedule.Create") return create(p, out);
    if (method == "Schedule.Delete") {
      for (size_t i = 0; i < jobs_.size(); i++)
        if (p["id"].is<int>() && jobs_[i].id == p["id"].as<int>()) {
          jobs_.erase(jobs_.begin() + i);
          mustSave_ = true;
          return true;
        }
      return wrong(out, "that timer is gone already");
    }
    return wrong(out, "the switch does not know this");
  }

  // ---- Kept over a power cut ----
  void save(JsonDocument& out) const {
    out.clear();
    out["auto_off_s"] = autoOffS_;
    list(out["jobs"].to<JsonArray>());
  }
  void load(JsonVariantConst kept) {
    const uint32_t s = kept["auto_off_s"] | 0u;
    autoOffS_ = s <= MAX_SECONDS ? s : 0;
    jobs_.clear();
    for (JsonVariantConst j : kept["jobs"].as<JsonArrayConst>()) {
      Job job;
      if (jobs_.size() < MAX_TIMERS && read(j, job)) { job.id = nextId_++; jobs_.push_back(job); }
    }
    mustSave_ = false;
  }

  // Minutes after midnight, or -1 where the sun does not rise or set that day. Good to a few minutes.
  static int sun(bool rise, int dayOfYear, double lat, double lon, long utcOffsetS) {
    const double rad = M_PI / 180, g = 2 * M_PI / 365 * (dayOfYear - 1 + (rise ? 6 : 18) / 24.0 - 0.5);
    const double eq = 229.18 * (0.000075 + 0.001868 * cos(g) - 0.032077 * sin(g) - 0.014615 * cos(2 * g) - 0.040849 * sin(2 * g));
    const double decl = 0.006918 - 0.399912 * cos(g) + 0.070257 * sin(g) - 0.006758 * cos(2 * g) + 0.000907 * sin(2 * g) - 0.002697 * cos(3 * g) + 0.00148 * sin(3 * g);
    const double c = cos(90.833 * rad) / (cos(lat * rad) * cos(decl)) - tan(lat * rad) * tan(decl);
    if (!(c >= -1 && c <= 1)) return -1;
    const double ha = acos(c) / rad;
    const double m = 720 - 4 * (lon + (rise ? ha : -ha)) - eq + utcOffsetS / 60.0;
    return ((int)lround(m) % 1440 + 1440) % 1440;
  }

  static bool goodTemp(float t) { return isfinite(t) && t > -20 && t < 125; }

 private:
  enum Kind : uint8_t { kClock, kSunrise, kSunset };
  struct Job {
    int id = 0;
    Kind kind = kClock;
    uint8_t hour = 0, minute = 0;
    uint8_t days = 0;   // bit 0 is Sunday, as in struct tm
    bool on = false;
  };

  static bool wrong(JsonDocument& out, const char* why) { out["message"] = std::string(why); return false; }
  static bool seconds(JsonVariantConst v, uint32_t& s) {
    if (!v.is<double>()) return false;
    const double d = v.as<double>();
    if (!(d >= 1 && d <= MAX_SECONDS)) return false;
    s = (uint32_t)d;
    return true;
  }

  void go(bool on) {
    if (on != on_) changed_ = true;
    on_ = on;
    backS_ = 0;
    over_ = 0;
  }
  const char* whyNot() const {
    if (!goodTemp(look_.tempC)) return "no temperature";
    if (hot_ || look_.tempC >= limits_.heatC) return "too hot";
    if (limits_.hasCurrent && !isfinite(look_.amps)) return "current sensor failed";
    return nullptr;
  }
  void protect() {
    if (goodTemp(look_.tempC)) {
      if (look_.tempC >= limits_.heatC) hot_ = true;
      else if (look_.tempC < limits_.heatC - 15) hot_ = false;
    }
    if (!on_) return;
    const char* why = whyNot();
    if (!why && limits_.hasCurrent) {
      over_ = look_.amps > limits_.maxAmps * 1.1f ? over_ + 1 : 0;
      if (over_ >= 3) why = "too much current";
    }
    if (why) {
      go(false);
      note_ = why;
    }
  }

  void timers(time_t epoch) {
    const time_t minute = epoch / 60;
    // The clock was just set, or it jumped: go on from here, and never catch up on old timers
    if (!lastMinute_ || minute < lastMinute_ || minute - lastMinute_ > 2) { lastMinute_ = minute - 1; }
    while (lastMinute_ < minute) {
      lastMinute_++;
      const time_t at = lastMinute_ * 60;
      struct tm t;
      localtime_r(&at, &t);
      for (const Job& j : jobs_) {
        if (!(j.days >> t.tm_wday & 1)) continue;
        int due = j.hour * 60 + j.minute;
        if (j.kind != kClock) {
          if (!hasPlace) continue;
          due = sun(j.kind == kSunrise, t.tm_yday + 1, lat, lon, offset(at, t));
        }
        if (due == t.tm_hour * 60 + t.tm_min) set(j.on);
      }
    }
  }
  // Seconds that the local clock is ahead of UTC
  static long offset(time_t at, const struct tm& local) {
    struct tm utc;
    gmtime_r(&at, &utc);
    int days = local.tm_yday - utc.tm_yday;
    if (days > 1) days = -1;
    if (days < -1) days = 1;
    return ((days * 24L + local.tm_hour - utc.tm_hour) * 60 + local.tm_min - utc.tm_min) * 60;
  }

  bool status(JsonDocument& out) const {
    out["id"] = 0;
    out["output"] = on_;
    if (limits_.hasCurrent && isfinite(look_.amps)) out["current"] = roundf(look_.amps * 100) / 100;
    if (goodTemp(look_.tempC)) out["temperature"]["tC"] = roundf(look_.tempC * 10) / 10;
    if (backS_) {
      out["timer_left"] = backS_ - (uint32_t)((nowMs_ - backFromMs_) / 1000);
      if (epoch_) {
        out["timer_started_at"] = (long long)epoch_ - (long long)((nowMs_ - backFromMs_) / 1000);
        out["timer_duration"] = backS_;
      }
    }
    return true;
  }

  static const char* const* dayNames() {
    static const char* const n[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    return n;
  }
  void list(JsonArray jobs) const {
    for (const Job& j : jobs_) {
      JsonObject o = jobs.add<JsonObject>();
      o["id"] = j.id;
      o["enable"] = true;
      std::string s = j.kind == kSunrise ? "@sunrise+00h00m" : j.kind == kSunset ? "@sunset+00h00m" : "0 " + std::to_string(j.minute) + " " + std::to_string(j.hour);
      s += " * * ";
      bool first = true;
      for (int d = 1; d <= 7; d++)
        if (j.days >> (d % 7) & 1) {
          if (!first) s += ",";
          s += dayNames()[d % 7];
          first = false;
        }
      o["timespec"] = s;
      JsonObject c = o["calls"].to<JsonArray>().add<JsonObject>();
      c["method"] = "Switch.Set";
      c["params"]["id"] = 0;
      c["params"]["on"] = j.on;
    }
  }
  static bool number(const std::string& s, int most, uint8_t& n) {
    if (s.empty() || s.size() > 2) return false;
    for (char c : s) if (c < '0' || c > '9') return false;
    const int v = atoi(s.c_str());
    n = (uint8_t)v;
    return v <= most;
  }
  static bool read(JsonVariantConst in, Job& j) {
    const char* spec = in["timespec"];
    JsonVariantConst call = in["calls"][0];
    if (!spec || strlen(spec) > 60 || strcmp(call["method"] | "", "Switch.Set") || !call["params"]["on"].is<bool>()) return false;
    j.on = call["params"]["on"];
    std::vector<std::string> f(1);
    for (const char* c = spec; *c; c++) {
      if (*c == ' ') f.emplace_back(); else f.back() += *c;
    }
    size_t at;
    if (f[0] == "@sunrise+00h00m" || f[0] == "@sunset+00h00m") {
      j.kind = f[0][4] == 'r' ? kSunrise : kSunset;
      at = 1;
    } else {
      if (f.size() != 6 || f[0] != "0" || !number(f[1], 59, j.minute) || !number(f[2], 23, j.hour)) return false;
      at = 3;
    }
    if (f.size() != at + 3 || f[at] != "*" || f[at + 1] != "*") return false;
    j.days = 0;
    std::string day;
    for (char c : f[at + 2] + ",") {
      if (c != ',') { day += c; continue; }
      int found = -1;
      for (int d = 0; d < 7; d++) if (day == dayNames()[d]) found = d;
      if (found < 0) return false;
      j.days |= 1 << found;
      day.clear();
    }
    return true;
  }
  bool create(JsonVariantConst p, JsonDocument& out) {
    Job j;
    if (!read(p, j)) return wrong(out, "this timer can't be read");
    if (jobs_.size() >= MAX_TIMERS) return wrong(out, "there is room for 20 timers");
    if (j.kind != kClock && !hasPlace) return wrong(out, "first enter your place under Settings");
    j.id = nextId_++;
    jobs_.push_back(j);
    mustSave_ = true;
    out["id"] = j.id;
    return true;
  }

  const Limits limits_;
  bool on_, hot_ = false, changed_ = true, mustSave_ = false;
  int over_ = 0, nextId_ = 1;
  std::string note_;
  Look look_;
  uint64_t nowMs_ = 0, backFromMs_ = 0;
  uint32_t backS_ = 0, autoOffS_ = 0;
  time_t epoch_ = 0, lastMinute_ = 0;
  std::vector<Job> jobs_;
};
