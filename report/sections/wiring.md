# 5. Pin Map and Wiring

## 5.1 Fixed Pin Assignment

Every external module operates from the **external 5 V supply (`>= 1 A`)**. Its ground (`GND`) connects to LaunchPad `GND` (`J2.1` or `J3.2`) so all signals share one reference. The external 5 V rail **never** connects to LaunchPad `J3.1` (`VBUS`); the LaunchPad is powered strictly from its `DEBUG` USB port with `SW3` (`POWER SELECT`) set to `DEBUG`. Table 9 gives the pins fixed by the course and Figure 6 the complete wiring.

**Table 9.** Fixed pin assignment

| Component | Module Pin | TM4C123 Pin | Header | Configuration & Verified Polarity |
|---|---|---|---|---|
| Lamp relay module | `IN1` | `PA2` | `J2.10` | Output, push-pull, active-low (`RELAY_ACTIVE_LEVEL = GPIO_LOW`), safe-start OFF |
| Plug relay module | `IN2` | `PA3` | `J2.9` | Output, push-pull, active-low (`RELAY_ACTIVE_LEVEL = GPIO_LOW`), safe-start OFF |
| Magnetic door switch | Wire A (Wire B to GND) | `PA4` | `J2.8` | Input with internal pull-up; magnet near = `GPIO_LOW` (`CLOSED`) |
| LM35 sensor | `OUT` (via `280 Ω` filter) | `PE3` (`AIN0`) | `J3.9` | Analog input (`AFSEL=1`, `DEN=0`, `AMSEL=1`), `ADC0` SS3 |
| Bluetooth module | `TXD` | `PB0` (`U1Rx`) | `J1.3` | Alternate function (`PCTL=1`), idle measured ~3.28 V (`<= 3.6 V` limit, direct wire) |
| Bluetooth module | `RXD` | `PB1` (`U1Tx`) | `J1.4` | Alternate function (`PCTL=1`), 3.3 V output from LaunchPad |
| On-board Blue LED | — | `PF2` | — | Output; toggled every 1 s in `PROTO_voidSecondTask()` as firmware heartbeat |

![Hardware Wiring Diagram](../figures/wiring_diagram.svg)

**Figure 6.** Hardware wiring diagram

## 5.2 LM35 Output Conditioning Filter

During Stage 2 bench testing (`diag_lm35`), connecting the LM35 directly to `PE3` over jumper wires caused the sensor output to oscillate (`40–45 °C` readings and intermittent `0`-count dropouts) because the LM35 cannot drive capacitive wiring directly. Adding `280 Ω` in series at the LM35 `OUT` pin, `2.65 µF` from `PE3` to `GND` (corner frequency `≈ 214 Hz`), and `100 nF` across LM35 `+Vs`/`GND` stabilized readings to `22.8 °C` with a 4–7 count spread (`~0.5 °C`).

## 5.3 Mains (220 VAC) Wiring & Safety Rules

- **Lamp channel:** Relay 1 `COM` and `NO` contacts are wired in **parallel** with the manual wall switch. Either the manual switch or the app relay closes the live path to the lamp.
- **Plug channel:** Relay 2 `COM` and `NO` contacts are wired in **series** with the **live** wire feeding the wall socket (neutral is never switched). When the plug relay is OFF, the socket has `0 V`.
- **Safety:** All mains wiring was done with everything unplugged, inspected by the supervisor before Stage 4 power-up, mounted on a panel with covered terminal blocks and no exposed conductors, and never powered during Stages 1–3 layer tests.

## 5.4 Bonus LCD Wiring

The LCD uses six free LaunchPad pins, listed in Table 10, so the fixed pin map is unchanged. It runs from the external 5 V supply, with a 10 kΩ potentiometer on `V0` for the contrast. `RW` is tied to `GND`: the display is only written, so it never drives a 5 V level into the microcontroller.

**Table 10.** Pins of the bonus LCD

| LCD signal | LCD pin | TM4C123 Pin | Header |
|---|---|---|---|
| `RS` | 4 | `PA5` | `J1.8` |
| `E` | 6 | `PA6` | `J1.9` |
| `D4` | 11 | `PC4` | `J4.4` |
| `D5` | 12 | `PC5` | `J4.5` |
| `D6` | 13 | `PC6` | `J4.6` |
| `D7` | 14 | `PC7` | `J4.7` |
| `RW` | 5 | — (tied to `GND`) | — |
