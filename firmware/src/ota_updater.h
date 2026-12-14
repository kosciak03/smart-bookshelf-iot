/**
 * @file ota_updater.h
 * @brief Firmware updates over Wi-Fi (ArduinoOTA, `pio run -e esp32dev_ota -t upload`).
 */
#pragma once

#include <stdint.h>

class LedStrip;

namespace ota_updater {

/**
 * @brief Remembers the OTA parameters; the service starts once Wi-Fi is up.
 * @param hostname mDNS name (`smartshelf-<n>` → `smartshelf-<n>.local`).
 * @param password Device password required by the upload tool.
 * @param leds Strip used as a progress bar during the upload.
 */
void configure(const char* hostname, const char* password, LedStrip* leds);

/**
 * @brief Starts the service on the first call with @p networkUp, then handles uploads; call from `loop()`.
 * @param networkUp Whether the ESP32 is connected to Wi-Fi.
 */
void tick(bool networkUp);

/** @brief Whether the service is listening. */
bool running();

}  // namespace ota_updater
