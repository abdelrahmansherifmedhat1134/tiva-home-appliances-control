# Pin map and wiring

Project: Home Appliances Control (CSE322, Fall 2026)
Author: Omar Ashraf
Board: EK-TM4C123GXL "Tiva C Series TM4C123G LaunchPad", TM4C123GH6PM (silicon revision 7)
Status: final for the required system; LCD pins (Section 1.1, bonus) chosen from the free header pins. Header positions verified against the TI user's guide.

References:
- [UG] Tiva C Series TM4C123G LaunchPad Evaluation Board User's Guide, TI SPMU296 (April 2013): §2.1.2 USB Connectivity, §2.1.4 Table 2-2, §2.1.5 Tables 2-3 to 2-6, §2.2.1 Power Supplies, §2.2.3 Clocking, §2.3 Tables 2-7 and 2-8.
- [DS] TM4C123GH6PM Data Sheet, TI SPMS376E: §10.1 (5 V tolerance), Table 24-1 (absolute maximum ratings), Table 24-6 (GPIO pad operating conditions).

---

## 1. Fixed pin map (from the course brief — not to be changed)

| Component | Module pin | MCU pin | Function used | Header position [UG] | Pin config |
|---|---|---|---|---|---|
| Lamp relay module | IN | **PA2** | GPIO output | **J2.10** (Table 2-4) | output, started with `GPIO_voidInitOutputPin` at the OFF level (SYS-02) |
| Plug relay module | IN | **PA3** | GPIO output | **J2.9** (Table 2-4) | same as PA2 |
| Magnetic door switch | one wire (other wire to GND) | **PA4** | GPIO input | **J2.8** (Table 2-4) | input, internal pull-up |
| LM35 | OUT | **PE3** | AIN0 (ADC0) | **J3.9** (Table 2-5) | analog: AFSEL = 1, DEN = 0, AMSEL = 1 |
| HC-05 | TXD | **PB0** | U1Rx | **J1.3** (Table 2-3) | alternate function, PCTL = 1 |
| HC-05 | RXD | **PB1** | U1Tx | **J1.4** (Table 2-3) | alternate function, PCTL = 1 |

All six header positions were checked in [UG] §2.1.5 and match the positions used in the course wiring diagram.

### 1.1 Added pins: character LCD (bonus, LCD-01)

The brief's bonus adds a display for the temperature. It uses a 16×2 HD44780-compatible character LCD on a 4-bit parallel bus (no I2C backpack). The six pins were chosen among the header pins that have no on-board connection ([UG] Table 2-3 and Table 2-6: the "On-board" column is empty for PA5, PA6 and PC4–PC7). They do not change the fixed pin map above.

| LCD module pin | Signal | MCU pin | Function used | Header position [UG] | Pin config |
|---|---|---|---|---|---|
| 4 | RS (register select) | **PA5** | GPIO output | **J1.8** (Table 2-3) | output, started low with `GPIO_voidInitOutputPin` |
| 6 | E (enable strobe) | **PA6** | GPIO output | **J1.9** (Table 2-3) | output, started low (no strobe at boot) |
| 11 | D4 | **PC4** | GPIO output | **J4.4** (Table 2-6) | output, started low |
| 12 | D5 | **PC5** | GPIO output | **J4.5** (Table 2-6) | output, started low |
| 13 | D6 | **PC6** | GPIO output | **J4.6** (Table 2-6) | output, started low |
| 14 | D7 | **PC7** | GPIO output | **J4.7** (Table 2-6) | output, started low |
| 5 | RW (read/write) | — | — | — | **tied to GND**: the LCD is only written, so it never drives a Tiva pin |

### 1.2 Added pin: manual lamp switch (lamp XOR, `architecture.md` decision 47)

The team replaced the brief's parallel lamp wiring by "wall switch XOR app": the wall switch becomes a low-voltage input and the lamp relay alone switches the lamp. The switch uses one more header pin with no on-board connection ([UG] Table 2-3: the "On-board" column is empty for PA7). It does not change the fixed pin map above.

| Part | Wire | MCU pin | Function used | Header position [UG] | Pin config |
|---|---|---|---|---|---|
| Manual lamp switch (any on/off wall or panel switch) | one wire (other wire to GND) | **PA7** | GPIO input | **J1.10** (Table 2-3) | input, internal pull-up, debounced 30 ms (`LAMPSW_cfg.h`) |

The switch carries only 3.3 V and a fraction of a milliamp (pull-up current); it must have **no mains wire connected** (`hardware_safety.md` item 5).

