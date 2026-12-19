# Toolchain

Status: final (matches integrated Phase 3 project). Reference for building, flashing and debugging the firmware.

## 1. Tools

| Tool | Version | Use |
|---|---|---|
| IAR Embedded Workbench for Arm (EWARM) | 9.10.1 (IDE), `iarbuild` 9.0.4.7242, full licence | Compile, link, flash, debug. The only firmware toolchain. |
| TI Stellaris ICDI drivers | 2.2.1.0 | USB drivers of the on-board debugger: ICDI JTAG/SWD (WinUSB), DFU (WinUSB), virtual COM port (usbser). |
| Serial terminal | any (IAR Terminal I/O is not used) | UART0 output, 115200 8N1, on the LaunchPad virtual COM port (COM9 on the development PC). |
| Antigravity IDE + clangd 22.1.6 | optional | Code reading/editing with diagnostics. Not used to build. |
| Android Studio or MIT App Inventor | team choice | The Android app (`app/`), outside IAR. |

## 2. Firmware project

- Workspace `firmware/home_ctrl.eww`, project `firmware/home_ctrl.ewp` (debugger settings in `home_ctrl.ewd`).
- Device: **TexasInstruments TM4C123GH6PM**. Debugger driver: **TI Stellaris** (on-board ICDI). Flash loader: `FlashTC4_H6_o.board` (256 KB).
- Startup and linker files: `firmware/startup/startup_ewarm.c` (vector table, `Reset_Handler` → IAR `__iar_program_start` → `main`), `firmware/startup/tm4c123gh6pm.icf` (flash 256 KB at `0x0000_0000`, SRAM 32 KB at `0x2000_0000`, 2 KB stack, no heap).
- Include paths: `lib/Common`, `lib/Common/RINGBUF`, `lib/MCAL` (vendor header), one folder per MCAL module (`lib/MCAL/CLK`, `GPIO`, `NVIC`, `SYSTICK`, `UART`, `ADC`) and one folder per HAL module (`lib/HAL/LED`, `RELAY`, `DOORSW`, `LAMPSW`, `LM35`, `BT`, `LCD`). The same list is in `firmware/compile_flags.txt` for clangd.
- Source exclusion: the MCAL and RINGBUF `.c` files are built in `app`, `test_mcal`, `diag_adc` and `test_hal`, and excluded from `test_base` and `spike` (those two are register-level and define their own `SysTick_Handler`). The HAL `.c` files are built in `app` and `test_hal` only; `LCD.c` (bonus) in `app` and `test_lcd` only.
- Compiler: language conformance **Standard** (IAR extensions off; only `startup_ewarm.c` enables them with `#pragma language=extended`), warnings are errors, diagnostic `Pe001` suppressed (the unedited vendor header `tm4c123gh6pm.h` has no newline at its end; in "Strict" conformance this is an error that cannot be suppressed). Linker: warnings are errors. No semihosting.
- Build configurations (each compiles only its own `main` file; output in `firmware/build/<configuration>/`):

| Configuration | Main file | Purpose |
|---|---|---|
| `app` | `src/APP/main.c` | The application, without the bonus LCD. |
| `app_lcd` | `src/APP/main.c` | The application with the bonus LCD: clone of `app` with the preprocessor symbol `APP_LCD_ENABLE=1`, which adds `LCD_voidInit`/`LCD_voidTask` and `DISPLAY` to `main.c`; `DISPLAY.c` is built only here. |
| `test_base` | `test_mains/test_base.c` | Phase 0 board smoke test. |
| `spike` | `test_mains/spike_blink.c` | Phase 0 toolchain spike (PF1 blink). |
| `test_mcal` | `test_mains/test_mcal.c` | MCAL bench test T-MCAL-01 … 11 (`test_plan.md` §2); options cloned from `test_base`. |
| `diag_adc` | `test_mains/diag_adc.c` | ADC clock diagnostic: tries five ADC clock set-ups and prints the registers (found that the ADC needs the PLL powered, architecture.md decision 24). |
| `diag_lm35` | `test_mains/diag_lm35.c` | LM35 / PE3 diagnostic: PE3 to GND, PE3 to 3.3 V, then the live LM35 in bursts or 1 Hz continuous windows (found the LM35 output filter, `problems_log.md` 2026-12-05). |
| `test_hal` | `test_mains/test_hal.c` | HAL bench test T-HAL-01 … 11 (`test_plan.md` §4), run by stage (start menu: all, or Stage 1, 2 or 3); options cloned from `test_mcal`. |
| `test_lcd` | `test_mains/test_lcd.c` | Bonus LCD bench test T-LCD-01 … 08 (`test_plan.md` §4.1); options cloned from `test_hal`; builds what `test_hal` builds plus `LCD.c`, with `test_lcd.c` as its main file. |
| `test_service` | `test_mains/test_service.c` | SERVICE layer bench test (T-SRV-01..09). |
| `test_app` | `test_mains/test_app.c` | APP layer bench test (T-APP-01..12). |
| `test_<layer>` | `test_mains/test_<layer>.c` | One per layer, added with the layer. |

