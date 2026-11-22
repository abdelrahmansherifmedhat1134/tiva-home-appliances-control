# Firmware architecture

Project: Home Appliances Control (CSE322, Fall 2026)
Author: Abdelrahman Sherif Medhat
Target: TM4C123GH6PM on the EK-TM4C123GXL LaunchPad (silicon revision 7), IAR EWARM 9.10
Status: design baseline. It becomes "final" when the integrated code matches it (Phase 3).

Related documents: `pin_map.md` (pins and wiring), `uart_protocol.md` (Bluetooth messages), `test_plan.md` (bench tests and traceability), `hardware_safety.md` (mains safety and bring-up), `toolchain.md` (build and flash).

References used in this document:
- [DS] TM4C123GH6PM Microcontroller Data Sheet, TI SPMS376E (2014).
- [UG] Tiva C Series TM4C123G LaunchPad Evaluation Board User's Guide, TI SPMU296 (April 2013).
- [ER] TM4C123x Microcontrollers Silicon Revisions 6 and 7, Silicon Errata, TI SPMZ849F.

---

## 1. Overview

The board connects a phone (over an HC-05 Bluetooth module) to two relays, a door switch and an LM35 temperature sensor. The firmware is bare-metal, register-level C in four layers. A 1 ms SysTick tick drives a cooperative super-loop; no code waits on hardware after initialisation.

```
            +-------------------------------------------------------------+
  APP       |  main.c   APPLIANCE   DOOR   CLIMATE   PROTO                |
            +-------------------------------------------------------------+
  SERVICE   |  SCHED    CMD    MAVG    FMT                                 |   (hardware-free)
            +-------------------------------------------------------------+
  HAL       |  RELAY    DOORSW    LM35    LED    BT                        |
            +-------------------------------------------------------------+
  MCAL      |  CLK   GPIO   UART   ADC   SYSTICK   NVIC                    |   (only layer with registers)
            +-------------------------------------------------------------+
  Common    |  std_types.h   Bit_math.h   SYS_cfg.h   RINGBUF              |   (used by every layer)
            +-------------------------------------------------------------+
```

---

## 2. Layer rules

1. A module calls only the layer directly below it. APP modules may also call SERVICE.
2. `main.c` is the one place that sees every layer: it calls the init function of every module, reads the tick (`SYSTICK_u32GetTick`) and passes it to the scheduler, and calls the APP tasks. It holds no other logic.
3. Only MCAL includes `tm4c123gh6pm.h`. APP code has no register, port or pin number. Pin numbers, polarities, periods and sizes are `#define`s in `<MOD>_cfg.h` files only.
4. SERVICE modules are pure C with no hardware access, so they can be tested on the board without any external part.
5. `Common/` holds what every layer includes: types, bit macros, the clock define (`SYS_cfg.h`) and the ring buffer `RINGBUF` (a dependency-free data structure, used by the UART driver).
6. No dynamic memory, no `printf`, no floating point, no function-pointer tables. Interrupt handlers only move bytes or count ticks.

---

## 3. Clock

`SYSCLK_HZ = 16 000 000` (one `#define` in `SYS_cfg.h`). Every baud divisor, the SysTick reload and the ADC timing are computed from it at compile time.

| Item | Choice | Reason |
|---|---|---|
| System clock | **MOSC, 16 MHz crystal Y2**, PLL bypassed | [UG] §2.2.3 "Clocking": the LaunchPad uses a 16.0 MHz crystal (Y2) for the main oscillator. [DS] Table 24-21: with the PLL bypassed and the ADC running, the system clock must be 16 MHz within 15.9952–16.0048 MHz (±0.03 %); the PIOSC is only ±1 % calibrated / ±3 % over temperature ([DS] §5.2.5.3) and errata ELEC#05 allows more. The crystal meets the limit; the PIOSC does not. |
| ADC clock | **PIOSC** (ADCCC.CS = PIOSC) | Errata ADC#08 workaround: the ADC does not sample when the same oscillator (PIOSC or MOSC) is both system clock and ADC clock. [DS] §13.3.2.6 "Module Clocking": to clock the ADC from the PIOSC, power up the PLL, select the PIOSC in ADCCC, then power the PLL down. |
| Reset clock | PIOSC (reset default) | Used only until `CLK_voidInit` switches to the MOSC. |

