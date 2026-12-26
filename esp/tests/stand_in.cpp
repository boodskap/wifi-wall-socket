// The switch's own file behind a pipe, for test_page.js. A line in: METHOD JSON. A line out: 200 or 400 and JSON.
#include <iostream>
#include "../wifi_switch/switch_core.h"
int main() {
  setenv("TZ", "IST-5:30", 1); tzset();
  Look look; look.tempC = 31; uint64_t ms = 0; time_t clock = time(nullptr);
  SwitchCore c({2, 75, true, false}); c.name = "Porch lamp"; c.hasPlace = true; c.lat = 13.08; c.lon = 80.27; c.begin(0, look);
  std::string line;
  while (std::getline(std::cin, line)) {
    const size_t cut = line.find(' '); const std::string m = line.substr(0, cut); JsonDocument in, out; bool ok = true;
    if (cut != std::string::npos) deserializeJson(in, line.substr(cut + 1));
    if (m == "heat") { look.tempC = in["c"]; c.tick(ms += 1000, ++clock, look); }
    else if (m == "wait") for (int i = in["s"]; i--;) c.tick(ms += 1000, ++clock, look);
    else if (m == "state") { out["name"] = c.name; out["max_a"] = 2; out["note"] = c.note(); out["hot"] = c.hot(); out["settings"] = true; }
    else ok = c.rpc(m, in, out);
    c.tick(ms, clock, look);
    std::cout << (ok ? "200 " : "400 "); serializeJson(out, std::cout); std::cout << std::endl;
  }
}
