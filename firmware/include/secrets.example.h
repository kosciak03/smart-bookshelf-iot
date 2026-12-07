/**
 * @file secrets.example.h
 * @brief Template of the network settings.
 *
 * Copy this file to `secrets.h` in the same folder and fill in your values.
 * `secrets.h` is ignored by git, so passwords never reach the repository.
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
/** @brief Broker user name; leave empty for the anonymous development broker. */
#define MQTT_USER ""
/** @brief Broker password; leave empty for the anonymous development broker. */
#define MQTT_PASSWORD ""
