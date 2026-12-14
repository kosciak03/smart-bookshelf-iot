/**
 * @file secrets.example.h
 * @brief Optional factory defaults of the network settings.
 *
 * Normally the settings are entered from a phone in the setup portal and kept
 * in the ESP32 flash. If you copy this file to `secrets.h` (ignored by git),
 * its values are used on the first start instead, so no portal is needed.
 */
#pragma once

/** @brief Wi-Fi network name (2.4 GHz; the ESP32 has no 5 GHz radio). */
#define WIFI_SSID "your-wifi-name"
/** @brief Wi-Fi password. */
#define WIFI_PASSWORD "your-wifi-password"

/** @brief IP address of the computer running `docker compose` (the Mosquitto broker). */
#define MQTT_HOST "192.168.1.10"
/** @brief Broker port. */
#define MQTT_PORT 1883
/** @brief Broker user name; empty for the anonymous development broker. */
#define MQTT_USER ""
/** @brief Broker password; empty for the anonymous development broker. */
#define MQTT_PASSWORD ""
