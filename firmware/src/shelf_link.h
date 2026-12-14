/**
 * @file shelf_link.h
 * @brief Wi-Fi and MQTT connection of the shelf (`docs/mqtt-protocol.md`).
 */
#pragma once

#include <MQTT.h>
#include <WiFi.h>

#include "network_settings.h"
#include "shelf_protocol.h"

/** @brief Called when a valid LED frame arrives. */
using LedFrameHandler = void (*)(const shelf::LedFrame& frame);

/** @brief Called right after the MQTT session is (re)established, e.g. to resend the FSR states. */
using ConnectedHandler = void (*)();

/**
 * @brief Connection state machine: Wi-Fi → MQTT → online.
 *
 * Failed attempts are retried with exponential back-off, so the main loop
 * (LEDs, sensors) keeps running while the network is down.
 */
class ShelfLink {
 public:
  /** @brief Connection states. */
  enum class State {
    WifiConnecting,  ///< Waiting for Wi-Fi.
    MqttWaiting,     ///< Wi-Fi up, waiting for the next broker attempt.
    Online,          ///< MQTT session established.
  };

  /** @brief Sets up the MQTT buffer and the initial back-off. */
  ShelfLink();

  /**
   * @brief Starts Wi-Fi and prepares the MQTT client.
   * @param settings Wi-Fi and broker settings (copied).
   * @param onFrame Called for every valid `leds` frame.
   * @param onConnected Called after every successful MQTT connect.
   */
  void begin(const shelf::NetworkSettings& settings, LedFrameHandler onFrame, ConnectedHandler onConnected);

  /** @brief Closes the MQTT session and leaves the Wi-Fi network (before the setup portal opens). */
  void stop();

  /**
   * @brief Advances the state machine and processes incoming messages; call from `loop()`.
   * @param nowMs Current `millis()`.
   */
  void tick(uint32_t nowMs);

  /**
   * @brief Publishes an FSR state change (QoS 1).
   * @return `true` if the broker acknowledged it.
   */
  bool publishFsr(uint8_t channel, bool occupied, uint16_t raw);

  /**
   * @brief Publishes a tag read (QoS 1).
   * @return `true` if the broker acknowledged it.
   */
  bool publishRfid(const char* uidHex);

  /** @brief Whether the MQTT session is up. */
  bool online() const { return state_ == State::Online; }

  /** @brief Human-readable state for the serial console. */
  const char* stateName() const;

  /** @brief MQTT client id (`shelf-<n>-<MAC suffix>`). */
  const char* clientId() const { return clientId_; }

  /** @brief Network host name (`smartshelf-<n>`), also the mDNS name for OTA. */
  const char* hostname() const { return hostname_; }

  /** @brief Whether Wi-Fi has connected at least once since @ref begin. */
  bool everConnected() const { return everConnected_; }

 private:
  /** @brief Tries to open the MQTT session (blocks up to the MQTT timeout). */
  bool connectMqtt();
  /** @brief Publishes the retained `online: true` status. */
  bool publishStatus();
  /** @brief Publishes a payload to one of the shelf topics. */
  bool publish(shelf::Topic kind, const char* payload, bool retained);
  /** @brief Schedules the next broker attempt with back-off. */
  void scheduleRetry(uint32_t nowMs);
  /** @brief MQTT message callback. */
  static void onMessage(MQTTClient* client, char topic[], char bytes[], int length);

  WiFiClient net_;
  MQTTClient mqtt_;
  State state_ = State::WifiConnecting;
  uint32_t nextAttemptMs_ = 0;
  uint32_t retryDelayMs_;
  uint32_t lastStatusMs_ = 0;
  bool wifiReported_ = false;
  bool started_ = false;
  bool everConnected_ = false;
  shelf::NetworkSettings settings_;
  char clientId_[32] = {0};
  char hostname_[32] = {0};
  char statusTopic_[64] = {0};
  char ledsTopic_[64] = {0};
  char willPayload_[24] = {0};

  static LedFrameHandler frameHandler_;
  static ConnectedHandler connectedHandler_;
};
