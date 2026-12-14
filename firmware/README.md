# Shelf firmware (ESP32)

Firmware of the smart shelf main board (ESP32-DevKitC, PCB rev 1.1). It reads
the RFID reader and the five pressure sensors, drives the LED strip and talks
to the backend only over MQTT, as specified in [`docs/mqtt-protocol.md`](../docs/mqtt-protocol.md).

## Structure

| Path | Contents |
| --- | --- |
| `include/config.h` | Pinout, FSR thresholds, LED brightness, timing |
| `include/secrets.example.h` | Template of the Wi-Fi and broker settings |
| `lib/shelf_core/` | Hardware-independent logic: FSR debounce and hysteresis, RFID repeat filter, MQTT topics and payloads, LED frame parsing |
| `src/led_strip.*` | WS2812B strip: shows the server frame, blinking, power-on test |
| `src/fsr_bank.*` | Samples the FSR channels (ADC1) |
| `src/rfid_reader.*` | MFRC522 reader: tag polling, health check |
| `src/shelf_link.*` | Wi-Fi and MQTT state machine with back-off, Last Will |
| `src/main.cpp` | Wiring of the modules and the serial console |
| `test/test_shelf_core/` | Unit tests of `lib/shelf_core` (run on the PC) |

The main loop never blocks on `delay()`: every module is a `millis()` state
machine, so the LEDs keep blinking and the sensors keep reporting while the
network reconnects.

## Pinout

| Function | GPIO |
| --- | --- |
| LED strip data (via level shifter and 330 Ω) | 13 |
| RC522 SDA (CS) / SCK / MISO / MOSI / RST | 5 / 18 / 19 / 23 / 22 |
| FSR channels 0–4 (slots 1–5) | 34 / 35 / 32 / 33 / 36 |

## Building and flashing

Requirements: [PlatformIO](https://platformio.org/) (VS Code extension or `pip install platformio`).

1. Copy `include/secrets.example.h` to `include/secrets.h` and fill in the
   Wi-Fi network (2.4 GHz) and the IP address of the computer running
   `docker compose`. `secrets.h` is ignored by git.
2. Connect the ESP32 by USB. If the module sits on the main board, remove
   the level shifter module first (silkscreen: *REMOVE MODULE FOR USB*).
3. Build, flash and open the serial console:

   ```sh
   pio run -e esp32dev -t upload
   pio device monitor
   ```

On power-up every LED lights white in turn, then the whole strip shows red,
green and blue. This checks the strip wiring and the colour order without
the network.

## Serial console

115200 baud; type a command and press Enter.

| Command | Effect |
| --- | --- |
| `help` | List of commands |
| `status` | Network state, IP, RSSI, RC522 version, FSR values and states |
| `fsr` | Live printout of the five FSR values every 250 ms (type again to stop) |
| `ledtest` | Runs the LED test again |
| `reboot` | Restarts the ESP32 |

## Calibrating the pressure sensors

The thresholds in `include/config.h` depend on the sensors, the divider
resistors and the weight of the books.

1. Type `fsr` and note the values of an empty slot and of a slot holding
   the lightest book.
2. Set `kFsrOnThreshold` a bit below the lightest book, and `kFsrOffThreshold`
   clearly above the empty slot. The gap between them (hysteresis) prevents
   flicker when a book wobbles.
3. Flash again and check with `status` that all five slots switch reliably.

## Unit tests

The logic in `lib/shelf_core` has no hardware dependencies and is tested on
the PC with Unity:

```sh
pio test -e native
```

This needs a host C++ compiler (`g++`). Without one, run the tests in Docker:

```sh
docker run --rm -v "$PWD:/src:ro" python:3.12-slim sh -c \
  "apt-get update -qq && apt-get install -y -qq g++ && pip install -q platformio && \
   cp -r /src /fw && cd /fw && rm -rf .pio && pio test -e native"
```

## API documentation

All modules carry Doxygen comments. To generate the HTML reference, run
from the repository root (output: `docs/doxygen/html/index.html`, ignored by git):

```sh
doxygen docs/doxygen/Doxyfile
```
