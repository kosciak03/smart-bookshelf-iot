/**
 * @file network_settings.h
 * @brief Network settings entered in the setup portal: storage layout, validation, HTML escaping.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace shelf {

/** @brief Wi-Fi, broker and device password, as stored in the ESP32 flash (NVS). */
struct NetworkSettings {
  char wifiSsid[33] = {0};        ///< @brief 1–32 bytes (802.11 limit).
  char wifiPassword[64] = {0};    ///< @brief Empty for an open network, otherwise 8–63 characters (WPA2).
  char mqttHost[65] = {0};        ///< @brief Broker host name or IPv4 address.
  uint16_t mqttPort = 1883;       ///< @brief Broker port.
  char mqttUser[33] = {0};        ///< @brief Empty for the anonymous development broker.
  char mqttPassword[65] = {0};    ///< @brief Broker password.
  char devicePassword[64] = {0};  ///< @brief Password of the setup access point and of OTA updates, 8–63 characters.
};

/** @brief Field that failed validation. */
enum class SettingsError {
  None,
  WifiSsid,
  WifiPassword,
  MqttHost,
  MqttPort,
  DevicePassword,
};

/**
 * @brief Checks the settings before they are saved.
 * @return The first invalid field, or @ref SettingsError::None.
 */
SettingsError validateSettings(const NetworkSettings& settings);

/** @brief Whether the settings are enough to try connecting (Wi-Fi name and broker host set). */
bool isConfigured(const NetworkSettings& settings);

/**
 * @brief Copies a form value into a fixed buffer.
 * @return `false` (and @p dst unchanged) if the value does not fit.
 */
bool copySetting(char* dst, size_t dstSize, const char* value);

/**
 * @brief Parses a TCP port (1–65535, digits only).
 * @return `false` for anything else.
 */
bool parsePort(const char* text, uint16_t* port);

/**
 * @brief Escapes `& < > " '` so a value can be put inside an HTML attribute or text.
 * @return `false` if the result did not fit (the output is then truncated but terminated).
 */
bool htmlEscape(const char* in, char* out, size_t outSize);

}  // namespace shelf
