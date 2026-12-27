# 2. Contribution of Each Team Member

<!-- Report section. Source of the role division: docs/ownership.md. Keep both in step. -->

The prototype was built by a team of five. The work was divided so that every member owns a part of the technical work (firmware, hardware or software) as well as a share of the testing and documentation. Each member wrote or maintained the files of their area and is named as their author. Every member also took part in the shared work listed at the end of this section.

## 2.1 Overview

Table 3 summarises the work of each member.

**Table 3.** Work of each team member

| Member | Technical work | Testing and documentation |
|---|---|---|
| Abdelrahman Sherif Medhat | Firmware architecture, MCAL drivers, toolchain, integration | Architecture and toolchain documents, MCAL test program, README, review of every pull request |
| Omar Ashraf | HAL drivers including the bonus LCD, wiring and power, Bluetooth module bring-up | Pin map, safety checklist, HAL and LCD test programs, wiring diagram |
| Zeyad Osama | Bluetooth protocol, service modules, command handling, lamp and plug logic | Protocol specification, service and application test programs |
| Omar Ahmed | Android app (classic and BLE), door logic | App unit tests, door checks in the application test |
| Omar Khaled | Temperature, limit and alarm logic, LCD screen content (bonus) | Test plan and acceptance test, demo video, report assembly |

## 2.2 Firmware Layers and Their Owners

The firmware is built in four layers. Table 4 shows who wrote each part, so the technical work of every member can be traced in the code.

**Table 4.** Firmware modules and their owners

| Layer | Modules | Owner |
|---|---|---|
| MCAL (chip drivers) | Clock, GPIO, UART, ADC, SysTick, interrupts | Abdelrahman Sherif Medhat |
| HAL (board parts) | Relays, door switch, LM35, onboard LED, Bluetooth module, LCD (bonus) | Omar Ashraf |
| SERVICE (helpers) | Scheduler, command parser, moving average, number formatting | Zeyad Osama |
| APP (behaviour) | `PROTO` (commands and replies), `APPLIANCE` (lamp and plug) | Zeyad Osama |
| APP (behaviour) | `DOOR` (door events) | Omar Ahmed |
| APP (behaviour) | `CLIMATE` (temperature, limit, alarm), `DISPLAY` (LCD rows, bonus) | Omar Khaled |
| Integration | `main.c`, full build | Abdelrahman Sherif Medhat |

## 2.3 Abdelrahman Sherif Medhat: architecture, MCAL and integration

- Firmware architecture and layer design.
- IAR toolchain setup, project, start-up and linker files.
- MCAL drivers (clock, GPIO, UART, ADC, SysTick, interrupts) and their test program.
- Board bring-up and silicon-errata analysis, including the clock choice that keeps the ADC working.
- Integration of `main.c`, the full application build and its memory figures.
- Review and merge of every pull request.

## 2.4 Omar Ashraf: hardware, HAL and Bluetooth module

- Pin map, wiring, power and grounding.
- HAL drivers for the relays, door switch, LM35, onboard LED and Bluetooth module, and their test program.
- Bonus LCD driver and its test program.
- Bring-up of the Bluetooth module, a Bluetooth Low Energy module sold as "HC-05": baud rate and settings checked and recorded.
- Wiring diagram, panel and enclosure.
- Mains-safety checklist and staged bring-up.

## 2.5 Zeyad Osama: protocol, services and command handling

- Bluetooth protocol specification shared by the board and the app.
- Service modules: scheduler, command parser, moving average and number formatting.
- The interfaces (header files) of all application modules, so the three APP owners could work in parallel.
- `PROTO`: reading commands, sending confirmations, the status reply and the periodic temperature report.
- `APPLIANCE`: switching the lamp and plug relays, with both off at start-up.
- Service and application test programs.

## 2.6 Omar Ahmed: Android app and door logic

- Android app in Kotlin: Bluetooth connection, lamp and plug switches that follow the board's confirmation, live door and temperature display, limit setting with an on-screen alert, and a door log stamped with the phone's clock that is kept after the app closes.
- Support for both Bluetooth types: the project's module turned out to be a BLE module sold as "HC-05", so the app connects over BLE to such modules and over classic Bluetooth to a genuine HC-05.
- Main-screen design laid out like a wall switch panel, with light and dark modes.
- App unit tests and the automatic build of the installable APK on GitHub.
- `DOOR`: turning debounced door changes into `DOOR:OPEN` and `DOOR:CLOSED` events, and its checks in the application test.

## 2.7 Omar Khaled: climate logic, testing and report

- `CLIMATE`: the averaged temperature, the user's limit and the alarm that is sent only when it changes, and its automatic check in the application test.
- `DISPLAY`: the two text rows of the bonus LCD.
- Test plan, bench results and the final acceptance test.
- Demo-video script and recording.
- Report assembly and figures.

## 2.8 Shared Work

Every member took part in the activities of Table 5. The lead organised each one.

**Table 5.** Shared activities and their leads

| Activity | Lead |
|---|---|
| Panel assembly and low-voltage wiring | Omar Ashraf |
| Mains wiring, checked by the supervisor, never done alone | Omar Ashraf |
| Bench tests of each firmware layer | Owner of that layer |
| Flowcharts: each owner drew their own modules from the real code | Omar Khaled (assembled) |
| Acceptance test and demo video | Omar Khaled |
| Problems log entries | Omar Khaled |
| Report proofreading | Omar Khaled |
