/**
 * @file main.cpp
 * @brief Smart Bookshelf firmware: ties the sensors, the LED strip and the MQTT link together.
 *
 * Every module is a non-blocking `millis()` state machine ticked from `loop()`.
 *
 * Serial console (115200 baud, commands end with Enter):
 * - `help`     list of commands,
 * - `status`   network, reader and sensor state,
 * - `fsr`      live printout of the five FSR values (toggle, for calibration),
 * - `ledtest`  runs the LED test sequence again,
 * - `settings` saved network settings (passwords hidden),
 * - `setup`    opens the setup portal (same as holding BOOT for 3 s),
 * - `reboot`   restarts the ESP32.
 *
 * Network settings come from the flash (entered in the setup portal from a
 * phone). The portal opens by itself when nothing is configured or when Wi-Fi
 * does not connect within a minute after power-up.
 */
#include <Arduino.h>

#include "config.h"
#include "fsr_bank.h"
#include "led_strip.h"
#include "ota_updater.h"
#include "rfid_reader.h"
#include "settings_store.h"
#include "setup_portal.h"
#include "shelf_link.h"

namespace {

LedStrip leds;
FsrBank fsrs;
RfidReader rfid;
ShelfLink shelfLink;
SetupPortal portal;
shelf::NetworkSettings settings;

/** @brief Whether the live FSR printout is on. */
bool fsrPrintout = false;
/** @brief Time of the last live FSR printout. */
uint32_t lastFsrPrintMs = 0;
/** @brief MQTT state in the previous loop, to detect a lost connection. */
bool wasOnline = false;
/** @brief When the BOOT button was pressed, or 0 while released. */
uint32_t buttonDownMs = 0;
/** @brief Console input line. */
char consoleLine[32];
/** @brief Number of characters in @ref consoleLine. */
size_t consoleLength = 0;

/**
 * @brief Publishes an FSR change and logs it.
 * @param channel FSR channel 0–4.
 * @param occupied New state.
 * @param raw Smoothed ADC value.
 */
void onFsrChange(uint8_t channel, bool occupied, uint16_t raw) {
  Serial.printf("[fsr] channel %u (slot %u): %s, raw %u\n", channel, channel + 1, occupied ? "occupied" : "empty", raw);
  shelfLink.publishFsr(channel, occupied, raw);
}

/** @brief Publishes a tag read and logs it. */
void onTag(const char* uidHex) {
  Serial.printf("[rfid] tag %s%s\n", uidHex, shelfLink.online() ? "" : " (offline, not sent)");
  shelfLink.publishRfid(uidHex);
}

/** @brief Shows a frame received from the server. */
void onLedFrame(const shelf::LedFrame& frame) { leds.setFrame(frame); }

/** @brief After (re)connecting, resends every FSR state so the server can resynchronise. */
void onConnected() {
  if (!fsrs.ready()) return;  // Not sampled yet; changes are reported as they come.
  for (uint8_t channel = 0; channel < config::kFsrCount; ++channel) {
    shelfLink.publishFsr(channel, fsrs.occupied(channel), fsrs.filtered(channel));
  }
}

/** @brief LED frame of the setup mode: walls blink in the setup colour, slots off. */
shelf::LedFrame setupFrame() {
  shelf::LedFrame frame = shelf::defaultFrame(config::kLedCount, config::kSetupColor);
  for (size_t i = 0; i < frame.count; i += 2) frame.pixels[i].blink = true;
  return frame;
}

/** @brief Leaves the normal mode and opens the setup portal. */
void openSetupPortal() {
  if (portal.active()) return;
  shelfLink.stop();
  leds.setFrame(setupFrame());
  portal.begin(settings, shelf::isConfigured(settings));
}

/**
 * @brief Opens the portal when BOOT is held for @ref config::kSetupButtonHoldMs.
 * @param nowMs Current `millis()`.
 */
void pollSetupButton(uint32_t nowMs) {
  if (digitalRead(config::kSetupButtonPin) != LOW) {
    buttonDownMs = 0;
    return;
  }
  if (buttonDownMs == 0) buttonDownMs = nowMs == 0 ? 1 : nowMs;
  if (!portal.active() && nowMs - buttonDownMs >= config::kSetupButtonHoldMs) {
    Serial.println("[setup] BOOT button held");
    openSetupPortal();
  }
}

/** @brief Prints the saved network settings without the passwords. */
void printSettings() {
  Serial.printf("Wi-Fi: \"%s\", password %s\n", settings.wifiSsid, settings.wifiPassword[0] != '\0' ? "set" : "none");
  Serial.printf("broker: %s:%u, user %s, password %s\n", settings.mqttHost[0] != '\0' ? settings.mqttHost : "(not set)",
                static_cast<unsigned>(settings.mqttPort), settings.mqttUser[0] != '\0' ? settings.mqttUser : "(none)",
                settings.mqttPassword[0] != '\0' ? "set" : "none");
  Serial.printf("device password: %s\n", strcmp(settings.devicePassword, config::kDefaultDevicePassword) == 0
                                               ? "DEFAULT - change it in the setup portal"
                                               : "set");
  Serial.printf("stored in flash: %s\n", settings_store::hasSaved() ? "yes" : "no (defaults)");
}

/** @brief Prints the state of all modules. */
void printStatus() {
  Serial.printf("firmware %s, shelf %u, uptime %lu s\n", FIRMWARE_VERSION, config::kShelfNumber,
                static_cast<unsigned long>(millis() / 1000));
  Serial.printf("network: %s", shelfLink.stateName());
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf(", IP %s, RSSI %d dBm", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  }
  Serial.printf(", client id %s\n", shelfLink.clientId());
  if (portal.active()) Serial.printf("setup portal open: Wi-Fi \"%s\", http://192.168.4.1\n", portal.apName());
  Serial.printf("OTA: %s\n", ota_updater::running() ? "ready" : "waiting for Wi-Fi");
  Serial.printf("RC522: %s (version 0x%02X)\n", rfid.present() ? "ok" : "NOT RESPONDING", rfid.version());
  Serial.print("FSR:");
  for (size_t channel = 0; channel < config::kFsrCount; ++channel) {
    Serial.printf("  %u:%4u %s", static_cast<unsigned>(channel), fsrs.filtered(channel), fsrs.occupied(channel) ? "[book]" : "[ -- ]");
  }
  Serial.printf("\nthresholds: on >= %u, off <= %u, debounce %lu ms\n", config::kFsrOnThreshold, config::kFsrOffThreshold,
                static_cast<unsigned long>(config::kFsrDebounceMs));
}

/**
 * @brief Executes one console command.
 * @param command Command text without the line ending.
 */
void runCommand(const char* command) {
  if (strcmp(command, "help") == 0) {
    Serial.println("commands: help, status, fsr (toggle live FSR values), ledtest, settings, setup, reboot");
  } else if (strcmp(command, "status") == 0) {
    printStatus();
  } else if (strcmp(command, "fsr") == 0) {
    fsrPrintout = !fsrPrintout;
    Serial.printf("live FSR printout %s\n", fsrPrintout ? "on (type fsr again to stop)" : "off");
  } else if (strcmp(command, "ledtest") == 0) {
    leds.startTest();
    Serial.println("LED test: each LED white in turn, then all red, green, blue");
  } else if (strcmp(command, "settings") == 0) {
    printSettings();
  } else if (strcmp(command, "setup") == 0) {
    openSetupPortal();
  } else if (strcmp(command, "reboot") == 0) {
    Serial.println("rebooting...");
    Serial.flush();
    ESP.restart();
  } else if (command[0] != '\0') {
    Serial.printf("unknown command \"%s\" - type help\n", command);
  }
}

/** @brief Reads console characters without blocking and runs complete lines. */
void pollConsole() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      consoleLine[consoleLength] = '\0';
      runCommand(consoleLine);
      consoleLength = 0;
    } else if (consoleLength < sizeof(consoleLine) - 1) {
      consoleLine[consoleLength++] = c;
    }
  }
}

