# Bluetooth protocol

Project: Home Appliances Control (CSE322, Fall 2026)
Author: Zeyad Osama
Status: frozen interface for the firmware and the Android app. Changes only by team agreement.

The message set is fixed by the course brief (one test rig checks every team). This document adds the exact formats and the behaviour the brief leaves open; those points are marked **(design decision)** and listed in `architecture.md` §9.

---

## 1. Link

| Item | Value |
|---|---|
| Module | HC-05, classic Bluetooth serial port profile (SPP), not BLE |
| Board side | UART1: PB0 = U1Rx ← HC-05 TXD, PB1 = U1Tx → HC-05 RXD |
| Format | 9600 baud, 8 data bits, no parity, 1 stop bit, no flow control |
| Character set | ASCII, upper case as written below; case-sensitive |
| Line end sent by the board | `\n` (0x0A) **(design decision)** |
| Line end accepted by the board | `\n` or `\r\n`; `\r` is ignored anywhere |

## 2. Messages

### 2.1 App → board

| Message | Meaning | Board reply |
|---|---|---|
| `LAMP:1` / `LAMP:0` | lamp relay on / off | `ACK:LAMP:1` / `ACK:LAMP:0` after the relay is switched |
| `PLUG:1` / `PLUG:0` | plug relay on / off | `ACK:PLUG:1` / `ACK:PLUG:0` after the relay is switched |
| `LIMIT:<n>` | set the temperature limit to `<n>` °C (whole number) | `ACK:LIMIT:<n>`, then `ALARM:x` at once if the alarm state changes with the new limit |
| `STATUS?` | ask for the full state | five lines (Section 2.3), no `ACK:` **(design decision)** |

### 2.2 Board → app

| Message | When |
|---|---|
| `TEMP:<t>` | every second. `<t>` = average temperature, one decimal, e.g. `TEMP:27.5`, `TEMP:9.0`, `TEMP:-0.4` |
| `DOOR:OPEN` / `DOOR:CLOSED` | on every debounced door change (not at start-up **(design decision)**) |
| `ALARM:1` | the temperature went above the limit |
| `ALARM:0` | the temperature returned to the limit or below |
| `ACK:<command>` | confirms a valid `LAMP`, `PLUG` or `LIMIT` command; `<command>` is the received line exactly as received, without `\r` **(design decision)** |

### 2.3 `STATUS?` reply **(design decision)**

Five lines, in this order, each in the same format as the normal message:

```
LAMP:<0|1>
PLUG:<0|1>
DOOR:<OPEN|CLOSED>
TEMP:<t>
ALARM:<0|1>
```

`LAMP` and `PLUG` report the **relay** state. Since the lamp XOR (`architecture.md` decision 47) the lamp relay is the only path to the lamp, so `LAMP:x` is also the real lamp state.

**`LAMP:x` without a request (decision 47).** When the manual wall switch toggles the lamp, the board sends the same `LAMP:1` / `LAMP:0` line as in the `STATUS?` reply, within 10 ms of the debounced flip, so the app's lamp switch follows the wall switch. It is the only line of the `STATUS?` reply that is also sent on its own; no new message type is added.

## 3. Values

| Field | Format | Rule |
|---|---|---|
| relay value | `0` or `1` | exactly one character |
| limit `<n>` | optional `-`, then 1 to 5 digits | must fit `s16` (−32768 … 32767) **(design decision)**; default before the first `LIMIT:` is **30** |
| temperature `<t>` | optional `-`, integer part without leading zeros (at least one digit), `.`, one digit | average of the last 10 samples taken every 100 ms; truncated toward zero to 0.1 °C |
| alarm | `0` or `1` | `1` when `temperature > limit`, `0` when `temperature ≤ limit`; compared in tenths of a degree |

## 4. Board receive rules

