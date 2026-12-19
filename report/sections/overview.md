# 1. System Overview

This report documents the **Home Appliances Control** prototype built for **CSE322: Introduction to Embedded Systems (Fall 2026)**. The system allows an Android mobile application (`app/`) to control and monitor two 220 V mains appliances, a magnetic door switch, and an LM35 room temperature sensor over a Bluetooth serial link connected to a **TI EK-TM4C123GXL LaunchPad** (`TM4C123GH6PM`, silicon revision 7).

## 1.1 Implemented Features

| # | Feature | Implementation Summary |
|---|---|---|
| 1 | 220 V lamp + manual switch (XOR) | `LAMP:1` / `LAMP:0` switches `PA2` (`ACK:LAMP:x`). The manual wall switch keeps working: it is read at low voltage on `PA7` and every flip toggles the lamp (lamp = app XOR switch), reported to the app as `LAMP:x`. The relay alone switches the lamp, so the board reports the real lamp state. This replaces the brief's parallel wiring, which lets the switch keep the lamp on against the app (`architecture.md` decision 47). |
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

## 1.2 Layered Firmware Architecture & Resource Usage

The firmware is written in bare-metal Standard C (IAR EWARM 9.10, zero warnings as errors) in four strict layers:

- **Common:** `std_types.h`, `Bit_math.h`, `SYS_cfg.h`, `RINGBUF`
- **MCAL:** `CLK`, `GPIO`, `UART`, `ADC`, `SYSTICK`, `NVIC` (the only layer including `tm4c123gh6pm.h`)
- **HAL:** `RELAY`, `DOORSW`, `LAMPSW`, `LM35`, `LED`, `BT`, `LCD` (bonus)
- **SERVICE:** `SCHED`, `CMD`, `MAVG`, `FMT` (hardware-free pure C)
- **APP:** `APPLIANCE`, `DOOR`, `CLIMATE`, `PROTO`, and `main.c`

From `firmware/build/app/List/app.map`:

- **Flash (Code + Read-only data):** `5,528 B + 836 B = 6,364 B` (`6.21 KB` of `256 KB`, budget `< 16 KB`)
- **RAM (Read/write data):** `2,517 B` (`2.46 KB` of `32 KB`, including `2,048 B` stack and `336 B` UART rings, budget `< 2.6 KB`)

## 1.3 Verification & Stage 4 Acceptance Summary

Every firmware layer passed its bench test (`test_base`, `test_mcal`, `test_service`, `test_hal`, `test_app`), and all nine IAR configurations built with `0 errors` and `0 warnings`. On `2026-12-05`, after supervisor inspection of the 220 V mains wiring, the integrated `app` build and Android app passed all twelve Stage 4 acceptance steps (`AT-01` through `AT-12`) in `docs/test_plan.md`, including parallel lamp switching, zero-voltage plug isolation at OFF, debounced door event logging, `1 s` `TEMP:` updates, limit alarm alerts, Bluetooth reconnect resynchronisation, safe-start reset behaviour, and a continuous 10-minute stability run. The lamp XOR (decision 47) came after that run: its firmware builds with `0 errors` and `0 warnings` in all eleven configurations, and its bench steps (`AT-14`, `AT-15`) are run on the rewired lamp before the demo. The recorded prototype demonstration is included in the repository at `Demo_Video/project_demo.mp4`.