## 3. Build

From the IDE: select the configuration in the Workspace pane, then *Project → Make* (F7).

From the command line (PowerShell, repository root):

```powershell
& 'C:\Program Files\IAR Systems\Embedded Workbench 9.0\common\bin\iarbuild.exe' firmware\home_ctrl.ewp -build test_base -log warnings
```

Replace `test_base` with `app`, `spike` or `test_<layer>`. `-build` is incremental; `-make` builds all out-of-date files; `-clean` removes outputs. The result ends with `Total number of errors: 0` / `Total number of warnings: 0`. Flash and RAM use is at the end of `firmware/build/<configuration>/List/<configuration>.map`.

## 4. Flash and run

1. USB cable in the **DEBUG** port, POWER SELECT switch on **DEBUG**.
2. Open `firmware/home_ctrl.eww`, select the configuration.
3. *Project → Download and Debug* (Ctrl+D): IAR builds if needed, programs the flash and stops at `main`.
4. *Debug → Go* (F5) to run; *Debug → Stop Debugging* (Ctrl+Shift+D) to leave. The program stays in flash and runs after a reset.

## 5. Serial monitor

Open the LaunchPad virtual COM port (Device Manager: "Stellaris Virtual Serial Port (COMx)") at 115200 baud, 8 data bits, no parity, 1 stop bit, no flow control, in any terminal (PuTTY, Tera Term, the Arduino serial monitor, …). Close the terminal before unplugging the board.

## 6. Editor (optional)

Antigravity with the clangd extension. `firmware/compile_flags.txt` gives clangd the target and include paths, so headers resolve without a build database. clangd checks with Clang rules, not IAR rules; the IAR build is the reference. The PlatformIO extension is not used by this project.

## 7. Recovering a board that does not accept code

Symptoms: IAR cannot connect to the target, or the download fails although the USB devices are present.

1. Close IAR and any program using the board, unplug and replug the USB cable, try again.
2. If it still fails: TI **LM Flash Programmer** (do not unplug or reset the board while the unlock runs: errata MEM#05 says the device can be left non-functional) → *Configuration*: "TM4C123G LaunchPad"; *Other Utilities* → **Debug Port Unlock** (Tiva C / TM4C) → follow the prompts (hold RESET when asked, power-cycle). This mass-erases the flash and unlocks the debug port.
3. Flash again from IAR.

## 8. Common errors and fixes

| Message | Cause | Fix |
|---|---|---|
| `Error[Pe001]: last line of file ends without a newline` (in `tm4c123gh6pm.h`) | Language conformance set to "Strict" | Keep conformance "Standard" with `Pe001` suppressed (Section 2). Never edit the vendor header. |
| Download works but nothing runs; wrong flash size | Device selected as TM4C123GE6PM (copied lab project) | *Options → General Options → Target*: TM4C123GH6PM. |
| Interrupt never runs; debugger stops in `Default_Handler` | Handler name differs from the vector table name | Use the exact name from `startup/startup_ewarm.c` (e.g. `SysTick_Handler`, `UART1_Handler`). |
| No text in the terminal | Wrong COM port or baud | Check Device Manager for the COM number; 115200 8N1. |
| No text in the terminal although the board was flashed | Another build configuration (e.g. `spike`) was active when flashing; the file open in the editor does not choose what is built | Select the configuration in the Workspace pane drop-down, then Ctrl+D. |