`CLK_voidInit` sequence (register details are written in the MCAL CLK driver, with [DS] §5.2.5 as reference): set RCC.XTAL = 0x15 (16.0 MHz, [DS] RCC register field table), enable the main oscillator (MOSCDIS = 0), wait for the MOSC to be valid (init only), select OSCSRC = MOSC with BYPASS = 1, then do the ADCCC sequence above when the ADC is initialised. With the MOSC as system clock and the PIOSC as ADC clock, the system clock (16 MHz) is not lower than the ADC clock, as [DS] §13.3.2.6 requires.

80 MHz (PLL) is not needed: the heaviest work is a few dozen bytes per 10 ms.

---

## 4. Modules

### 4.1 MCAL

| Module | Responsibility | Main API (draft) | Interrupt |
|---|---|---|---|
| `CLK` | System clock (Section 3), peripheral clock gating helper | `CLK_voidInit()` | — |
| `GPIO` | Port clock, direction, digital enable, pull-up, alternate function, analog mode, open-drain, read/write one pin | `GPIO_voidInitPort`, `GPIO_voidSetPinDirection`, `GPIO_voidSetPinValue`, `GPIO_u8GetPinValue`, `GPIO_voidSetPinPullUp`, `GPIO_voidSetPinAltFunc`, `GPIO_voidSetPinAnalog` | — |
| `UART` | UART0 (debug, 115200) and UART1 (HC-05, 9600), 8N1, FIFOs on; RX ring and TX ring per channel | `UART_voidInit(ch)`, `UART_u8ReceiveByte(ch, *byte)`, `UART_u8SendString(ch, str)` | `UART0_Handler`, `UART1_Handler`: RX → RX ring; TX FIFO refilled from TX ring |
| `ADC` | ADC0, sample sequencer 3, one channel (AIN0 = PE3), processor trigger, hardware averaging | `ADC_voidInit()`, `ADC_voidStartConversion()`, `ADC_u8GetResult(*u16)` | — (polled flag, non-blocking) |
| `SYSTICK` | 1 ms tick, reload `SYSCLK_HZ / 1000 - 1`, core clock | `SYSTICK_voidInit()`, `SYSTICK_u32GetTick()` | `SysTick_Handler`: increments the tick |
| `NVIC` | Enable a peripheral IRQ, global interrupt enable/disable (`intrinsics.h`, the only compiler intrinsics in the project) | `NVIC_voidEnableIrq(n)`, `NVIC_voidEnableGlobal()`, `NVIC_voidDisableGlobal()` | — |

Interrupt model: each handler is named exactly as in `startup/startup_ewarm.c`. No module needs a callback: the UART handler only moves bytes between the hardware FIFO and the ring buffers, the SysTick handler only counts. (CLAUDE.md §4 allows the callback pattern; it is not used because nothing above MCAL has work to do inside an interrupt.)

Baud divisor (compile time, [DS] UART "Baud-Rate Generation"): `BRD × 64 = (SYSCLK_HZ × 4 + baud / 2) / baud`; IBRD = BRD64 / 64, FBRD = BRD64 % 64. At 16 MHz: 9600 → IBRD 104, FBRD 11 (error 0.01 %); 115200 → IBRD 8, FBRD 44 (error 0.08 %).

