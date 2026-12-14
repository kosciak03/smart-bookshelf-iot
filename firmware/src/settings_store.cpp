/**
 * @file settings_store.cpp
 * @brief NVS storage of @ref shelf::NetworkSettings via the Arduino `Preferences` API.
 */
#include "settings_store.h"

#include <Preferences.h>

#include "config.h"

#if __has_include("secrets.h")
#include "secrets.h"
#define HAS_SECRETS 1
#endif

namespace settings_store {

namespace {

/** @brief NVS namespace (at most 15 characters). */
constexpr const char* kNamespace = "shelfnet";

/** @brief Reads a string key into a fixed buffer; keeps the buffer unchanged if the key is missing. */
void readString(Preferences& prefs, const char* key, char* dst, size_t dstSize) {
  if (prefs.isKey(key)) prefs.getString(key, dst, dstSize);
}

}  // namespace

shelf::NetworkSettings load() {
  shelf::NetworkSettings settings;
#ifdef HAS_SECRETS
  shelf::copySetting(settings.wifiSsid, sizeof(settings.wifiSsid), WIFI_SSID);
  shelf::copySetting(settings.wifiPassword, sizeof(settings.wifiPassword), WIFI_PASSWORD);
  shelf::copySetting(settings.mqttHost, sizeof(settings.mqttHost), MQTT_HOST);
  settings.mqttPort = MQTT_PORT;
  shelf::copySetting(settings.mqttUser, sizeof(settings.mqttUser), MQTT_USER);
  shelf::copySetting(settings.mqttPassword, sizeof(settings.mqttPassword), MQTT_PASSWORD);
#endif
  shelf::copySetting(settings.devicePassword, sizeof(settings.devicePassword), config::kDefaultDevicePassword);

  Preferences prefs;
  if (!prefs.begin(kNamespace, true)) return settings;  // Namespace not created yet.
  readString(prefs, "ssid", settings.wifiSsid, sizeof(settings.wifiSsid));
  readString(prefs, "wifipass", settings.wifiPassword, sizeof(settings.wifiPassword));
  readString(prefs, "host", settings.mqttHost, sizeof(settings.mqttHost));
  settings.mqttPort = prefs.getUShort("port", settings.mqttPort);
  readString(prefs, "user", settings.mqttUser, sizeof(settings.mqttUser));
  readString(prefs, "mqttpass", settings.mqttPassword, sizeof(settings.mqttPassword));
  readString(prefs, "devpass", settings.devicePassword, sizeof(settings.devicePassword));
  prefs.end();
  return settings;
}

bool save(const shelf::NetworkSettings& settings) {
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool ok = prefs.putString("ssid", settings.wifiSsid) > 0;
  prefs.putString("wifipass", settings.wifiPassword);  // May be empty (open network).
  ok = ok && prefs.putString("host", settings.mqttHost) > 0;
  ok = ok && prefs.putUShort("port", settings.mqttPort) > 0;
  prefs.putString("user", settings.mqttUser);
  prefs.putString("mqttpass", settings.mqttPassword);
  ok = ok && prefs.putString("devpass", settings.devicePassword) > 0;
  prefs.end();
  return ok;
}

bool hasSaved() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, true)) return false;
  const bool saved = prefs.isKey("ssid");
  prefs.end();
  return saved;
}

}  // namespace settings_store
