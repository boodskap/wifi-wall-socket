// The connection to Boodskap, in a task of its own: a slow internet must not hold up the switch.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include "root_ca.h"

class Cloud {
 public:
  struct Order { char id[64]; char name[24]; char value[24]; };

  void begin(const String& url, const String& token) {
    if (url.isEmpty() || token.isEmpty() || reports_) return;
    url_ = url;
    token_ = token;
    reports_ = xQueueCreate(1, sizeof(String*));
    orders_ = xQueueCreate(4, sizeof(Order));
    done_ = xQueueCreate(4, sizeof(Order));
    xTaskCreate([](void* self) { static_cast<Cloud*>(self)->run(); }, "boodskap", 10240, this, 1, nullptr);
  }
  bool active() const { return reports_ != nullptr; }
  // Only the newest report counts, so an older one that still waits is replaced.
  void report(const String& json) {
    if (!reports_) return;
    String* old;
    if (xQueueReceive(reports_, &old, 0) == pdTRUE) delete old;
    String* text = new String(json);
    if (xQueueSend(reports_, &text, 0) != pdTRUE) delete text;
  }
  bool next(Order& o) { return orders_ && xQueueReceive(orders_, &o, 0) == pdTRUE; }
  void confirm(const Order& o) { if (done_) xQueueSend(done_, &o, 0); }
  int lastCode() const { return code_; }

 private:
  static constexpr uint32_t ASK_EVERY_MS = 3000, FRESH_MS = 30000, REST_MS = 60000;

  int call(const String& path, const String* body, const String& key, String* answer) {
    HTTPClient http;
    http.setReuse(true);
    http.setTimeout(10000);
    if (!http.begin(tls_, url_ + path)) return 0;
    http.addHeader("Authorization", "Bearer " + token_);
    if (body) http.addHeader("Content-Type", "application/json");
    if (key.length()) http.addHeader("Idempotency-Key", key);
    const int status = body ? http.POST(*body) : http.GET();
    const bool ok = status >= 200 && status < 300;
    if (ok && answer) *answer = http.getString();
    http.end();
    code_ = status;
    if (!ok) { restFrom_ = millis(); resting_ = true; }   // away or refused: leave it alone for a minute
    return status;
  }
  static bool good(int status) { return status >= 200 && status < 300; }

  void run() {
    tls_.setCACert(BOODSKAP_ROOT_CA);
    const uint32_t boot = esp_random();
    const String empty = "{}";
    while (true) {
      vTaskDelay(pdMS_TO_TICKS(200));
      // The date is needed to check the server's certificate
      if (WiFi.status() != WL_CONNECTED || time(nullptr) < 1700000000) continue;
      if (resting_ && millis() - restFrom_ < REST_MS) continue;
      resting_ = false;
      Order o;
      String* text;
      if (xQueuePeek(done_, &o, 0) == pdTRUE) {
        const int status = call(String("/commands/") + o.id + "/ack", &empty, "", nullptr);
        if (good(status) || (status >= 400 && status < 500)) xQueueReceive(done_, &o, 0);
      } else if (xQueueReceive(reports_, &text, 0) == pdTRUE) {
        const String key = "sw-" + String(boot, HEX) + "-" + String(++count_);
        if (!good(call("/messages", text, key, nullptr)) && xQueueSend(reports_, &text, 0) == pdTRUE) continue;
        delete text;
      } else if (millis() - askedAt_ >= ASK_EVERY_MS) {
        ask();
      }
    }
  }

  void ask() {
    const uint32_t sentAt = millis();
    askedAt_ = sentAt;
    String answer;
    if (!good(call("/commands" + (last_.isEmpty() ? String() : "?after=" + last_), nullptr, "", &answer))) return;
    // Boodskap keeps an order for an hour. After a restart or a gap nobody knows how old one is, and a
    // lamp or a load must not come on long after somebody asked. So those are passed over.
    const bool fresh = answered_ && sentAt - answeredAt_ < FRESH_MS;
    answered_ = true;
    answeredAt_ = sentAt;
    JsonDocument doc;
    if (deserializeJson(doc, answer)) return;
    for (JsonObjectConst c : doc["data"].as<JsonArrayConst>()) {
      const char* id = c["id"];
      if (!id || strlen(id) >= sizeof(Order::id)) continue;
      last_ = id;
      if (!fresh) continue;
      Order o;
      strlcpy(o.id, id, sizeof o.id);
      strlcpy(o.name, c["name"] | "", sizeof o.name);
      const String v = c["value"].is<const char*>() ? c["value"].as<String>() : c["value"].isNull() ? String() : [&] { String s; serializeJson(c["value"], s); return s; }();
      strlcpy(o.value, v.c_str(), sizeof o.value);
      xQueueSend(orders_, &o, 0);
    }
  }

  String url_, token_, last_;
  WiFiClientSecure tls_;
  QueueHandle_t reports_ = nullptr, orders_ = nullptr, done_ = nullptr;
  uint32_t count_ = 0, askedAt_ = 0, answeredAt_ = 0, restFrom_ = 0;
  bool answered_ = false, resting_ = false;
  volatile int code_ = 0;
};
