"""Wi-Fi wall socket board with a soldered ESP32-C3 and a 16 A relay.
x and y are measured from the middle of the bought surface box, seen from the front, in millimetres.
The right side carries 230 V, the left side low voltage. mains.py keeps them apart."""
from boardkit import Board, run
import mains
b = Board("wifi_wall_socket", "Wi-Fi wall socket board", version="0.1", date="2026-12-26", radius=1.2,
          outline=[(12.6, -40.9), (55.5, -40.9), (55.5, 40.9), (12.6, 40.9)],
          holes=[(16.2, 37.2, 3.2), (16.2, -37.6, 3.2), (37.5, 14.4, 3.2)],
          cutouts=[[(33.5, -8.5, .59), (34.7, -8.5, .59), (34.7, 11, .59), (33.5, 11, .59)]],
          texts=[("230 V", 45.8, 14.4, {"size": 1.6, "bold": 0.3}),
                 ("N", 41.6, 36.75, {"size": 1.4, "bold": 0.25}), ("L IN", 40.6, 29.25, {"size": 1.4, "bold": 0.25}), ("L OUT", 39.8, 21.75, {"size": 1.4, "bold": 0.25})]
                + [(t, 17.9, -22.05 - 2.54 * i, {"size": 0.8, "bold": 0.13}) for i, t in enumerate(("5V", "D-", "D+", "GND", "IO9"))],
          notes=["Right side of the board: 230 V. Left side: low voltage, isolated by U2, K1 and T1.",
                 "The live wire of the cable goes through the hole of T1 before it goes under the screw L IN.",
                 "Never connect USB while the board is connected to the mains."])
B = "230 V side"
b.add("J1", "Connector_Generic:Conn_01x03", "TerminalBlock_MetzConnect:TerminalBlock_MetzConnect_Type171_RT13703HBWC_1x03_P7.50mm_Horizontal", "230 V, 10 A max",
      {1: "N", 2: "L_IN", 3: "L_OUT"}, (49, 36.75), -90, "MX129V-7.50-3P or same size", "Screw terminal, 3 poles, 7.5 mm, 20 A or more, 2.5 mm2", B)
b.add("F1", "Device:Fuse", "Fuse:Fuse_Littelfuse_395Series", "1A slow 250V", {1: "L_IN", 2: "L_FUSED"}, (50.35, 3.0), -90, "TE5 size, 1 A slow, 250 V AC", "Fuse for the supply, soldered, 5.08 mm", B)
b.add("RV1", "Device:Varistor", "Varistor:RV_Disc_D7mm_W3.8mm_P5mm", "7D471K", {1: "L_FUSED", 2: "N"}, (49.3, -6.5), 0, "7D471K", "Varistor 300 V AC, 7 mm", B)
b.add("U2", "Converter_ACDC:HLK-PM01", "Converter_ACDC:Converter_ACDC_Hi-Link_HLK-PMxx", "HLK-PM01", {1: "L_FUSED", 2: "N", 3: "GND", 4: "+5V"}, (52, -32.9), 180, "HLK-PM01", "Isolated supply, 230 V AC to 5 V 0.6 A", B)
B = "Relay"
b.add("K1", "Relay:G2RL-1-E", "Relay_THT:Relay_SPDT_Omron_G2RL-1-E", "HF115F/005-1ZS3", {"A1": "+5V", "A2": "COIL", "11": "L_IN", "12": None, "14": "L_OUT"}, (45.5, -16.95), 180,
      "HF115F/005-1ZS3", "Relay, 5 V coil, 16 A 250 V AC, 29 x 12.7 x 15.7 mm", B)
b.add("Q1", "Transistor_BJT:MMBT3904", "Package_TO_SOT_SMD:SOT-23", "S8050", {1: "Q1_B", 2: "GND", 3: "COIL"}, (31.2, -12.2), 0, "S8050", "NPN transistor, SOT-23, pins 1 B, 2 E, 3 C", B)
b.res("R1", "1k", {1: "RELAY", 2: "Q1_B"}, (27.0, -10.8), 0, size="0603", block=B)
b.res("R2", "10k", {1: "Q1_B", 2: "GND"}, (27.0, -12.7), 0, size="0603", block=B)
b.add("D1", "Diode:1N4148W", "Diode_SMD:D_SOD-123", "1N4148W", {1: "+5V", 2: "COIL"}, (31.8, -15.9), 0, "1N4148W", "Diode, SOD-123, takes the coil's kick", B)
B = "3.3 V supply"
b.add("U3", "Regulator_Linear:AMS1117-3.3", "Package_TO_SOT_SMD:SOT-223-3_TabPin2", "AMS1117-3.3", {1: "GND", 2: "+3V3", 3: "+5V"}, (16.2, -15.8), 90, "AMS1117-3.3", "3.3 V regulator, SOT-223", B)
b.cap("C1", "22uF", {1: "+5V", 2: "GND"}, (23.4, -17.5), 0, "1206", "X5R 10 V", B)
b.cap("C2", "22uF", {1: "+3V3", 2: "GND"}, (23.4, -14.9), 0, "1206", "X5R 10 V", B)
b.cap("C3", "100nF", {1: "+3V3", 2: "GND"}, (19.8, -8.9), 0, size="0603", block=B)
B = "Processor and Wi-Fi"
b.add("U1", "RF_Module:ESP32-C3-WROOM-02", "RF_Module:ESP32-C3-WROOM-02", "ESP32-C3-WROOM-02-N4", {1: "+3V3", 2: "EN", 3: "RELAY", 4: "BUTTON", 5: "LIGHT", 6: None, 7: "IO8", 8: "BOOT", 9: "GND", 10: None,
      11: None, 12: None, 13: "USB_DM", 14: "USB_DP", 15: None, 16: "IO2", 17: "TEMP", 18: "CURRENT", 19: "GND"}, (25.15, 3.0), 90, "ESP32-C3-WROOM-02-N4 (or -H4)", "Wi-Fi module, soldered", B)
