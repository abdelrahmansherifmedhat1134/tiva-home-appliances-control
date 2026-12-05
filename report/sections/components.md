# 4. List of Components

The bill of materials below lists all required course-brief parts along with the bench/panel passives verified during hardware bring-up (`hardware/components.md`, `docs/pin_map.md`).

## 4.1 Core System Parts

| Part | Qty | Exact Type / Rating | Role in System |
|---|---|---|---|
| TI LaunchPad | 1 | EK-TM4C123GXL (`TM4C123GH6PM`, silicon rev. 7) | Main bare-metal controller (`SYS-01`) |
| Bluetooth module | 1 | BLE serial module sold as "HC-05" (6-pin breakout, 5 V VCC, ~3.28 V TXD idle, 9600 8N1) | Wireless UART1 link to Android app (`COM-01`, `APP-06`) |
| Temperature sensor | 1 | LM35 / LM35DZ (TO-92, 10 mV/°C, 4–30 V supply) | Analog room temperature sensor on `PE3` (`TMP-01`, `TMP-02`) |
| Magnetic door switch | 1 | Two-wire reed switch + magnet (closed when magnet near) | Door open/closed sensor on `PA4` (`DOR-01`, `DOR-02`) |
| 2-channel 5 V relay module | 1 | Optocoupler-isolated, active-low, SRD-05VDC-SL-C (`10 A 250 VAC`) | Switches 220 V lamp (`PA2`) and 220 V plug (`PA3`) |
| External 5 V DC supply | 1 | `5 V DC`, `>= 1 A` (total module load ~250 mA) | Powers relay coils, LM35, and Bluetooth module |
| 220 V lamp + manual switch | 1 set | Mains lamp, holder, and wall-type manual switch | Controlled in parallel by lamp relay (`LMP-01`, `LMP-02`) |
| 220 V power socket + plug | 1 | Wall socket fed via mains plug and cable | Controlled in series on live wire by plug relay (`PLG-01`) |
| Mounting panel / enclosure | 1 | Panel board with covered mains terminal blocks | Houses hardware, hides wires, isolates mains screws |
| Android mobile phone | 1 | Android (API 24+) running Home Control (`app/`) | User interface, alert display, and timestamped door log |

## 4.2 Supporting Wiring & Conditioning Parts

| Part | Qty | Value / Rating | Purpose |
|---|---|---|---|
| USB A to Micro-B cable | 1 | Data-capable | Powers LaunchPad via `DEBUG` port; flashing & UART0 |
| Breadboard & jumper wires | 1 + ~30 | 830-point breadboard, male-female & male-male | Low-voltage interconnections and common ground bus |
| Series resistor (LM35 filter) | 1 | `280 Ω`, 1/4 W | Isolates LM35 output from wire capacitance (`PE3`) |
| Filter capacitor (LM35) | 1 | `2.65 µF`, `>= 16 V` | Low-pass filter from `PE3` side of `280 Ω` to GND (`fc ≈ 214 Hz`) |
| Supply bypass capacitor (LM35) | 1 | `100 nF` ceramic, `>= 16 V` | Placed directly across LM35 `+Vs` and `GND` pins |
| Mains wire & terminal blocks | ~3 m + ~4 | Insulated copper `>= 250 VAC`, covered screw blocks | Safe Stage 4 220 V lamp and socket connections |
| Stage 3 test loads (bench only) | 2 + 2 | 5 mm LEDs + `330 Ω` resistors | Safe 5 V low-voltage relay verification prior to mains |
