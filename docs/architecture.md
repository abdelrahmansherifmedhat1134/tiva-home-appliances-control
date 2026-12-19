# Firmware architecture

Project: Home Appliances Control (CSE322, Fall 2026)
Author: Abdelrahman Sherif Medhat
Target: TM4C123GH6PM on the EK-TM4C123GXL LaunchPad (silicon revision 7), IAR EWARM 9.10
Status: final for the required system (matches integrated Phase 3 code). The LCD bonus (HAL `LCD`, APP `DISPLAY`; Sections 4.2, 4.4, 6.8, decisions 40–45) is the design the LCD work builds to.

Related documents: `pin_map.md` (pins and wiring), `uart_protocol.md` (Bluetooth messages), `test_plan.md` (bench tests and traceability), `hardware_safety.md` (mains safety and bring-up), `toolchain.md` (build and flash).

References used in this document:
- [DS] TM4C123GH6PM Microcontroller Data Sheet, TI SPMS376E (2014).
- [UG] Tiva C Series TM4C123G LaunchPad Evaluation Board User's Guide, TI SPMU296 (April 2013).
- [ER] TM4C123x Microcontrollers Silicon Revisions 6 and 7, Silicon Errata, TI SPMZ849F.

---

## 1. Overview

The board connects a phone (over an HC-05 Bluetooth module) to two relays, a door switch and an LM35 temperature sensor, and shows the temperature on a 16×2 character LCD (bonus). The firmware is bare-metal, register-level C in four layers. A 1 ms SysTick tick drives a cooperative super-loop; no code waits on hardware after initialisation.

