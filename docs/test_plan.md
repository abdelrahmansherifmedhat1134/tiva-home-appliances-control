# Test plan

Project: Home Appliances Control (CSE322, Fall 2026)
Author: Omar Khaled
Status: acceptance complete (2026-12-05). Each step's result column is filled in when the step is run on the board.

Every requirement of CLAUDE.md §6 is covered by at least one bench step (Section 7). Wiring: `pin_map.md`. Bring-up stages and safety: `hardware_safety.md`. **No mains during the layer tests (Sections 2–5).**

---

## 1. Test programs

| Program (IAR configuration) | Main file | Stage | Covers |
|---|---|---|---|
| `test_base` | `test_mains/test_base.c` | 1 | toolchain, clock, UART0, SysTick, LED, chip ID (passed in Phase 0) |
| `test_mcal` | `test_mains/test_mcal.c` | 1 (+ jumper wires) | CLK, GPIO, UART, ADC, SYSTICK, NVIC |
| `test_hal` | `test_mains/test_hal.c` | 2–3 | RELAY, DOORSW, LM35, LED, BT |
| `test_lcd` | `test_mains/test_lcd.c` | 2 | LCD (bonus) |
| `test_service` | `test_mains/test_service.c` | 1 | SCHED, CMD, MAVG, FMT, RINGBUF |
| `test_app` | `test_mains/test_app.c` | 3 | APPLIANCE, DOOR, CLIMATE, PROTO |
| `app` | `src/APP/main.c` | 4 | acceptance (Section 6) |

Common output rules: UART0 at 115200 8N1 (LaunchPad virtual COM port). One line per check, `[PASS] <module>: <what>` or `[FAIL] <module>: <what>`, then `SUMMARY: <p> passed, <f> failed`. LED: blinking blue while running, solid green when all passed, fast-blinking red on any failure. A manual check prints `[TODO] <instruction> -> expect <result>` then waits, with no time limit, until Enter is pressed in the terminal; from then it waits (by the scheduler tick, not a delay) for the event or a timeout of 60 s, which counts as a failure.

Tools: PC terminal on the virtual COM port; a Bluetooth serial terminal (phone app such as "Serial Bluetooth Terminal", or the PC paired with the HC-05); multimeter; a jumper wire; the door magnet; a warm finger or hair dryer on low for the LM35.

## 2. MCAL — `test_mcal` (Stage 1)

