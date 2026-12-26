# Program for the ESP32-C3 boards (bulb holder and wall socket)

`wifi_switch/config.h`: `PRODUCT_BULB 1` is the bulb holder (2 A, on after a power cut), `0` the wall socket (10 A, off after a power cut, push button, light, current transformer).

- Pins: IO4 relay (HIGH = on), IO5 button to ground, IO6 light, IO1 heat sensor (10 k B3950 to ground, 10 k to 3.3 V), IO0 current transformer (rests at 1.65 V).
- Current transformer: set `AMPS_PER_VOLT` = turns / burden resistor in ohms. It switches off after 3 seconds over 1.1 times the limit, and when the resting voltage is wrong.
- Off at 75 °C on the board, and on again only by hand below 60 °C. Off when the heat sensor breaks.
- Pages: `page.html` (the same as on the Shelly module, one folder up in `firmware/`) and `settings.html`. After a change run `make_pages.py`.
- First start: its own Wi-Fi `wifi-bulb-xxxx` or `wifi-socket-xxxx`. The password is different for each unit and shown over USB (115200). Page: http://192.168.4.1. It opens again when the home's Wi-Fi is away for 3 minutes.
- Boodskap: reports `switched_on`, `current`, `module_temperature`, `alarm`; commands `switch` and `on_for_min`. The same names as on the Shelly module.

Build: Arduino ESP32 core 3.3.5 or 2.0.9 (both compile), ArduinoJson 7, board "ESP32C3 Dev Module", USB CDC On Boot "Enabled", Partition Scheme "Minimal SPIFFS (1.9MB APP with OTA)".

Tests: `ARDUINOJSON=folder/src tests/run.sh`. All pass on a computer. Never run on a real board.