ADC: one conversion with 16× hardware averaging (ADCSAC) takes about 16 µs. The 100 ms task reads the previous result (if ready) and then starts the next conversion, so a sequencer is never retriggered before it finished (errata ADC#01). Only SS3 is used (ADC#07). ADC0 is reset with `SRADC` after its clock is enabled and before it is configured (ADC#14). PE3 is in analog mode (AMSEL set, DEN clear); ADC#13 has no effect with the LM35's low output impedance.

### 4.2 HAL

| Module | Hides | Main API (draft) |
|---|---|---|
| `RELAY` | PA2 (lamp), PA3 (plug), active level (`RELAY_ACTIVE_LEVEL`), drive mode | `RELAY_voidInit()`, `RELAY_voidSet(id, RELAY_ON/OFF)` |
| `DOORSW` | PA4, internal pull-up, closed level (`DOORSW_CLOSED_LEVEL`), debounce (`DOORSW_STABLE_COUNT`) | `DOORSW_voidInit()`, `DOORSW_voidUpdate()` (every 10 ms), `DOORSW_u8GetState()` → `DOORSW_UNKNOWN/OPEN/CLOSED` |
| `LM35` | ADC channel, mV per count, conversion to tenths of °C | `LM35_voidInit()`, `LM35_voidStartSample()`, `LM35_u8GetTempX10(*s16)`, `LM35_s16ReadBlocking()` (init only) |
| `LED` | PF1/PF2/PF3 | `LED_voidInit()`, `LED_voidSet(color)`, `LED_voidToggle(color)` |
| `BT` | UART1, 9600 baud, newline | `BT_voidInit()`, `BT_u8ReadByte(*byte)`, `BT_u8SendLine(str)` (adds `\n`; queues the whole line or nothing) |

Safe start (SYS-02): `RELAY_voidInit` writes the OFF level to the data register **before** setting the pin as output, so the pin goes from input (high impedance, relay de-energised) straight to OFF. [DS] §10.5, GPIODATA: written values reach the pin only when the pin is configured as output, so the value is in place when the direction changes. `RELAY_voidInit` is the first module init after the clock.

LM35 conversion: `temp_x10 = adc × 3300 / 4096` (3.3 V reference, 12 bits, 10 mV/°C → 1 mV = 0.1 °C). The product fits in `u32` (max 4095 × 3300 = 13 513 500). Integer division truncates toward zero (decision 9). Resolution 0.08 °C per count.

Door debounce (in `DOORSW`): the raw pin is sampled every 10 ms; the stable state changes only after `DOORSW_STABLE_COUNT` (3) equal samples that differ from it, i.e. a change is accepted 30 ms after the contact settles.

### 4.3 SERVICE

| Module | Responsibility | Main API (draft) |
|---|---|---|
| `SCHED` | Periodic task timing from the tick value given by `main` | `SCHED_voidInit(now)`, `SCHED_u8IsDue(task, now)` |
| `CMD` | Assemble received bytes into lines; parse a line into a command | `CMD_voidInit()`, `CMD_u8PutChar(ch)` → `CMD_LINE_READY` when a line is complete, `CMD_voidParse(*cmd)` |
| `MAVG` | Moving average of the last N `s16` values | `MAVG_voidInit(*avg)`, `MAVG_voidAdd(*avg, value)`, `MAVG_s16Get(*avg)` |
| `FMT` | Numbers to text, no `printf` | `FMT_u8S16ToText(value, *buf)`, `FMT_u8TempX10ToText(value, *buf)` ("27.5", "-0.3", "0.0") |

`SCHED`: for each task, `if ((now - last) >= period) { last += period; return 1; }`. Unsigned subtraction handles the 32-bit tick wrap (49.7 days). `last += period` keeps the 1 s report on a steady grid.

`CMD` output: a structure `{ type, value, text }`: `type` ∈ `CMD_LAMP, CMD_PLUG, CMD_LIMIT, CMD_STATUS, CMD_INVALID`, `value` the number, `text` the received line (for the `ACK:` echo). Grammar and limits: `uart_protocol.md` §4.

### 4.4 APP

| Module | Owns | Calls |
|---|---|---|
| `APPLIANCE` | lamp and plug relay states | `RELAY` |
| `DOOR` | last reported door state, door-change event | `DOORSW` |
| `CLIMATE` | temperature average, limit, alarm state, alarm-change event | `LM35`, `MAVG` |
| `PROTO` | Bluetooth link: line input, command dispatch, all messages to the phone | `BT`, `CMD`, `FMT`, `APPLIANCE`, `DOOR`, `CLIMATE` |
| `main.c` | init order, super-loop | every module's init and task functions, `SYSTICK_u32GetTick`, `SCHED`, `NVIC` |

Only `PROTO` sends on the link; the other APP modules report through get-functions and events that `PROTO` reads (`DOOR_u8GetEvent(*state)`, `CLIMATE_u8GetAlarmEvent(*alarm)`: return 1 once per change).

---

## 5. Timing model

`SysTick_Handler` runs every 1 ms and increments `volatile u32` tick (an aligned 32-bit read is atomic on Cortex-M4, so `main` reads it without a critical section).

| Period | Task (called from `main.c` in this order) | Work |
|---|---|---|
| every loop | — | nothing else; the loop only checks the scheduler |
| 10 ms | `DOOR_voidTask()` | `DOORSW_voidUpdate()`, then compare with the last reported state |
| 10 ms | `PROTO_voidTask()` | read all received bytes, handle each complete line, then send pending `DOOR:` and `ALARM:` events |
| 100 ms | `CLIMATE_voidSampleTask()` | take the last LM35 result into the average, start the next conversion |
| 1 s | `CLIMATE_voidSecondTask()` | compute the average, evaluate the alarm |
| 1 s | `PROTO_voidSecondTask()` | send `TEMP:xx.x`; toggle the blue LED (heartbeat) |

Periods are named constants in `SCHED_cfg.h` (`SCHED_PERIOD_10MS_MS`, …), sample count and period in `CLIMATE_cfg.h`.

Load: at 9600 baud at most ~10 bytes arrive per 10 ms; the RX ring (64 bytes) holds 64 ms of input, so a late 10 ms task loses nothing. The longest task (a `STATUS?` reply, ~50 characters copied into the TX ring) takes well under 100 µs at 16 MHz.

Shared data between interrupt and loop:
- Tick: `volatile u32`, written only by the handler.
- Ring buffers: single producer, single consumer. Each side writes only its own index (`volatile u8`), and writes the data byte before moving its index, so no critical section is needed.
- The UART driver re-enables its TX interrupt after queuing bytes; this read-modify-write of `UARTIM` is done with interrupts disabled for a few instructions (inside MCAL only).

---

## 6. State machines

### 6.1 `main.c` — start-up and super-loop

```
RESET
  -> CLK_voidInit            (MOSC 16 MHz, Section 3)
  -> RELAY_voidInit          (both relays OFF before pins become outputs, SYS-02)
  -> LED, DOORSW, LM35 (ADC), BT (UART1) init
  -> APPLIANCE, DOOR, CLIMATE (seeded with one blocking LM35 reading), PROTO init
  -> SYSTICK_voidInit, SCHED_voidInit(0), NVIC enable UART1 IRQ, global enable
  -> LOOP forever:
        now = SYSTICK_u32GetTick()
        if SCHED_u8IsDue(10 ms)  : DOOR_voidTask(); PROTO_voidTask()
        if SCHED_u8IsDue(100 ms) : CLIMATE_voidSampleTask()
        if SCHED_u8IsDue(1 s)    : CLIMATE_voidSecondTask(); PROTO_voidSecondTask()
```

### 6.2 `APPLIANCE` — one machine per relay (lamp, plug)

| State | Event | Action | Next |
|---|---|---|---|
| (reset) | init | `RELAY_voidSet(id, OFF)` | OFF |
| OFF | set ON | `RELAY_voidSet(id, ON)` | ON |
| ON | set OFF | `RELAY_voidSet(id, OFF)` | OFF |
| OFF / ON | set to the same state | write the relay again (harmless) | unchanged |

The state is the **relay** state (LMP-02: the manual switch can light the lamp while the relay is OFF).

### 6.3 `DOORSW` (HAL) — debounce

| State | Condition each 10 ms | Next |
|---|---|---|
| UNKNOWN (reset) | `DOORSW_STABLE_COUNT` equal raw samples | OPEN or CLOSED |
| OPEN / CLOSED | raw = stable | unchanged, counter = 0 |
| OPEN / CLOSED | raw ≠ stable, counter < 3 | unchanged, counter + 1 |
| OPEN / CLOSED | raw ≠ stable, counter reaches 3 | the other state, counter = 0 |

### 6.4 `DOOR` (APP) — change reporting

| State | Event (debounced state from `DOORSW`) | Action | Next |
|---|---|---|---|
| INIT | UNKNOWN | — | INIT |
| INIT | OPEN / CLOSED | store it; **no event** (start-up is not a change) | OPEN / CLOSED |
| CLOSED | OPEN | raise event | OPEN |
| OPEN | CLOSED | raise event | CLOSED |

Every change raises one event; `PROTO` sends `DOOR:OPEN` / `DOOR:CLOSED` within 10 ms (DOR-02). If two changes happen before `PROTO` reads the event, both messages are sent in order (the event is a small queue of 4 entries, `DOOR_EVENT_QUEUE_SIZE`), so the phone's log misses no opening or closing.

### 6.5 `CLIMATE` — average and alarm

Average: every 100 ms one sample enters a window of `CLIMATE_AVG_SAMPLES` (10); every second the average (tenths of °C, truncated) becomes the reported temperature. At init the window is seeded with one blocking reading, so the first `TEMP:` is valid.

Alarm (LIM-02), compared in tenths: `above = (temp_x10 > limit × 10)`.

| State | Event | Action | Next |
|---|---|---|---|
| (reset) | init, limit = 30 | — | ALARM_OFF |
| ALARM_OFF | evaluation with `above` | raise event (1) | ALARM_ON |
| ALARM_ON | evaluation with not `above` (temp ≤ limit) | raise event (0) | ALARM_OFF |
| any | evaluation, no change | — | unchanged |

Evaluation runs every second (after the new average) and **at once** when the limit changes (`CLIMATE_voidSetLimit`), using the last average. No hysteresis (the brief defines the threshold exactly); the 1 s averaging keeps the alarm from chattering faster than once per second.

### 6.6 `CMD` (SERVICE) — line assembly

| State | Byte | Action | Next |
|---|---|---|---|
| COLLECT | `\r` | ignore | COLLECT |
| COLLECT | `\n`, buffer empty | ignore (empty line) | COLLECT |
| COLLECT | `\n`, buffer not empty | terminate the line, report `CMD_LINE_READY` | COLLECT (buffer cleared after parsing) |
| COLLECT | other, buffer not full | append | COLLECT |
| COLLECT | other, buffer full | clear buffer | DISCARD |
| DISCARD | `\n` | — (the overlong line is dropped) | COLLECT |
| DISCARD | other | ignore | DISCARD |

### 6.7 `PROTO` — dispatch (each 10 ms)

```
while BT has a byte:
    if CMD_u8PutChar(byte) == CMD_LINE_READY:
        CMD_voidParse(&cmd)
        LAMP   -> APPLIANCE_voidSetLamp(value);  send "ACK:" + line
        PLUG   -> APPLIANCE_voidSetPlug(value);  send "ACK:" + line
        LIMIT  -> send "ACK:" + line;  CLIMATE_voidSetLimit(value)   (re-evaluates, may raise an alarm event)
        STATUS -> send LAMP:x, PLUG:x, DOOR:..., TEMP:xx.x, ALARM:x
        INVALID-> nothing
while DOOR_u8GetEvent(&state):        send DOOR:OPEN | DOOR:CLOSED
if CLIMATE_u8GetAlarmEvent(&alarm):   send ALARM:x
```

Every second: send `TEMP:xx.x`. Because the alarm is evaluated in the 1 s task and sent by the next 10 ms task, a `TEMP:` line always comes before the `ALARM:` it caused.

---

## 7. Data ownership

| Data | Owner | Type | Writers | Readers |
|---|---|---|---|---|
| tick | SYSTICK | `volatile u32` | `SysTick_Handler` | `main` |
| UART RX/TX rings | UART | `RINGBUF` per channel | handler / loop (one side each) | loop / handler |
| lamp, plug state | APPLIANCE | `u8` | PROTO (via setters) | PROTO |
| debounced door state | DOORSW | `u8` | `DOORSW_voidUpdate` | DOOR |
| door event queue | DOOR | `u8[4]` | DOOR | PROTO |
| temperature window, average | CLIMATE | `MAVG`, `s16` | CLIMATE | PROTO |
| limit | CLIMATE | `s16`, default 30 | PROTO (via setter) | CLIMATE, PROTO |
| alarm state, event | CLIMATE | `u8` | CLIMATE | PROTO |
| line buffer | CMD | `char[32]` | CMD | PROTO |

---

## 8. Memory budget (estimate; replaced by the map-file figures after the Phase 3 build)

| Item | RAM (bytes) |
|---|---|
| UART1 rings: RX 64, TX 128 | 192 |
| UART0 rings: RX 16, TX 128 (test programs; small in `app`) | 144 |
| CMD line buffer | 32 |
| MAVG window (10 × `s16`) + state | ~30 |
| Other module state | < 64 |
| Stack (linker file) | 2048 |
| **Total** | **< 2.6 KB of 32 KB** |

Flash: estimated < 8 KB of 256 KB. Text constants are `const` (flash).

---

## 9. Design decisions

Items 1–12 are the open decisions of CLAUDE.md §11; 13–20 are decisions this design adds. "Recommendation" is the value the firmware uses unless the team decides otherwise.

| # | Decision | Recommendation | Notes |
|---|---|---|---|
| 1 | `STATUS?` reply | Five lines, existing formats, order `LAMP`, `PLUG`, `DOOR`, `TEMP`, `ALARM`; no `ACK:` | The app reuses its normal line parser. |
| 2 | Limit before the app sets one | 30 °C | `/* ASSUMPTION */` in `CLIMATE_cfg.h`. The app sends its limit after connecting. |
| 3 | Unknown or malformed command | Ignored silently | No new message types on the link. |
| 4 | Line terminator sent | `\n`; `\n` and `\r\n` accepted | |
| 5 | Door polarity | Magnet near = contact closed = PA4 low = CLOSED | `DOORSW_CLOSED_LEVEL` in `DOORSW_cfg.h`; verified at Stage 2. |
| 6 | Relay polarity | Active-low until tested | `RELAY_ACTIVE_LEVEL` in `RELAY_cfg.h`; verified at Stage 3 (`hardware_safety.md`). |
| 7 | System clock | **16 MHz MOSC crystal (Y2) as system clock, PIOSC as ADC clock**, PLL off | Section 3. Needed for the ADC (errata ADC#08, [DS] Table 24-21) and gives crystal-accurate baud and tick (ELEC#05). `SYSCLK_HZ` stays 16 MHz, so `test_base` and all divisors are unchanged. |
| 8 | Limit range | Any integer that fits `s16` (−32768 … 32767); non-numeric text rejected | |
| 9 | TEMP rounding | Truncate toward zero, one decimal | |
| 10 | Toolchain | IAR EWARM 9.10 only | Decided in Phase 0. |
| 11 | App tool | Team choice; MIT App Inventor is the fastest for classic SPP | HC-05 is classic Bluetooth, not BLE. |
| 12 | App alert | On-screen alert, optional sound/vibration | App side only. |
| 13 | `RINGBUF` location | `lib/Common/RINGBUF` instead of SERVICE | The UART driver (MCAL) needs it and may not call SERVICE; it has no dependencies. |
| 14 | ACK text | `ACK:` + the received line exactly as received (without `\r`) | "Repeats the command received" (brief). Only valid commands are acknowledged. |
| 15 | Door message at start-up | None; the app gets the door state from `STATUS?` | The brief asks for a message on every change; start-up is not a change. |
| 16 | `ALARM:` at start-up | Sent only if the first evaluation is above the limit (a change from the OFF start state) | Consistent with "sent on change". |
| 17 | Alarm hysteresis | None | Exactly as the brief: above → 1, ≤ limit → 0. |
| 18 | TX buffer full | A line that does not fit in the TX ring is dropped whole (never cut) | Only possible if the phone floods `STATUS?`. |
| 19 | Callbacks from MCAL | Not used | No module above MCAL needs to run inside an interrupt. |
| 20 | Relay drive mode | Push-pull output; open-drain (PA2/PA3 are 5 V tolerant) if a module does not release at 3.3 V | `RELAY_DRIVE_OPEN_DRAIN` in `RELAY_cfg.h`; decided at Stage 3. |
