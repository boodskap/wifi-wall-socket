// Wi-Fi switch for the bulb holder and the wall socket: ESP32-C3 on our own board. MIT license.
// Arduino IDE: board "ESP32C3 Dev Module", USB CDC On Boot "Enabled", Partition Scheme
// "Minimal SPIFFS (1.9MB APP with OTA)". Library: ArduinoJson 7.
//
// NEVER connect a computer to the board while it has 230 V. First program on the table, mains unplugged.
#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_task_wdt.h>

#include "cloud.h"
#include "config.h"
#include "pages.h"
#include "sensors.h"
#include "switch_core.h"

static SwitchCore core({MAX_AMPS, HEAT_OFF_C, START_ON, HAS_CURRENT});
static WebServer server(80);
static Preferences store;
static Cloud cloud;
static String ssid, wifiKey, password, timeZone, code, host;
static Look now;
static uint32_t restartAt = 0, lookedAt = 0, offlineAt = 0, triedAt = 0, reportedAt = 0;
static bool apOn = false, updateOk = false;
static constexpr uint32_t AP_AFTER_MS = 180000, REPORT_EVERY_MS = 300000;
static constexpr int WATCHDOG_S = 15;

static void showRelay() {
  digitalWrite(PIN_RELAY, core.on() ? HIGH : LOW);
}

// ---- Kept settings ------------------------------------------------------------------------------

static void loadAll() {
  store.begin("switch", false);
  ssid = store.getString("ssid", "");
  wifiKey = store.getString("key", "");
  password = store.getString("pass", "");
  timeZone = store.getString("tz", "IST-5:30");
  core.name = store.getString("name", PRODUCT_BULB ? "Bulb holder" : "Wall socket").c_str();
  core.hasPlace = store.getBool("place", false);
  core.lat = store.getDouble("lat", 0);
  core.lon = store.getDouble("lon", 0);
  code = store.getString("code", "");
  if (code.length() != 10) {            // made once, different for every unit
    code = "";
    for (int i = 0; i < 10; i++) code += "abcdefghjkmnpqrstuvwxyz23456789"[esp_random() % 31];
    store.putString("code", code);
  }
  JsonDocument kept;
  if (!deserializeJson(kept, store.getString("timers", "{}"))) core.load(kept);
}
static void saveTimers() {
  JsonDocument kept;
  core.save(kept);
  String text;
  serializeJson(kept, text);
  store.putString("timers", text);
}

// ---- Web pages ----------------------------------------------------------------------------------

static void sendJson(int status, const JsonDocument& doc) {
  String text;
  serializeJson(doc, text);
  server.sendHeader("Cache-Control", "no-store");
  server.send(status, "application/json", text);
}
static void sendWrong(int status, const char* why) {
  JsonDocument doc;
  doc["message"] = why;
  sendJson(status, doc);
}
// Before the set-up there is no password yet. Then only its own Wi-Fi works, which has the code as its key.
static bool known() { return password.isEmpty() || server.authenticate("admin", password.c_str()); }
static bool allowed() {
  if (known()) return true;
  server.requestAuthentication(DIGEST_AUTH, host.c_str());
  return false;
}
// Other web sites can't send this header here, so they can't press our buttons with your password.
static bool fromOurPage() { return server.header("Content-Type").startsWith("application/json") || server.header("X-Switch") == "1"; }

static void sendPage(const char* page) {
  if (!allowed()) return;
  server.sendHeader("Cache-Control", "no-cache");
  server.sendHeader("X-Frame-Options", "DENY");
  server.send_P(200, "text/html; charset=utf-8", page);
}

static void onRpc() {
  if (!allowed()) return;
  if (server.method() != HTTP_POST || !fromOurPage()) return sendWrong(400, "ask with a JSON POST");
  JsonDocument in, out;
  if (server.arg("plain").length() > 2000 || deserializeJson(in, server.arg("plain"))) return sendWrong(400, "that can't be read");
  const bool ok = core.rpc(server.uri().substring(5).c_str(), in, out);
  showRelay();
  sendJson(ok ? 200 : 400, out);
}

static void onState() {
  if (!allowed()) return;
  JsonDocument out;
  out["name"] = core.name;
  out["max_a"] = MAX_AMPS;
  out["heat_c"] = HEAT_OFF_C;
  out["note"] = core.note();
  out["hot"] = core.hot();
  out["settings"] = true;
  out["clock"] = time(nullptr) > 1700000000;
  sendJson(200, out);
}

