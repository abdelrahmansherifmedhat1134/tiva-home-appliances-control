# List of components

Project: Home Appliances Control (CSE322, Fall 2026)
Author : Omar Ashraf
Status : parts list for the bench (Stages 1–3) and the panel (Stage 4). Source of the report's "list of components".

References: course brief p. 1 (hardware list) and p. 3 (wiring diagram); `docs/pin_map.md` §4–5 (pins, limits, wiring, current budget); `docs/hardware_safety.md` (ratings, stages); `docs/test_plan.md` §1 and §4 (bench tools).

Status column: **have** = on the bench and used in a passed test; **to confirm** = R2 checks and changes it to *have* or *to buy*.

---

## 1. Parts required by the brief

| Part | Qty | Exact type / rating | Why it is needed | Status |
|---|---|---|---|---|
| TM4C123G LaunchPad | 1 | TI EK-TM4C123GXL, TM4C123GH6PM, silicon rev. 7 (verified by `test_base`) | SYS-01; whole system | have |
| HC-05 Bluetooth module | 1 | Classic Bluetooth SPP, 6-pin breakout (VCC, GND, TXD, RXD, STATE, EN), 5 V supply, 3.3 V logic, factory 9600 baud | COM-01, APP-06 | have |
| LM35 temperature sensor | 1 | LM35DZ (or LM35), TO-92, 10 mV/°C, 4–30 V supply | TMP-01, TMP-02 | have |
| Magnetic door switch | 1 | Two-wire reed sensor + magnet part, normally open (closes when the magnet is near); a push-button is the brief's fallback | DOR-01, DOR-02 | have |
| 5 V relay module, 2 channels | 1 | SRD-05VDC-SL-C relays, contacts **10 A 250 VAC**, optocoupler inputs IN1/IN2, VCC/GND; usually active-low | LMP-01, PLG-01, SYS-02; `hardware_safety.md` §1.4, §4 | have |
| External 5 V power supply | 1 | 5 V DC, **≥ 1 A** (load ≈ 250 mA: two relay coils 70–90 mA each, HC-05 ≤ 40 mA, LM35 < 0.1 mA) | Powers relays, LM35, HC-05; `pin_map.md` §5 | have |
| 220 V lamp with manual switch | 1 set | Lamp + lamp holder + wall-type manual switch | LMP-01, LMP-02 (lamp on the relay only; the switch is read on PA7 at low voltage, lamp = app XOR switch, `docs/architecture.md` decision 47) | to confirm |
| Power plug (socket) | 1 | 220 V wall socket, fed by a mains plug + cable | PLG-01 (relay in series with the live wire) | to confirm |
| Panel | 1 | Board or enclosure to mount everything, wires hidden, mains terminals covered | Brief p. 1; `hardware_safety.md` §1.3 | to confirm |
| Mobile phone | 1 | Android with classic Bluetooth | APP-01 … APP-06 | have |

## 2. Bench and panel parts (from the docs)

| Part | Qty | Exact type / rating | Why it is needed | Status |
|---|---|---|---|---|
| USB cable | 1 | USB A to Micro-B, data-capable | Powers the LaunchPad (DEBUG port), flashing, UART0 terminal; `pin_map.md` §2 | have |
| Breadboard | 1 | Full size (830 points) with two power rails (+5 V, GND) | Stages 2–3 wiring, common ground (brief wiring diagram) | have |
| Jumper wires | ~20 + ~10 | Male–female (LaunchPad header → module pins) and male–male (breadboard) | All low-voltage connections; keep them short (errata GPIO#10) | have |
| Resistor 1 kΩ | 1 | ¼ W, 5 % | Optional HC-05 TXD divider (series part); `pin_map.md` §4 | to confirm |
| Resistor 280 Ω | 1 | ¼ W, 5 % | LM35 output filter, series part (required, bench 2026-12-05); `pin_map.md` §5 | have |
| Resistor 2 kΩ | 1 | ¼ W, 5 % (or 2 × 1 kΩ in series) | Optional HC-05 TXD divider (to GND), only if TXD idle > 3.3 V (T-HAL-10) | to confirm |
| Capacitor 2.65 µF | 1 | ≥ 16 V (if electrolytic: + toward PE3) | LM35 output filter at PE3, after the 280 Ω (required) | have |
| Capacitor 100 nF | 1 | Ceramic, ≥ 16 V | LM35 supply bypass across its +Vs and GND legs | have |
| LED | 2 | 5 mm, any colour | Stage 3 low-voltage load, one per relay contact (no mains during layer tests) | have |
| Resistor 330 Ω | 2 | ¼ W, 5 % (5 V supply: ≈ 9 mA per LED) | Current limit for the Stage 3 LED loads | have |
| Terminal blocks | ~4 | Screw terminal blocks, mains-rated (≥ 250 VAC, ≥ 10 A), with cover | Stage 4 mains joints on the panel, no exposed screws; `hardware_safety.md` §1.3 | to confirm |
| Mains wire | ~3 m | Insulated copper, rated ≥ 250 VAC, ≥ 0.75 mm², two colours (live / neutral) | Stage 4 lamp and socket wiring | to confirm |
| Multimeter | 1 | DC voltage, continuity | T-HAL-10 (HC-05 TXD ≤ 3.6 V before PB0), relay polarity checks, mains checks before Stage 4; `test_plan.md` §1 | have |
| Room thermometer | 1 | Any, ±1 °C | T-HAL-05 (LM35 within ±2 °C) | to confirm |

## 2.1 Bonus: LCD display (REQ-LCD)

| Part | Qty | Exact type / rating | Why it is needed | Status |
|---|---|---|---|---|
| Character LCD 16×2 | 1 | "1602" module, HD44780-compatible controller, 5 V, 16-pin header, **without** I2C backpack (or with the backpack removed) | LCD-01…03: shows temperature, limit and alarm | to buy |
| Potentiometer 10 kΩ | 1 | Trimmer or panel type, linear | LCD contrast (V0, pin 3); `pin_map.md` §5 | to buy |
| Pin header 1×16 | 1 | 2.54 mm, soldered to the LCD if it has bare holes | Breadboard / jumper connection | to confirm |
| Jumper wires | ~10 | Male–female and male–male | RS, E, D4–D7, power, RW to GND | have |
| Resistor 220 Ω | 1 | ¼ W, 5 % | Backlight series resistor, only if the module has none on board | to confirm |
| 74HCT245 | 1 | Octal buffer, powered at 5 V | Only if T-LCD-01 shows the LCD does not accept 3.3 V levels (`pin_map.md` §4) | only if needed |

## 3. Notes

- **No mains during any layer test.** In Stages 2–3 the relay contacts switch only the LED + 330 Ω loads from the 5 V supply (`hardware_safety.md` §1.7, §3).
- The external 5 V supply never connects to the LaunchPad 5 V pin (J3.1); only GND is shared (J2.1 or J3.2).
- The LM35 filter is required (bench 2026-12-05, `problems_log.md`). The HC-05 divider is fitted only if T-HAL-10 measures TXD above 3.3 V.
- The brief's text asks for one 2-channel relay module, while its wiring diagram draws two single-channel modules. Either works with the same pins (PA2, PA3); this list follows the text.
