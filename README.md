# Wi-Fi Wall Socket

A switch that plugs into a wall socket and gives you a socket back, for loads up to **10 A**. Turn it on and off from your phone, with a countdown, by weekly timers, at sunset, or with the push switch on its front. It can send its readings to [Boodskap](https://boodskap.io), an IoT platform.

![The switch in a wall socket: a warm white body with a thin blue ring round the new socket](docs/images/on_the_wall.png)

![Top and bottom of the circuit board](docs/images/pcb.png)

![The finished circuit board](docs/images/pcb_assembled.png)

> [!NOTE]
> This is an open-source prototype, shared for you to build, learn from and improve. The programs are tested on a computer, and trying them on real boards is the next step. Please review the design for your own needs and use it at your own discretion. If you build one, we'd love to hear how it goes.
>
> This product works with mains power or safety. Have a qualified person check it before use, and don't rely on it as your only protection.

> [!CAUTION]
> **230 V can kill.** A licensed electrician does the wiring and tests it before use. Printing the shell is a good job for anyone. Opening the box is not.

## How it is built, and why

**The printed parts are only an outer skin.** Every live part, terminal and wire joint is inside a bought, rated part with a closed cover of its own: the plug, or the surface box that holds the socket and our circuit board. Only one cable, with its outer sheath on, passes through the printed shell. If the shell breaks, no live part is meant to be exposed.

**Why not print the whole case and make it smaller?** Then the print would be all that keeps fingers from 230 V and holds a hot contact in place. Printed layers can leave gaps, ordinary filament softens at 60 to 80 °C and burns, and a loose 10 A contact can get far hotter than that. A pocket-size version needs a moulded flame-retardant case and tests in a laboratory: see [To make this a product](#to-make-this-a-product).

**Why a 16 A plug for 10 A?** In Indian homes the usual sockets are 6 A and 16 A. 10 A is too much for a 6 A plug, so the plug, the cable, the relay and the socket are all 16 A types, and the program sets the limit to 10 A. It does not fit a 6 A wall socket. Do not use an adapter.

## How it fits together

![Cutaway of the switch in a wall socket, with the plug above and the box with the circuit board and the socket below](docs/images/cutaway.png)

![Exploded view with every part named](docs/images/exploded.png)

The pictures are drawn from the 3D model. The bought parts are simplified, and the cable, wires, joints and screws are not drawn. The body is 130 mm wide, 173 mm high and 52 mm deep. The top is only 66 mm wide, to leave the switches beside your wall socket free.

## What may be plugged in

At most **10 A, about 2,300 W**. Until yours has passed the [heat test](#heat-test), stay at 5 A (1,150 W) and do not leave it alone.

**Never plug in:**

- heaters, irons, geysers, kettles, cookers or anything else that gets hot. They may start with nobody there, and many take more than 10 A
- medical equipment, or anything a person's health depends on
- anything that can hurt somebody when it **starts** by itself: tools, pumps, machines
- anything that does harm when it **stops**: fridges, aquarium equipment, alarms
- another switch of this kind, or a power strip

**"Off" does not mean safe to touch.** Only one wire is switched, and relay contacts can stick. Pull the plug before you work on an appliance.

## Parts, about ₹2,200

| Part | About ₹ |
|---|---|
| **The circuit board with all its parts**, see [below](#circuit-board) | 890 |
| 16 A 3-pin plug top, rewirable, ISI mark, **cable leaving at the bottom**, body at most 56 × 60 × 40 mm | 150 (est.) |
| 6/16 A socket, 2 modules (45 × 45 mm), shuttered, ISI mark | 250 (est.) |
| Bell push switch, 1 module, 230 V. It must spring back | 100 (est.) |
| Surface box for 3 modules with grid and cover plate, 118 × 88 × 46 mm with the plate on | 250 (est.) |
| 3-core flexible cable with a round outer sheath, 3 × 1.5 mm² copper, 0.4 m, ISI mark | 60 (est.) |
| One lever connector for 3 wires, 2.5 mm², at least 16 A, and a cable gland for the box | 90 (est.) |
| Screws: 4 of 3.5 × 9.5 mm pan head for the box, 2 of 3 × 16 mm countersunk, for plastic. Three stick-on **nylon** spacers, 5 mm, with nylon M3 screws. A sheet of insulating board, 43 × 82 mm | 60 (est.) |
| About 225 g of flame-retardant filament | 350 (est.) |

> [!IMPORTANT]
> **Buy first, measure, then print.** The sizes of the plug and the box come from shop pages and differ between makers. If yours differ, change `width`, `height`, `depth` and `edge` in [`plug.part.txt`](hardware/source/plug.part.txt) and [`wall_box.part.txt`](hardware/source/wall_box.part.txt), and the shell follows. The plug's pin face needs a bevel of about 1.6 mm round its edge: that is what the back plate holds. Choose another plug if yours has none.

## Printing

Use **flame-retardant** PETG or ABS (V-0 on its data sheet), matte warm white, and blue for the ring. No PLA. Nothing needs supports, and the files already lie the right way up.

| File in [`hardware/stl`](hardware/stl) | Walls | Infill | Layer |
|---|---|---|---|
| `skin.stl`, front face down | 6 | 100 % | 0.16 mm |
| `back.stl` | 5 | 100 % | 0.2 mm |
| `ring.stl` | 3 | 100 % | 0.16 mm |

The first layer is the face that people see: print it on a clean textured plate. [`plate_1.3mf`](hardware/plate_1.3mf) and [`plate_2.3mf`](hardware/plate_2.3mf) hold the same parts with these settings, for a 256 mm bed. [`wifi_wall_socket.step`](hardware/wifi_wall_socket.step) is for CAD programs.

### Will it hold?

Simulated in ordinary PETG at 50 °C, for a hard pull of 100 N (10 kg) at the socket. Our target was 2.

| Part | Times the load before it gives way | Moves |
|---|---|---|
| Skin | 2.05 | 1.0 mm |
| Back plate | 2.7 | 1.4 mm |

These are estimates for one part each, not tests of a printed one. A poor print could break below the full load. Flame-retardant filament can be weaker, and it was not simulated. Neither were drops, wear, years of use or the screws. Hold the body with one hand when you pull a plug out.

## Wiring

![Wiring diagram with every part named](docs/images/wiring.png)

Also as a [PDF to print](docs/wiring_diagram.pdf). For the electrician:

| From | To |
|---|---|
| Plug L | once through the hole of the blue transformer T1, then to the board's **L IN** |
| Plug N | N joint |
| N joint | Board **N**, and socket N |
| Board **L OUT** | Socket L |
| Plug E | Socket E, in one piece, never switched |
| Push switch, both sides | Board **SWITCH** (3.3 V, either way round) |

- 1.5 mm² copper for everything at 230 V. The push switch gets thin wire with 300 V insulation, in a sleeve, kept away from the other wires. Use a push switch made for 230 V all the same, because it sits beside them.
- The outer sheath goes all the way into the plug and into the box, and both clamp it.
- The wall socket must have a working earth and be behind a 16 A breaker and a 30 mA earth-leakage switch (RCCB). **The breaker protects the wires.** The 10 A limit is only the program's.
- If live and neutral are swapped in the wall socket, the new socket stays live when it is off. Check it before use.

## Putting it together

1. Wire the plug and close it. Draw the cable tight, so that only 10 mm of it shows between plug and box.
2. Lay the plug into the back plate's window from the front, pins through, cable toward the box. Its face has to be level with the plate's back.
3. Lead the cable through the gland into the box. Fix the box to the back plate with the four 3.5 × 9.5 mm screws, from inside the box. **Not longer:** the holes end inside the feet, so that no metal reaches the back.
4. Lay the insulating sheet over the screw heads in the box, and stick the circuit board on its three nylon spacers at the right side of the floor, terminal at the top. Finish the wiring. **Check that nothing on the board touches the push switch or the socket.** Fit the socket on the left with its earth hole up, the push switch on the right, and the cover plate.
5. **Now the electrician tests it:** earth from pin to socket, no connection from L or N to earth, insulation, and polarity.
6. Hook the skin over the bevelled lower edge of the back plate and swing it shut. Fix it from behind with the two 3 × 16 mm screws.
7. Press the ring in from the front, with four small drops of glue on the skin's side.
8. **Try it in the wall socket with the breaker off.** The plug has to go in fully, with no gap. If the feet touch the wall first, print the back plate with a smaller `foot` (6 mm now). If there is room, stick felt under the feet so that they just touch.

## Circuit board

The board is 43 × 82 mm, with a soldered **ESP32-C3-WROOM-02** Wi-Fi module, a 16 A relay, a small isolated 5 V supply, a current sensor and a heat sensor.

> [!IMPORTANT]
> This board has been designed and checked on a computer only. Nobody has made or tested one. **It carries 230 V.** Have someone qualified review it before you order it.

- **230 V stays on the right.** The supply, the relay and the current transformer are the only parts that reach across. Copper on the two sides is at least 5.5 mm apart through air and 6.4 mm along the surface, and a slot is milled between the relay and the Wi-Fi module. KiCad checks these distances with [our rules](hardware/pcb/wifi_wall_socket.kicad_dru).
- **It switches off by itself** above 11 A for 3 seconds, at 75 °C on the board, and when the heat or current sensor fails. A relay whose contacts have stuck together stays on: the program can't help then.
- A 1 A fuse and a varistor protect the supply only. The current to your appliance is protected by the breaker in your home.
- It measures current only, not power or units. Compare it once with a clamp meter and correct `AMPS_PER_VOLT` in `config.h`.

| Main parts | About ₹ |
|---|---|
| ESP32-C3-WROOM-02-N4, soldered | 313 ([Evelta](https://evelta.com/esp32-c3-wroom-02-n4-wi-fi-ble-module-4mb-flash-pcb-antenna)) |
| HLK-PM01, 230 V to 5 V, isolated | 190 ([Electronicscomp](https://www.electronicscomp.com/hi-link-hlk-pm01-5v-3w-power-supply-module-india)) |
| Relay Hongfa HF115F/005-1ZS3, 5 V coil, 16 A | 115 ([Evelta](https://evelta.com/hf115f-005-1zs3-5vdc-1c-5-0mm-1-pole-16a-miniature-high-power-relay-29-0-12-7-15-7mm)) |
| Current transformer ZMCT103C | 60 (est.) |
| Terminal, fuse, varistor, regulator, heat sensor and the small parts | 120 (est.) |
| Bare board, one of ten | 90 (est.) |

Prices are for one piece with tax, without delivery, as a web search showed them in December 2026.

**To order:** send [`wifi_wall_socket_gerbers.zip`](hardware/pcb/fabrication/wifi_wall_socket_gerbers.zip): 2 layers, 1.6 mm, FR-4, 1 oz copper, lead-free finish. The [parts list](hardware/pcb/fabrication/wifi_wall_socket_parts_list.csv) and [placement file](hardware/pcb/fabrication/wifi_wall_socket_placement.csv) are for a maker who fits the parts too. Print the [paper template](hardware/pcb/fabrication/wifi_wall_socket_paper_template.pdf) at full size and try it in your box first. There are also the [circuit](hardware/pcb/fabrication/wifi_wall_socket_schematic.pdf) and an [assembly drawing](hardware/pcb/fabrication/wifi_wall_socket_assembly_drawing.pdf).

**To solder by hand:** the small parts first, then the Wi-Fi module, and the tall parts last. The metal square under the module may stay unsoldered. Leave J3 as bare holes. The heat sensor is a 10 kΩ, B 3950 bead on wires: sleeve its legs and glue the bead to the side of the relay. Compare the pins of your relay, supply, transformer and terminal with the paper template before you order.

**First test, without mains:** give 5 V through the USB holes, check 3.3 V, load the program, and listen for the relay. Only then does the electrician go on.

## Setting it up

The program runs on the board. It needs no cloud and no app: your phone opens a page on your own Wi-Fi.

> [!CAUTION]
> **Never connect USB while the board is wired to the mains.** Load the first program before the board goes into the box.

1. Install the Arduino IDE with the ESP32 core 3.3.5 and ArduinoJson 7. Open [`esp/wifi_switch`](esp/wifi_switch). It is already set for this socket.
2. Choose "ESP32C3 Dev Module", USB CDC On Boot "Enabled", Partition Scheme "Minimal SPIFFS (1.9MB APP with OTA)".
3. Solder a cut USB cable to 5V, D-, D+ and GND of J3 for now. If the computer does not find the board, join IO9 and GND while you plug it in. Load the program.
4. Open the serial monitor at 115200. It shows the password of the switch's own Wi-Fi, `wifi-socket-xxxx`. Join it with your phone, open `http://192.168.4.1` and enter your home's Wi-Fi. Later programs can go in over Wi-Fi.
5. Take the USB cable off.

| Setting | Value |
|---|---|
| Limit | 10 A |
| After a power cut | off, until somebody switches it on or a timer does |
| Heat | off at 75 °C on the board, and on again only by hand below 60 °C |
| Push switch | on and off, also without Wi-Fi |

**From outside your home,** use Boodskap or your own VPN. Never open the switch's page to the internet.

Checked so far: the program compiles for this product, and its tests pass on a computer. It has not run on a real board yet. More in [`esp`](esp/README.md).

### Heat test

We expect about 4 W inside at 10 A, and 20 to 25 °C more than the room. That is a rough estimate. The supply is listed for surroundings up to 60 °C, and the terminal, the relay's contacts and the plug are what gets hot first.

With someone beside it all the time, load it with 5 A for two hours and then with 10 A for two hours. Look at the temperature on its page and feel the plug, the skin and the wall socket. Stop if anything smells, discolours or gets too hot to hold. Only an electrician measures inside.

## With a bought module instead

If you don't want to have a board made, a bought **Shelly 1PM Gen3** (16 A, 37 × 42 × 16 mm) does the same job in the same box and shell. It is a finished product, but dear in India: the only offer we found is an [importer](https://www.cart2india.com/outlet-switches/shelly-1pm-gen3-wifi-bluetooth-smart-relay-switch-with-power-metering-1channel-16a-home-automation-compatible-with-alexa-google-home-ios-android-app-no-hub-wireless-lighting-control/00000000004389686940) at about ₹5,500, against about 17 € in Europe. We found no statement of a BIS or WPC approval for it.

![Wiring with the bought module](docs/images/wiring_bought_module.png)

Bring it into your Wi-Fi as its own guide describes, then run `python3 tools/setup.py 192.168.1.50 --product socket --name "Desk lamp"` with its address. `--help` lists the rest. The module is listed for surroundings up to 40 °C, so in a hot room at 10 A it would be above its rating. The names of two push switch settings are from memory: if your module refuses one, `setup.py` stops and says so. It obeys its push switch before the program does, so when it is too hot the relay closes for a moment before it opens again.

## To make this a product

It is a starting point that a company can take further. **It must not be sold as it is.**

- **Test first:** heat at 10 A in a 40 °C room, thousands of switchings, contact welding, pull and drop, and a glow-wire test of the shell.
- **Make it pocket-size:** this circuit board in a moulded V-0 polycarbonate case with its own pins and shuttered socket. The board then has to be laid out again for that case.
- **Add:** a thermal fuse at the contacts, a second way to switch off when a relay sticks, and switching of both wires.
- **Look into:** IS 1293 for plugs and sockets, IS/IEC 60669-2-1 for electronic switches, BIS and WPC approval. Ask BIS which apply.

## In this repository

| Folder | What is in it |
|---|---|
| [`esp`](esp) | The program on our board and its pages. Shared with our Wi-Fi bulb holder |
| [`hardware/pcb`](hardware/pcb) | The circuit board: KiCad 9 project, files for the maker, pictures |
| [`hardware`](hardware) | Print files, STEP, and the source of the 3D model |
| [`docs`](docs) | Pictures and wiring diagram |
| [`firmware`](firmware), [`tools`](tools), [`tests`](tests) | Program, set-up tool and tests for the bought module |

## License

[MIT](LICENSE)
