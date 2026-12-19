# Hardware safety and staged bring-up

Project: Home Appliances Control (CSE322, Fall 2026)
Author: Omar Ashraf
Status: final (Stage 4 acceptance complete, 2026-12-05). Every safety-relevant observation goes into `problems_log.md`.

References: [UG] TI SPMU296; [DS] TI SPMS376E; [ER] TI SPMZ849F (silicon errata, revisions 6 and 7). Pins and header positions: `pin_map.md`.

---

## 1. Mains (220 V) rules

1. All wiring is done with **everything unplugged**: mains plug out, 5 V supply off, USB out.
2. Before the first mains power-up, the mains side is checked by the supervisor or another experienced person. Nobody powers mains alone.
3. Mains parts are mounted on the panel or in an enclosure; terminals are covered; no exposed screws or bare conductors. Wires are hidden as the brief requires.
4. Relay module contacts are rated for the load (SRD-05VDC-SL-C type: 10 A 250 VAC). A lamp and a phone charger/small appliance stay far below that.
5. Mains wiring: lamp relay COM and NO in **series** with the **live** wire to the lamp, and nothing else in that path (lamp XOR, `architecture.md` decision 47: the brief's parallel wiring is replaced). The wall switch is **disconnected from the mains completely** and wired only to PA7 (J1.10) and GND at 3.3 V; a switch that was in the mains before is re-wired with its two mains wires removed and capped. Plug relay contacts in **series** with the **live** wire. Neutral is never switched. The supervisor checks the new lamp wiring before the first power-up.
6. Hands off the board and the relay module while mains is connected. Firmware is changed and flashed only with mains unplugged.
7. **No mains during any layer test** (MCAL, HAL, SERVICE, APP tests). Mains is connected only at Stage 4.

## 2. Low-voltage rules

1. The external 5 V supply (≥ 1 A) powers the relays, the LM35 and the HC-05. It **never** connects to the LaunchPad 5 V pin (J3.1); only its GND is joined to the LaunchPad GND (J2.1 or J3.2).
2. The LaunchPad runs from USB in the DEBUG port, POWER SELECT on DEBUG ([UG] §2.2.1).
3. Never feed 5 V into a Tiva pin. **PB0/PB1 are limited to 3.6 V** ([DS] §10.1, Table 24-1): measure the HC-05 TXD level before connecting it to PB0.
4. The LM35 output stays below 1.5 V in its range; PE3 is safe.
5. Keep relay and sensor wires short and the common ground solid (errata GPIO#10: very fast edges on a pin can cause high current).
6. If the board does not start after power-on, power-cycle it (errata SYSCTL#16, rare LDO start-up failure on a slow or bouncing supply ramp).
7. During a debug-port unlock (board recovery, `toolchain.md` §7) never remove power or press reset (errata MEM#05).

## 3. Staged bring-up

Each stage starts only when the previous one passed completely. Pass criteria refer to `test_plan.md`.

| Stage | Connected | Purpose | Pass criteria |
|---|---|---|---|
| 1 | LaunchPad + USB only | Toolchain, flash, clock, UART0 | `test_base` passes (done in Phase 0); `test_mcal` passes (T-MCAL-*) |
| 2 | + external 5 V supply, common GND, HC-05, LM35, door switch, bonus LCD | Low-voltage inputs, the Bluetooth link and the LCD | HC-05 TXD level measured ≤ 3.6 V before wiring PB0; door polarity confirmed; LM35 reads room temperature; phone/PC terminal pairs with the HC-05 (T-HAL-*); LCD text readable (T-LCD-*) |
| 3 | + relay module, contacts switching a **low-voltage load** (LED + resistor or 5 V buzzer from the 5 V supply), no mains | Relay polarity and drive, safe start | Section 4 checks pass; relays stay OFF through reset and power-up (T-HAL-01/02, T-APP-01) |
| 4 | + mains lamp and plug, after the supervisor's check | Full system | Acceptance test AT-* passes with the phone app |

## 4. Relay module checks (Stage 3)

Relay modules differ; most 2-channel 5 V modules are **active-low** (input LOW = relay energised), with an optocoupler LED between VCC (5 V) and IN.

1. Power the module from the 5 V supply, IN pins not connected: both relay LEDs off, no click.
2. Connect IN1 to GND by a wire: relay 1 clicks and its LED lights → the module is active-low. (If it energises with IN at 5 V instead, it is active-high.) Repeat for IN2. Set `RELAY_ACTIVE_LEVEL` accordingly.
3. Connect PA2/PA3 and run the HAL test. Check that the Tiva's 3.3 V high level **fully releases** the relay. With an active-low module whose optocoupler is fed from 5 V, a 3.3 V high can leave about 1.7 V across the optocoupler LED and resistor; the relay may stay on or chatter.
4. If the relay does not release at 3.3 V, fixes in order of preference:
   - a. Drive the pin **open-drain** (`RELAY_DRIVE_OPEN_DRAIN 1`): output low = ON, released = the module pulls IN up to its own 5 V. PA2/PA3 are 5 V tolerant ([DS] §10.1, Table 24-1 max 5.5 V); confirm the open-drain case in [DS] §10 before enabling it.
   - b. Module jumper (JD-VCC/VCC) set so that the optocoupler side runs from 3.3 V, if the module has that option.
   - c. An NPN transistor stage per channel.
   The pin assignment never changes.
5. Safe start (SYS-02): press RESET and power-cycle the board several times with the module connected: no relay may click or flash its LED. The firmware sets the OFF level while the pin is still undriven (digital enable off) and only then lets it drive (`GPIO_voidInitOutputPin`); between reset and init the pin is a high-impedance input, which leaves an active-low module released.
6. Record the result (polarity, drive mode, any fix) in `problems_log.md` and in `RELAY_cfg.h`.

## 5. Door switch and LM35 checks (Stage 2)

- Door switch: run the HAL test, move the magnet to the sensor and away. Magnet near must read CLOSED. If it reads the opposite, change `DOORSW_CLOSED_LEVEL` (one `#define`).
- LM35 (flat face toward you: +Vs, OUT, GND — confirm on the part's datasheet before wiring). At 25 °C the output is 250 mV. A reversed LM35 gets hot quickly: switch off at once if the part warms without being touched.
- LM35 output filter (required, `pin_map.md` §5): 280 Ω in series at the OUT leg, 2.65 µF from the PE3 side to GND, 100 nF across +Vs/GND at the sensor.
- Bonus LCD (`pin_map.md` §1.1, §5): wire it with the 5 V supply off. RW (pin 5) goes to GND before the first power-up, so the 5 V LCD can never drive a Tiva pin. VDD and the backlight come from the external 5 V supply, never from the LaunchPad 5 V pin. Check the pin 1 mark on the module: a reversed VDD/VSS damages the controller.

## 6. Observations to record for the report

Relay polarity and drive result, HC-05 TXD level, door polarity, any noise on the LM35 reading and the fix, any unexpected reset or relay click at power-up, and every mains check done before Stage 4.

Recorded results (Stages 2–4, `test_hal` and Stage 4 acceptance, 2026-12-05):

| Item | Result |
|---|---|
| Relay polarity | Active-low (`RELAY_ACTIVE_LEVEL GPIO_LOW`), T-HAL-02 |
| Relay drive | Push-pull; clean release at the 3.3 V high level, no open-drain or transistor needed, T-HAL-02 |
| Safe start | No click and no relay LED through 5 resets and 3 power-ups, T-HAL-01 (SYS-02); confirmed under mains load on reset in AT-11 |
| HC-05 TXD idle level | About 3.28 V (limit 3.6 V); PB0 wired directly, no divider, T-HAL-10 |
| LM35 | Unstable output without a filter (40–45 °C, dropouts to 0); stable with the §5 filter: 19–23 °C indoors, spread 4–15 counts (`problems_log.md` 2026-12-05) |
| Door polarity | Confirmed magnet near = CLOSED (`DOORSW_CLOSED_LEVEL GPIO_LOW`); 30 ms debounce verified in T-HAL-03/04, T-APP-05, and AT-05 (2026-12-05) |
| Mains checks | Stage 4 passed (`AT-01..AT-12`, 2026-12-05): parallel manual switch + lamp relay verified (`AT-03`), series live plug relay with no socket voltage at OFF verified (`AT-04`), safe-start OFF after reset (`AT-11`), 10-minute stability run (`AT-12`) |
