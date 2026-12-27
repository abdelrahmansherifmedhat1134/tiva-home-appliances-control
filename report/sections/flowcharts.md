# 3. Program Flowcharts

The five diagrams below are drawn directly from the integrated firmware source (`main.c`, `CMD.c`, `PROTO.c`, `DOORSW.c`, `DOOR.c`, `CLIMATE.c`, `DISPLAY.c`, and `LCD.c`).

## 3.1 Main Program Flow (`firmware/src/APP/main.c`)

`main()` disables global interrupts before touching any peripheral (`NVIC_voidDisableGlobal()`), switches the system clock to the 16 MHz external crystal (`CLK_voidInit()`), and immediately executes `RELAY_voidInit()` so `PA2` and `PA3` drive OFF from their very first driven edge. Remaining HAL and APP modules are initialised next (`CLIMATE_voidInit()` seeds the 10-point moving average using one bounded blocking ADC read), SysTick and the scheduler are started (`SCHED_voidInit(SYSTICK_u32GetTick())`), and global interrupts are enabled. The `for (;;)` super-loop checks `SCHED_u8IsDue()` against the 1 ms SysTick counter and runs the `10 ms`, `100 ms`, and `1 s` tasks without blocking, as shown in Figure 1. The build with the bonus LCD (`app_lcd`) follows the same flow and adds four calls: `LCD_voidInit()` and `DISPLAY_voidInit()` at start-up, `LCD_voidTask()` in the `10 ms` task and `DISPLAY_voidSecondTask()` in the `1 s` task.

![Main Program Flow](../figures/flowchart_main.svg)

**Figure 1.** Main program flow (`main.c`)

## 3.2 Protocol Line Assembler, Parser, and Dispatch (`CMD.c` & `PROTO.c`)

Every `10 ms`, `PROTO_voidTask()` drains up to `PROTO_MAX_BYTES_PER_PASS` (64) bytes from UART1 via `BT_u8ReadByte()` and passes each byte to `CMD_u8PutChar()`. The assembler operates in two states (`COLLECT` and `DISCARD`): `\r` is ignored anywhere, empty lines are ignored, lines up to 31 characters terminate cleanly on `\n` with `CMD_LINE_READY`, and overlong lines transition to `DISCARD` until the next `\n` to resynchronise. `CMD_voidParse()` copies the line into `CMD_t.acText` (so `ACK:` echoes the exact received command) and validates `LAMP:0|1`, `PLUG:0|1`, `STATUS?`, and signed 16-bit `LIMIT:<n>`. `PROTO_voidDispatchCmd()` executes valid commands, ignores invalid lines silently, and then drains queued `DOOR:` events, `ALARM:` changes, and deferred `STATUS?` snapshots. Figure 2 shows both halves.

![Protocol Parser and Dispatch](../figures/flowchart_protocol.svg)

**Figure 2.** Protocol line assembly, parsing and dispatch (`CMD.c`, `PROTO.c`)

## 3.3 Door Debounce and Event Queue (`DOORSW.c` & `DOOR.c`)

`DOOR_voidTask()` runs every `10 ms` and steps `DOORSW_voidUpdate()`. On start-up (`DOORSW_UNKNOWN`), `DOORSW` waits for `DOORSW_STABLE_COUNT` (3) identical raw readings on `PA4` (`30 ms`) before declaring `OPEN` or `CLOSED`. Thereafter, any bounce matching the current stable state resets the counter to `0`; only 3 consecutive opposite samples transition the debounced state. `DOOR_voidTask()` suppresses the initial `UNKNOWN -> OPEN|CLOSED` transition (start-up is not logged; the app fetches initial state via `STATUS?`) and pushes every subsequent `OPEN <-> CLOSED` transition into a 4-entry FIFO read by `PROTO_voidTask()` (Figure 3).

![Door Debounce and Event Queue](../figures/flowchart_door.svg)

**Figure 3.** Door debounce and event queue (`DOORSW.c`, `DOOR.c`)

## 3.4 Temperature Averaging and Alarm Logic (`CLIMATE.c` & `LM35.c`)

At start-up, `CLIMATE_voidInit()` sets the default limit to `30 °C`, seeds the 10-element `MAVG` window with one bounded `LM35_u8ReadBlocking()` sample (falling back to an empty window on `LM35_TIMEOUT` so init never hangs), and starts the first conversion. Every `100 ms`, `CLIMATE_voidSampleTask()` collects the completed ADC sample (`temp_x10 = adc * 3300 / 4096`) into `MAVG` and starts the next conversion. Every `1 s`, `CLIMATE_voidSecondTask()` updates the truncated integer average and evaluates `(s32)temp_x10 > (s32)limit * 10L` (32-bit math prevents `s16` overflow for extreme limits). Because `CLIMATE_voidSecondTask()` runs before `PROTO_voidSecondTask()`, and `CLIMATE_voidSetLimit()` re-evaluates immediately, `TEMP:` or `ACK:LIMIT:` always precedes any `ALARM:` transition message it causes (Figure 4).

![Temperature Averaging and Alarm Logic](../figures/flowchart_climate.svg)

**Figure 4.** Temperature averaging and alarm logic (`CLIMATE.c`, `LM35.c`)

## 3.5 Bonus LCD Display (`DISPLAY.c` & `LCD.c`)

The bonus requirement is to show the room temperature on an LCD module. The work is split in two modules, shown in Figure 5. `DISPLAY` prepares the text once per second: row 1 is the average of the last three one-second temperatures, renewed every `3 s` so the digits do not jitter, and row 2 is the limit with `HIGH` when the alarm is on or `OK` when it is off. Until the first average is ready, row 1 shows `Temp: --.-`.

`LCD` drives the 16×2 module over four data lines. It keeps two copies of the screen, the wanted text and the text already shown, and each call sends one address or one character for the first cell that differs. A call every `10 ms` is longer than any command of the display needs, so the busy flag is never read and the other tasks never wait. Every `5 s` the driver repeats the 4-bit handshake and sends the whole screen again, so a character spoiled by a poor contact is corrected without a reset. The display adds no Bluetooth message.

![Bonus LCD Display](../figures/flowchart_lcd.svg)

**Figure 5.** Bonus LCD: screen text and driver (`DISPLAY.c`, `LCD.c`)
