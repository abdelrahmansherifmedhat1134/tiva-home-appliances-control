# Contribution of each team member

<!-- Report section. Source of the role division: docs/ownership.md. Keep both in step. -->

The prototype was built by a team of five. Each member was responsible for one area of the project, wrote or maintained its files and is named as their author. On top of that, every member took part in the shared work listed at the end of this section.

## Team and roles

The roles follow the path of a command through the system: the board's base drivers, the hardware and its drivers, the firmware logic and protocol, the phone app, and finally testing and documentation.

| Member | Role |
|---|---|
| Abdelrahman Sherif Medhat | Technical lead: firmware architecture, MCAL and integration |
| Omar Ashraf | Hardware and HAL |
| Zeyad Osama | Services, application firmware and protocol |
| Omar Ahmed | Android app |
| Omar Khaled | Test, video and report |

## Abdelrahman Sherif Medhat: technical lead

- Firmware architecture and layer design (`docs/architecture.md`).
- IAR toolchain setup, project, start-up and linker files (`docs/toolchain.md`).
- MCAL drivers: clock, GPIO, UART, ADC, SysTick and NVIC, with their test program.
- Board bring-up and silicon-errata analysis, including the clock choice that keeps the ADC working.
- Integration of `main.c`.
- Review and merge of every pull request.

## Omar Ashraf: hardware and HAL

- Pin map, wiring, power and grounding (`docs/pin_map.md`).
- HAL drivers: relays, door switch, LM35, onboard LED and Bluetooth module, with their test program.
- Panel and enclosure.
- Mains-safety checklist and staged bring-up (`docs/hardware_safety.md`).

## Zeyad Osama: services, application firmware and protocol

- Bluetooth protocol specification shared by the board and the app (`docs/uart_protocol.md`).
- Service modules: scheduler, command parser, moving average and number formatting.
- Application modules: lamp and plug, door, climate (temperature, limit, alarm) and protocol replies.
- Service and application test programs.

## Omar Ahmed: Android app

- Android app in Kotlin (`app/`): Bluetooth connection, lamp and plug switches that follow the board's confirmation, live door and temperature display, limit setting with an on-screen alert, and a door log stamped with the phone's clock that is kept after the app closes.
- Support for both Bluetooth types. The project's module is a Bluetooth Low Energy module sold as "HC-05", so the app connects over BLE to such modules and over classic Bluetooth to a genuine HC-05.
- Main-screen design laid out like a wall switch panel, with light and dark modes.
- Unit tests for the message parser, line handling and door-log rules.
- Automatic build of the installable APK on GitHub, published on the repository's Releases page.

## Omar Khaled: test, video and report

- Test plan and bench results (`docs/test_plan.md`).
- Final acceptance test.
- Demo-video script and recording.
- Report assembly, figures and flowcharts.
- Problems log (`docs/problems_log.md`).

## Shared work

Every member took part in these activities. The lead for each organised it.

| Activity | Lead |
|---|---|
| Panel assembly and low-voltage wiring | Omar Ashraf |
| Mains wiring, checked by the supervisor, never done alone | Omar Ashraf |
| Bench tests of each firmware layer | Owner of that layer |
| Acceptance test and demo video | Omar Khaled |
| Problems log entries | Omar Khaled |
| Report proofreading | Omar Khaled |