static void onSettings() {
  if (!allowed()) return;
  if (server.method() == HTTP_GET) {
    JsonDocument out;                   // never the passwords
    out["name"] = core.name;
    out["ssid"] = ssid;
    out["tz"] = timeZone;
    if (core.hasPlace) { out["lat"] = core.lat; out["lon"] = core.lon; }
    out["url"] = store.getString("url", "");
    out["has_token"] = store.getString("token", "").length() > 0;
    out["has_password"] = password.length() > 0;
    out["boodskap"] = cloud.active() ? cloud.lastCode() : 0;
    out["address"] = host + ".local";
    out["built"] = __DATE__;
    return sendJson(200, out);
  }
  if (!fromOurPage()) return sendWrong(400, "ask with a JSON POST");
  JsonDocument in;
  if (server.arg("plain").length() > 3000 || deserializeJson(in, server.arg("plain"))) return sendWrong(400, "that can't be read");
  const String newSsid = in["ssid"] | "", newKey = in["key"] | "", newPass = in["password"] | "", url = in["url"] | "", token = in["token"] | "", name = in["name"] | "", tz = in["tz"] | "";
  // Look at everything first, and only then keep it
  if (name.isEmpty() || name.length() > 40) return sendWrong(400, "the name needs 1 to 40 letters");
  if (newSsid.isEmpty() || newSsid.length() > 32) return sendWrong(400, "the Wi-Fi's name is missing");
  if (newKey.length() && (newKey.length() < 8 || newKey.length() > 63)) return sendWrong(400, "a Wi-Fi password has 8 to 63 letters");
  if (newPass.length() ? newPass.length() < 8 || newPass.length() > 63 : password.isEmpty()) return sendWrong(400, "choose a password with 8 letters or more");
  if (tz.isEmpty() || tz.length() > 50) return sendWrong(400, "the time zone is missing");
  if (url.length() && !url.startsWith("https://")) return sendWrong(400, "Boodskap's address starts with https://");
  if (in["lat"].isNull() != in["lon"].isNull()) return sendWrong(400, "latitude and longitude belong together");
  const bool place = !in["lat"].isNull();
  if (place && (!in["lat"].is<double>() || !in["lon"].is<double>() || fabs(in["lat"].as<double>()) > 90 || fabs(in["lon"].as<double>()) > 180)) return sendWrong(400, "that place is not on the map");
  if (newKey.length() || newSsid != ssid) store.putString("key", newKey);
  store.putString("ssid", newSsid);
  if (newPass.length()) store.putString("pass", newPass);
  store.putString("name", name);
  store.putString("tz", tz);
  store.putBool("place", place);
  if (place) { store.putDouble("lat", in["lat"]); store.putDouble("lon", in["lon"]); }
  // A token belongs to its address: it never goes to a new one
  if (token.length() || url != store.getString("url", "")) store.putString("token", token);
  store.putString("url", url);
  JsonDocument out;
  out["address"] = host + ".local";
  sendJson(200, out);
  restartAt = millis() + 1500;
  if (!restartAt) restartAt = 1;
}

static void everySecond();
static void onUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    updateOk = !password.isEmpty() && known() && fromOurPage() && Update.begin(UPDATE_SIZE_UNKNOWN);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    everySecond();                      // heat is still watched while it loads
    esp_task_wdt_reset();
    if (updateOk && Update.write(up.buf, up.currentSize) != up.currentSize) updateOk = false;
  } else if (up.status == UPLOAD_FILE_END) {
    updateOk = updateOk && Update.end(true);
  } else {
    Update.abort();
    updateOk = false;
  }
}
static void onUpdated() {
  if (!allowed()) return;
  const bool ok = updateOk;
  updateOk = false;
  if (!ok) return sendWrong(400, "the new program was not accepted, the old one goes on");
  sendJson(200, JsonDocument());
  restartAt = millis() + 1500;
}

static void startWeb() {
  static const char* wanted[] = {"Content-Type", "X-Switch"};
  server.collectHeaders(wanted, 2);
  server.on("/", [] { sendPage(password.isEmpty() ? SETTINGS_PAGE : PAGE); });
  server.on("/settings", [] { sendPage(SETTINGS_PAGE); });
  server.on("/state", onState);
  server.on("/config", onSettings);
  server.on("/update", HTTP_POST, onUpdated, onUpload);
  server.onNotFound([] {
    if (server.uri().startsWith("/rpc/")) return onRpc();
    sendWrong(404, "there is nothing here");
  });
  server.begin();
}

// ---- Wi-Fi --------------------------------------------------------------------------------------

