# Team ownership

Project: Home Appliances Control (CSE322, Fall 2026)
Author: Abdelrahman Sherif Medhat
Status: agreed role division for a team of five. Source for CLAUDE.md §14, the file headers (`Author:` = owner) and the report section "Contribution of each team member".

---

## 1. How the team works

All five members build and test the prototype together: assembling the panel, wiring the low-voltage parts, running the bench tests, the Stage 4 mains bring-up (with the supervisor) and recording the demo video. On top of that shared work, each member is **responsible** for one area: they write or maintain its files, are named as their author, keep its documentation current and answer for it in reviews.

Rules (CLAUDE.md §14):
- A module's header file (`.h`) is its contract. It changes only when its owner and the lead agree.
- Each member works on their own branch and opens a pull request. The lead reviews every PR before it is merged into `main`.
- The `Author:` line of every file names the owner of the area the file belongs to.
- Every member adds a line to `docs/problems_log.md` when something goes wrong and how it was fixed.

## 2. Roles

| # | Role | Member | Owns (files and documents) | Requirements |
|---|---|---|---|---|
| R1 | **Technical lead: firmware architecture, MCAL and integration** | **Abdelrahman Sherif Medhat** | `docs/architecture.md`, `docs/toolchain.md`, IAR project and startup/linker files, `lib/Common/`, MCAL (`CLK`, `GPIO`, `UART`, `ADC`, `SYSTICK`, `NVIC`), `test_mains/test_base.c`, `test_mains/test_mcal.c`, `src/APP/main.c` (integration), `README.md`. Reviews and merges every PR. | SYS-01…04, COM-01 (driver level), TMP-01 (ADC) |
| R2 | Hardware and HAL | _Member 2 — name to be filled in_ | `docs/pin_map.md`, `docs/hardware_safety.md`, `hardware/` (wiring diagram, photos), HAL (`RELAY`, `DOORSW`, `LM35`, `LED`, `BT`), `test_mains/test_hal.c`. Panel, enclosure, power and mains-safety checklist. | SYS-02, LMP-02, PLG-01 (wiring), DOR-01, TMP-01, COM-01 |
| R3 | Services, application firmware and protocol | _Member 3 — name to be filled in_ | `docs/uart_protocol.md`, SERVICE (`SCHED`, `CMD`, `MAVG`, `FMT`) and `lib/Common/RINGBUF`, APP (`APPLIANCE`, `DOOR`, `CLIMATE`, `PROTO`), `test_mains/test_service.c`, `test_mains/test_app.c`. | LMP-01, PLG-01, DOR-02, TMP-02, LIM-01, LIM-02, COM-02…04 |
| R4 | Android app | _Member 4 — name to be filled in_ | `app/` (whole project): connection, switches, door and temperature display, limit and alert, door log. | APP-01…06, DOR-03, LIM-03 |
| R5 | Test, video and report | _Member 5 — name to be filled in_ | `docs/test_plan.md` (bench results), acceptance run, demo-video script and recording, `report/` (sections, figures, flowcharts, final PDF), `docs/problems_log.md` (collects the entries). | DEL-01…03, every AT-* step |

A pull request from R1 is reviewed by the owner of the area it touches (for example R3 for a change to `main.c` that calls the APP modules).

## 3. Shared work (all members)

| Activity | Lead for it | Done by |
|---|---|---|
| Panel assembly and low-voltage wiring (Stages 2–3) | R2 | all |
| Mains wiring (Stage 4), checked by the supervisor | R2 | all, never alone |
| Layer bench tests (`test_plan.md` §2–5) | owner of the layer | all |
| Acceptance test and demo video | R5 | all |
| Problems log entries | R5 | all |
| Report proof-reading | R5 | all |

## 4. Where this division appears

- CLAUDE.md §14 (ownership table).
- `Author:` line in every firmware and document file.
- Pull requests: the owner opens, R1 reviews.
- Report: `report/sections/contributions.md`.