```
            +-------------------------------------------------------------+
  APP       |  main.c   APPLIANCE   DOOR   CLIMATE   PROTO   DISPLAY      |
            +-------------------------------------------------------------+
  SERVICE   |  SCHED    CMD    MAVG    FMT                                 |   (hardware-free)
            +-------------------------------------------------------------+
  HAL       |  RELAY    DOORSW    LAMPSW    LM35    LED    BT    LCD       |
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
| ADC clock | **PIOSC** (ADCCC.CS = PIOSC) | Errata ADC#08 workaround: the ADC does not sample when the same oscillator (PIOSC or MOSC) is both system clock and ADC clock. [DS] §13.3.2.6 "Module Clocking": to clock the ADC from the PIOSC, power up the PLL, select the PIOSC in ADCCC, then power the PLL down. The PLL stays powered (bypassed) because the ADC does not convert without it (decision 24). |
| Reset clock | PIOSC (reset default) | Used only until `CLK_voidInit` switches to the MOSC. |

`CLK_voidInit` sequence ([DS] §5.2.5, RCC/RIS/MOSCCTL registers; details in the header of `lib/MCAL/CLK/CLK.c`):
1. RCC: XTAL = 0x15 (16.0 MHz), MOSCDIS = 0 (MOSC on), OSCSRC still PIOSC, BYPASS = 1, PWRDN = 1 (PLL off until the ADC is initialised), USESYSDIV = 0.
2. Wait (init only, bounded by `CLK_MOSC_WAIT_LOOPS`) for RIS.MOSCPUPRIS, the MOSC start-up timer.
3. MOSCCTL: CVAL = 1 (MOSC monitor on), MOSCIM = 1 (a failure falls back to the PIOSC and sets RIS.MOFRIS, no reset). Enabled only now, because the monitor would flag a MOSC that is still off, and MOFRIS cannot be cleared by software.
4. If MOSCPUPRIS is set and MOFRIS is clear: OSCSRC = MOSC. Otherwise the board stays on the 16 MHz PIOSC and `CLK_u8GetSysClkSource()` returns `CLK_SOURCE_PIOSC` (bench test T-MCAL-01 fails; the ADC then does not sample, errata ADC#08, but nothing blocks).

`CLK_voidSetAdcClockPiosc` (called by `ADC_voidInit` after the ADC0 clock is on and ADC0 has been reset): PWRDN = 0 (PLL up, system clock unchanged because BYPASS = 1), wait for PLLSTAT.LOCK (bounded), ADCCC.CS = PIOSC. The PLL then **stays powered** (decision 24): [DS] §13.3.2.6 says to disable it again, but on this board the ADC sequencer then stays BUSY forever and ADC0 cannot even be reset; with the PLL powered it converts normally (measured with `test_mains/diag_adc.c`, matching [DS] §13.4.1 "the PLL must be enabled"). The PLL never clocks the CPU. With the MOSC as system clock and the PIOSC as ADC clock, the system clock (16 MHz) is not lower than the ADC clock, as [DS] §13.3.2.6 requires.

MOSC failure after it has been running is not detected (errata SYSCTL#03; the TI workaround, watchdog 1 on the PIOSC, is outside the scope of the brief).

80 MHz (PLL) is not needed: the heaviest work is a few dozen bytes per 10 ms.

---

## 4. Modules

### 4.1 MCAL

| Module | Responsibility | API | Interrupt |
|---|---|---|---|
| `CLK` | System clock (Section 3); PIOSC ADC clock | `CLK_voidInit()`, `CLK_voidSetAdcClockPiosc()`, `CLK_u8GetSysClkSource()` → `CLK_SOURCE_MOSC / _PIOSC / _OTHER` | — |
| `GPIO` | Port clock, direction + digital enable, pull-up, open-drain, alternate function (AFSEL + PCTL), analog mode, read/write one pin through the masked DATA address; refuses the reserved pins of `GPIO_cfg.h` (PB6/PB7, PC0–PC3, PD0/PD1/PD7, PF0) | `GPIO_voidInitPort(port)`, `GPIO_voidSetPinDirection(port, pin, GPIO_INPUT/OUTPUT)`, `GPIO_voidInitOutputPin(port, pin, level)` (glitch-free first level, SYS-02), `GPIO_voidSetPinValue(port, pin, GPIO_LOW/HIGH)`, `GPIO_u8GetPinValue(port, pin)`, `GPIO_voidSetPinPullUp(port, pin, GPIO_ENABLE/DISABLE)`, `GPIO_voidSetPinOpenDrain(port, pin, en)`, `GPIO_voidSetPinAltFunc(port, pin, pmc)`, `GPIO_voidSetPinAnalog(port, pin)` | — |
| `UART` | UART0 (debug, 115200) and UART1 (HC-05, 9600), 8N1, FIFOs on; RX ring and TX ring per channel | `UART_voidInit(UART_CH0/CH1)`, `UART_u8ReceiveByte(ch, *byte)` → `UART_OK / UART_NO_DATA`, `UART_u8SendString(ch, str)` → `UART_OK / UART_BUSY` (whole string or nothing), `UART_u8GetTxFree(ch)` | `UART0_Handler`, `UART1_Handler`: RX FIFO → RX ring; TX ring → TX FIFO |
| `ADC` | ADC0, sample sequencer 3, AIN0 = PE3, processor trigger, 16× hardware averaging | `ADC_voidInit()`, `ADC_voidStartConversion()` (ignored while one runs), `ADC_u8GetResult(*u16)` → `ADC_OK / ADC_BUSY / ADC_NO_RESULT` | — (polled, non-blocking) |
| `SYSTICK` | 1 ms tick, reload `SYSCLK_HZ / 1000 - 1` (compile-time 24-bit check), system clock source | `SYSTICK_voidInit()`, `SYSTICK_u32GetTick()` | `SysTick_Handler`: increments the tick |
| `NVIC` | Enable a peripheral IRQ, set an IRQ pending, global interrupt enable/disable (`intrinsics.h`, the only compiler intrinsics in the project) | `NVIC_voidEnableIrq(n)`, `NVIC_voidSetPendingIrq(n)`, `NVIC_voidEnableGlobal()`, `NVIC_voidDisableGlobal()` | — |

`RINGBUF` (`lib/Common/RINGBUF`, decision 13): `RINGBUF_voidInit(*ring, *storage, size)` (size a power of two, 2–128, checked at compile time by the user with `RINGBUF_SIZE_IS_VALID`), `RINGBUF_u8Push` → `RINGBUF_OK / RINGBUF_FULL`, `RINGBUF_u8Pop` → `RINGBUF_OK / RINGBUF_EMPTY`, `RINGBUF_u8GetCount`, `RINGBUF_u8GetFree`.

MCAL modules call each other where the hardware requires it: `UART` uses `GPIO` (pins), `NVIC` (its IRQ line) and `RINGBUF`; `ADC` uses `GPIO` (PE3) and `CLK` (ADC clock).

Interrupt model: each handler is named exactly as in `startup/startup_ewarm.c`. No module needs a callback: the UART handler only moves bytes between the hardware FIFOs and the ring buffers, the SysTick handler only counts (decision 19). `UART_voidInit` enables its channel's IRQ line in the NVIC; the handlers run once `main` enables interrupts globally.

UART transmit start: the TX interrupt is raised only when the TX FIFO level passes the trigger level ([DS] §14.3.9), so an idle UART never raises it by itself. `UART_u8SendString` queues the string and then sets the channel's IRQ pending (`NVIC_voidSetPendingIrq`, a write-1 register); the handler fills the FIFO and the FIFO-level interrupt keeps it filled until the ring is empty. TXIM stays enabled, so `UARTIM` is written only at init and the handler is the only consumer of the TX ring.

Baud divisor (compile time, [DS] §14.3.2): `BRD × 64 = (SYSCLK_HZ × 4 + baud / 2) / baud`; IBRD = BRD64 / 64, FBRD = BRD64 % 64. At 16 MHz: 9600 → IBRD 104, FBRD 11 (9599.5 baud, error −0.005 %); 115200 → IBRD 8, FBRD 44 (115 108 baud, error −0.08 %). RX interrupt at ½ FIFO plus the receive timeout; TX interrupt at ½ FIFO.

ADC: one conversion with 16× hardware averaging (ADCSAC) takes about 16 µs. The caller collects the previous result (if ready) and then starts the next conversion; `ADC_voidStartConversion` does nothing while a conversion is not yet collected, so a sequencer is never retriggered before it finished (errata ADC#01). Only SS3 is used (ADC#07). ADC0 is reset with `SRADC` after its clock is enabled and before it is configured (ADC#14); the ADCCC write comes after that reset. PE3 is in analog mode (AFSEL set, DEN clear, AMSEL set); ADC#13 has no effect with the LM35's low output impedance.

GPIO and safe start (SYS-02): a level written to GPIODATA while the pin is an input is **not** kept (measured by T-MCAL-04; [DS] §10.5 GPIODATA only promises that written values reach pins configured as outputs). `GPIO_voidInitOutputPin(port, pin, level)` therefore clears DEN first (the pin is "undriven (tristate)", [DS] §10.5 GPIODEN), sets DIR = output, writes the level (accepted now), and only then sets DEN: the first level the pin drives is the requested one. T-MCAL-04 checks it on the real pins (PA2 latch left high, `GPIO_voidInitOutputPin(low)` drives low). `GPIO_voidSetPinDirection(OUTPUT)` keeps the level last written while the pin was an output (low after reset).

### 4.2 HAL

HAL modules call only MCAL and `lib/Common`; none includes the register header. Pins, polarities, counts and periods are in each module's `_cfg.h`.

| Module | Hides | API |
|---|---|---|
| `RELAY` | PA2 (lamp), PA3 (plug), active level (`RELAY_ACTIVE_LEVEL`, default `GPIO_LOW`), drive mode (`RELAY_DRIVE_OPEN_DRAIN`, default 0); invalid values stop the build (`#error`) | `RELAY_voidInit()`, `RELAY_voidSet(RELAY_LAMP/RELAY_PLUG, RELAY_ON/RELAY_OFF)` (any other state value = OFF; unknown id ignored) |
| `DOORSW` | PA4, internal pull-up, closed level (`DOORSW_CLOSED_LEVEL`, default `GPIO_LOW`), debounce (`DOORSW_STABLE_COUNT` = 3) | `DOORSW_voidInit()`, `DOORSW_voidUpdate()` (every 10 ms), `DOORSW_u8GetState()` → `DOORSW_UNKNOWN/OPEN/CLOSED` |
| `LAMPSW` | manual lamp switch (low voltage) on PA7 (J1.10), internal pull-up, closed level (`LAMPSW_CLOSED_LEVEL`, default `GPIO_LOW`), debounce (`LAMPSW_STABLE_COUNT` = 3); same scheme as `DOORSW` (decision 47) | `LAMPSW_voidInit()`, `LAMPSW_voidUpdate()` (every 10 ms, called by `APPLIANCE_voidTask`), `LAMPSW_u8GetState()` → `LAMPSW_UNKNOWN/OPEN/CLOSED` |
| `LM35` | ADC0/AIN0 (through `ADC_voidInit`), mV per count, conversion to tenths of °C | `LM35_voidInit()`, `LM35_voidStartSample()`, `LM35_u8GetTempX10(*s16)` → `LM35_OK / LM35_BUSY / LM35_NO_SAMPLE / LM35_INVALID`, `LM35_u8ReadBlocking(*s16)` (init only, at most `LM35_BLOCKING_MAX_POLLS` polls) → `LM35_OK / LM35_TIMEOUT / LM35_INVALID` |
| `LED` | PF1/PF2/PF3, on level (`LED_ON_LEVEL`) | `LED_voidInit()`, `LED_voidSet(LED_RED/GREEN/BLUE, LED_ON/LED_OFF)`, `LED_voidToggle(color)` |
| `BT` | UART1 (`BT_UART_CHANNEL`), 9600 baud (`UART_cfg.h`), newline, longest line (`BT_LINE_MAX` = 48) | `BT_voidInit()`, `BT_u8ReadByte(*byte)` → `BT_OK / BT_NO_DATA / BT_INVALID`, `BT_u8SendLine(str)` (adds `\n`; queues the whole line or nothing) → `BT_OK / BT_BUSY / BT_TOO_LONG / BT_INVALID` |
| `LCD` (bonus) | 16×2 HD44780-compatible LCD on a 4-bit bus: RS PA5, E PA6, D4–D7 PC4–PC7, RW on GND (`LCD_cfg.h`); size (`LCD_ROWS` = 2, `LCD_COLS` = 16); start-up wait (`LCD_POWER_ON_WAIT_TASKS` = 6 calls); E pulse length (`LCD_E_PULSE_LOOPS`, from `SYSCLK_HZ`) | `LCD_voidInit()`, `LCD_voidTask()` (every 10 ms), `LCD_u8WriteText(row, col, *text)` → `LCD_OK / LCD_INVALID`, `LCD_voidClear()`, `LCD_u8IsReady()` → 1 once the start-up sequence is done |

