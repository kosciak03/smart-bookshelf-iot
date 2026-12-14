/**
 * @file network_settings.cpp
 * @brief Validation and escaping helpers for @ref shelf::NetworkSettings.
 */
#include "network_settings.h"

#include <string.h>

namespace shelf {

namespace {

/** @brief Host names and IPv4 addresses use only letters, digits, dots and hyphens. */
bool isHostChar(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-';
}

/** @brief WPA2 passphrase rule: 8–63 characters. */
bool isWpaPassphrase(const char* text) {
  const size_t length = strlen(text);
  return length >= 8 && length <= 63;
}

}  // namespace

SettingsError validateSettings(const NetworkSettings& settings) {
  const size_t ssidLength = strlen(settings.wifiSsid);
  if (ssidLength == 0 || ssidLength > 32) return SettingsError::WifiSsid;
  if (settings.wifiPassword[0] != '\0' && !isWpaPassphrase(settings.wifiPassword)) return SettingsError::WifiPassword;

  if (settings.mqttHost[0] == '\0') return SettingsError::MqttHost;
  for (const char* c = settings.mqttHost; *c != '\0'; ++c) {
    if (!isHostChar(*c)) return SettingsError::MqttHost;
  }
  if (settings.mqttPort == 0) return SettingsError::MqttPort;
  if (!isWpaPassphrase(settings.devicePassword)) return SettingsError::DevicePassword;
  return SettingsError::None;
}

bool isConfigured(const NetworkSettings& settings) { return settings.wifiSsid[0] != '\0' && settings.mqttHost[0] != '\0'; }

bool copySetting(char* dst, size_t dstSize, const char* value) {
  if (dst == nullptr || dstSize == 0 || value == nullptr) return false;
  const size_t length = strlen(value);
  if (length >= dstSize) return false;
  memcpy(dst, value, length + 1);
  return true;
}

bool parsePort(const char* text, uint16_t* port) {
  if (text == nullptr || *text == '\0' || strlen(text) > 5) return false;
  uint32_t value = 0;
  for (const char* c = text; *c != '\0'; ++c) {
    if (*c < '0' || *c > '9') return false;
    value = value * 10 + static_cast<uint32_t>(*c - '0');
  }
  if (value == 0 || value > 65535) return false;
  *port = static_cast<uint16_t>(value);
  return true;
}

bool htmlEscape(const char* in, char* out, size_t outSize) {
  if (out == nullptr || outSize == 0) return false;
  size_t used = 0;
  bool fits = true;
  for (const char* c = in; c != nullptr && *c != '\0'; ++c) {
    const char* replacement = nullptr;
    switch (*c) {
      case '&': replacement = "&amp;"; break;
      case '<': replacement = "&lt;"; break;
      case '>': replacement = "&gt;"; break;
      case '"': replacement = "&quot;"; break;
      case '\'': replacement = "&#39;"; break;
      default: break;
    }
    const size_t length = replacement != nullptr ? strlen(replacement) : 1;
    if (used + length >= outSize) {
      fits = false;
      break;
    }
    if (replacement != nullptr) {
      memcpy(out + used, replacement, length);
    } else {
      out[used] = *c;
    }
    used += length;
  }
  out[used] = '\0';
  return fits;
}

}  // namespace shelf
