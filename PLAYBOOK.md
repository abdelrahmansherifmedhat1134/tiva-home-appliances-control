# PLAYBOOK — how to run this project with Claude Code

This is the human-side guide. `CLAUDE.md` is what Claude reads; this file is what **you** read: how to run the sessions, what to paste, what to check, and the lessons from the ATmega32 smart-home project so this one is at least as good.

---

## 1. The ten habits that made the last project work

1. **Gated phases.** Phase 0 (environment) → 1 (design docs) → 2 (layers) → 3 (integration). Claude stops at each gate and you approve. Never let it skip ahead.
2. **Design before code.** The architecture, pin map, protocol and test plan were written and approved first. Almost every later bug was found by comparing code against those documents.
3. **Bottom-up layers, one session per layer.** MCAL → HAL → SERVICE → APP. A short, focused session is cheaper and more accurate than one huge chat.
4. **A test program per layer.** `[PASS]`/`[FAIL]` lines over the serial port and a status LED. You run it on the board and paste back the output. "It compiles" is never "it works".
5. **Requirement IDs everywhere.** Every requirement has an ID, appears in a code comment, in the test plan, and in the coverage table. The instructor can pick any requirement and you can show the code and the test.
6. **No blocking delays.** Tick + flags + non-blocking state machines. This is the thing instructors ask about most.
7. **Assumptions are written down.** Anything the brief does not say is marked `/* ASSUMPTION */` and listed. You can explain every choice.
8. **Isolate, then fix.** When the 7-segment display failed, a small bench isolated the cause before the design changed. Do the same for any hardware problem.
9. **Docs as final reference.** Write them as "how the system works", not "what we did today". The cleanup of work-log wording cost a whole extra round last time.
10. **Honest numbers.** Every number in the README (flash, RAM, test count, tag count) is checked against the code before it is published.

---

## 2. Mistakes to avoid (all happened last time)

| What happened | How to avoid it |
|---|---|
| The simulation blinked an LED: `main.c` had never been changed, because the PR was not merged and the wrong branch was checked out | Before every test: `git branch`, `git pull`, confirm which IAR build configuration you flashed |
| A test reported a failure, but the test itself was wrong (its own output filled the TX buffer) | Ask "is the test or the driver wrong?" before touching a driver |
| `git add` run from inside a subfolder with a full path from the repo root | Open the terminal **at the repo root** and use paths from there |
| Docs said "Claude did X", `CLAUDE.md` sat in the repo, authors were wrong in file headers | Docs are final-reference style from day one; headers name the real author. This `CLAUDE.md` is written neutrally, so it can stay in the repo (teammates need it too); if you want it hidden at the end, move its content to `docs/specification.md` as last time |
| A hardware design (multiplexed display) was kept too long | If a part fails twice, build a one-part bench; if the bench fails, change the design |
| README claimed "78 steps" while the real number was 130 | Update numbers from the source files, not from memory |
| Video and large files hit upload limits | Keep large media out of git; use a link or the release archive |

Hardware-specific traps for **this** board (real hardware, no simulator): GPIO needs its clock enabled and a short wait before the first access; `PA4` needs the internal pull-up; relay modules are usually active-low; the relay can click at power-up if the pin is configured in the wrong order; all grounds must be common; the LM35 is noisy without averaging; HC-05 is classic Bluetooth (not BLE) and some apps cannot see it.

---

## 3. Setting up Claude Code for this project

1. Create the repo from the project folder (`git init`, push to GitHub, make the first commit only after Claude asked and you agreed).
2. Open the folder in the Claude desktop app, Code tab, Local. Use **plan/ask mode while designing (Phase 1)** and a mode that lets Claude edit files without asking each time while implementing, so you review at the **layer gates** instead of every edit.
3. Start **one new chat per phase / per layer**. Paste the matching prompt from Section 4. Do not carry a long chat across layers.
4. Model: use the strongest model for Phase 1 (design) and for debugging; a faster model is fine for routine layer code if you review the output.
5. Keep `CLAUDE.md` lean. It is read at the start of every session, so every extra line costs tokens in every chat. Put long explanations here in `PLAYBOOK.md` instead.

---

## 4. Prompt templates

Replace the text in `<…>`. Each starts a **new chat**.

### Phase 0 — environment
```
Read CLAUDE.md fully, then docs/course_brief_home_appliances_control.pdf.
We are in Phase 0. The toolchain is IAR EWARM (CLAUDE.md Section 2): create the IAR project skeleton,
fill Section 4 of CLAUDE.md, and write test_mains/test_base.c
(clock, RGB LED blink, UART0 print at 115200, SysTick counter).
Build it, tell me exactly how to flash it and what I should see, then stop and wait.
```