Changes from the Phase 1 draft: `LED_voidSet` takes the state as a second argument; `LM35_s16ReadBlocking()` became `LM35_u8ReadBlocking(*s16)`, which returns a status instead of a value that could look valid after a timeout (decision 27); the LM35 and BT functions return named status codes. `RELAY` has no state getter: the commanded relay state is owned by `APPLIANCE` (Section 7; decision 29).

Safe start (SYS-02): `RELAY_voidInit` sets each relay pin with `GPIO_voidInitOutputPin(port, pin, OFF level)`, so the pin goes from reset (DEN = 0, undriven; an active-low module stays released) straight to driving OFF, with no other level in between (Section 4.1, decision 25). `RELAY_voidInit` is the first module init after the clock. With `RELAY_DRIVE_OPEN_DRAIN = 1`, `GPIO_voidSetPinOpenDrain` is called first, while the pin is still an undriven input, so ODR is set before the digital enable as in [DS] §10.3, and the first driven state is already open-drain OFF (decision 28).

BT line output: `BT_u8SendLine` copies the text and its `\n` into one local buffer of `BT_LINE_MAX + 2` bytes and queues it with one `UART_u8SendString` call, which takes the whole string or nothing; two calls (text, then `\n`) could leave a line without its end when the second call finds the ring full (decision 26).

LM35 conversion: `temp_x10 = adc × 3300 / 4096` (3.3 V reference, 12 bits, 10 mV/°C → 1 mV = 0.1 °C). The product fits in `u32` (max 4095 × 3300 = 13 513 500). Integer division truncates toward zero (decision 9). Resolution 0.08 °C per count.

Door debounce (in `DOORSW`): the raw pin is sampled every 10 ms; the stable state changes only after `DOORSW_STABLE_COUNT` (3) equal samples that differ from it, i.e. a change is accepted 30 ms after the contact settles.

LCD driver (bonus, LCD-01…04): nothing waits for the display. `LCD_u8WriteText` only copies text into a 2 × 16 *wanted* buffer, clipped at the end of the row (no wrap to the other row); it returns `LCD_INVALID` for a row ≥ 2, a column ≥ 16 or a null pointer. `LCD_voidTask` (every 10 ms) sends at most one byte per call: during start-up, the next step of the HD44780 initialisation (Section 6.8); after it, it compares the wanted buffer with a *shown* buffer and sends either a set-address command (`0x80 | address`, row 0 starts at `0x00`, row 1 at `0x40`) when the next differing cell is not where the LCD cursor is, or that character (the LCD moves its cursor right by itself). A byte is two 4-bit writes (high nibble first); each write sets RS and D4–D7, then raises E for about 1 µs (`LCD_E_PULSE_LOOPS`) and lowers it: this pulse is the only busy-wait (a call takes about 20 µs). The 10 ms between calls is longer than any HD44780 command time (≤ 1.52 ms), so the busy flag is never read and RW stays on GND. A full redraw takes 34 calls (0.34 s); a one-digit temperature change takes two calls.

### 4.3 SERVICE