static void openOwnWifi() {
  if (apOn) return;
  WiFi.mode(ssid.length() ? WIFI_AP_STA : WIFI_AP);
  apOn = WiFi.softAP(host.c_str(), code.c_str());
  Serial.printf("Its own Wi-Fi is open: %s, password %s, page http://192.168.4.1\n", host.c_str(), code.c_str());
}
static void watchWifi() {
  const uint32_t t = millis();
  if (ssid.isEmpty()) return openOwnWifi();
  if (WiFi.status() == WL_CONNECTED) {
    offlineAt = t;
    if (apOn) {
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      apOn = false;
    }
    return;
  }
  if (t - offlineAt > AP_AFTER_MS) openOwnWifi();
  // Looking for the home's Wi-Fi throws a phone off our own, so not while somebody is there
  if (t - triedAt > 30000 && !(apOn && WiFi.softAPgetStationNum())) {
    triedAt = t;
    WiFi.disconnect();
    WiFi.begin(ssid.c_str(), wifiKey.length() ? wifiKey.c_str() : nullptr);
  }
}

// ---- Boodskap -----------------------------------------------------------------------------------

static void report() {
  JsonDocument m;
  m["switched_on"] = core.on();
  if (HAS_CURRENT && isfinite(now.amps)) m["current"] = roundf(now.amps * 100) / 100;
  if (SwitchCore::goodTemp(now.tempC)) m["module_temperature"] = roundf(now.tempC * 10) / 10;
  m["alarm"] = !core.note().empty();
  String text;
  serializeJson(m, text);
  cloud.report(text);
  reportedAt = millis();
}
static void obey(const Cloud::Order& o) {
  bool ok = false;
  if (!strcmp(o.name, "switch")) {
    if (!strcmp(o.value, "true")) ok = core.set(true);
    else if (!strcmp(o.value, "false")) ok = core.set(false);
  } else if (!strcmp(o.name, "on_for_min")) {
    char* end;
    const float min = strtof(o.value, &end);
    if (end != o.value && !*end && min > 0 && min <= 1440) ok = core.set(true, (uint32_t)ceilf(min * 60));
  }
  if (ok) cloud.confirm(o);
}

// ---- Start and loop -----------------------------------------------------------------------------

static void everySecond() {
  const uint32_t t = millis();
  if (t - lookedAt < 1000) return;
  lookedAt = t;
  now = readSensors();
  const time_t clock = time(nullptr);
  core.tick(esp_timer_get_time() / 1000, clock > 1700000000 ? clock : 0, now);
  showRelay();
}

static void button() {
  static bool down = false;
  static uint32_t since = 0;
  const bool pressed = digitalRead(PIN_BUTTON) == LOW;
  if (pressed == down) { since = millis(); return; }
  if (millis() - since < 40) return;    // it still bounces
  down = pressed;
  if (down) core.toggle();
}
static void light() {
  // Steady: on. Short flash each second: it switched off by itself. Slow blink: it waits for the set-up.
  const uint32_t t = millis() % 1000;
  digitalWrite(PIN_LIGHT, !core.note().empty() ? t < 100 : core.on() ? true : ssid.isEmpty() ? t < 500 : false);
}

void setup() {
  digitalWrite(PIN_RELAY, LOW);
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_LIGHT, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);             // don't wait for a computer that isn't there
#endif
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  const esp_task_wdt_config_t dog = {.timeout_ms = WATCHDOG_S * 1000, .idle_core_mask = 0, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&dog) != ESP_OK) esp_task_wdt_init(&dog);
#else
  esp_task_wdt_init(WATCHDOG_S, true);
#endif
  esp_task_wdt_add(nullptr);

  // The lamp comes first, the network after it
  loadAll();
  startSensors();
  now = readSensors();
  core.begin(esp_timer_get_time() / 1000, now);
  showRelay();

  char id[5];
  snprintf(id, sizeof id, "%04x", (unsigned)(ESP.getEfuseMac() >> 32 & 0xFFFF));
  host = String("wifi-") + KIND + "-" + id;
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);         // watchWifi() does it
  WiFi.setHostname(host.c_str());
  if (ssid.isEmpty()) {
    openOwnWifi();
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), wifiKey.length() ? wifiKey.c_str() : nullptr);
    triedAt = offlineAt = millis();
  }
  configTzTime(timeZone.c_str(), "in.pool.ntp.org", "pool.ntp.org", "time.google.com");
  MDNS.begin(host.c_str());
  MDNS.addService("http", "tcp", 80);
  startWeb();
  cloud.begin(store.getString("url", ""), store.getString("token", ""));
}

void loop() {
  esp_task_wdt_reset();
  server.handleClient();
  button();
  everySecond();
  Cloud::Order o;
  while (cloud.next(o)) obey(o);
  showRelay();
  light();
  static uint32_t wifiAt = 0;
  if (millis() - wifiAt > 1000) { wifiAt = millis(); watchWifi(); }
  if (core.mustSave()) saveTimers();
  if (core.changed() || millis() - reportedAt > REPORT_EVERY_MS) report();
  if (restartAt && (int32_t)(millis() - restartAt) >= 0) ESP.restart();
  delay(2);
}