| Step | Action | Expected | Result |
|---|---|---|---|
| T-MCAL-01 | Flash, open the terminal, reset | Banner; `[PASS] CLK: MOSC selected` (RCC reads OSCSRC = MOSC, BYPASS = 1) | PASS (2026-11-24) |
| T-MCAL-02 | (automatic) count SysTick ticks over a UART-timed interval and print `tick=` every second for 10 s; compare with a phone stopwatch | `[PASS] SYSTICK: 1000 ticks per second`; 10 printed seconds = 10 s ± 0.1 s | PASS (2026-11-24) |
| T-MCAL-03 | (automatic) GPIO: drive PF1/PF2/PF3 one by one | Red, blue, green each lit 0.5 s; `[PASS] GPIO: output` | PASS (2026-11-24) |
| T-MCAL-04 | Jumper PA2 → PA4 (both 3.3 V logic). Test drives PA2 high/low, reads PA4 | `[PASS] GPIO: PA2 -> PA4 high`, `... low` | PASS (2026-11-24) |
| T-MCAL-05 | Remove the jumper. Test enables the PA4 pull-up and reads it; then asks to touch PA4 to GND | Open: reads 1; touched: reads 0 → `[PASS] GPIO: pull-up` | PASS (2026-11-24) |
| T-MCAL-06 | Type characters in the terminal | Echoed through the UART0 RX/TX rings; `[PASS] UART0: echo` after the test sees `ok\n` typed | PASS (2026-11-24) |
| T-MCAL-07 | Jumper PB1 → PB0 (UART1 loopback, 9600). Test sends a 100-byte pattern | Same 100 bytes received, `[PASS] UART1: loopback 100 bytes`; main loop never blocked (tick printing continues) | PASS (2026-11-24) |
| T-MCAL-08 | Jumper PE3 → GND, then PE3 → 3.3 V (J1.1) | ADC ≤ 10 counts, then ≥ 4085 counts; `[PASS] ADC: 0 V`, `[PASS] ADC: 3.3 V`. Proves sampling with MOSC system clock + PIOSC ADC clock (errata ADC#08) | PASS (2026-11-24) |
| T-MCAL-09 | (automatic) 1000 conversions in a row | No stuck or zero conversion; `[PASS] ADC: 1000 conversions` | PASS (2026-11-24) |
| T-MCAL-10 | (automatic) NVIC: UART1 interrupt enabled, global enable/disable | Loopback of T-MCAL-07 needs the interrupt; with global disable no byte arrives, after enable they do → `[PASS] NVIC` | PASS (2026-11-24) |
| T-MCAL-11 | Build both `test_mcal` and `app` | 0 errors, 0 warnings | PASS (2026-11-24) |

## 3. SERVICE — `test_service` (Stage 1, no external parts)

| Step | Check (automatic) | Expected | Result |
|---|---|---|---|
| T-SRV-01 | RINGBUF: fill to capacity, one more push fails, pop in order, wrap-around | `[PASS] RINGBUF: ...` (4 checks) | PASS (2026-12-05, 5/5) |
| T-SRV-02 | SCHED: feed tick values 0…3000 ms, count due events | 300 × 10 ms, 30 × 100 ms, 3 × 1 s; also correct across the `u32` wrap (start at 0xFFFFFC18, 1000 ms before the u32 wrap) | PASS (2026-12-05, 7/7) |
| T-SRV-03 | CMD valid lines: `LAMP:1`, `LAMP:0`, `PLUG:1`, `PLUG:0`, `LIMIT:30`, `LIMIT:-5`, `LIMIT:0`, `LIMIT:32767`, `LIMIT:-32768`, `STATUS?` | Correct type and value each | PASS (2026-12-05, 11/11) |
| T-SRV-04 | CMD `\r\n` ending, empty lines, `\r` alone | Same results as `\n`; empty lines give no command | PASS (2026-12-05, 5/5) |
| T-SRV-05 | CMD invalid: `lamp:1`, `LAMP:2`, `LAMP: 1`, `LAMP:10`, `LIMIT:`, `LIMIT:abc`, `LIMIT:+5`, `LIMIT:32768`, `LIMIT:1.5`, `STATUS`, `HELLO` | `CMD_INVALID` each | PASS (2026-12-05, 13/13) |
| T-SRV-06 | CMD overflow: 40 characters + `\n`, then `LAMP:1\n` | First line dropped, `LAMP:1` parsed (resync) | PASS (2026-12-05, 2/2) |
| T-SRV-07 | MAVG: 10 values, partial window, negative values | Averages equal precomputed values, truncated toward zero | PASS (2026-12-05, 6/6) |
| T-SRV-08 | FMT: 275 → `27.5`, 90 → `9.0`, 0 → `0.0`, −4 → `-0.4`, −123 → `-12.3`, 1500 → `150.0`; S16 text for −32768 and 32767 | Exact strings | PASS (2026-12-05, 15/15) |
| T-SRV-09 | Build `test_service` and `app` | 0 errors, 0 warnings | PASS (2026-12-05, built, 0 warnings) |

## 4. HAL — `test_hal` (Stages 2 and 3)

| Step | Action | Expected | Result |
|---|---|---|---|
| T-HAL-01 | Relay module powered from 5 V, IN1/IN2 on PA2/PA3, low-voltage load on contacts. Reset the board 5 times and power-cycle it 3 times | No click, no relay LED at any time before the test switches them (SYS-02) | PASS (2026-12-05) |
| T-HAL-02 | Test switches lamp relay ON 2 s, OFF; then plug relay | Each relay clicks, its LED lights and the load turns on only during ON; release is clean (no chatter) at 3.3 V high or after the fix of `hardware_safety.md` §4 | PASS (2026-12-05) |
| T-HAL-03 | Door: magnet away, then near, then away | `OPEN`, `CLOSED`, `OPEN` printed, one line per change (polarity per decision 5) | PASS (2026-12-05, confirmed in `test_hal` and `test_app`) |
| T-HAL-04 | Door: tap the switch wire on/off fast for 2 s (bounce) | Only the final stable state is reported; no burst of changes shorter than 30 ms | PASS (2026-12-05, confirmed in `test_hal` and `test_app`) |
| T-HAL-05 | LM35 at room temperature, compare with a room thermometer | Printed value within ±2 °C of the thermometer | PASS (2026-12-05) |
| T-HAL-06 | Warm the LM35 with a finger for 20 s | Value rises by several °C, falls again after release | PASS (2026-12-05) |
| T-HAL-07 | LED: test cycles red, green, blue | Each colour visible | PASS (2026-12-05) |
| T-HAL-08 | Pair a phone/PC Bluetooth terminal with the HC-05 (PIN usually 1234), connect | Terminal shows `BT test ready` sent by the board | PASS (2026-12-05) |
| T-HAL-09 | Type `hello` + newline in the Bluetooth terminal | UART0 terminal shows the received bytes `hello`; board answers `echo:hello` on Bluetooth | PASS (2026-12-05) |
| T-HAL-10 | HC-05 TXD idle level measured with a multimeter (before wiring PB0) | ≤ 3.6 V (record the value) | PASS (2026-12-05) |
| T-HAL-11 | Build `test_hal` and `app` | 0 errors, 0 warnings | PASS (2026-12-05) |

### 4.1 LCD (bonus) — `test_lcd` (Stage 2)

Parts: the LCD wired as `pin_map.md` §1.1 and §5 (5 V supply, common GND, RW on GND, contrast potentiometer). No relay or mains. The LCD is written only by `LCD_voidTask`, called every 10 ms from the test's scheduler loop.

| Step | Action | Expected | Result |
|---|---|---|---|
| T-LCD-01 | Power the 5 V supply, flash `test_lcd`, reset; turn the contrast potentiometer until the text is sharp | Within 0.5 s of reset row 1 shows `LCD test`, row 2 shows `t=0` counting up; characters are clear at 3.3 V logic levels (decision 44) | |
| T-LCD-02 | (automatic) start-up state machine | `LCD_u8IsReady()` is 0 right after `LCD_voidInit()` and 1 after at most 20 task calls (200 ms) → `[PASS] LCD: ready` | |
| T-LCD-03 | (automatic) argument checks | `LCD_u8WriteText` returns `LCD_INVALID` for row 2, column 16 and a null text, `LCD_OK` for row 1 column 15 → `[PASS] LCD: arguments` | |
| T-LCD-04 | Watch row 2 for 10 s | `t=` counter goes up by one each second; no flicker, no stray characters | |
| T-LCD-05 | Test writes `Temp: 27.5` + degree sign + `C` in row 1 | Degree sign visible after `27.5` (LCD ROM code `0xDF`, `DISPLAY_DEGREE_CHAR`) | |
| T-LCD-06 | Test writes a 20-character text in row 1 from column 10 | Only its first 6 characters appear, in columns 10–15; row 2 is unchanged (no wrap) | |
| T-LCD-07 | Press RESET 5 times, with the LCD powered all the time | Each time the start-up text is back within 0.5 s, no garbage or black boxes (decision 43) | |
| T-LCD-08 | Build `test_lcd` and `app` | 0 errors, 0 warnings | |

## 5. APP — `test_app` (Stage 3, low-voltage load, Bluetooth terminal)

`test_app` runs the real APP modules and scheduler; the replies are observed on the phone's Bluetooth terminal; UART0 shows the steps and the results and runs automatic checks of the alarm logic with fixed temperature values.

| Step | Action (Bluetooth terminal unless stated) | Expected on the Bluetooth terminal | Result |
|---|---|---|---|
| T-APP-01 | Reset with the relays connected | No relay click; first `TEMP:` about 1 s after reset; no `DOOR:` at start | PASS (2026-12-05) |
| T-APP-02 | `LAMP:1`, `LAMP:0`, `PLUG:1`, `PLUG:0` | `ACK:LAMP:1`, … each; relay and load follow | PASS (2026-12-05) |
| T-APP-03 | `STATUS?` with lamp on, plug off, door closed | `LAMP:1`, `PLUG:0`, `DOOR:CLOSED`, `TEMP:xx.x`, `ALARM:0` in this order | PASS (2026-12-05) |
| T-APP-04 | Watch for 30 s | `TEMP:` once per second (30 ± 1 lines), one decimal | PASS (2026-12-05) |
| T-APP-05 | Open and close the door 5 times (move the magnet away and near the magnetic door switch on PA4) | 10 `DOOR:` lines alternating, none missing | PASS (2026-12-05) |
| T-APP-06 | `LIMIT:<room − 2>` | `ACK:LIMIT:<n>` then `ALARM:1` immediately | PASS (2026-12-05) |
| T-APP-07 | `LIMIT:<room + 5>` | `ACK:LIMIT:<n>` then `ALARM:0` immediately | PASS (2026-12-05) |
| T-APP-08 | `LIMIT:<room + 1>`, warm the LM35 | `ALARM:1` right after the first `TEMP:` above the limit; `ALARM:0` after cooling to ≤ limit | PASS (2026-12-05) |
| T-APP-09 | Send `lamp:1`, `LAMP:2`, `LIMIT:abc`, a 40-character line, then `LAMP:1` | No reply to the four invalid lines; `ACK:LAMP:1` to the last | PASS (2026-12-05) |
| T-APP-10 | Send `LAMP:1` with `\r\n` ending (terminal setting CR+LF) | `ACK:LAMP:1` | PASS (2026-12-05) |
| T-APP-11 | (automatic) CLIMATE evaluation: limit 30, temps 29.9 / 30.0 / 30.1 / 30.0 | alarm 0 / 0 / 1 / 0, events only on change → `[PASS]` | PASS (2026-12-05) |
| T-APP-12 | Build `test_app` and `app` | 0 errors, 0 warnings | PASS (2026-12-05) |
| T-APP-13 | (LCD bonus) With the LCD connected, watch the LCD and the Bluetooth terminal for 10 s, then send `LIMIT:<room − 2>` and `LIMIT:<room + 5>` | LCD row 1 changes once every 3 s and shows the average of the last three `TEMP:` lines (within 0.1 °C); row 2 shows the new limit within 1 s, `HIGH` while `ALARM:1`, `OK` after `ALARM:0` | |

## 6. Acceptance — `app` with the phone app (Stage 4, mains connected after the supervisor's check)

These steps are also the demo-video script, in the order of the brief.

| Step | Action | Expected | Result |
|---|---|---|---|
| AT-01 | Power up board and modules, open the app, connect | App connects, sends `STATUS?`, shows lamp, plug, door, temperature, alarm state; both relays off | PASS (2026-12-05) |
| AT-02 | App lamp switch ON, then OFF | Lamp lights / goes off; app switch follows the `ACK:` | PASS (2026-12-05) |
| AT-03 | Relay OFF: use the manual switch on and off; then relay ON with the manual switch off | Manual switch lights the lamp with the relay off; relay lights it with the switch off (parallel wiring) | PASS (2026-12-05), with the parallel wiring; replaced by AT-14/15 since the lamp XOR (decision 47) |
| AT-04 | App plug switch ON, then OFF, with a lamp/charger in the plug; measure with a tester at OFF | Load runs only when ON; **no voltage at the socket when OFF** | PASS (2026-12-05) |
| AT-05 | Open and close the door | App door label follows within 0.1 s | PASS (2026-12-05) |
| AT-06 | Watch the temperature 10 s, then warm the LM35 | Value refreshes every second; rises when warmed | PASS (2026-12-05) |
| AT-07 | Set a limit below the room temperature in the app | App shows the alert at once; set a limit above: alert clears | PASS (2026-12-05) |
| AT-08 | Limit just above room temperature, warm the LM35 | Alert appears when the temperature passes the limit, clears after cooling | PASS (2026-12-05) |
| AT-09 | Open/close the door 3 times, open the log | 6 entries with the phone's date and time, in order | PASS (2026-12-05) |
| AT-10 | Turn Bluetooth off on the phone, change the door state, reconnect | App reconnects, `STATUS?` shows the current state; log kept | PASS (2026-12-05) |
| AT-11 | Reset the board with the lamp on | Lamp goes off and stays off until a new command; app sees `TEMP:` resume | PASS (2026-12-05) |
| AT-12 | Run for 10 minutes | No freeze; `TEMP:` every second throughout | PASS (2026-12-05) |
| AT-13 | (LCD bonus) Watch the LCD and the app for 10 s, then warm the LM35 | LCD shows the app's temperature averaged over 3 s, refreshed every 3 s; both rise together | |
| AT-14 | (Lamp XOR, decision 47; first at Stage 3 with the LED load, then with the lamp) Reset with the wall switch in either position; flip it; send `LAMP:0` from the app; flip it again; send `LAMP:1`; flip it once more | Lamp stays OFF after reset whatever the switch position; each flip toggles the lamp and the app's lamp switch follows within 1 s (`LAMP:x` line); `LAMP:0` turns it off even with the switch still in its "on" position; `LAMP:1` turns it on; `STATUS?` always reports the real lamp state | |
| AT-15 | (Lamp XOR) Flip the wall switch slowly and with a bounce (half-press) 10 times | Exactly one lamp toggle per real flip; a bounce shorter than 30 ms never toggles it | |

## 7. Traceability

| Requirement | Implemented in (modules) | Bench steps |
|---|---|---|
| SYS-01 board, pin map | all `_cfg.h`, `pin_map.md` | T-MCAL-04/07/08, T-HAL-01…10 |
| SYS-02 safe start | RELAY, APPLIANCE, `main.c` init order | T-HAL-01, T-APP-01, AT-11 |
| SYS-03 non-blocking | SYSTICK, SCHED, UART rings, all tasks | T-MCAL-07, T-SRV-02, T-APP-04, AT-12 |
| SYS-04 one clock define | `SYS_cfg.h`, CLK, UART, SYSTICK | T-MCAL-01/02/07 |
| LMP-01 lamp command | PROTO, CMD, APPLIANCE, RELAY | T-HAL-02, T-APP-02, AT-02 |
| LMP-02 manual switch keeps working (team change: switch XOR app, decision 47) | LAMPSW, APPLIANCE, PROTO, RELAY; switch on PA7 at low voltage | AT-14, AT-15 (AT-03 for the earlier parallel wiring) |
| PLG-01 plug command, no power when off | PROTO, CMD, APPLIANCE, RELAY; series wiring | T-HAL-02, T-APP-02, AT-04 |
| DOR-01 door from PA4 | DOORSW, GPIO | T-MCAL-05, T-HAL-03 |
| DOR-02 debounced, every change sent | DOORSW, DOOR, PROTO | T-HAL-04, T-APP-05, AT-05 |
| DOR-03 phone-time log | Android app | AT-09 |
| TMP-01 LM35 on PE3 | LM35, ADC, CLK (ADC clock) | T-MCAL-08/09, T-HAL-05/06 |
| TMP-02 `TEMP:` each second, averaged | CLIMATE, MAVG, FMT, PROTO, SCHED | T-SRV-07/08, T-APP-04, AT-06 |
| LIM-01 `LIMIT:` + ACK | CMD, PROTO, CLIMATE | T-SRV-03/05, T-APP-06/07 |
| LIM-02 `ALARM:` on change, at once on limit change | CLIMATE, PROTO | T-APP-06/07/08/11 |
| LIM-03 app alert | Android app | AT-07, AT-08 |
| COM-01 HC-05 on UART1 9600 | UART, BT | T-MCAL-07, T-HAL-08/09 |
| COM-02 lines, `\r\n`, empty, resync | CMD | T-SRV-04/06, T-APP-09/10 |
| COM-03 `STATUS?` | PROTO | T-APP-03, AT-01 |
| COM-04 `ACK:` | PROTO | T-APP-02/06/07 |
| APP-01 … APP-06 | Android app | AT-01 … AT-10 |
| LCD-01 LCD on PA5, PA6, PC4–PC7 (bonus) | LCD, GPIO; `pin_map.md` §1.1 | T-LCD-01 |
| LCD-02 temperature on the LCD (3 s average, every 3 s) | DISPLAY, CLIMATE, FMT, LCD | T-LCD-05, T-APP-13, AT-13 |
| LCD-03 limit and alarm on row 2 | DISPLAY, CLIMATE, FMT, LCD | T-APP-13 |
| LCD-04 non-blocking, protocol unchanged | LCD (one byte per 10 ms call), SCHED | T-LCD-02/04/06/07, AT-12 |
| DEL-02 demo video | — | Section 6 order is the video script |