### Phase 1 — design
```
Read CLAUDE.md fully and the course brief. We are in Phase 1 (docs only, no firmware).
Write docs/architecture.md, pin_map.md, uart_protocol.md, test_plan.md, hardware_safety.md
as in CLAUDE.md Section 3. Include state machines for every APP module and a traceability
table (requirement ID -> modules -> bench steps). List every open decision from Section 11
with your recommendation. Stop for my approval.
After approval, write docs/phase_summaries/phase1_design.txt (CLAUDE.md Section 3, Phase summary).
```

### Phase 2 — a layer (repeat for MCAL, HAL, SERVICE, APP)
```
Read CLAUDE.md fully and docs/architecture.md, pin_map.md, test_plan.md.
We are in Phase 2, layer <MCAL | HAL | SERVICE | APP>. Implement the modules of this layer one at a time
(write -> build -> fix -> short summary), then write test_mains/test_<layer>.c with its IAR build configuration.
Follow the conventions in Section 4 exactly and the definition of done in Section 15.
Finish with the exact 3-line instruction (build command, file to flash, what to watch).
After the bench results are in, write docs/phase_summaries/phase2_<layer>.txt
(CLAUDE.md Section 3, Phase summary) and put it in the layer's PR.
Do not start the next layer.
```

### Review a finished layer (new chat, fresh eyes)
```
Read CLAUDE.md. Review the <layer> layer on branch <branch> against docs/architecture.md and
test_plan.md: spec compliance, hidden bugs, convention drift, ISR/shared-variable safety,
blocking code, missing requirement IDs. Report findings ranked by severity; fix nothing yet.
```

### A hardware or test failure
```
Layer <x> test on the real board failed. Here is the UART0 output: <paste>.
Wiring right now: <describe or paste a photo>. What I did: <steps>. What I expected: <…>.
First decide whether the test or the driver is wrong, and propose the smallest bench test to isolate the cause
before changing any design.
```
What to paste: the **whole** serial output (not a screenshot of a part), a photo of the wiring, the test file header, and the exact board/module (relay module model, which LED lit).

### Integration and acceptance (Phase 3)
```
Read CLAUDE.md and all docs. Phase 3: write main.c (init order, interrupts, super-loop only), build the app target,
update architecture.md and test_plan.md to match the real code, write README.md. Then give me the acceptance
script: every requirement, in order, with what I do on the phone and what I must see.
After the acceptance run, write docs/phase_summaries/phase3_integration.txt (CLAUDE.md Section 3, Phase summary).
```

### Pull requests
```
The <layer> layer is approved. Create branch <name>, commit once per module with clear messages,
push and open a PR. Do not push to main.
```

---

## 5. What YOU must check at every gate

- **Phase 0:** the board flashes, the RGB LED blinks, the PC terminal shows the counter.
- **Phase 1:** read the pin map against the brief's table character by character; read the protocol table against the brief; check that no module exists without a requirement.
- **Each layer:** run the test program, paste the output, and tick each bench step in `test_plan.md`. Look at the code for any `while` that waits on hardware.
- **Before mains:** Stage 3 (low-voltage load on the relay contacts) passed completely; a supervisor checked the mains wiring.
- **Phase 3:** run the acceptance script on the phone, then **record the video right away from the same script** (keep spare time for a second take).

---

## 6. Time plan (work backwards from Week 13)

| Share of the time | Work |
|---|---|
| ~10 % | Phase 0 and Phase 1 (design approved, protocol frozen, app work can start) |
| ~30 % | MCAL and HAL with bench tests, Stage 1–3 of hardware bring-up |
| ~20 % | SERVICE and APP |
| ~10 % | Integration and acceptance on the phone, then mains (Stage 4) |
| ~15 % | App polish, report, flowcharts, photos |
| ~15 % buffer | Video re-takes, problems found late, submission packaging |

Record the demo video **at least three days before the deadline**.

---

## 7. Working as a team

- Freeze `docs/uart_protocol.md` first, so firmware and app people never block each other.
- Each member owns modules (see `CLAUDE.md` Section 14) and works on their own branch; the architecture owner reviews PRs.
- Keep `docs/problems_log.md` — every member adds a line when something goes wrong and how it was fixed. It becomes the report section "Problems faced and solutions".
- The report needs each member's contribution: let git history and the ownership table be the source of truth.

---

## 8. Interview and viva preparation

Be ready to answer, from your own code: why the SysTick handler only sets flags; what a callback is and why MCAL uses one; how the vector table finds the handler; how the UART baud is computed from the clock and the actual error; ADC resolution and the LM35 scaling (`adc × 3300 / 4096`); why integer maths; how the door switch is debounced; how the parser survives garbage and long lines; what happens at power-up to the relays and why; how the alarm avoids repeated messages; what would break if the loop blocked for 50 ms. Use the mock-viva method: Claude asks one question at a time, you answer, it grades you.

---

## 9. Final repository polish (do it as you go, not at the end)

README with the architecture picture, a "run it" section, the verification table (requirement → steps → result), the team and course credit; docs with "Status: final"; the release with the firmware image, the app, and the report PDF; a short demo GIF in the README and the full video as a link.