SERVICE modules are pure C with no hardware access and no standard-library dependencies; configuration constants live in each module's `_cfg.h` (`FMT` has no `_cfg.h`).

| Module | Responsibility | Main API |
|---|---|---|
| `SCHED` | Periodic task timing from the tick value given by `main` (`SCHED_TASK_10MS` = 10 ms, `SCHED_TASK_100MS` = 100 ms, `SCHED_TASK_1S` = 1000 ms) | `SCHED_voidInit(now)`, `SCHED_u8IsDue(task, now)` → `SCHED_DUE / SCHED_NOT_DUE` |
| `CMD` | Assemble received bytes into lines (`CMD_LINE_SIZE` = 32, max 31 chars + `0`); parse a line into a command | `CMD_voidInit()`, `CMD_u8PutChar(ch)` → `CMD_NO_LINE / CMD_LINE_READY`, `CMD_voidParse(*cmd)` (`CMD_t`) |
| `MAVG` | Moving average of the last `MAVG_WINDOW_SIZE` (10) `s16` values | `MAVG_voidInit(*avg)`, `MAVG_voidAdd(*avg, value)`, `MAVG_s16Get(*avg)` (0 when empty), `MAVG_u8GetCount(*avg)` |
| `FMT` | Signed 16-bit and tenths-of-degree numbers to text, no `printf` (`FMT_S16_BUF_SIZE` = 7, `FMT_TEMP_BUF_SIZE` = 8) | `FMT_u8S16ToText(value, *buf)` → length, `FMT_u8TempX10ToText(value, *buf)` → length ("27.5", "-0.4", "0.0") |

`SCHED`: for each valid task (`task < SCHED_TASK_COUNT`), `if ((now - last) >= period) { last += period; return SCHED_DUE; }` (otherwise `SCHED_NOT_DUE`; invalid task indices also return `SCHED_NOT_DUE`). Unsigned subtraction handles the 32-bit tick wrap (49.7 days). `last += period` keeps the 1 s report on a steady grid and returns one `SCHED_DUE` per missed period if the loop was late (decision 30).

`CMD` output: `CMD_t` `{ u8Type, s16Value, acText[CMD_LINE_SIZE] }`: `u8Type` ∈ `CMD_LAMP, CMD_PLUG, CMD_LIMIT, CMD_STATUS, CMD_INVALID`, `s16Value` the number (`0/1` for `LAMP`/`PLUG`, limit for `LIMIT`), `acText` a copy of the received line without `\r` (for the `ACK:` echo after the internal buffer is reused, decision 32). If `CMD_u8PutChar` is called while a ready line has not been parsed yet, the unparsed line is dropped first (decision 33). `LIMIT:` accepts leading zeros within 1–5 digits and `s16` range (decision 31). Grammar and limits: `uart_protocol.md` §4.

### 4.4 APP

| Module | Owns | Calls | Main API |
|---|---|---|---|
| `APPLIANCE` | lamp and plug relay states; lamp = app command XOR manual switch (decision 47) | `RELAY`, `LAMPSW` | `APPLIANCE_voidInit()`, `APPLIANCE_voidTask()` (every 10 ms, before `PROTO`), `APPLIANCE_voidSetLamp(state)`, `APPLIANCE_voidSetPlug(state)`, `APPLIANCE_u8GetLamp()`, `APPLIANCE_u8GetPlug()`, `APPLIANCE_u8GetLampEvent(*state)` → 1 when the switch changed the lamp |
| `DOOR` | last reported door state, door-change event FIFO (`DOOR_EVENT_QUEUE_SIZE` = 4) | `DOORSW` | `DOOR_voidInit()`, `DOOR_voidTask()`, `DOOR_u8GetState()`, `DOOR_u8GetEvent(*state)` |
| `CLIMATE` | temperature average (`MAVG_WINDOW_SIZE` = 10), limit (`CLIMATE_DEFAULT_LIMIT_C` = 30), alarm state, alarm-change event | `LM35`, `MAVG` | `CLIMATE_voidInit()`, `CLIMATE_voidSampleTask()`, `CLIMATE_voidSecondTask()`, `CLIMATE_voidSetLimit(limitC)`, `CLIMATE_s16GetTempX10()`, `CLIMATE_s16GetLimit()`, `CLIMATE_u8GetAlarm()`, `CLIMATE_u8GetAlarmEvent(*alarm)`, `CLIMATE_u8IsAboveLimit(tempX10, limitC)` |
| `PROTO` | Bluetooth link: line input, command dispatch, all messages to the phone (`PROTO_LINE_MAX` = 40, `PROTO_MAX_BYTES_PER_PASS` = 64) | `BT`, `LED`, `CMD`, `FMT`, `APPLIANCE`, `DOOR`, `CLIMATE` | `PROTO_voidInit()`, `PROTO_voidTask()`, `PROTO_voidSecondTask()` |
| `DISPLAY` (bonus) | the text of the two LCD rows | `LCD`, `FMT`, `CLIMATE` | `DISPLAY_voidInit()`, `DISPLAY_voidSecondTask()` |
| `main.c` | init order, super-loop | every module's init and task functions, `SYSTICK_u32GetTick`, `SCHED`, `NVIC` | — |

Only `PROTO` sends on the link; the other APP modules report through get-functions and events that `PROTO` reads (`DOOR_u8GetEvent(*state)`, `CLIMATE_u8GetAlarmEvent(*alarm)`: return 1 once per change).

`DISPLAY` (bonus, LCD-02/03) is called each second, after `CLIMATE_voidSecondTask`, and hands the rows to `LCD_u8WriteText`; it never sends on the Bluetooth link, so the protocol is unchanged. Each row is padded with spaces to 16 characters, so an old longer text never stays on screen:
- row 1: `Temp: 27.5` + degree sign + `C`: the sum of the `CLIMATE_s16GetTempX10()` values that `PROTO` sends as `TEMP:` in the seconds of the period, averaged over `DISPLAY_TEMP_PERIOD_S` = 3 seconds and rewritten once per period, so the digits change at most every 3 s (decision 46); formatted by `FMT_u8TempX10ToText`; the degree sign is the LCD ROM code `0xDF` (`DISPLAY_DEGREE_CHAR`, `DISPLAY_cfg.h`);
- row 2: `Lim:30C` from column 0 (`FMT_u8S16ToText` of `CLIMATE_s16GetLimit()`), and `HIGH` or `  OK` in columns 12–15 from `CLIMATE_u8GetAlarm()`.

