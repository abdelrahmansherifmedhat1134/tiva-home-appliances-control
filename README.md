# Home Appliances Control (CSE322, Fall 2026)

Bluetooth-controlled home-appliance prototype built on a **TI EK-TM4C123GXL LaunchPad** (`TM4C123GH6PM`, silicon revision 7) with an **HC-05** Bluetooth module and an **Android app** (`app/`). Bare-metal C firmware in four layers drives two 220 V relay channels (lamp and power plug), reads a magnetic door switch, and samples an LM35 temperature sensor over a 1 ms SysTick cooperative super-loop.

---

## Features and Requirements

| Feature | Summary | Requirement IDs |
|---|---|---|
| **220 V lamp control** | Switched from the app via `LAMP:1` / `LAMP:0` (`PA2` relay) **and** from the wall switch, which is read at low voltage on `PA7`: lamp = app XOR switch, so either side can always turn the lamp on or off. The relay alone switches the lamp, so the firmware reports the real lamp state, and a flip of the wall switch is sent to the app as `LAMP:x` (team change to the brief's parallel wiring, [decision 47](docs/architecture.md)). | `REQ-LMP-01`, `REQ-LMP-02` |
| **220 V power plug control** | Switched from the app via `PLUG:1` / `PLUG:0` (`PA3` relay). Relay contacts are wired in **series** with the live wire so OFF cuts mains power to the socket. | `REQ-PLG-01` |
| **Door status & log** | Magnetic reed switch on `PA4` with internal pull-up and 30 ms debounce (3 × 10 ms). Emits `DOOR:OPEN` / `DOOR:CLOSED` on every change; the Android app logs each event with the phone's clock timestamp. | `REQ-DOR-01`, `REQ-DOR-02`, `REQ-DOR-03` |
| **Room temperature** | LM35 sensor on `PE3` (`AIN0`, `ADC0`), sampled every 100 ms and averaged over 10 samples. Emits `TEMP:<t>` (one decimal, °C) every 1 s. | `REQ-TMP-01`, `REQ-TMP-02` |
| **Temperature limit & alert** | App sets whole-degree threshold via `LIMIT:<n>` (default 30 °C). Board emits `ALARM:1` when temperature > limit and `ALARM:0` when ≤ limit, on change and immediately on limit update; app displays an alert. | `REQ-LIM-01`, `REQ-LIM-02`, `REQ-LIM-03` |
| **LCD temperature display (bonus)** | 16×2 character LCD on a 4-bit parallel bus (`PA5` RS, `PA6` E, `PC4`–`PC7` D4–D7, no I2C) shows the temperature, limit and alarm state, refreshed every second, through a non-blocking driver. Designed in [docs/architecture.md](docs/architecture.md); driver and display module are being built. | `REQ-LCD-01` … `REQ-LCD-04` |
| **Safe start & non-blocking timing** | Both relays start OFF from reset before any interrupt is enabled (`RELAY_voidInit` immediately after `CLK_voidInit`); no blocking waits occur after initialisation. | `REQ-SYS-02`, `REQ-SYS-03` |

---

## Hardware and Pin Map

All external modules run from an **external 5 V supply (≥ 1 A)** whose GND connects to the LaunchPad GND (`J2.1` or `J3.2`). Never connect the external 5 V rail to the LaunchPad 5 V pin (`J3.1`); the LaunchPad is powered via its `DEBUG` USB port (`POWER SELECT` on `DEBUG`).

| Component | Module Pin | TM4C123 Pin | Header | Notes |
|---|---|---|---|---|
| Lamp relay module | `IN1` | `PA2` | `J2.10` | Active-low, push-pull output; safe-start OFF at reset |
| Plug relay module | `IN2` | `PA3` | `J2.9` | Active-low, push-pull output; safe-start OFF at reset |
| Magnetic door switch | Wire A (other to GND) | `PA4` | `J2.8` | Input with internal pull-up; magnet near = low = `CLOSED` |
| Manual lamp switch (lamp XOR) | Wire A (other to GND) | `PA7` | `J1.10` | Input with internal pull-up, 30 ms debounce; low voltage only, no mains on this switch |
| LM35 temperature sensor | `OUT` | `PE3` (`AIN0`) | `J3.9` | Required filter: `280 Ω` series at LM35 `OUT`, `2.65 µF` from `PE3` side to GND, `100 nF` across `+Vs`/`GND` |
| HC-05 Bluetooth | `TXD` | `PB0` (`U1Rx`) | `J1.3` | 9600 8N1; TXD idle measured at ~3.28 V (≤ 3.6 V pin limit), wired directly |
| HC-05 Bluetooth | `RXD` | `PB1` (`U1Tx`) | `J1.4` | 3.3 V logic from LaunchPad |
| Character LCD 16×2 (bonus) | `RS`, `E` | `PA5`, `PA6` | `J1.8`, `J1.9` | 3.3 V logic into a 5 V HD44780 LCD; `RW` tied to GND (write-only) |
| Character LCD 16×2 (bonus) | `D4`–`D7` | `PC4`–`PC7` | `J4.4`–`J4.7` | 4-bit mode; `D0`–`D3` not connected; contrast from a 10 kΩ potentiometer on `V0` |
| On-board RGB LED (blue) | — | `PF2` | — | 1 s heartbeat toggle in `app` |

See [docs/pin_map.md](docs/pin_map.md) for header tables and wiring notes, and [docs/hardware_safety.md](docs/hardware_safety.md) for mains safety rules and staged bring-up checks.

---

## Firmware Architecture

The firmware is bare-metal, register-level Standard C arranged in four strict layers plus shared utilities:

```
APP      main.c   APPLIANCE   DOOR   CLIMATE   PROTO
SERVICE  SCHED    CMD         MAVG   FMT               (hardware-free)
HAL      RELAY    DOORSW      LAMPSW LM35      LED       BT
MCAL     CLK      GPIO        UART   ADC       SYSTICK   NVIC
Common   std_types.h   Bit_math.h   SYS_cfg.h   RINGBUF
```

- **Clocking (`CLK`):** 16 MHz MOSC crystal (`SYSCLK_HZ = 16000000`) for CPU, UART, and SysTick; PIOSC for `ADC0` (errata `ADC#08` workaround, PLL bypassed and kept powered for ADC conversions).
- **Scheduler (`SCHED` + `SYSTICK`):** 1 ms SysTick interrupt drives a cooperative super-loop in [firmware/src/APP/main.c](firmware/src/APP/main.c):
  - `10 ms`: `DOOR_voidTask()`, `PROTO_voidTask()` (UART1 RX/TX ring buffers, command parsing, `ACK:`, `DOOR:`, `ALARM:`, `STATUS?`)
  - `100 ms`: `CLIMATE_voidSampleTask()` (collects `LM35` sample into 10-point `MAVG` and starts next conversion)
  - `1 s`: `CLIMATE_voidSecondTask()`, `PROTO_voidSecondTask()` (computes average, evaluates alarm, sends `TEMP:xx.x`, toggles blue LED)

See [docs/architecture.md](docs/architecture.md) for module APIs, state machines, design decisions, and memory figures, and [docs/uart_protocol.md](docs/uart_protocol.md) for the complete Bluetooth ASCII line protocol.

---

## Build and Flash (Firmware)

Toolchain: **IAR Embedded Workbench for Arm (EWARM) 9.10** (full licence). Project: `firmware/home_ctrl.ewp`, workspace: `firmware/home_ctrl.eww`.

### Command line (PowerShell, repository root)

```powershell
& 'C:\Program Files\IAR Systems\Embedded Workbench 9.0\common\bin\iarbuild.exe' firmware\home_ctrl.ewp -build app -log warnings
```

Expected output ends with `Total number of errors: 0` and `Total number of warnings: 0`.

### IAR IDE (flash & run)

1. Connect the LaunchPad USB cable to the **DEBUG** port with **POWER SELECT** on **DEBUG**.
2. Open `firmware/home_ctrl.eww` and select configuration **`app`** in the Workspace drop-down.
3. Click **Project → Download and Debug** (`Ctrl+D`), then **Debug → Go** (`F5`) (or **Stop Debugging** `Ctrl+Shift+D` and press **RESET**).

Other available IAR build configurations (`test_app`, `test_service`, `test_hal`, `test_mcal`, `test_base`, `diag_adc`, `diag_lm35`, `spike`) and recovery steps are documented in [docs/toolchain.md](docs/toolchain.md).

---

## Android App

The Android project (`com.cse322.homecontrol`, Kotlin, `minSdk = 24`) is in [`app/`](app/).

- **Install prebuilt APK:** Download `HomeControl.apk` from the repository's GitHub Releases (`main-latest` tag) directly on an Android phone and install it.
- **Build from source:** Open `app/` in Android Studio (or run `./gradlew assembleDebug` inside `app/`) and deploy to a physical Android phone over USB debugging (Bluetooth SPP requires real hardware).
- **Pairing & protocol:**
  1. Pair the phone with the HC-05 in Android Bluetooth settings (factory PIN typically `1234`).
  2. Open **Home Control**, grant Bluetooth permissions, and select the paired HC-05 (supports classic SPP UUID `00001101-0000-1000-8000-00805F9B34FB` with RFCOMM channel 1 fallback, plus BLE serial modules).
  3. On connection the app sends `STATUS?` and the configured `LIMIT:<n>`, then processes newline-terminated (`\n` / `\r\n`) ASCII messages at 9600 baud 8N1 (`TEMP:`, `DOOR:`, `ALARM:`, `ACK:LAMP:`, `ACK:PLUG:`, `ACK:LIMIT:`).

---

## Team

| Role | Member | Code | Owns |
|---|---|---|---|
| R1 Technical lead: architecture, MCAL, integration | Abdelrahman Sherif Medhat | `2300100` | `architecture.md`, `toolchain.md`, IAR project, `lib/Common/`, MCAL, `test_base`, `test_mcal`, `main.c`, `README.md`; reviews every PR |
| R2 Hardware + HAL + Bluetooth module | Omar Ashraf Abdelhamed | `2301056` | `pin_map.md`, `hardware_safety.md`, `hardware/`, HAL, `test_hal`, Bluetooth module bring-up; wiring, power, panel, mains safety |
| R3 SERVICE + protocol + `PROTO` / `APPLIANCE` | Zeyad Osama Mohamed | `2300678` | `uart_protocol.md`, SERVICE, `RINGBUF`, APP headers, `PROTO`, `APPLIANCE`, `test_service`, `test_app` |
| R4 Android app + `DOOR` | Omar Ahmed Hassan | `2300206` | `app/`, APP `DOOR` |
| R5 `CLIMATE` + test + report | Omar Khaled Abdelaty | `2300366` | APP `CLIMATE`, `test_plan.md` results, acceptance run, video, `report/`, `problems_log.md` |

---

## Demo Video and Technical Report

- **Demo Video:** [Demo_Video/project_demo.mp4](Demo_Video/project_demo.mp4)
- **Technical Report (PDF):** [report/Home_Appliances_Control_Report.pdf](report/Home_Appliances_Control_Report.pdf)

---

## Repository Structure and Documentation

```
.
├── app/                        # Android Studio Kotlin project
├── Demo_Video/                 # Prototype demonstration video (project_demo.mp4)
├── docs/                       # Design specifications, test plan, logs, phase summaries
├── firmware/
│   ├── lib/
│   │   ├── Common/             # std_types.h, Bit_math.h, SYS_cfg.h, RINGBUF
│   │   ├── MCAL/               # CLK, GPIO, UART, ADC, SYSTICK, NVIC, tm4c123gh6pm.h
│   │   ├── HAL/                # RELAY, DOORSW, LAMPSW, LM35, LED, BT, LCD
│   │   └── Service/            # SCHED, CMD, MAVG, FMT
│   ├── src/APP/                # main.c, APPLIANCE, DOOR, CLIMATE, PROTO
│   ├── startup/                # startup_ewarm.c, tm4c123gh6pm.icf
│   └── test_mains/             # Per-layer bench tests and diagnostics
├── hardware/                   # Component list, wiring diagrams, prototype photos
├── report/                     # Technical report sections, SVG figures, and PDF report
└── README.md
```

### Documentation Index

| Document | Contents |
|---|---|
| [docs/architecture.md](docs/architecture.md) | Layers, module APIs, timing model, state machines, memory figures, design decisions |
| [docs/pin_map.md](docs/pin_map.md) | Fixed pin map, LaunchPad header positions, voltage limits, wiring & filter details |
| [docs/uart_protocol.md](docs/uart_protocol.md) | 9600 baud ASCII protocol grammar, timing, overload rules, example sessions |
| [docs/hardware_safety.md](docs/hardware_safety.md) | 220 V mains rules, low-voltage rules, 4-stage bring-up, recorded hardware checks |
| [docs/test_plan.md](docs/test_plan.md) | Bench test steps (`test_base` through `AT-01..12`) and requirement traceability |
| [docs/toolchain.md](docs/toolchain.md) | IAR EWARM 9.10 setup, build/flash commands, board recovery, common errors |
| [docs/ownership.md](docs/ownership.md) | Detailed team role and PR workflow rules |
| [docs/problems_log.md](docs/problems_log.md) | Chronological log of hardware/firmware problems, root causes, and fixes |
| `docs/phase_summaries/` | Plain-text phase handoff summaries (`phase1_design.txt`, `phase2_*.txt`, `phase3_integration.txt`) |
