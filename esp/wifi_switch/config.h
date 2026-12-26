// Which product this is. Set for the wall socket here.
#pragma once
#ifndef PRODUCT_BULB
#define PRODUCT_BULB 0      // 1: bulb holder, 2 A.   0: wall socket, 10 A
#endif

#if PRODUCT_BULB
#define KIND "bulb"
constexpr float MAX_AMPS = 2;          // kept by the 2 A fuse on the board
constexpr bool START_ON = true;        // like a normal lamp: the wall switch still works
constexpr bool HAS_CURRENT = false;
#else
#define KIND "socket"
constexpr float MAX_AMPS = 10;
constexpr bool START_ON = false;       // nothing starts by itself after a power cut
constexpr bool HAS_CURRENT = true;
#endif
constexpr float HEAT_OFF_C = 75;       // measured on the board, between the relay and the ESP32

// Current transformer (wall socket only): amperes in the wire for each volt on the pin
#ifndef AMPS_PER_VOLT
#define AMPS_PER_VOLT 21.3f      // 1000 turns, 47 ohm
#endif

// Pins of the ESP32-C3
constexpr int PIN_CURRENT = 0, PIN_TEMP = 1, PIN_RELAY = 4, PIN_BUTTON = 5, PIN_LIGHT = 6;
