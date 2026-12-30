# Shelf firmware (ESP32)

Firmware of the smart shelf main board (ESP32-DevKitC, PCB rev 1.1). It reads
the RFID reader and the five pressure sensors, drives the LED strip and talks
to the backend only over MQTT, as specified in [`docs/mqtt-protocol.md`](../docs/mqtt-protocol.md).

## Structure

| Path | Contents |
| --- | --- |
| `include/config.h` | Pinout, FSR thresholds, LED brightness, timing |
| `include/secrets.example.h` | Optional built-in defaults of the network settings |
| `lib/shelf_core/` | Hardware-independent logic: FSR debounce and hysteresis, RFID repeat filter, MQTT topics and payloads, LED frame parsing, validation of the network settings |
| `src/led_strip.*` | WS2812B strip: shows the server frame, blinking, power-on test |
| `src/fsr_bank.*` | Samples the FSR channels (ADC1) |
| `src/rfid_reader.*` | MFRC522 reader: tag polling, health check |
| `src/shelf_link.*` | Wi-Fi and MQTT state machine with back-off, Last Will |
| `src/settings_store.*` | Network settings in the ESP32 flash (NVS) |
| `src/setup_portal.*` | Setup access point with a settings page for a phone |
| `src/ota_updater.*` | Firmware updates over Wi-Fi (ArduinoOTA) |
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

1. Connect the ESP32 by USB. If the module sits on the main board, remove
   the level shifter module first (silkscreen: *REMOVE MODULE FOR USB*).
2. Build, flash and open the serial console:

   ```sh
   pio run -e esp32dev -t upload
   pio device monitor
   ```

   If the upload stops with `Wrong boot mode detected` or keeps printing
   `Connecting....`, the module does not enter the download mode by itself
   (common on cheaper DevKitC clones). Hold **BOOT** while `Connecting...` is
   shown, tap **EN** once if it still does not start, and release BOOT when
   `Writing at 0x...` appears. Later updates can go over Wi-Fi (see OTA below).

   If `pio` is not recognised in PowerShell, add it to the path of the
   current session: `$env:Path += ";$env:USERPROFILE\.platformio\penv\Scripts"`.

On power-up every LED lights white in turn, then the whole strip shows red,
green and blue. This checks the strip wiring and the colour order without
the network.

## Network setup from a phone

The Wi-Fi and broker settings are not compiled in: they are entered from a
phone and kept in the ESP32 flash, so they survive power cuts and firmware
updates.

1. Power the shelf. Without saved settings the wall LEDs blink blue and the
   shelf opens its own Wi-Fi network **`SmartShelf-1`**.
2. Turn off mobile data on the phone, then join the network with the device
   password (default `smartshelf`) and confirm staying connected without
   internet. The settings page usually opens by itself; if not, open
   `http://192.168.4.1`. With mobile data on, the phone may send the form over
   the mobile network and the page keeps loading after *Save*.
3. Pick the home network from the list (2.4 GHz only), type its password,
   the IP address of the computer running `docker compose` and port `1883`.
   Set a new device password.
4. Tap *Save and restart*. The setup network disappears and the shelf
   connects; it shows up as online in the web app.

The setup page opens again when:

- the BOOT button on the ESP32 is held for 3 seconds,
- the `setup` console command is typed,
- Wi-Fi does not connect within a minute after power-up (wrong password,
  renamed network). Without any request for 5 minutes the shelf restarts and
  tries the saved network again, so a router that was briefly off does not
  leave it stuck in setup mode.

Password fields are never sent back to the page; leaving one blank keeps
the saved value.

For bench work, `include/secrets.example.h` can be copied to
`include/secrets.h` (ignored by git): its values are used until settings are
saved from the phone.

## Updating over Wi-Fi (OTA)

Once the shelf is on the network, new firmware can be uploaded without USB,
e.g. when the board is already mounted in the shelf. The upload is protected
by the device password and the LED strip shows the progress.

```powershell
$env:SHELF_DEVICE_PASSWORD = "your-device-password"
pio run -e esp32dev_ota -t upload
```

A wrong password ends with `Authentication Failed` and the running firmware
stays untouched. On the first upload Windows may ask to allow Python through
the firewall: allow it on private networks, because the shelf connects back
to the PC to fetch the image.

The upload tool prints its options, including the password, in the
`[DEBUG]: Options` line, so do not share upload logs publicly.

The shelf is found as `smartshelf-1.local` (mDNS). If the PC cannot resolve
that name, use the IP address from the `status` command:
`pio run -e esp32dev_ota -t upload --upload-port 192.168.1.50`.

## Serial console

115200 baud; type a command and press Enter.

| Command | Effect |
| --- | --- |
| `help` | List of commands |
| `status` | Network state, IP, RSSI, RC522 version, FSR values and states |
| `fsr` | Live printout of the five FSR values every 250 ms (type again to stop) |
| `ledtest` | Runs the LED test again |
| `settings` | Saved network settings (passwords hidden) |
| `setup` | Opens the setup network and page |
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