`DISPLAY_voidInit` writes `Temp: --.-` and the default limit, shown until the first second. The longest texts fit: `Temp: -3276.8` + `°C` is 15 characters; `Lim:-32768C` is 11.

---

## 5. Timing model

`SysTick_Handler` runs every 1 ms and increments `volatile u32` tick (an aligned 32-bit read is atomic on Cortex-M4, so `main` reads it without a critical section).

| Period | Task (called from `main.c` in this order) | Work |
|---|---|---|
| every loop | — | nothing else; the loop only checks the scheduler |
| 10 ms | `DOOR_voidTask()` | `DOORSW_voidUpdate()`, then compare with the last reported state |
| 10 ms | `PROTO_voidTask()` | read all received bytes, handle each complete line, then send pending `DOOR:` and `ALARM:` events |
| 10 ms | `LCD_voidTask()` (bonus) | send at most one byte to the LCD (start-up step, address or character) |
| 100 ms | `CLIMATE_voidSampleTask()` | take the last LM35 result into the average, start the next conversion |
| 1 s | `CLIMATE_voidSecondTask()` | compute the average, evaluate the alarm |
| 1 s | `PROTO_voidSecondTask()` | send `TEMP:xx.x`; toggle the blue LED (heartbeat) |
| 1 s | `DISPLAY_voidSecondTask()` (bonus) | write the limit and alarm row into the LCD buffer; every 3rd call also the temperature row (3 s average) |

Periods are named constants in `SCHED_cfg.h` (`SCHED_PERIOD_10MS_MS`, …), sample count and period in `CLIMATE_cfg.h`.

Load: at 9600 baud at most ~10 bytes arrive per 10 ms; the RX ring (64 bytes) holds 64 ms of input, so a late 10 ms task loses nothing. The longest task (a `STATUS?` reply, ~50 characters copied into the TX ring) takes well under 100 µs at 16 MHz.

Shared data between interrupt and loop:
- Tick: `volatile u32`, written only by the handler.
- Ring buffers: single producer, single consumer. Each side writes only its own index (`volatile u8`), and writes the data byte before moving its index, so no critical section is needed.
- UART transmit start: `UART_u8SendString` sets the channel's IRQ pending in the NVIC (write-1 register, no read-modify-write); `UARTIM` is written only at init (Section 4.1), so no critical section is needed in the driver.
- GPIO configuration registers are changed only during init; pin reads and writes use the masked DATA address (one store per pin).

---

## 6. State machines

### 6.1 `main.c` — start-up and super-loop

```
RESET
  -> NVIC_voidDisableGlobal  (PRIMASK = 0 after reset: no interrupt before init is done)
  -> CLK_voidInit            (MOSC 16 MHz, Section 3)
  -> RELAY_voidInit          (both relay pins start driving OFF: GPIO_voidInitOutputPin, SYS-02)
  -> LED, DOORSW, LAMPSW, LM35 (ADC), BT (UART1), LCD init  (LCD: pins low, start-up state machine armed; nothing waits)
  -> APPLIANCE, DOOR, CLIMATE (seeded with one blocking LM35 reading), PROTO, DISPLAY init
  -> SYSTICK_voidInit, SCHED_voidInit(SYSTICK_u32GetTick()), NVIC_voidEnableGlobal  (UART_voidInit has enabled the UART1 IRQ line)
  -> LOOP forever:
        now = SYSTICK_u32GetTick()
        if SCHED_u8IsDue(10 ms)  : DOOR_voidTask(); APPLIANCE_voidTask(); PROTO_voidTask(); LCD_voidTask()
        if SCHED_u8IsDue(100 ms) : CLIMATE_voidSampleTask()
        if SCHED_u8IsDue(1 s)    : CLIMATE_voidSecondTask(); PROTO_voidSecondTask(); DISPLAY_voidSecondTask()
```

### 6.2 `APPLIANCE` — one machine per relay (lamp, plug)

| State | Event | Action | Next |
|---|---|---|---|
| (reset) | init | `RELAY_voidSet(id, OFF)` | OFF |
| OFF | set ON | `RELAY_voidSet(id, ON)` | ON |
| ON | set OFF | `RELAY_voidSet(id, OFF)` | OFF |
| OFF / ON | set to the same state | write the relay again (harmless) | unchanged |

Lamp only — manual switch XOR app command (LMP-02, decision 47). The lamp relay is the only path to the lamp, so the lamp state is the real lamp state.

| State | Event (debounced position from `LAMPSW`, each 10 ms) | Action | Next |
|---|---|---|---|
| switch reference UNKNOWN (reset) | first OPEN / CLOSED | store it as the reference; lamp unchanged (stays OFF, SYS-02) | reference known |
| lamp OFF / ON | position ≠ reference | reference = position; toggle the lamp relay; raise lamp event | lamp ON / OFF |
| lamp OFF / ON | `LAMP:x` from the app | set the lamp to x (the next flip toggles it again) | x |

Written as XOR: lamp = A XOR S, with S the switch position and A the app's share; `LAMP:x` sets A = x XOR S, so the lamp always follows the last action of either side. `PROTO` reports a lamp event as `LAMP:1` / `LAMP:0` (the line of the `STATUS?` reply), so the app's switch follows a flip of the wall switch.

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

Every change raises one event; `PROTO` sends `DOOR:OPEN` / `DOOR:CLOSED` within 10 ms (DOR-02). If two changes happen before `PROTO` reads the event, both messages are sent in order (the event is a small queue of 4 entries, `DOOR_EVENT_QUEUE_SIZE`), so the phone's log misses no opening or closing. If the queue is full, the new event is dropped (decision 34).

