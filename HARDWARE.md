# NightHub hardware notes

Facts checked on the actual board, plus decisions that add to `SPEC.md`.

## Board

| Item | Value |
|---|---|
| Chip | ESP32-S3, revision 0.2 |
| Flash / PSRAM | 16 MB / 8 MB (likely an N16R8 module; PSRAM not yet tested) |
| **Onboard LED** | **GPIO 48**, one addressable RGB LED, confirmed with `../LedTest` |
| USB for flashing and logs | The direct USB port (USB Serial/JTAG) |

Do not flash through the CH343 (UART) port: larger transfers from this Mac get corrupted with the built-in macOS driver.

## Prototype wiring

Planned pins. **Not yet tested with real parts.**

| Board pin | Connects to |
|---|---|
| GPIO 4 | Strip A data in (DIN), through a 330 ohm resistor |
| GPIO 5 | Strip B data in (DIN), through a 330 ohm resistor |
| GPIO 6 | PIR output |
| GND | Common ground: 5 V supply, both strips and PIR |

- **Strips:** 5 V and GND straight from the 5 V supply, not through the board. Resistor (220-470 ohm is fine) close to the first pixel. A 470-1000 uF capacitor, rated 10 V or more, across 5 V and GND at each strip; the striped leg goes to GND.
- **PIR:** if it is an HC-SR501, power it from 5 V. Before connecting its output to GPIO 6, measure it while triggered: it must be no more than 3.3 V.
- **Board power:** use USB for now. **Do not connect the supply's 5 V to the board's 5V pin while USB is plugged in**, only GND.

## Pins to avoid

- **GPIO 48:** onboard LED
- **GPIO 19, 20:** direct USB port
- **GPIO 35, 36, 37:** used by the PSRAM on N16R8 modules

## Status LED decision (adds to SPEC.md section 5.3)

During setup/pairing, the onboard LED and both WS2812B strips show the same status, such as flashing blue. At all other times, status appears on the onboard LED only. The strips are off during an OTA update. See `docs/PLAN.md` section 4.
