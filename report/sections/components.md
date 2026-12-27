# 4. List of Components

The bill of materials below lists all required course parts along with the bench/panel passives verified during hardware bring-up (`hardware/components.md`, `docs/pin_map.md`).

Prices are unit prices in Egyptian pounds (EGP), taken from the online listings of Egyptian electronics stores in December 2026 (Section 4.4). They are a snapshot: shop prices change often, so they show the order of cost, not a quote. "n/a" = no Egyptian store listing was found for that exact part.

## 4.1 Core System Parts

Table 6 lists the parts the project cannot work without.

**Table 6.** Core system parts

| Part | Qty | Exact Type / Rating | Role in System | Unit price (EGP) | Store |
|---|---|---|---|---|---|
| TI LaunchPad | 1 | EK-TM4C123GXL (`TM4C123GH6PM`, silicon rev. 7) | Main bare-metal controller (`SYS-01`) | 2,200 | Ekostra (other shops 2,400–3,000) |
| Bluetooth module | 1 | BLE serial module sold as "HC-05" (6-pin breakout, 5 V VCC, ~3.28 V TXD idle, 9600 8N1) | Wireless UART1 link to Android app (`COM-01`, `APP-06`) | 195 | Ampere Electronics, Makers Electronics, Free Electronic |
| Temperature sensor | 1 | LM35 / LM35DZ (TO-92, 10 mV/°C, 4–30 V supply) | Analog room temperature sensor on `PE3` (`TMP-01`, `TMP-02`) | 70 | Makers Electronics, Electra Store |
| Magnetic door switch | 1 | Two-wire reed switch + magnet (closed when magnet near), MC-38 type | Door open/closed sensor on `PA4` (`DOR-01`, `DOR-02`) | 65 | Ampere Electronics, Flux Electronix |
| 2-channel 5 V relay module | 1 | Optocoupler-isolated, active-low, SRD-05VDC-SL-C (`10 A 250 VAC`) | Switches 220 V lamp (`PA2`) and 220 V plug (`PA3`) | 60 | Baymax e-store, Amazon.eg |
| External 5 V DC supply | 1 | `5 V DC`, `>= 1 A` (total module load ~250 mA); 5 V 2 A adapter | Powers relay coils, LM35, and Bluetooth module | 70 | Ekostra |
| 220 V lamp + manual switch | 1 set | Mains lamp, holder, and wall-type manual switch | Controlled in parallel by lamp relay (`LMP-01`, `LMP-02`) | ≈ 80 (LED bulb 55 + switch 25; holder n/a) | Venus catalogue, Bticino price list |
| 220 V power socket + plug | 1 | Wall socket fed via mains plug and cable | Controlled in series on live wire by plug relay (`PLG-01`) | ≈ 9 (socket; plug and cable n/a) | Bticino price list |
| Mounting panel / enclosure | 1 | Panel board with covered mains terminal blocks | Houses hardware, hides wires, isolates mains screws | n/a | team-made |
| Android mobile phone | 1 | Android (API 24+) running Home Control (`app/`) | User interface, alert display, and timestamped door log | — | team member's own phone |

## 4.2 Supporting Wiring & Conditioning Parts

Table 7 lists the wiring, filter and test parts.

**Table 7.** Supporting wiring and conditioning parts

| Part | Qty | Value / Rating | Purpose | Unit price (EGP) | Store |
|---|---|---|---|---|---|
| USB A to Micro-B cable | 1 | Data-capable | Powers LaunchPad via `DEBUG` port; flashing & UART0 | 45 (often included with the LaunchPad) | Noon Egypt |
| Breadboard & jumper wires | 1 + ~30 | 830-point breadboard, male-female & male-male | Low-voltage interconnections and common ground bus | 45 + 30 per set of 40 wires | Ekostra (MB102), Electrolik |
| Series resistor (LM35 filter) | 1 | `280 Ω`, 1/4 W | Isolates LM35 output from wire capacitance (`PE3`) | 0.25 | Ekostra |
| Filter capacitor (LM35) | 1 | `2.65 µF`, `>= 16 V` | Low-pass filter from `PE3` side of `280 Ω` to GND (`fc ≈ 214 Hz`) | n/a | — |
| Supply bypass capacitor (LM35) | 1 | `100 nF` ceramic, `>= 16 V` | Placed directly across LM35 `+Vs` and `GND` pins | 2.50 | Electrolik |
| Mains wire & terminal blocks | ~3 m + ~4 | Insulated copper `>= 250 VAC`, covered screw blocks | Safe Stage 4 220 V lamp and socket connections | ≈ 15 per m (1.5 mm² El Sewedy, from the 100 m roll price) + 4.50 per block | Souq Led price list, Ampere Electronics |
| Stage 3 test loads (bench only) | 2 + 2 | 5 mm LEDs + `330 Ω` resistors | Safe 5 V low-voltage relay verification prior to mains | LED n/a + 0.25 per resistor | Ekostra |