PC4–PC7 are the upper half of port C. PC0–PC3 (JTAG/SWD) stay untouched: they are in `GPIO_RESERVED_PINS_PORTC`, and every pin write uses the masked DATA address of its own pin. The pins are `#define`s in `LCD_cfg.h` only.

## 2. Power and ground pins on the headers

| Signal | Header position [UG] | Use in this project |
|---|---|---|
| GND | **J2.1** (Table 2-4), **J3.2** (Table 2-5) | Common ground: external 5 V supply GND → one of these pins. |
| 3.3 V | **J1.1** (Table 2-3) | Not used to power modules. (Reference only.) |
| 5.0 V (VBUS) | **J3.1** (Table 2-5) | **Never connected.** The external 5 V supply must not be tied to the LaunchPad's 5 V pin. |

The LaunchPad is powered from its USB cable in the **DEBUG** port with the POWER SELECT switch (SW3) on **DEBUG** ([UG] §2.2.1: "Select only one source at a time").

## 3. On-board pins (debug and status only)

| Pin | On-board function [UG] | Use |
|---|---|---|
| PF1 | RGB LED red (Table 2-2) | Test result: fast blink = failure |
| PF2 | RGB LED blue (Table 2-2) | Test running; app heartbeat (1 s toggle) |
| PF3 | RGB LED green (Table 2-2) | Test result: solid = all passed |
| PF4 | SW1 (Table 2-2) | Not used |
| PF0 | SW2 (Table 2-2), locked by default | Not used |
| PA0 / PA1 | U0RX / U0TX → ICDI virtual COM port (Table 2-8) | Test programs, 115200 8N1 |
| PC0–PC3 | JTAG/SWD to the ICDI (Table 2-7) | **Never used** (errata GPIO#01 for PC0). PC4–PC7 are free and drive the LCD data lines (Section 1.1). |
| PD4 / PD5 | USB0DM / USB0DP to the device USB connector (Table 2-1) | Not used |
| PD0↔PB6, PD1↔PB7 | joined by 0 Ω R9/R10 (Tables 2-4, 2-5) | **Never used** |

## 4. Voltage limits that matter

| Pin(s) | Limit | Source | Consequence |
|---|---|---|---|
| **PB0, PB1** | Not 5 V tolerant: input limited to **VDD + 0.3 V = 3.6 V** | [DS] §10.1 (all GPIOs are 5 V tolerant as inputs except PD4, PD5, PB0, PB1); Table 24-1 | The HC-05 TXD level must be ≤ 3.6 V at PB0. Measure the TXD idle level of the actual module before wiring (Stage 2). If it is above 3.3 V, add a divider (e.g. 1 kΩ series / 2 kΩ to GND). |
| PA2, PA3, PA4, PE3 | 5 V tolerant (max 5.5 V) | [DS] §10.1, Table 24-1 | Allows an open-drain relay drive if needed (`hardware_safety.md` §4). Still, never connect 5 V to a Tiva pin on purpose. |
| Logic-high input | VIH ≥ 0.65 × VDD ≈ 2.15 V | [DS] Table 24-6 | A 3.3 V HC-05 TXD is a valid high. |
| Output high | VOH ≥ 2.4 V at 2 mA drive | [DS] Table 24-6 | Relay module input: see `hardware_safety.md` §4. |
| LCD inputs (RS, E, D4–D7) | The LCD runs at 5 V; the Tiva drives them with 3.3 V levels | HD44780U data sheet (Hitachi), DC characteristics at VCC = 4.5–5.5 V: VIH1 ≥ 2.2 V | A 3.3 V high is a valid high for an HD44780U. Compatible controllers on some modules may need more: check with T-LCD-01. If the text does not appear, put a 74HCT245 (5 V supply, VIH 2.0 V) between the Tiva and the LCD, or use a 3.3 V LCD module; never move the pins. RW on GND keeps 5 V away from the Tiva. |
| Per-pin current | ≤ 25 mA absolute maximum | [DS] Table 24-1 | Relay module inputs draw a few mA (optocoupler LED). |

PB0/PB1 and USB: [UG] §2.1.2 says PB0/PB1 connect to the USB ID/VBUS signals only when R25 and R29 are fitted as 0 Ω (for USB OTG). On this board they are not used for USB, so PB0/PB1 are free for UART1. Check visually that R25/R29 are not fitted as 0 Ω links before wiring the HC-05.

## 5. Wiring

External 5 V supply (≥ 1 A) powers every module. Its GND goes to LaunchPad GND (J2.1 or J3.2).

| From | To | Note |
|---|---|---|
| 5 V supply + | relay module DC+ (VCC), HC-05 VCC, LM35 +Vs, LCD VDD (pin 2) and backlight A (pin 15) | Never to the LaunchPad. |
| 5 V supply − | relay module DC− (GND), HC-05 GND, LM35 GND, LCD VSS (pin 1), RW (pin 5) and backlight K (pin 16), LaunchPad GND (J2.1) | All grounds common. |
| LaunchPad J2.10 (PA2) | relay module IN1 (lamp channel) | |
| LaunchPad J2.9 (PA3) | relay module IN2 (plug channel) | |
| LaunchPad J2.8 (PA4) | door switch wire A | wire B → GND. |
| LaunchPad J1.10 (PA7) | manual lamp switch wire A | wire B → GND (J2.1 or J3.2). Low voltage only, no mains wire on this switch (decision 47). |
| LaunchPad J3.9 (PE3) | LM35 OUT through 280 Ω | Required filter (bench 2026-12-05, `problems_log.md`): 280 Ω in series at the LM35 OUT leg, 2.65 µF from the PE3 side of the resistor to GND (corner ≈ 214 Hz); 100 nF across the LM35 +Vs and GND legs. Without it the LM35 output was unstable (the LM35 must not drive a wire's capacitance directly; the series resistor isolates it). |
| LaunchPad J1.3 (PB0, U1Rx) | HC-05 TXD | ≤ 3.6 V (Section 4). |
| LaunchPad J1.4 (PB1, U1Tx) | HC-05 RXD | 3.3 V logic from the Tiva. |
| — | HC-05 STATE, EN | Not connected. |
| LaunchPad J1.8 (PA5) | LCD RS (pin 4) | 3.3 V logic (Section 4). |
| LaunchPad J1.9 (PA6) | LCD E (pin 6) | |
| LaunchPad J4.4, J4.5, J4.6, J4.7 (PC4–PC7) | LCD D4, D5, D6, D7 (pins 11–14) | LCD D0–D3 (pins 7–10) not connected (4-bit mode). |
| 10 kΩ potentiometer: ends to 5 V and GND, wiper | LCD V0 (pin 3) | Contrast: turn until the characters are clear and the empty cells are just invisible. |
| — | LCD backlight A (pin 15) | Through the module's own series resistor; if the module has none, add 220 Ω. |

Current budget on the 5 V supply (typical module data, to confirm on the real parts): two relay coils ~70–90 mA each, HC-05 up to ~40 mA while pairing, LM35 < 0.1 mA, LCD ~2 mA logic + ~20 mA backlight → about 275 mA, well inside 1 A.

Mains side (Stage 4 only, `hardware_safety.md`):
- **Lamp:** relay COM and NO in **series** with the live wire to the lamp, alone (decision 47: wall switch XOR app in software). The wall switch is not in the mains circuit any more; it is read on PA7. (The brief's original wiring, relay in parallel with the switch, is replaced.)
- **Plug:** relay COM and NO in **series** with the live wire to the socket (PLG-01). Relay OFF = no power at the socket.

## 6. Configuration constants that depend on wiring

| Constant | File | Default | Verified at |
|---|---|---|---|
| `RELAY_ACTIVE_LEVEL` | `RELAY_cfg.h` | low (active-low module) | **Verified** 2026-12-05, T-HAL-02: the module is active-low |
| `RELAY_DRIVE_OPEN_DRAIN` | `RELAY_cfg.h` | 0 (push-pull) | **Verified** 2026-12-05, T-HAL-02: both relays release cleanly at the 3.3 V high level |
| `DOORSW_CLOSED_LEVEL` | `DOORSW_cfg.h` | low (magnet near = closed contact) | **Verified** 2026-12-05, T-HAL-03 / T-APP-05: magnet near reads CLOSED |
| `LAMPSW_CLOSED_LEVEL` | `LAMPSW_cfg.h` | low (closed contact pulls PA7 to GND) | To be verified with AT-14; a reversed level still toggles the lamp on every flip |
| `BT_BAUD` | `UART_cfg.h` (`UART1_BAUD`) | 9600 | **Verified** 2026-12-05, T-HAL-08/09: HC-05 at its factory 9600 baud |
| `LCD_RS_PORT/PIN`, `LCD_E_PORT/PIN`, `LCD_D4…D7_PORT/PIN` | `LCD_cfg.h` | PA5, PA6, PC4–PC7 (Section 1.1) | To be verified with T-LCD-01 |

Measured HC-05 TXD idle level: about 3.28 V (T-HAL-10, limit 3.6 V), so PB0 is wired directly, without the divider.
