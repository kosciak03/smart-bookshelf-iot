/**
 * @file config.h
 * @brief Pinout and tunable parameters of the shelf firmware.
 *
 * Network credentials are not here: they are entered in the setup portal and
 * kept in the flash (optional defaults: `secrets.h`, not in git).
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

/** @brief Firmware version reported in the `status` message. */
#define FIRMWARE_VERSION "1.1.0"

namespace config {

// ---------------------------------------------------------------- MQTT ----

/** @brief Topic prefix; must match `MQTT_TOPIC_PREFIX` of the backend. */
constexpr const char* kTopicPrefix = "smartbookshelf";
/** @brief Number of this shelf (the prototype is shelf 1). */
constexpr uint16_t kShelfNumber = 1;
/** @brief MQTT keep-alive in seconds; the broker publishes the Last Will after 1.5 × this without traffic. */
constexpr int kMqttKeepAliveS = 15;
/** @brief Timeout of one blocking MQTT operation (connect, QoS 1 publish), in ms. */
constexpr int kMqttTimeoutMs = 2000;
/** @brief Interval of the periodic `status` refresh (Wi-Fi RSSI), in ms. */
constexpr uint32_t kStatusIntervalMs = 60000;
/** @brief First reconnect delay; doubled after every failure up to @ref kReconnectMaxMs. */
constexpr uint32_t kReconnectMinMs = 1000;
/** @brief Longest reconnect delay, in ms. */
constexpr uint32_t kReconnectMaxMs = 30000;

// ------------------------------------------------- Setup portal, OTA ----

/** @brief Device password before one is set in the setup portal (setup access point and OTA). Change it on first setup. */
constexpr const char* kDefaultDevicePassword = "smartshelf";
/** @brief Network host name (`smartshelf-<n>.local`), also used for OTA uploads. */
constexpr const char* kHostnamePrefix = "smartshelf-";
/** @brief BOOT button of the DevKitC (active low); holding it opens the setup portal. */
constexpr uint8_t kSetupButtonPin = 0;
/** @brief How long the BOOT button must be held, in ms. */
constexpr uint32_t kSetupButtonHoldMs = 3000;
/** @brief Open the setup portal if Wi-Fi has not connected once within this time after power-up (wrong password?), in ms. */
constexpr uint32_t kWifiSetupFallbackMs = 60000;
/** @brief Restart and retry the saved network after this much inactivity in the portal, in ms. */
constexpr uint32_t kSetupIdleTimeoutMs = 300000;
/** @brief Colour of the wall LEDs (blinking) while the setup portal is open. */
constexpr uint32_t kSetupColor = 0x0091EA;

// ---------------------------------------------------------- LED strip ----

/** @brief WS2812B data pin (through the 3.3 V → 5 V level shifter and R1 330 Ω). */
constexpr uint8_t kLedPin = 13;
/** @brief LEDs on the strip: `WALL | SLOT1 | WALL | … | SLOT5 | WALL`. */
constexpr size_t kLedCount = 11;
/** @brief Global brightness 0–255, limits the current drawn from the 5 V supply. */
constexpr uint8_t kLedBrightness = 64;
/** @brief Colour of the wall LEDs before the server sends a frame. */
constexpr uint32_t kWallColor = 0xFFFFFF;
/** @brief Step of the power-on LED test (each LED lights up in turn), in ms. */
constexpr uint32_t kLedTestStepMs = 120;

// ------------------------------------------------------- RFID (RC522) ----

constexpr uint8_t kRfidSsPin = 5;    ///< @brief SDA / chip select.
constexpr uint8_t kRfidSckPin = 18;  ///< @brief SPI clock.
constexpr uint8_t kRfidMisoPin = 19; ///< @brief SPI MISO.
constexpr uint8_t kRfidMosiPin = 23; ///< @brief SPI MOSI.
constexpr uint8_t kRfidRstPin = 22;  ///< @brief Reset.
/** @brief Interval between tag polls, in ms. */
constexpr uint32_t kRfidPollMs = 100;
/** @brief The same UID is reported again only after this quiet time, in ms. */
constexpr uint32_t kRfidRepeatWindowMs = 2000;
/** @brief Interval of the reader health check (re-initialises a hung RC522), in ms. */
constexpr uint32_t kRfidHealthCheckMs = 10000;

// ------------------------------------------------------- FSR sensors ----

/** @brief Number of FSR channels. */
constexpr size_t kFsrCount = 5;
/** @brief ADC1 pins of FSR channels 0–4 (ADC2 cannot be used together with Wi-Fi). */
constexpr uint8_t kFsrPins[kFsrCount] = {34, 35, 32, 33, 36};
/** @brief Interval between ADC samples of all channels, in ms. */
constexpr uint32_t kFsrSampleMs = 20;
/** @brief Filtered ADC value at or above which a slot is occupied. Calibrate with the `fsr` console command. */
constexpr uint16_t kFsrOnThreshold = 1500;
/** @brief Filtered ADC value at or below which a slot becomes empty again. */
constexpr uint16_t kFsrOffThreshold = 900;
/** @brief A new slot state must be stable this long before it is reported, in ms. */
constexpr uint32_t kFsrDebounceMs = 300;

// ------------------------------------------------------------ Serial ----

/** @brief Serial monitor speed. */
constexpr uint32_t kSerialBaud = 115200;
/** @brief Interval of the live FSR printout (`fsr` command), in ms. */
constexpr uint32_t kFsrPrintMs = 250;

}  // namespace config
