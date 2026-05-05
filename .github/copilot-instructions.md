# Copilot Instructions

## Build & Flash

```bash
pio run                                        # Build
pio run --target upload                        # Flash to device
pio run --target upload && pio device monitor  # Flash + serial monitor
pio run --target clean                         # Clean build artifacts
pio device monitor                             # Serial monitor (115200 baud)
```

There are no tests or linters configured.

## Architecture

Single-file Arduino firmware (`src/main.cpp`) for an **ESP32-S3 DevKit C-1** that drives a physical puzzle/game device. The main loop is non-blocking, using `millis()`-based timing instead of `delay()`.

### Hardware peripherals

| Peripheral | Interface | Notes |
|---|---|---|
| 3 buttons (red/yellow/green) | Single analog pin (GPIO 8) | Resistor ladder — each button produces a distinct ADC range |
| 4× WS2812B LEDs | FastLED on GPIO 48 | Chase effect, solid colors, success/fail feedback |
| TM1637 4-digit display | CLK 45 / DIO 38 | Shows counter value or code entry digits |
| KY-040 rotary encoder | CLK 12 / DT 10 / SW 16 | Digit selection for code entry; counter mode otherwise |
| RGB LED (common anode) | GPIO 15/7/6 | Active-LOW: `LOW` = on, `HIGH` = off |
| Relay | GPIO 47 | Currently initialized LOW (off) |
| Piezo buzzer | GPIO 2 | Sounds on yellow button press |

### Key program states

1. **Idle** — buttons trigger LED colors, buzzer, and RGB feedback
2. **Code entry** — activated by long-pressing green (≥1 s). Rotary encoder selects digits on the TM1637; encoder button advances to next digit. Correct code (`1234`) lights LEDs green, wrong code lights red
3. **Result display** — 2-second timeout, then returns to idle

## Conventions

- **Language**: Code comments and Serial output are in German
- **Pin definitions**: All `#define`d at the top of `main.cpp` with `PIN_` prefix
- **Timing**: All animations and debouncing use `millis()` — never use `delay()` in `loop()`
- **Button reading**: Analog thresholds (e.g., `RED_LO`/`RED_HI`) detect which button is pressed on a shared analog pin. Adjust these ranges if the resistor ladder changes
- **RGB LED polarity**: Common-anode, so logic is inverted — `LOW` turns a color on
- **Backup files**: `*.cpp.bak` and `*.cpp.disabled` in `src/` are prior iterations, not part of the build
