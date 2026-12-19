# 5. Pin Map and Wiring

## 5.1 Fixed Pin Assignment

Every external module operates from the **external 5 V supply (`>= 1 A`)**. Its ground (`GND`) connects to LaunchPad `GND` (`J2.1` or `J3.2`) so all signals share one reference. The external 5 V rail **never** connects to LaunchPad `J3.1` (`VBUS`); the LaunchPad is powered strictly from its `DEBUG` USB port with `SW3` (`POWER SELECT`) set to `DEBUG`.

| Component | Module Pin | TM4C123 Pin | Header | Configuration & Verified Polarity |
|---|---|---|---|---|
| Lamp relay module | `IN1` | `PA2` | `J2.10` | Output, push-pull, active-low (`RELAY_ACTIVE_LEVEL = GPIO_LOW`), safe-start OFF |
| Plug relay module | `IN2` | `PA3` | `J2.9` | Output, push-pull, active-low (`RELAY_ACTIVE_LEVEL = GPIO_LOW`), safe-start OFF |
| Magnetic door switch | Wire A (Wire B to GND) | `PA4` | `J2.8` | Input with internal pull-up; magnet near = `GPIO_LOW` (`CLOSED`) |
| Manual lamp switch (lamp XOR) | Wire A (Wire B to GND) | `PA7` | `J1.10` | Input with internal pull-up, 30 ms debounce; 3.3 V only, no mains wire (team addition, outside the brief's pin map) |
| LM35 sensor | `OUT` (via `280 Ω` filter) | `PE3` (`AIN0`) | `J3.9` | Analog input (`AFSEL=1`, `DEN=0`, `AMSEL=1`), `ADC0` SS3 |
| Bluetooth module | `TXD` | `PB0` (`U1Rx`) | `J1.3` | Alternate function (`PCTL=1`), idle measured ~3.28 V (`<= 3.6 V` limit, direct wire) |
| Bluetooth module | `RXD` | `PB1` (`U1Tx`) | `J1.4` | Alternate function (`PCTL=1`), 3.3 V output from LaunchPad |
| On-board Blue LED | — | `PF2` | — | Output; toggled every 1 s in `PROTO_voidSecondTask()` as firmware heartbeat |

## 5.2 LM35 Output Conditioning Filter

During Stage 2 bench testing (`diag_lm35`), connecting the LM35 directly to `PE3` over jumper wires caused the sensor output to oscillate (`40–45 °C` readings and intermittent `0`-count dropouts) because the LM35 cannot drive capacitive wiring directly. Adding `280 Ω` in series at the LM35 `OUT` pin, `2.65 µF` from `PE3` to `GND` (corner frequency `≈ 214 Hz`), and `100 nF` across LM35 `+Vs`/`GND` stabilized readings to `22.8 °C` with a 4–7 count spread (`~0.5 °C`).

## 5.3 Mains (220 VAC) Wiring & Safety Rules

- **Lamp channel:** Relay 1 `COM` and `NO` contacts are wired in **series** with the **live** wire to the lamp, alone. The manual wall switch is taken out of the mains circuit and read at 3.3 V on `PA7`; the firmware combines it with the app command by XOR, so either side can always turn the lamp on or off. (The brief's wiring puts the relay in parallel with the switch; with it, the app cannot turn the lamp off while the switch is on.)
- **Plug channel:** Relay 2 `COM` and `NO` contacts are wired in **series** with the **live** wire feeding the wall socket (neutral is never switched). When the plug relay is OFF, the socket has `0 V`.
- **Safety:** All mains wiring was done with everything unplugged, inspected by the supervisor before Stage 4 power-up, mounted on a panel with covered terminal blocks and no exposed conductors, and never powered during Stages 1–3 layer tests.

![Hardware Wiring Diagram](../figures/wiring_diagram.svg)