1. Bytes are collected until `\n`. `\r` is dropped. An empty line is ignored.
2. A line is at most **31 characters** (`CMD_LINE_SIZE` 32 including the terminator). A longer line is discarded up to and including its `\n`; the next line is read normally (resync).
3. A line is valid only if it matches one of the forms in Section 2.1 exactly: no spaces, no lower case, no extra characters, no `+` sign.
4. An invalid line (unknown command, bad value, out-of-range limit) is **ignored silently**: no reply, no state change **(design decision)**.
5. Commands are handled in the order received, within 10 ms of their `\n` arriving.

## 5. Timing

| Item | Value |
|---|---|
| `TEMP:` period | 1 s ± 1 ms (crystal-based tick); the first `TEMP:` about 1 s after reset |
| Command → `ACK:` | ≤ 10 ms processing + transmission time (about 1 ms per character at 9600 baud) |
| Door change → `DOOR:` | 30 ms debounce + ≤ 10 ms |
| `LIMIT` → `ALARM:` (if it changes) | sent right after the `ACK:LIMIT:` line |
| Temperature crossing → `ALARM:` | at the next 1 s evaluation, right after that second's `TEMP:` line |

Ordering guarantees: an `ACK:` is sent after its command took effect; a `TEMP:` line is sent before the `ALARM:` it causes; door changes are sent in the order they happened.

## 6. Buffers and overload

- Board receive buffer: 64 bytes (about 65 ms of continuous input at 9600 baud).
- Board transmit buffer: 128 bytes. A line that does not fit is dropped whole, never cut **(design decision)**. In normal use the board sends ≤ 60 bytes per second; overload happens only if the app sends `STATUS?` many times per second. The app sends `STATUS?` only on connect (and optionally on user refresh).

## 7. Example sessions

Connect, ask the state, switch the lamp, set a limit below the room temperature:

```
app → board   STATUS?
board → app   LAMP:0
              PLUG:0
              DOOR:CLOSED
              TEMP:26.3
              ALARM:0
app → board   LAMP:1
board → app   ACK:LAMP:1
board → app   TEMP:26.3
app → board   LIMIT:25
board → app   ACK:LIMIT:25
              ALARM:1
board → app   TEMP:26.4
app → board   LIMIT:30
board → app   ACK:LIMIT:30
              ALARM:0
```

Door opened and closed:

```
board → app   DOOR:OPEN        (app stores: DOOR:OPEN, phone time 14:02:11)
board → app   TEMP:26.4
board → app   DOOR:CLOSED      (app stores: DOOR:CLOSED, phone time 14:02:13)
```

Invalid input (all ignored, no reply): `lamp:1`, `LAMP:2`, `LAMP: 1`, `LIMIT:abc`, `LIMIT:40000`, `HELLO`, a 40-character line.

## 8. App-side requirements (for the app owners)

1. Connect to the paired HC-05 over classic Bluetooth SPP (UUID `00001101-0000-1000-8000-00805F9B34FB`), then send `STATUS?` and the user's limit (`LIMIT:<n>`) (APP-06).
2. Send each command as one line ending in `\n` (`\r\n` also accepted).
3. Read the input stream as lines: buffer partial data until `\n`, drop `\r`, ignore unknown lines.
4. Update the lamp/plug switches from `ACK:` and from the `STATUS?` reply, not from the button press alone.
5. Show the temperature from each `TEMP:` line (APP-03).
6. On `ALARM:1` show the alert; on `ALARM:0` clear it (APP-04, LIM-03).
7. On every `DOOR:` line, add an entry with the **phone's** current date and time to the door log and show the list (APP-05, DOR-03). The `STATUS?` reply uses the same `DOOR:` format, so the app logs a `DOOR:` line only when it **differs from the last door state the app knows**; the first state after connecting only sets the label. (The board never sends two equal `DOOR:` events in a row, so no real change is lost.)
8. On disconnect, show it, keep the log, and allow reconnect; after reconnect send `STATUS?` again.
