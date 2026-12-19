# CLAUDE.md — Home Appliances Control (TM4C123GH6PM + HC-05 + Android app)

Single source of truth for every Claude Code session in this repo. Read it fully at the start of every session.
The course brief is `docs/course_brief_home_appliances_control.pdf` (CSE322, Fall 2026). If this file and the PDF disagree, follow the PDF for hardware, pins and protocol, and point out the difference to the user.
The human-side guide (prompts, how to run sessions, lessons learned) is `PLAYBOOK.md`; you do not need it to work, but follow the rules below that come from it.

---

## 1. What this project is

A Bluetooth-controlled home-appliance prototype on a **TM4C123GH6PM LaunchPad** with an **Android app**, built by a team of 4–6 (see Section 14 for ownership). Deliverables are due by **Week 13**: firmware + app project, a 5-minute demo video of every requirement on the real prototype, and a PDF technical report.

The board and the app must do:

| # | Requirement from the brief |
|---|---|
| 1 | Switch a 220 V lamp on/off from the app. Relay contacts are wired **in parallel with the existing manual switch**, so the manual switch keeps working. |
| 2 | Switch a power plug on/off from the app. Relay off → the plug has no power (relay in series with the live wire). |
| 3 | Show the door status (open/closed), read from a magnetic door switch. |
| 4 | Show the room temperature in the app, refreshed every second, read from an LM35. |
| 5 | The user sets a temperature limit in the app. Above the limit the app shows an alert. |
| 6 | The app saves the time of every door opening and closing and shows the list (time = phone clock). |
| B | **Bonus:** show the room temperature on an LCD module. Built as a 16×2 character LCD on a 4-bit parallel bus (no I2C), on free header pins (Section 7). |

The project is graded on a **working, demonstrable prototype that follows the fixed pin map and protocol exactly** (one test rig checks every team), plus the report and the video. It is also a portfolio piece: the previous project (ATmega32 smart home) set the quality bar — layered architecture, non-blocking timing, requirement traceability, per-layer test programs, honest documentation. This project must meet that bar on real hardware, scaled to its smaller scope.

**Scope rule: build exactly what the brief asks, and make it solid. Do not add features, messages, pins or modules that the brief does not list.** Extras can only break the test rig. Anything cheap that makes a required feature more reliable is allowed (Section 9). The bonus LCD (row B, REQ-LCD) is the one extra the team chose: it adds pins and modules but no Bluetooth message, and the fixed pin map stays unchanged.

---

## 2. Toolchain, build and flash (decided: IAR only)

The firmware uses **one toolchain: IAR Embedded Workbench for Arm (EWARM) 9.10, full licence** — the tool of the course labs. No second build system (no PlatformIO, GCC/Makefile, Keil or CCS). Details and versions are recorded in Section 4 and `docs/toolchain.md`.