## 4.3 Bonus: LCD Display

Table 8 lists the parts added for the bonus display.

**Table 8.** Parts of the bonus LCD display

| Part | Qty | Value / Rating | Purpose | Unit price (EGP) | Store |
|---|---|---|---|---|---|
| Character LCD 16×2 | 1 | "1602", HD44780-compatible, 5 V, parallel (no I2C board) | Shows temperature, limit and alarm (`LCD-01`…`03`) | 55 | Ampere Electronics (Ekostra 70) |
| Potentiometer 10 kΩ | 1 | Trimmer, linear | LCD contrast (V0) | 5.50 | Microohm Electronics |
| 74HCT245 (only if needed) | 0–1 | Octal buffer at 5 V | Only if the LCD does not accept 3.3 V logic | 23 (74245, DIP-20) | Microohm Electronics |

**Approximate total:** about **2,965 EGP** for the parts with a price above (the LaunchPad is about three quarters of it), or about **3,025 EGP** with the bonus LCD. Not included: the phone, the panel, the lamp holder, the mains plug and cable, the 2.65 µF capacitor and the LEDs.

## 4.4 Price Sources (December 2026)

- LaunchPad: [Ekostra](https://ekostra.com/product/ti-launchpad-tiva-c-ek-tm4c123gxl-evaluation-kit/), [Microohm](https://microohm-eg.com/product/launch-pad-ek-tm4c123gxl-tiva-c/), [Amazon.eg](https://www.amazon.eg/-/en/LaunchPad-Tiva-EK-TM4C123GXL-Evaluation-Kit/dp/B0FDGMBGYJ)
- HC-05: [Ampere Electronics](https://ampere-electronics.com/product/hc-05-bluetooth-module-serial-ttl/), [Makers Electronics](https://makerselectronics.com/product/bluetooth-module-hc-05/), [Free Electronic](https://free-electronic.com/product/bluetooth-module-hc-05-6pin-button/)
- LM35: [Makers Electronics](https://makerselectronics.com/product/lm35dz-temperature-sensor-original/), [Electra Store](https://electra.store/products/lm35-precision-centigrade-temperature-sensor)
- Door switch: [Ampere Electronics](https://ampere-electronics.com/product/mc-38-magnetic-switch-door-sensor/), [Flux Electronix](https://fluxelectronix.com/shop/mc-38-magnetic-switch-door-sensor/)
- Relay module: [Baymax e-store](https://www.baymax-estore.com/product/5v-2-channel-relay-module/), [Amazon.eg](https://www.amazon.eg/-/en/Relay-2-Channel-Module-5V/dp/B0B6RMP52S)
- 5 V adapter: [Ekostra](https://ekostra.com/product/5v-2a-power-adapter-with-dc-plug/)
- Lamp, switch, socket: [Venus catalogue](https://live-prices.net/%D9%83%D8%AA%D8%A7%D9%84%D9%88%D8%AC-%D8%A3%D8%B3%D8%B9%D8%A7%D8%B1-%D9%85%D9%81%D8%A7%D8%AA%D9%8A%D8%AD-%D9%88-%D9%84%D9%85%D8%A8%D8%A7%D8%AA-%D9%81%D9%8A%D9%86%D9%88%D8%B3/), [switch price list 2026](https://www.pricesworld.net/%D8%A7%D8%B3%D8%B9%D8%A7%D8%B1-%D9%85%D9%81%D8%A7%D8%AA%D9%8A%D8%AD-%D8%A7%D9%84%D9%83%D9%87%D8%B1%D8%A8%D8%A7%D8%A1)
- USB cable: [Noon Egypt](https://www.noon.com/egypt-en/micro-usb-data-sync-charging-cable-white/ZF1DB8CF0AA15DBBC2E1BZ/p/)
- Breadboard and jumpers: [Ekostra](https://ekostra.com/product/mb102-830-points-breadboard/), [Electrolik](https://electrolik-eg.com/product-category/cables/wires/)
- Resistors: [Ekostra](https://ekostra.com/product/100-ohm-1-4-watt-4pcs/); 100 nF capacitor: [Electrolik](https://electrolik-eg.com/product/ceramic-capacitor-100nf-250v-104-2-pcs/)
- Mains wire: [Souq Led El Sewedy price list](https://souqled.com/pricelistelsewedey/); terminal blocks: [Ampere Electronics](https://ampere-electronics.com/product/pluggable-terminal-block-2-pin/)
- LCD: [Ampere Electronics](https://ampere-electronics.com/product/1602-lcd-display-blue-backlight-16x2-character/), [Ekostra](https://ekostra.com/product/lcd1602-parallel-lcd-display-with-blue-backlight/); potentiometer and 74245: [Microohm](https://microohm-eg.com/product/potentiometer-10k-ohm-3-pin/), [Microohm 74 series](https://microohm-eg.com/product-category/electronic-components/ics/74-series/)