b.res("R3", "10k", {1: "+3V3", 2: "EN"}, (23.0, -8.9), 0, size="0603", block=B)
b.cap("C4", "1uF", {1: "EN", 2: "GND"}, (22.7, -11.0), 0, size="0603", block=B)
b.res("R4", "10k", {1: "+3V3", 2: "IO8"}, (28.6, -8.6), 0, size="0603", block=B)
b.res("R5", "10k", {1: "+3V3", 2: "IO2"}, (23.6, 14.2), 0, size="0603", block=B)
b.add("D2", "Device:LED", "LED_SMD:LED_0805_2012Metric", "green", {1: "GND", 2: "LIGHT_A"}, (27.6, -17.6), 0, "LED green 0805", "Light, for the first tests", B)
b.res("R6", "1k", {1: "LIGHT", 2: "LIGHT_A"}, (27.3, -14.8), 0, size="0603", block=B)
b.add("J3", "Connector_Generic:Conn_01x05", "Connector_PinHeader_2.54mm:PinHeader_1x05_P2.54mm_Vertical", "USB, MAINS OFF", {1: "+5V", 2: "USB_DM", 3: "USB_DP", 4: "GND", 5: "BOOT"}, (15.2, -22.05), 0, "",
      "Holes for a cut USB cable, first program only", B, bom=False)
B = "Current, 47 mV per ampere on 1.65 V"
b.add("T1", "Transformer:ZMCT103C", "Transformer_THT:Transformer_Zeming_ZMCT103C", "ZMCT103C", {1: "CT", 2: "BIAS"}, (26, 25.1), 90, "ZMCT103C", "Current transformer 1000:1", B)
b.res("R7", "47", {1: "CT", 2: "BIAS"}, (23.6, 20.2), 0, size="0603", block=B)
b.res("R8", "1k", {1: "CT", 2: "CURRENT"}, (20.2, 18.3), 0, size="0603", block=B)
b.cap("C5", "10nF", {1: "CURRENT", 2: "GND"}, (20.2, 20.2), 0, kind="X7R 25 V", size="0603", block=B)
b.add("D3", "Diode:BAT54S", "Package_TO_SOT_SMD:SOT-23", "BAT54S", {1: "GND", 2: "+3V3", 3: "CURRENT"}, (20.4, 15.4), 90, "BAT54S", "Two Schottky diodes, protect the input", B)
b.res("R9", "10k", {1: "+3V3", 2: "BIAS"}, (23.6, 16.2), 0, size="0603", block=B)
b.res("R10", "10k", {1: "BIAS", 2: "GND"}, (23.6, 18.2), 0, size="0603", block=B)
b.cap("C6", "10uF", {1: "BIAS", 2: "GND"}, (27.6, 20.0), 0, kind="X5R 10 V", block=B)
B = "Heat sensor, bead against the relay"
b.wires("J4", 2, "NTC 10k", {1: "TEMP", 2: "GND"}, (31.2, 18.6), 0, None, B)
b.res("R11", "10k", {1: "+3V3", 2: "TEMP"}, (27.4, 17.6), 0, size="0603", block=B)
b.cap("C7", "100nF", {1: "TEMP", 2: "GND"}, (27.4, 15.2), 0, size="0603", block=B)
B = "Push switch"
b.jst("J2", "XH", 2, "SWITCH", {1: "SW_IN", 2: "GND"}, (16.6, 28.2), 90, None, B)
b.res("R12", "10k", {1: "+3V3", 2: "BUTTON"}, (15.6, 24.4), 0, size="0603", block=B)
b.res("R13", "1k", {1: "SW_IN", 2: "BUTTON"}, (15.6, 22.4), 0, size="0603", block=B)
b.cap("C8", "100nF", {1: "BUTTON", 2: "GND"}, (15.6, 20.2), 0, size="0603", block=B)
mains.setup(b)
run(b)
