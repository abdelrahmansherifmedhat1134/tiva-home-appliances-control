# 1. System Overview

This report documents the **Home Appliances Control** prototype built for **CSE322: Introduction to Embedded Systems (Fall 2026)**. The system allows an Android mobile application (`app/`) to control and monitor two 220 V mains appliances, a magnetic door switch, and an LM35 room temperature sensor over a Bluetooth serial link connected to a **TI EK-TM4C123GXL LaunchPad** (`TM4C123GH6PM`, silicon revision 7). As a bonus, the room temperature, the limit and the alarm state are also shown on a 16×2 character LCD.

## 1.1 Implemented Features

Table 1 lists every implemented feature and how it works.

**Table 1.** Implemented features

| # | Feature | Implementation Summary |
|---|---|---|
| 1 | 220 V lamp + parallel manual switch | `LAMP:1` / `LAMP:0` switches `PA2` (`ACK:LAMP:x`). Relay `COM`/`NO` contacts sit in parallel with the manual wall switch so manual switching continues working; the board reports the commanded relay state. |
| 2 | 220 V power plug in series | `PLUG:1` / `PLUG:0` switches `PA3` (`ACK:PLUG:x`). Relay `COM`/`NO` contacts sit in series with the live wire so OFF leaves `0 V` at the socket. |
| 3 | Door state & phone log | `PA4` (internal pull-up, `DOORSW_CLOSED_LEVEL = GPIO_LOW`) is debounced over 3 × 10 ms samples (`30 ms`). Every `OPEN` ↔ `CLOSED` transition emits `DOOR:OPEN` / `DOOR:CLOSED` and is stamped with the phone clock in the Android app. |
| 4 | LM35 1 s averaged temperature | `PE3` (`AIN0`, 16× hardware oversampling) is sampled every `100 ms` into a 10-sample moving average (`MAVG`) and sent every `1 s` as `TEMP:<t>` (integer tenths math, truncated toward zero). |
| 5 | Temperature limit & alert | `LIMIT:<n>` sets an `s16` threshold (default `30 °C`), confirms with `ACK:LIMIT:<n>`, and emits `ALARM:1` (`temp > limit`) or `ALARM:0` (`temp <= limit`) on change and immediately when the limit changes. |
| 6 | Fixed LaunchPad pin map | All six interface pins (`PA2`, `PA3`, `PA4`, `PE3`, `PB0`, `PB1`) match the course specification; `PF2` provides a `1 s` blue heartbeat LED. |
| 7 | Safe start from reset | `NVIC_voidDisableGlobal()` runs first; `RELAY_voidInit()` runs immediately after `CLK_voidInit()` and configures `PA2`/`PA3` via `GPIO_voidInitOutputPin()` (DEN off, DIR output, OFF level written, DEN on) so relays never glitch at boot or reset. |
| 8 | Non-blocking timing | A `1 ms` `SysTick_Handler` drives a cooperative super-loop in `main.c` (`10 ms`, `100 ms`, `1 s` tasks); UART1 RX and TX use interrupt-driven ring buffers. |
| 9 | Single clock definition | `SYSCLK_HZ = 16000000` (16 MHz MOSC crystal `Y2`) drives SysTick, UART baud divisors, and timing; `ADC0` uses PIOSC (`ADC#08` workaround). |
| 10 | 9600 baud ASCII protocol | UART1 (`PB0`/`PB1`) handles `\n` and `\r\n` lines up to 31 characters with overflow resync, `STATUS?` 5-line snapshots, and `ACK:` replies. |
| 11 | Android app | Kotlin app (`com.cse322.homecontrol`) supporting both classic Bluetooth SPP (UUID `00001101-0000-1000-8000-00805F9B34FB` with RFCOMM channel 1 fallback) and BLE serial modules, issuing `STATUS?` on connect and maintaining a persisted door log. |
| 12 | LCD display (bonus) | 16×2 HD44780-compatible LCD on a 4-bit parallel bus (`PA5`, `PA6`, `PC4`–`PC7`). Row 1 shows the temperature averaged over 3 s, row 2 the limit and `HIGH` / `OK`. The driver sends at most one byte every 10 ms, so nothing waits for the display. Built as the separate configuration `app_lcd`; the Bluetooth protocol is unchanged. |

## 1.2 Layered Firmware Architecture & Resource Usage

The firmware is written in bare-metal Standard C (IAR EWARM 9.10, warnings treated as errors) in four strict layers above a small set of common files:

- **Common:** `std_types.h`, `Bit_math.h`, `SYS_cfg.h`, `RINGBUF`
- **MCAL:** `CLK`, `GPIO`, `UART`, `ADC`, `SYSTICK`, `NVIC` (the only layer including `tm4c123gh6pm.h`)
- **HAL:** `RELAY`, `DOORSW`, `LM35`, `LED`, `BT`, and `LCD` (bonus)
- **SERVICE:** `SCHED`, `CMD`, `MAVG`, `FMT` (hardware-free pure C)
- **APP:** `APPLIANCE`, `DOOR`, `CLIMATE`, `PROTO`, `DISPLAY` (bonus), and `main.c`

Table 2 gives the memory use of the two application builds, read from the IAR map files. The design budget for `app` was less than 16 KB of flash and less than 2.6 KB of RAM.

**Table 2.** Memory use of the application builds

| Build | Code (B) | Read-only data (B) | Flash total (B) | RAM (B) |
|---|---|---|---|---|
| `app` | 5,528 | 836 | 6,364 | 2,517 |
| `app_lcd` (with the bonus LCD) | 7,036 | 904 | 7,940 | 2,593 |
| Available on the TM4C123GH6PM | — | — | 262,144 | 32,768 |

The RAM figures include the 2,048 B stack and 336 B of UART ring buffers.

## 1.3 Verification & Stage 4 Acceptance Summary

Every firmware layer passed its bench test (`test_base`, `test_mcal`, `test_service`, `test_hal`, `test_app`), and all nine IAR configurations of that version built with `0 errors` and `0 warnings`. On `2026-12-05`, after supervisor inspection of the 220 V mains wiring, the integrated `app` build and Android app passed all twelve Stage 4 acceptance steps (`AT-01` through `AT-12`) in `docs/test_plan.md`, including parallel lamp switching, zero-voltage plug isolation at OFF, debounced door event logging, `1 s` `TEMP:` updates, limit alarm alerts, Bluetooth reconnect resynchronisation, safe-start reset behaviour, and a continuous 10-minute stability run. The recorded prototype demonstration is submitted with this report.

The bonus LCD was added after this acceptance run. It has its own test program (`test_lcd`) and its own bench steps (`T-LCD-01` through `T-LCD-09` in `docs/test_plan.md`).