### 6.5 `CLIMATE` — average and alarm

Average: every 100 ms one sample enters a window of `MAVG_WINDOW_SIZE` (10); every second the average (tenths of °C, truncated) becomes the reported temperature. At init the window is seeded with one bounded blocking reading, so the first `TEMP:` is valid; on `LM35_TIMEOUT`, the window starts empty with temperature 0 until samples arrive (decision 36).

Alarm (LIM-02), compared in tenths in `s32` (decision 37): `above = ((s32)temp_x10 > (s32)limit × 10L)`.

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
up to PROTO_MAX_BYTES_PER_PASS (64) bytes while BT has a byte:
    if CMD_u8PutChar(byte) == CMD_LINE_READY:
        CMD_voidParse(&cmd)
        LAMP   -> APPLIANCE_voidSetLamp(value);  send "ACK:" + line
        PLUG   -> APPLIANCE_voidSetPlug(value);  send "ACK:" + line
        LIMIT  -> CLIMATE_voidSetLimit(value);   send "ACK:" + line;
                  if CLIMATE_u8GetAlarmEvent(&alarm): send ALARM:x  (decision 38)
        STATUS -> set status-pending flag
        INVALID-> nothing
if APPLIANCE_u8GetLampEvent(&lamp):   send LAMP:x  (wall switch flipped, decision 47)
while DOOR_u8GetEvent(&state):        send DOOR:OPEN | DOOR:CLOSED
if CLIMATE_u8GetAlarmEvent(&alarm):   send ALARM:x
if status pending and DOOR_u8GetState() != DOOR_STATE_UNKNOWN:      (decision 35)
    send LAMP:x, PLUG:x, DOOR:OPEN|CLOSED, TEMP:xx.x, ALARM:x; clear flag
```

Every second: send `TEMP:xx.x`. Because the alarm is evaluated in the 1 s task and sent by the next 10 ms task, a `TEMP:` line always comes before the `ALARM:` it caused.

---

### 6.8 `LCD` (HAL, bonus) — start-up and writer (each 10 ms)

```
POWER_WAIT : count LCD_POWER_ON_WAIT_TASKS calls (>= 50 ms after init; HD44780 needs >= 40 ms after VDD)
INIT       : one step per call, from the HD44780U data sheet, "Initializing by Instruction", 4-bit interface:
               nibble 0x3, nibble 0x3, nibble 0x3, nibble 0x2  (8-bit mode three times, then 4-bit)
               byte 0x28 (4-bit, 2 lines, 5x8 dots), 0x08 (display off), 0x01 (clear), 0x06 (cursor moves right),
               0x0C (display on, cursor off)            -> shown buffer = spaces, cursor = row 0 col 0
READY      : find the first cell (row 0 then row 1, col 0..15) where wanted != shown
               none                    -> nothing to send
               cell is not the cursor  -> send 0x80 | address(cell); cursor = cell
               cell is the cursor      -> send the character (RS = 1); shown = wanted for that cell;
                                          cursor = next column (after column 15 the cursor is unknown,
                                          so the next change sends an address first)
