# Contribution of each team member

<!-- Report section. Source of the role division: docs/ownership.md. Keep both in step. -->

The prototype was built by a team of five. All members took part in assembling and wiring the panel, running the bench tests, the mains bring-up under the supervisor's check, and recording the demo video. In addition, each member was responsible for one area of the project, as listed below.

| Member | Role | Main contributions |
|---|---|---|
| Abdelrahman Sherif Medhat | Technical lead: firmware architecture, MCAL and integration | Firmware architecture and layer design; IAR toolchain, project, start-up and linker files; MCAL drivers (clock, GPIO, UART, ADC, SysTick, NVIC) and their test program; board bring-up and silicon-errata analysis (clock choice for the ADC); integration of `main.c`; review of every pull request. |
| Omar Ashraf | Hardware and HAL | Pin map and wiring; power and grounding; relay, door-switch, LM35, LED and HC-05 drivers and their test program; panel and enclosure; mains-safety checklist and staged bring-up. |
| Zeyad Osama | Services, application firmware and protocol | Bluetooth protocol specification; scheduler, command parser, moving average and number formatting; lamp/plug, door, climate and protocol application modules; service and application test programs. |
| Omar Ahmed | Android app | Android app: Bluetooth connection, lamp and plug switches, door and temperature display, limit setting and alert, door log with phone timestamps. |
| Omar Khaled | Test, video and report | Test plan and bench results, acceptance test, demo-video script and recording, report assembly, flowcharts and problems log. |