- **Project:** one IAR workspace and project in `firmware/`. Device **TI TM4C123GH6PM** (check the device selection: the course lab projects select TM4C123GE6PM). Every program (`app`, `test_base`, `test_<layer>`) is a **build configuration** of that project, which includes only its own `main` file.
- **Build (Claude):** headless with `iarbuild.exe` (`C:\Program Files\IAR Systems\Embedded Workbench 9.0\common\bin\`): `iarbuild <project>.ewp -build <configuration>`. Its text output is the build result.
- **Flash and debug (user):** in the IAR IDE, select the configuration, then *Project → Download and Debug* (Ctrl+D) over the on-board ICDI (C-SPY driver: TI Stellaris). Claude gives the configuration name and what to watch; the user flashes.
- **Serial monitor:** any terminal on the LaunchPad virtual COM port (COM9 on the development PC), 115200 8N1.
- **Editor (optional):** Antigravity with clangd for reading/editing, fed by a hand-written `firmware/compile_flags.txt`. IAR remains the only build.
- **Android app:** Android Studio, project in `app/`, tested on a real phone over USB debugging (the HC-05 is classic Bluetooth SPP; emulators do not support it). MIT App Inventor (`.aia` in `app/`) is the allowed faster alternative. The app is the only part built outside IAR.

Rules:
- Bare-metal, register-level C. No TivaWare driver library calls, no Energia/Arduino, no RTOS. The only register header allowed is the vendor `tm4c123gh6pm.h`, and it is included **only from MCAL**.
- The system clock is set in one place (`CLK_voidInit`) and `F_CPU`/`SYSCLK_HZ` is one `#define`. Reset default is the 16 MHz PIOSC; 80 MHz via PLL is optional. Every baud, SysTick and ADC calculation is derived from that define at compile time, or clearly commented.
- Build after **every** module you add or change; fix all errors and warnings before moving on. The project compiles as Standard C with IAR extensions off (language conformance "Standard"; "Strict" rejects the unedited vendor header) and with "treat all warnings as errors" on, for the compiler and the linker. "Zero warnings" is part of "done".
- If you cannot build in this environment, say so and give the user the exact build command to run; never claim a build passed that you did not run.
- Do not change toolchain settings (clock, optimisation, linker script, startup file) without asking.

---

## 3. How to work in this repo (mandatory workflow)

### Phase 0 — Environment and conventions (no application code)
1. Create the IAR project skeleton in `firmware/` (Section 2), proven first by a register-level LED blink built with `iarbuild` and flashed from IAR.
2. Fill in Section 4 (Conventions) of this file with the decisions made.
3. Write `test_mains/test_base.c`: a smoke test of the board only — clock init, onboard RGB LED blink (PF1/PF2/PF3), UART0 (PA0/PA1, the LaunchPad USB virtual COM port) echo/print at 115200, SysTick 1 ms tick printing a counter. Purpose: prove toolchain → flash → board → PC terminal works before anything else is built.
4. Build, tell the user how to flash and what to see, then **stop and wait**.

### Phase 1 — Design (docs only, then wait for approval)
Write, in `docs/`, and stop for approval before any firmware:
- `architecture.md` — layers, modules, who calls whom, scheduler design, every APP state machine (states, events, transitions), data ownership, memory budget.
- `pin_map.md` — the fixed pin table (Section 7) plus the free pins used for debug/status, and the wiring notes (power, grounds, relay polarity).
- `uart_protocol.md` — every message (Section 8), with exact formats, timing, and the assumptions of Section 11.
- `test_plan.md` — numbered **bench test steps** (what to do on the real board/phone, what to see), one or more per requirement ID, plus the traceability table (requirement → steps → module).
- `hardware_safety.md` — the mains-safety rules and the staged bring-up (Section 10).
- The list of open decisions of Section 11 with your recommendation for each.

### Phase 2 — Implement bottom-up, one layer at a time
Order: **MCAL → HAL → SERVICE → APP**. One module at a time: write → build → fix → short summary → next module. **Stop for review after each layer.** Every layer ends with its own test program (below) and its own PR.

### Phase 3 — Integrate
`main.c` only: init in the right order, enable interrupts, run the super-loop. Run the full acceptance test (every row of `test_plan.md`) with the real phone app, update `architecture.md` and `test_plan.md` to match the real code, and write the project `README.md`.

### Phase 4 — Deliverables
Report sections, flowcharts, wiring diagrams, demo-video script, release archive (Section 13). The Android app has its own track (Section 12) and starts as soon as Phase 1 freezes the protocol.

### General rules
- Prefer small, reviewable changes. Never rewrite a working module just to restyle it.
- Never delete or rename existing files without asking.
- Every requirement you implement is traceable: put its ID in a comment where it is implemented (e.g. `/* REQ-DOR-02 */`).
- If a spec point is ambiguous, use the default in Section 11, mark it in the code with `/* ASSUMPTION: ... */`, and list it in your summary. Never silently invent behaviour.
- **Docs describe the finished system, not the work.** Write `architecture.md` etc. as reference documents ("Status: final" once the code matches), not as a diary of what Claude did. No "Claude/AI did this" wording in docs, code comments or README; the README may mention Claude Code once, in its Tools line, if the user wants.
- **Trust code over docs, and the brief over both.** When reading existing files, if code and docs disagree, report it.
- **Distinguish test bugs from code bugs.** A failing check can be a faulty test (previous project: a test's own output filled the UART ring). Before "fixing" a driver, prove the driver is wrong.
- **Isolate before redesigning.** When hardware misbehaves, build a minimal test bench for that one part before changing the design.
- Git: ask before the first commit. After the user agrees: one branch per layer (`mcal`, `hal`, `service`, `app`, `integration`), one commit per finished module, a clear message, then a PR. Never push to `main`. Never commit before the user approved the content. Commits are authored by the team member only; no AI co-author or attribution lines.
- Authorship: the header of every file names its real author (the team member who owns it, Section 14). Never credit a file to "Claude" or leave a placeholder.

### Phase summary (mandatory, end of every phase and every Phase 2 layer)
Every team member must be able to understand the whole project, including the parts they did not own. So each phase (and each layer of Phase 2) ends with a plain-text summary, written **before** the phase's final commit/PR and included in it:
- File: `docs/phase_summaries/phase<N>_<name>.txt` (Phase 2 layers: `phase2_<layer>.txt`, e.g. `phase2_mcal.txt`). Example and template: `docs/phase_summaries/phase1_design.txt`.
- Reader: a teammate who did not work on this phase. Plain words, no assumed knowledge beyond the course; explain *what* was built or decided, *why*, and *where* to read the details.
- Header: `Project`, `Author` (owner of the phase's area, Section 14), `Phase`, `Result` (merged PR / bench result), `Reader`. Plain ASCII, lines ≤ 78 characters.
- Sections, as they apply: purpose of the phase; files added or changed, with their owners; how it works (modules, state machines, timing); decisions made and why; bench test results; problems met and fixes (pointing to `docs/problems_log.md`); what changed in earlier phases' decisions; what the next phase starts from; where to read next.
- The summary describes the work and its results; the reference docs (`architecture.md` etc.) stay written as final references. Never rewrite an earlier phase's summary: a later change is recorded in the summary of the phase that made it.

### Test program per layer (mandatory)
- `src/APP/main.c` is the real application. It stays untouched until Phase 3.
- Every layer ends with `test_mains/test_<layer>.c` plus its own IAR build configuration. A test exercises **every module of its layer** and reports:
  - over UART0 (USB virtual COM, 115200): one line per check `[PASS] <module>: <what>` or `[FAIL] <module>: <what>`, then a summary line;
  - on the onboard RGB LED: blinking blue = running, solid green = all passed, fast-blinking red = at least one failure.
- Checks that need the user (touch a wire, move a magnet, warm the LM35, watch a relay LED) print the instruction and the expected result, and use the scheduler tick instead of long delays.
- Each test file starts with a header comment: parts needed, wiring (matching `docs/pin_map.md`), expected result.
- **Mains is never connected during layer tests.** Relay tests switch a low-voltage load (LED/buzzer on the relay contacts) or just listen for the click and watch the relay LED.
- A layer is **done** when its test target and the `app` target both build with zero warnings and the user confirmed the bench results.
- End each layer with exactly 3 lines for the user: the build command, the file to flash, and what to watch for.

---

## 4. Detected conventions (fill in during Phase 0)

> The previous project used the author's course style; this project continues it so all code looks like one person wrote it. Confirm or adapt each line in Phase 0 and then treat it as fixed.

- Layout: `firmware/lib/{MCAL,HAL,Service}/<MOD>/<MOD>.c`, `<MOD>.h`, `<MOD>_cfg.h`; APP in `firmware/src/APP/`; tests in `firmware/test_mains/`.
- Types: `u8 u16 u32 s8 s16 s32` from one `std_types.h`; `Bit_math.h` with `SET_BIT/CLR_BIT/GET_BIT/TOG_BIT`.
- Function naming: `MOD_voidVerbNoun(...)`, `MOD_u8GetX(...)`, e.g. `GPIO_voidSetPinValue`.
- Config: pins, polarities, periods and sizes are `#define`s in `<MOD>_cfg.h` only — never in APP code, never in a `.c`.
- Register access: only in MCAL, only via the vendor header.
- File header (every `.c`/`.h`): a `/****…****/` block with `File`, `Layer`, `Author` (real owner), `Target`, `Brief`; test programs add `Parts`, `Wiring`, `Expect`. Example: `firmware/lib/Common/std_types.h`, `firmware/test_mains/test_base.c`.
- Header guards: `#ifndef MOD_H_` / `#define MOD_H_` … `#endif /* MOD_H_ */` (file name in upper case).
- Include order: `std_types.h`, `Bit_math.h`, `*_cfg.h`, then the module's own header (MCAL: the vendor header last).
- Layout: 4 spaces, no tabs; Allman braces (opening brace on its own line), also for empty loops; `switch` cases indented one level.
- Names: `Global_u32X` (file-scope, `static`), `Local_u8X` (locals), `Copy_u8X` (parameters), `MOD_UPPER_CASE` for constants and config macros; integer constants carry `U`/`UL`.
- Common headers live in `firmware/lib/Common/`: `std_types.h`, `Bit_math.h`, `SYS_cfg.h` (holds `SYSCLK_HZ`).
- Interrupts: handlers use the exact names from the startup file (`SysTick_Handler`, `UART1_Handler`, …). Handlers do no real work. The callback pattern (MCAL stores a pointer, the layer above registers it with `MOD_voidSetCallBack_X`) is allowed but not used in this project: no module above MCAL needs to run inside an interrupt (`docs/architecture.md` decision 19).
- Return values: small `u8` status where a call can fail, otherwise `void`.
- Toolchain chosen: IAR EWARM 9.10 (full licence), built with `iarbuild`, flashed from the IAR IDE (Section 2). Exact versions: IAR EWARM 9.10.1 (IDE), `iarbuild` 9.0.4.7242. Project options: language conformance Standard with `Pe001` suppressed, warnings are errors for compiler and linker, no semihosting (`docs/toolchain.md` §2).
- Compiler-specific code: none in modules. The only intrinsics (`__enable_interrupt`/`__disable_interrupt` from `intrinsics.h`) are called in one MCAL function. Startup/vector table and linker configuration are toolchain files kept in `firmware/startup/`.

### Expertise level
Plain C, readable, well commented, no clever tricks. Do not introduce what the project does not need (RTOS, dynamic memory, `printf`, function-pointer dispatch tables, heavy macros, floating point). If something non-obvious is clearly needed, explain it in one short comment and in your summary.

---

## 5. Architecture

| Layer | Modules |
|---|---|
| **APP** | `APPLIANCE` (lamp + plug), `DOOR`, `CLIMATE` (temperature, limit, alarm), `PROTO` (command parsing, replies, periodic reports), `DISPLAY` (bonus: the two LCD rows) |
| **SERVICE** | `SCHED` (tick + task flags), `CMD` (line assembly + parsing), `MAVG` (moving average), `FMT` (number → text) |
| **HAL** | `RELAY` (lamp/plug, polarity from config), `DOORSW` (debounced door switch), `LAMPSW` (debounced manual lamp switch, decision 47), `LM35`, `LED` (onboard RGB), `BT` (HC-05 over UART1), `LCD` (bonus: 16×2 character LCD, 4-bit parallel, non-blocking) |
| **MCAL** | `CLK`, `GPIO`, `UART` (UART1 for HC-05, UART0 for debug), `ADC`, `SYSTICK`, `NVIC`/interrupt enable |
| **Common** | `std_types.h`, `Bit_math.h`, `SYS_cfg.h`, `RINGBUF` (byte ring buffer, in `lib/Common/` because the MCAL UART driver needs it; `docs/architecture.md` decision 13) |

Rules:
- A layer only calls the layer directly below it (APP may also use SERVICE). MCAL never includes HAL/APP headers.
- HAL modules hide pins and chips. **APP never touches a register, a port or a pin number.**
- Add a module only when a requirement needs it. If the list above is larger than the code needs, drop modules — do not invent work.
- `main.c` does only: init everything, enable interrupts, run the super-loop that dispatches scheduler tasks.

### Timing model (no blocking delays)
- **SysTick** gives a 1 ms tick: reload = `SYSCLK_HZ / 1000 - 1`. The handler only increments the tick and sets task flags.
- Super-loop tasks: 10 ms (door-switch debounce, parser), 100 ms (LM35 sample), 1 s (temperature report, alarm evaluation). Task periods are named constants.
- Every APP module is a non-blocking state machine: it keeps its state and returns. No `while` waiting on hardware, no busy-wait delay longer than a few microseconds (and none after init).
- UART1 RX: RX interrupt into a ring buffer, parsed in the loop. UART1 TX: TX ring buffer drained by the TX interrupt (or the FIFO), so a long message never blocks the loop.
- Variables shared between an ISR and the loop are `volatile`. On Cortex-M4 an aligned 32-bit read is atomic; anything larger than 32 bits, or a read-modify-write, is protected.
- Integer maths only. LM35 with a 3.3 V ADC reference and 12 bits: `temp_x10 = adc * 3300 / 4096` (tenths of a degree, because 10 mV = 1 °C and 1 mV = 0.1 °C).

### Memory
Small project: state the flash/RAM figures in `architecture.md` after the build. No dynamic memory. Text constants in flash (`const`), buffers sized by named constants.

---

## 6. Requirements (with IDs)

### System — REQ-SYS
- **SYS-01** Board = TM4C123GH6PM LaunchPad. Use exactly the pin map of Section 7. Onboard LEDs/switches and UART0 (virtual COM) may be used for status and debug.
- **SYS-02** **Safe start:** both relays are OFF from reset until the first valid command. The OFF level is set while the pin is still undriven (digital enable off), and only then is the pin made to drive (`GPIO_voidInitOutputPin`), so the relay never pulses at boot. Writing the level while the pin is an input does not work on this chip: the write is ignored (bench test T-MCAL-04, `docs/architecture.md` decision 25).
- **SYS-03** Non-blocking firmware: Section 5 timing model.
- **SYS-04** Everything derives from one clock define.

### Lamp / plug — REQ-LMP, REQ-PLG
- **LMP-01** `LAMP:1` / `LAMP:0` switches the lamp relay (PA2); reply `ACK:LAMP:1` / `ACK:LAMP:0`.
- **LMP-02** The manual switch keeps working. The brief wires the relay contacts in parallel with the manual switch. **Team change (`docs/architecture.md` decision 47): lamp = manual switch XOR app command.** The wall switch is a low-voltage input on PA7 (HAL `LAMPSW`), and the lamp relay alone switches the lamp. Each flip of the switch toggles the lamp, and each `LAMP:x` sets it. A toggle caused by the switch is sent as `LAMP:x`, the line of the `STATUS?` reply. The firmware reports the real lamp state. The report states this difference from the brief.
- **PLG-01** `PLUG:1` / `PLUG:0` switches the plug relay (PA3); reply `ACK:PLUG:x`. (Hardware) relay in series with the live wire: off = no power.

### Door — REQ-DOR
- **DOR-01** Door state from PA4 (switch to GND, internal pull-up). Open/closed mapping is a config constant, verified on the real sensor.
- **DOR-02** Debounced. `DOOR:OPEN` / `DOOR:CLOSED` is sent on **every** change.
- **DOR-03** (app) Every change is stored with the **phone's** clock time and shown as a list.

### Temperature — REQ-TMP, REQ-LIM
- **TMP-01** LM35 on PE3 (AIN0), ADC0, 10 mV/°C, powered from the external 5 V supply, common ground.
- **TMP-02** `TEMP:27.5` sent every second (one decimal). Value = average of the last N samples (N and the sample period are config constants; default 100 ms × 10).
- **LIM-01** `LIMIT:30` sets the limit (any whole number); reply `ACK:LIMIT:30`.
- **LIM-02** `ALARM:1` when temperature > limit, `ALARM:0` when it returns to ≤ limit. Sent on change, and re-evaluated at once when the limit changes.
- **LIM-03** (app) Above the limit the app shows an alert.

### LCD display (bonus) — REQ-LCD
- **LCD-01** 16×2 HD44780-compatible character LCD on a 4-bit parallel bus, no I2C: RS PA5, E PA6, D4–D7 PC4–PC7, RW tied to GND (write-only). Powered from the external 5 V supply; pins only in `LCD_cfg.h`.
- **LCD-02** Row 1 shows the room temperature, the average of the `TEMP:` values of the last 3 seconds, refreshed every 3 seconds so the digits do not jitter (`Temp: 27.5°C`; period `DISPLAY_TEMP_PERIOD_S`, `docs/architecture.md` decision 46).
- **LCD-03** Row 2 shows the limit and the alarm state (`Lim:30C` … `HIGH` / `OK`).
- **LCD-04** Non-blocking: the driver sends at most one byte per 10 ms task call (start-up sequence included) and never reads the busy flag. Nothing else waits for the LCD; the Bluetooth protocol is unchanged.

### Communication — REQ-COM
- **COM-01** HC-05 on UART1, PB0 = U1Rx (HC-05 TXD), PB1 = U1Tx (HC-05 RXD), 9600 baud, 8N1.
- **COM-02** ASCII text lines ending in a newline. Accept `\n` and `\r\n`; ignore empty lines; a line longer than the buffer is discarded up to its newline (resync).
- **COM-03** `STATUS?` → the board replies with lamp, plug, door, temperature and alarm state (format: Section 8).
- **COM-04** Every accepted command is confirmed with `ACK:` + the command received.

### Android app — REQ-APP
- **APP-01** Lamp and plug switches. **APP-02** Door status shown. **APP-03** Temperature shown, refreshed every second. **APP-04** Limit setting and alert. **APP-05** Door log with phone-clock times, shown as a list. **APP-06** Connects to the HC-05 (classic Bluetooth serial/SPP) and follows the protocol exactly; asks `STATUS?` on connect.

### Deliverables — REQ-DEL
- **DEL-01** One compressed file: firmware project folder + app project. **DEL-02** 5-minute video showing **every** requirement working on the real prototype. **DEL-03** One PDF report: contribution of each member, flowcharts of the main program flow, component list and wiring diagrams, prototype photos, problems faced and how they were solved.

---

## 7. Fixed pin map (from the brief — do not change)

| Component | Module pin | TM4C123 pin |
|---|---|---|
| Lamp relay module | IN | PA2 |
| Plug relay module | IN | PA3 |
| Magnetic door switch | one wire (other wire to GND) | PA4 |
| LM35 | OUT | PE3 (AIN0) |
| HC-05 | TXD | PB0 (U1Rx) |
| HC-05 | RXD | PB1 (U1Tx) |

Bonus LCD (team choice; pins with no on-board connection, `docs/pin_map.md` §1.1): RS **PA5** (J1.8), E **PA6** (J1.9), D4–D7 **PC4–PC7** (J4.4–J4.7), RW to GND.

Lamp XOR (team change, `docs/architecture.md` decision 47): the manual lamp switch is read on **PA7** (J1.10, no on-board connection), other wire to GND, low voltage only.

Free for status/debug only: PF1 red, PF2 blue, PF3 green LED; PF4 SW1, PF0 SW2 (PF0 needs the GPIO unlock sequence — avoid unless needed); PA0/PA1 = UART0 virtual COM. **Do not use PC0–PC3 (JTAG/debug).**

Power: relays, LM35 and HC-05 run from the **external 5 V supply (≥ 1 A)**; its GND is connected to a LaunchPad GND so all grounds are common; the LaunchPad itself is powered by USB.

### 7.1 The exact board — verify, never assume

Everything targets **one board: TI EK-TM4C123GXL "Tiva C Series TM4C123G LaunchPad"** (MCU TM4C123GH6PM). Board and chip facts come only from TI documents: the TM4C123GH6PM datasheet, the board user's guide (SPMU296) with its schematic, and the TM4C123x silicon errata. Name the document and section in the code comment or doc whenever a decision depends on a board or chip detail; never rely on "usual" Cortex-M or other-LaunchPad behaviour.

- **Identity check (Phase 0):** the silkscreen must read "Tiva C Series TM4C123G LaunchPad" (the older Stellaris LaunchPad EK-LM4F120XL looks the same but has an LM4F120H5QR); `test_base` prints DID0/DID1 over UART0 (part number and silicon revision). Record here → **Verified 2026-11-23:** board EK-TM4C123GXL REV B (silkscreen "Tiva C Series TM4C123G LaunchPad", R9/R10 fitted); chip marking unreadable; `test_base` read **DID0 = 0x18050102** (CLASS 0x05, MAJOR 1, MINOR 2 → die B2 = **silicon revision 7**, errata SPMZ849F Table 1) and **DID1 = 0x10A1606E** (PARTNO 0xA1 = TM4C123GH6PM, 64-pin).
- **Errata:** TI SPMZ849F (*TM4C123x Silicon Revisions 6 and 7*, rev. April 2016) applies. Before writing each MCAL driver, re-read its section and note the result in the driver header. Items that matter here (revision 7):
  - **ADC#08** — the ADC does **not sample** when the PIOSC (or MOSC) is both the system clock and the ADC clock. Affects the 16 MHz PIOSC default; decided in Section 11 item 7.
  - **ADC#14** — first two samples after enabling the ADC clock may be wrong: reset ADC0 with `SRADC` after enabling its clock, before configuring it.
  - **ADC#01** — never retrigger a sample sequencer before it finished. **ADC#07** — sequencer priority bug: use a single sequencer (SS3). **ADC#13** — glitch on PE3 when it is a GPIO; no effect when PE3 is AIN0 with a low source resistance (LM35 output is low-impedance).
  - **ELEC#05** — PIOSC may vary more than ±3 %: affects UART baud and tick accuracy while the PIOSC is the system clock (MOSC crystal is the fix).
  - **GPIO#01** — never use PC0/TCK as GPIO (already excluded). **GPIO#10** — fast edges (< 2 ns) on any pin can cause high current: keep relay/sensor wires short, common ground solid.
  - **SYSCTL#16** — rare LDO start-up failure on a non-monotonic power ramp: power-cycle if the board does not start. **SYSCTL#21** — `RESC` may not show the true reset cause.
  - **MEM#05** — never remove power or reset during a debug-port unlock (recovery, Section 7.1 *Flashing/recovery*).
  - UART: only UART#01 (SIR + µDMA, not used). SysTick: no advisory.
- **Power:** POWER SELECT switch on DEBUG, USB cable in the DEBUG port. The external 5 V supply never connects to the LaunchPad's VBUS/+5V pin; only GND is shared.
- **Fixed on-board wiring (from the schematic):** RGB LED PF1/PF2/PF3; SW1 PF4, SW2 PF0 (locked); UART0 PA0/PA1 → ICDI virtual COM; PC0–PC3 → ICDI JTAG/SWD. R9/R10 (0 Ω) tie PD0↔PB6 and PD1↔PB7, so those four pins are never used.
- **Header positions:** `docs/pin_map.md` gives the header and pin number on the board for PA2, PA3, PA4, PE3, PB0, PB1, 3V3 and GND, read from SPMU296, so wiring never depends on memory.
- **PB0/PB1 (HC-05):** these double as USB ID/VBUS pins on this chip; check their input-voltage limit in the datasheet before wiring and keep the HC-05 TXD level at 3.3 V (verify on the actual module).
- **Register header:** `firmware/lib/MCAL/tm4c123gh6pm.h` — TI's "TM4C123GH6PM Register Definitions", revision 1.0 of the Tiva Firmware Development Package (BSD licence, keep the TI notice), identical to the copy in the course labs (MD5 `0b0ca6b9b82c1704945a00e0cf693501`). Do not edit it; a newer copy (TivaWare 2.2.0.295, `SW-EK-TM4C123GXL`) replaces it only by decision.
- **Flashing/recovery:** on-board ICDI only. If the board stops accepting code, recover with a mass erase/unlock (TI LM Flash Programmer, *Other Utilities → Debug Port Unlock*) — record the exact procedure in `docs/toolchain.md`.

---

## 8. Bluetooth protocol (from the brief)

9600 baud, ASCII lines, newline-terminated.

| Direction | Message | Meaning |
|---|---|---|
| App → board | `LAMP:1` / `LAMP:0` | lamp relay on / off |
| App → board | `PLUG:1` / `PLUG:0` | plug relay on / off |
| App → board | `LIMIT:30` | temperature limit (whole number, °C) |
| App → board | `STATUS?` | ask for the full state |
| Board → app | `TEMP:27.5` | room temperature, every second |
| Board → app | `DOOR:OPEN` / `DOOR:CLOSED` | on every door change |
| Board → app | `ALARM:1` / `ALARM:0` | above the limit / back to or below it |
| Board → app | `ACK:LAMP:1` | confirms a command, repeats it |

The brief does not give the exact `STATUS?` reply. Section 11 sets the default.

---

## 9. Reliability extras that ARE allowed (cheap, interface-neutral)

- Relays forced OFF first thing after reset (SYS-02).
- Door switch: internal pull-up, debounce (e.g. state must be stable for 3 × 10 ms), report only changes.
- LM35: average of several samples; if readings jitter, a 100 nF capacitor at the ADC input plus averaging. Hardware ADC oversampling is allowed.
- Parser: fixed line buffer, overflow resync, tolerant of `\r`.
- Debug output on UART0 (not on the Bluetooth link).

Not allowed: new messages on the Bluetooth link, new pins (other than the bonus LCD pins of Section 7), anything that changes the protocol, features outside the brief (login, any display other than the bonus LCD, EEPROM, extra sensors…). Optional last-minute idea only if everything else is done and verified: store the limit in the Tiva's internal EEPROM.

---

## 10. Hardware safety and staged bring-up

- 220 V mains: wire with **everything unplugged**, mains side checked by the supervisor/an experienced person before the first power-up; use an enclosure or panel with covered terminals; no exposed mains screws.
- Stage 1: board + USB only (Phase 0 smoke test). Stage 2: add the external 5 V supply, HC-05, LM35, door switch, bonus LCD — low voltage only. Stage 3: relay modules switching a **low-voltage load** (LED + resistor or a 5 V buzzer on the contacts). Stage 4: only after Stage 3 passes completely, wire the mains side (lamp, plug) and run the acceptance test.
- Relay modules differ: many are **active-low**. The polarity is a `#define` in `RELAY_cfg.h`; "OFF" means whatever de-energises the relay. Verify with the module's LED before connecting any load. If a 3.3 V pin cannot drive the module, say so and propose the fix (module jumper/transistor) instead of changing the pin.
- Never feed 5 V into a Tiva pin. HC-05 data pins are 3.3 V; the LM35 output stays below 1.5 V in this range.
- Record every safety-relevant observation for the report ("Problems faced").

---

## 11. Open decisions — defaults to use unless the user says otherwise

1. **`STATUS?` reply format:** five lines, reusing existing messages, so the app needs no new parser: `LAMP:x`, `PLUG:x`, `DOOR:OPEN|CLOSED`, `TEMP:xx.x`, `ALARM:x`. No `ACK:` for `STATUS?` (the reply is the confirmation).
2. **Default limit before the app sets one:** 30 °C (the brief's example). `/* ASSUMPTION */`
3. **Unknown or malformed command:** ignored silently (no new message types on the link).
4. **Line terminator sent by the board:** `\n`; the board accepts `\n` and `\r\n`.
5. **Door polarity:** magnet near the sensor = circuit closed = pin low = door CLOSED. Confirm on the real sensor; it is one `#define`.
6. **Relay polarity:** active-low until the module is tested (Stage 3).
7. **System clock:** decided — 16 MHz (`SYSCLK_HZ`) from the **MOSC crystal (Y2)** as system clock, **PIOSC as ADC clock**, PLL bypassed but kept powered for the ADC (`docs/architecture.md` §3, decisions 7 and 24). With the PLL powered down the ADC never finishes a conversion on this board (measured with `test_mains/diag_adc.c`; [DS] §13.4.1); the PLL never clocks the CPU. Reason: errata ADC#08 stops the ADC when the same oscillator is system and ADC clock, and ELEC#05 allows > ±3 % PIOSC error. The PIOSC runs only from reset until `CLK_voidInit`.
8. **Limit range:** accept any integer that fits `s16`; reject non-numeric text.
9. **TEMP rounding:** truncate toward zero, one decimal.
10. **Toolchain:** decided — IAR EWARM only (Section 2).
11. **App tool:** the team's choice (MIT App Inventor with its Bluetooth client is the fastest for classic SPP; Android Studio if the team prefers). HC-05 is classic Bluetooth, not BLE.
12. **Alert on the app side:** visible on-screen alert plus optional sound/vibration (team's choice; not a firmware matter).

---

## 12. App track (parallel, owned by the app members)

The app only needs `docs/uart_protocol.md` frozen. It can be tested before the board exists with a Bluetooth serial terminal app on a second phone, or by pairing the HC-05 to a PC serial terminal. Keep the app source in `app/`. App tasks: pairing/connect screen, switches, status labels, limit input, alert, door log list with phone timestamps (persist the log if time allows), clean handling of disconnect/reconnect. The app must tolerate `\r\n` and partial lines.

---

## 13. Report, video and release

- `report/sections/` has one source file per report section (contributions, flowcharts, components, wiring, photos, problems/solutions); figures in `report/figures/`; the final PDF is built from them.
- Flowcharts: main program flow (init → loop → tasks), the protocol parser, the door debounce, the alarm logic. Draw them as proper diagrams from the real code.
- Wiring diagram and photos in `hardware/`. Keep a "problems and fixes" log from Phase 0 onward (`docs/problems_log.md`) — it becomes a report section for free.
- Demo video script: one scene per requirement in the order of Section 1, on the real prototype, with the phone screen visible. Rehearse from `test_plan.md`'s acceptance steps.
- Large media (video, raw photos) stay out of git (see `.gitignore`); keep a link or a copy in the release archive.

---

## 14. Team ownership

The previous project was solo. This one is a team of **5**, so parallel work needs **frozen interfaces and clear owners**. The APP layer is shared: R3 owns the APP headers, R3/R4/R5 each implement their own APP modules against them. The full division is `docs/ownership.md`; keep it and this table in step. All members build and test the hardware together; the role says who is responsible for (and named as author of) each area.

| Role | Owner | Owns |
|---|---|---|
| R1 Technical lead: architecture, MCAL, integration | Abdelrahman Sherif Medhat | `architecture.md`, `toolchain.md`, IAR project, `lib/Common/`, MCAL, `test_base`, `test_mcal`, `main.c`, `README.md`; reviews every PR |
| R2 Hardware + HAL + Bluetooth module | Omar Ashraf | `pin_map.md`, `hardware_safety.md`, `hardware/`, HAL (including the bonus `LCD`), `test_hal`, `test_lcd`, Bluetooth module bring-up; wiring, power, panel, mains safety |
| R3 SERVICE + protocol + PROTO/APPLIANCE | Zeyad Osama | `uart_protocol.md`, SERVICE, `RINGBUF`, APP headers, `PROTO`, `APPLIANCE`, `test_service`, `test_app` |
| R4 Android app + DOOR | Omar Ahmed | `app/` (Section 12), APP `DOOR` |
| R5 CLIMATE + test + report | Omar Khaled | APP `CLIMATE`, APP `DISPLAY` (bonus LCD rows), `test_plan.md` results, acceptance run, video, `report/`, `problems_log.md` |

Rules: a module's header (`.h`) is the contract — change it only by agreement; each member works on their own branch and opens a PR; R1 reviews before merge (a PR from R1 is reviewed by the owner of the area it touches). The `Author:` line of a new file names the owner of its area; names exactly as in this table.

---

## 15. Definition of done — checklist for every module and every layer

- [ ] Builds with zero warnings; test target and `app` target both build.
- [ ] Matches the conventions of Section 4.
- [ ] No blocking delays beyond Section 5; ISRs only set flags/move bytes.
- [ ] No register access or pin number in APP code; no pin number outside `_cfg.h`.
- [ ] ISR-shared variables are `volatile`, larger reads protected.
- [ ] Requirement IDs commented where implemented; assumptions marked.
- [ ] `docs/test_plan.md` has the bench steps for the module; the layer's test program covers it; the user ran it on the board and reported the result.
- [ ] Safety: no mains connected during any layer test.
- [ ] Docs are written as final reference, not as a work log; authors in file headers are real.
- [ ] (End of a phase or layer) `docs/phase_summaries/phase<N>_<name>.txt` written (Section 3, *Phase summary*) and part of the phase's PR.