/**
 * @brief Prints the FSR values periodically while the printout is on.
 * @param nowMs Current `millis()`.
 */
void printFsrValues(uint32_t nowMs) {
  if (!fsrPrintout || nowMs - lastFsrPrintMs < config::kFsrPrintMs) return;
  lastFsrPrintMs = nowMs;
  Serial.print("fsr");
  for (size_t channel = 0; channel < config::kFsrCount; ++channel) {
    Serial.printf("  %u:%4u%s", static_cast<unsigned>(channel), fsrs.filtered(channel), fsrs.occupied(channel) ? "*" : " ");
  }
  Serial.println();
}

}  // namespace

/** @brief Initialises all modules. */
void setup() {
  Serial.begin(config::kSerialBaud);
  Serial.printf("\nSmart Bookshelf firmware %s - type help for commands\n", FIRMWARE_VERSION);
  pinMode(config::kSetupButtonPin, INPUT_PULLUP);
  leds.begin();
  fsrs.begin();
  rfid.begin();

  settings = settings_store::load();
  if (shelf::isConfigured(settings)) {
    shelfLink.begin(settings, onLedFrame, onConnected);
    ota_updater::configure(shelfLink.hostname(), settings.devicePassword, &leds);
  } else {
    Serial.println("[setup] no network settings yet");
    openSetupPortal();
  }
}

/** @brief Main loop: every module advances its own state machine. */
void loop() {
  const uint32_t now = millis();
  fsrs.tick(now, onFsrChange);
  rfid.tick(now, onTag);
  pollSetupButton(now);

  if (portal.active()) {
    portal.tick(now);
  } else {
    shelfLink.tick(now);
    // Wrong password or a renamed network: let the user fix it from a phone.
    if (!shelfLink.everConnected() && now >= config::kWifiSetupFallbackMs) {
      Serial.println("[setup] Wi-Fi did not connect within a minute");
      openSetupPortal();
    }
  }
  ota_updater::tick(WiFi.status() == WL_CONNECTED);

  // Highlights come from the server; when it is unreachable, fall back to
  // the default frame instead of blinking a stale state forever.
  const bool online = shelfLink.online();
  if (wasOnline && !online && !portal.active()) leds.setFrame(shelf::defaultFrame(config::kLedCount, config::kWallColor));
  wasOnline = online;

  leds.tick(millis());
  pollConsole();
  printFsrValues(now);
}