```

The three `0x3` nibbles bring the LCD to a known state from any state, so the sequence also recovers a display that stayed powered through a board reset, even a reset between the two halves of a byte. The 10 ms gaps cover the waits of the sequence (> 4.1 ms after the first nibble, > 100 µs after the second, 1.52 ms for clear).

## 7. Data ownership

| Data | Owner | Type | Writers | Readers |
|---|---|---|---|---|
| tick | SYSTICK | `volatile u32` | `SysTick_Handler` | `main` |
| UART RX/TX rings | UART | `RINGBUF` per channel | handler / loop (one side each) | loop / handler |
| lamp, plug state | APPLIANCE | `u8` | PROTO (via setters), `APPLIANCE_voidTask` (lamp toggle) | PROTO |
| debounced manual lamp switch | LAMPSW | `u8` | `LAMPSW_voidUpdate` | APPLIANCE |
| switch reference, lamp event | APPLIANCE | `u8` | `APPLIANCE_voidTask` | PROTO (event) |
| debounced door state | DOORSW | `u8` | `DOORSW_voidUpdate` | DOOR |
| door event queue | DOOR | `u8[4]` | DOOR | PROTO |
| temperature window, average | CLIMATE | `MAVG`, `s16` | CLIMATE | PROTO |
| limit | CLIMATE | `s16`, default 30 | PROTO (via setter) | CLIMATE, PROTO |
| alarm state, event | CLIMATE | `u8` | CLIMATE | PROTO |
| line buffer | CMD | `char[32]` | CMD | PROTO |
| LCD wanted / shown rows (bonus) | LCD | `char[2][16]` each | DISPLAY (via `LCD_u8WriteText`) / `LCD_voidTask` | `LCD_voidTask` |

---

## 8. Memory

Figures from the IAR map files (`firmware/build/<configuration>/List/<configuration>.map`), IAR EWARM 9.10, optimisation as in the project.

| Configuration | Code (flash) | Read-only data (flash) | Read/write data (RAM) | Notes |
|---|---|---|---|---|
| `test_mcal` | 8 014 B | 3 086 B | 2 684 B | all MCAL modules + RINGBUF + test text; RAM = 2 048 B stack + 336 B UART rings + test state |
| `test_hal` | 10 053 B | 7 039 B | 2 683 B | all HAL and MCAL modules + RINGBUF + test text; RAM = 2 048 B stack + 336 B UART rings + test state |
| `test_lcd` | 5 503 B | 2 817 B | 2 660 B | LCD (bonus) bench test: all HAL and MCAL modules + RINGBUF + test text (unused HAL code dropped by the linker); RAM = 2 048 B stack + 336 B UART rings + LCD buffers (2 × 2 × 16 B) and state + test state |
| `app_lcd` | 7 244 B | 896 B | 2 596 B | application with the bonus LCD: `app` + `LCD` + `DISPLAY` (`APP_LCD_ENABLE=1`); 8 140 B flash, RAM = `app` + LCD buffers and state + DISPLAY average |
| `test_service` | 7 328 B | 2 968 B | 2 596 B | all SERVICE modules + RINGBUF + LED + MCAL + test text; RAM = 2 048 B stack + 336 B UART rings + test/CMD state |
| `test_app` | 8 199 B | 4 081 B | 2 686 B | all APP, SERVICE, HAL and MCAL modules + RINGBUF + test text; RAM = 2 048 B stack + 336 B UART rings + APP/test state |
| `app` | 5 916 B | 836 B | 2 522 B | integrated application (`main.c`, APP, SERVICE, HAL, MCAL, RINGBUF), with the lamp XOR (decision 47); 6 752 B flash total, RAM = 2 048 B stack + 336 B UART rings + 138 B ring descriptors and module state |

Confirmed against `firmware/build/app/List/app.map`: actual flash is 6 752 B (6.59 KB of 256 KB, within the < 16 KB target) and actual RAM is 2 522 B (2.46 KB of 32 KB, within the < 2.6 KB budget):

| Item | Planned RAM (bytes) |
|---|---|
| UART1 rings: RX 64, TX 128 | 192 |
| UART0 rings: RX 16, TX 128 | 144 |
| CMD line buffer | 32 |
| MAVG window (10 × `s16`) + state | ~30 |
| Other module state & ring descriptors | < 72 |
| Stack (linker file) | 2048 |
| **Planned / Actual Total** | **< 2.6 KB / 2 522 B of 32 KB** |

Flash: 6 752 B actual (< 16 KB of 256 KB planned). Text constants are `const` (flash). The vector table is 620 bytes of read-only data.

LCD bonus (planned): `LCD` keeps two 2 × 16 buffers and its state (about 70 B of RAM); `DISPLAY` keeps no buffer of its own beyond 17-byte locals. Both stay well inside the budget; the figures of this section are updated from the map files once `LCD` and `DISPLAY` are built.

---

## 9. Design decisions

Items 1–12 are the open decisions of CLAUDE.md §11; 13–39 are decisions this design adds; 40–46 belong to the LCD bonus; 47 is the team's lamp XOR change. "Recommendation" is the value the firmware uses unless the team decides otherwise.

| # | Decision | Recommendation | Notes |
|---|---|---|---|
| 1 | `STATUS?` reply | Five lines, existing formats, order `LAMP`, `PLUG`, `DOOR`, `TEMP`, `ALARM`; no `ACK:` | The app reuses its normal line parser. |
| 2 | Limit before the app sets one | 30 °C | `/* ASSUMPTION */` in `CLIMATE_cfg.h`. The app sends its limit after connecting. |
| 3 | Unknown or malformed command | Ignored silently | No new message types on the link. |
| 4 | Line terminator sent | `\n`; `\n` and `\r\n` accepted | |
| 5 | Door polarity | Magnet near = contact closed = PA4 low = CLOSED | `DOORSW_CLOSED_LEVEL` in `DOORSW_cfg.h`; verified at Stage 2. |
| 6 | Relay polarity | Active-low until tested | `RELAY_ACTIVE_LEVEL` in `RELAY_cfg.h`; verified at Stage 3 (`hardware_safety.md`). |
| 7 | System clock | **16 MHz MOSC crystal (Y2) as system clock, PIOSC as ADC clock**, PLL bypassed (powered only for the ADC, decision 24) | Section 3. Needed for the ADC (errata ADC#08, [DS] Table 24-21) and gives crystal-accurate baud and tick (ELEC#05). `SYSCLK_HZ` stays 16 MHz, so `test_base` and all divisors are unchanged. |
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
| 21 | UART transmit start | Set the UART IRQ pending in the NVIC after queuing; TXIM always enabled | The TX interrupt is level-transition based ([DS] §14.3.9); avoids a read-modify-write of `UARTIM` and keeps the handler the only TX-ring consumer (Section 4.1). |
| 22 | MOSC failure | MOSC monitor on (CVAL), MOSCIM = 1: stay on the PIOSC and report it | A crystal that never starts leaves the board running on the PIOSC instead of a dead clock; `CLK_u8GetSysClkSource` reports it. Loss after start is not detected (errata SYSCTL#03). |
| 23 | Reserved pins in GPIO | GPIO ignores configuration calls on PB6/PB7, PC0–PC3, PD0/PD1/PD7, PF0 | Board facts (R9/R10, JTAG, locked pins), CLAUDE.md §7.1; `GPIO_cfg.h`. |
| 24 | PLL for the ADC | PLL powered up by `CLK_voidSetAdcClockPiosc` and left powered (bypassed) | Bench result (`diag_adc`, revision 7): with ADCCC = PIOSC the ADC converts only while the PLL is powered; powering it down as [DS] §13.3.2.6 describes leaves SS3 BUSY and ADC0 unresettable. Cost: the PLL's supply current; it never clocks the CPU. |
| 25 | Safe-start output order | `GPIO_voidInitOutputPin`: DEN off, DIR output, DATA = level, DEN on | Bench result (T-MCAL-04): writing DATA while the pin is an input is ignored by the hardware, so "write the level, then set the direction" cannot work on this chip. With DEN off the pin does not drive, so the level is set before the first driven edge. |
| 26 | BT whole-line send | Text + `\n` built in one bounded local buffer (`BT_LINE_MAX` = 48), queued with one `UART_u8SendString` | One call is all-or-nothing, so a line can never lose its `\n`. The longest protocol line (`ACK:` + 31 characters) is 35. Alternative not used: check `UART_u8GetTxFree` ≥ length + 1, then two calls. |
| 27 | LM35 blocking read | `LM35_u8ReadBlocking(*s16)`: at most `LM35_BLOCKING_MAX_POLLS` (20 000) polls, returns `LM35_OK` or `LM35_TIMEOUT` | A status instead of a fallback temperature, so `CLIMATE` cannot mistake a failed ADC for a real reading. One conversion takes about 16 µs; the bound is several ms. |
| 28 | Open-drain relay start | `GPIO_voidSetPinOpenDrain` before `GPIO_voidInitOutputPin`; open-drain allowed only with `RELAY_ACTIVE_LEVEL = GPIO_LOW` (`#error` otherwise) | [DS] §10.3 sets ODR before DEN; the pin is an undriven input at that moment, so SYS-02 still holds. Open-drain can only pull low, so it cannot switch an active-high module on. |
| 29 | Relay state owner | `RELAY` has no getter; `APPLIANCE` keeps the commanded state | One owner per datum (Section 7). Since decision 47 the lamp relay is the only path to the lamp, so the lamp state is also the lamp's. |
| 30 | `SCHED` catch-up | A late loop gets one `SCHED_DUE` per missed period (`last += period`) | Keeps the 1 s `TEMP:` report on a fixed grid and avoids dropping scheduled ticks. |
| 31 | `LIMIT` leading zeros | Leading zeros accepted (`LIMIT:007` = 7, `LIMIT:-0` = 0); `ACK:` echoes the text as received | Consistent with `uart_protocol.md` §2.2 and §3 (1–5 digits). |
| 32 | `CMD_t` text copy | `CMD_t` carries a copy of the line (`acText`), so `PROTO` can echo it after the buffer is reused | Keeps `CMD`'s internal buffer independent of `PROTO` reply queuing. |
| 33 | Unparsed ready line | A ready line that was not parsed is dropped when the next byte arrives | Prevents stale data from corrupting the next line if `CMD_voidParse` is skipped. |
| 34 | Door event queue full | Drop the new event | Cannot happen in practice: debounce needs 30 ms while `PROTO` empties the queue every 10 ms. |
| 35 | `STATUS?` during unknown door | Reply waits until `DOOR_u8GetState() != DOOR_STATE_UNKNOWN` | Avoids dropping `STATUS?` or sending an invalid door state during the first 30 ms after reset. |
| 36 | LM35 start-up timeout | Start with an empty `MAVG` window and temperature `0` | First 1 s average uses whatever samples arrive by then; nothing blocks. |
| 37 | Alarm limit compare width | Compare in `s32`: `(s32)temp_x10 > (s32)limit × 10L` | `limit × 10` overflows `s16` for `\|limit\| > 3276`. |
| 38 | `ALARM:` after `LIMIT:` | Send `ALARM:` right after `ACK:LIMIT:` in the same 10 ms pass | Matches `uart_protocol.md` §5 without waiting for the end of the pass. |
| 39 | `test_app` link observation | Replies are observed on the phone terminal; `test_app` does not mirror Bluetooth on UART0 | Avoids adding a debug hook into `PROTO`. |
| 40 | LCD bus and pins (bonus) | 16×2 HD44780-compatible LCD, 4-bit parallel: RS PA5 (J1.8), E PA6 (J1.9), D4–D7 PC4–PC7 (J4.4–J4.7), RW on GND; no I2C backpack | Six free pins with no on-board connection ([UG] Tables 2-3, 2-6); the fixed pin map is unchanged; PC0–PC3 (JTAG) stay reserved. |
| 41 | LCD timing | Write-only, no busy-flag read; one byte per 10 ms task call | RW on GND means the 5 V LCD never drives a 3.3 V pin; 10 ms is longer than any command time (≤ 1.52 ms); no new scheduler period. |
| 42 | LCD update method | Wanted and shown buffers; send only changed cells | Each call stays about 20 µs; a full redraw takes 0.34 s, well inside the 1 s update. |
| 43 | LCD start-up | Initialisation by instruction (HD44780U data sheet, 4-bit) at every start, run as a state machine from the 10 ms task | Recovers a display that stayed powered through a board reset; nothing blocks during init. |
| 44 | 3.3 V logic into a 5 V LCD | Drive RS, E, D4–D7 directly. `/* ASSUMPTION */` until T-LCD-01 | HD44780U VIH1 ≥ 2.2 V at 5 V; if the module's controller needs more, add a 74HCT245 at 5 V or use a 3.3 V module; the pins do not change. |
| 45 | LCD content | Row 1 temperature (same value as `TEMP:`), row 2 limit and `HIGH`/`OK`, written by APP `DISPLAY` (row 1 every 3 s, decision 46; row 2 each second) | The bonus asks for the temperature; the limit and alarm already exist in `CLIMATE` and fill row 2 at no cost. No Bluetooth message is added or changed. |
| 46 | LCD temperature refresh | Row 1 shows the average of the last `DISPLAY_TEMP_PERIOD_S` = 3 per-second `TEMP:` values (30 LM35 samples) and changes once per 3 s; row 2 still follows each second | A 0.1 °C wobble of the 1 s average would flick the last digit every second; 3 s keeps the display steady and still follows a change. The alarm on row 2 and the `TEMP:`/`ALARM:` messages keep their 1 s timing. |
| 47 | Lamp: manual switch XOR app (team change to LMP-02) | The wall switch is a low-voltage contact on PA7 (J1.10, `LAMPSW`, pull-up, 30 ms debounce); the lamp relay alone switches the lamp. Each flip of the switch toggles the lamp, each `LAMP:x` sets it (lamp = A XOR S). The first switch position after reset is a reference only (lamp stays OFF, SYS-02). A toggle made by the switch is reported as `LAMP:x`, the line of the `STATUS?` reply | The brief wires the relay in parallel with the switch (OR): then the app cannot turn the lamp off while the switch is on. XOR lets either side always change the lamp, and the firmware knows the real lamp state. Costs: one pin outside the brief's pin map (PA7, no on-board connection, [UG] Table 2-3) and a `LAMP:x` line sent without a `STATUS?` request; the app already accepts it. Mains wiring changes: `hardware_safety.md`. |
