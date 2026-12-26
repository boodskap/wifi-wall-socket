#!/bin/sh
# Needs g++, node with Playwright, and ArduinoJson 7: ARDUINOJSON=folder/src tests/run.sh
set -e
cd "$(dirname "$0")"; T=$(mktemp -d); J=${ARDUINOJSON:-$HOME/Arduino/libraries/ArduinoJson/src}
g++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined -I"$J" test_core.cpp -o "$T/core"; "$T/core"
g++ -std=c++17 -I"$J" stand_in.cpp -o "$T/stand_in"; node test_page.js "$T/stand_in" $1
rm -r "$T"
