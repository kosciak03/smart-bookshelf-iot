/**
 * @file shelf_link.cpp
 * @brief Implementation of @ref ShelfLink.
 */
#include "shelf_link.h"

#include "config.h"

namespace {

/** @brief MQTT buffer size; an 11-pixel LED frame is about 450 bytes. */
constexpr int kMqttBufferSize = 1024;

}  // namespace

LedFrameHandler ShelfLink::frameHandler_ = nullptr;
ConnectedHandler ShelfLink::connectedHandler_ = nullptr;

ShelfLink::ShelfLink() : mqtt_(kMqttBufferSize), retryDelayMs_(config::kReconnectMinMs) {}

void ShelfLink::begin(const shelf::NetworkSettings& settings, LedFrameHandler onFrame, ConnectedHandler onConnected) {
  settings_ = settings;
  frameHandler_ = onFrame;
  connectedHandler_ = onConnected;

  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(clientId_, sizeof(clientId_), "shelf-%u-%02X%02X%02X", static_cast<unsigned>(config::kShelfNumber), mac[3], mac[4],
           mac[5]);
  shelf::buildTopic(config::kTopicPrefix, config::kShelfNumber, shelf::Topic::Status, statusTopic_, sizeof(statusTopic_));
  shelf::buildTopic(config::kTopicPrefix, config::kShelfNumber, shelf::Topic::Leds, ledsTopic_, sizeof(ledsTopic_));
  shelf::buildStatusPayload(false, nullptr, nullptr, 1, willPayload_, sizeof(willPayload_));

  snprintf(hostname_, sizeof(hostname_), "%s%u", config::kHostnamePrefix, static_cast<unsigned>(config::kShelfNumber));

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(hostname_);
  WiFi.setAutoReconnect(true);
  // Modem sleep delays incoming MQTT messages by up to a few hundred ms.
  WiFi.setSleep(false);
  WiFi.begin(settings_.wifiSsid, settings_.wifiPassword);

  mqtt_.begin(settings_.mqttHost, settings_.mqttPort, net_);
  mqtt_.setKeepAlive(config::kMqttKeepAliveS);
  mqtt_.setCleanSession(true);
  mqtt_.setTimeout(config::kMqttTimeoutMs);
  // Last Will: the broker announces a lost device by itself (power cut, Wi-Fi loss).
  mqtt_.setWill(statusTopic_, willPayload_, true, 1);
  mqtt_.onMessageAdvanced(&ShelfLink::onMessage);

  started_ = true;
  Serial.printf("[net] connecting to Wi-Fi \"%s\" as %s\n", settings_.wifiSsid, hostname_);
}

void ShelfLink::stop() {
  if (!started_) return;
  if (mqtt_.connected()) mqtt_.disconnect();
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  started_ = false;
  state_ = State::WifiConnecting;
  wifiReported_ = false;
  Serial.println("[net] stopped");
}

void ShelfLink::tick(uint32_t nowMs) {
  if (!started_) return;
  if (WiFi.status() != WL_CONNECTED) {
    if (state_ != State::WifiConnecting) {
      Serial.println("[net] Wi-Fi lost");
      state_ = State::WifiConnecting;
      wifiReported_ = false;
    }
    // WiFi.setAutoReconnect() reconnects in the background.
    return;
  }

  if (!wifiReported_) {
    wifiReported_ = true;
    everConnected_ = true;
    Serial.printf("[net] Wi-Fi up, IP %s, RSSI %d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
    state_ = State::MqttWaiting;
    nextAttemptMs_ = nowMs;
    retryDelayMs_ = config::kReconnectMinMs;
  }

  if (state_ == State::Online) {
    mqtt_.loop();
    if (!mqtt_.connected()) {
      Serial.printf("[mqtt] connection lost (error %d)\n", static_cast<int>(mqtt_.lastError()));
      state_ = State::MqttWaiting;
      scheduleRetry(nowMs);
      return;
    }
    if (nowMs - lastStatusMs_ >= config::kStatusIntervalMs) {
      lastStatusMs_ = nowMs;
      publishStatus();
    }
    return;
  }

  if (static_cast<int32_t>(nowMs - nextAttemptMs_) < 0) return;
  if (connectMqtt()) {
    state_ = State::Online;
    retryDelayMs_ = config::kReconnectMinMs;
    lastStatusMs_ = nowMs;
    if (connectedHandler_ != nullptr) connectedHandler_();
  } else {
    scheduleRetry(millis());
  }
}

bool ShelfLink::connectMqtt() {
  Serial.printf("[mqtt] connecting to %s:%u ...\n", settings_.mqttHost, static_cast<unsigned>(settings_.mqttPort));
  const bool hasUser = settings_.mqttUser[0] != '\0';
  const bool ok = hasUser ? mqtt_.connect(clientId_, settings_.mqttUser, settings_.mqttPassword) : mqtt_.connect(clientId_);
  if (!ok) {
    Serial.printf("[mqtt] connect failed (error %d, return code %d)\n", static_cast<int>(mqtt_.lastError()),
                  static_cast<int>(mqtt_.returnCode()));
    return false;
  }
  if (!publishStatus()) {
    mqtt_.disconnect();
    return false;
  }
  // The retained frame is delivered right after subscribing.
  if (!mqtt_.subscribe(ledsTopic_, 1)) {
    Serial.println("[mqtt] subscribe failed");
    mqtt_.disconnect();
    return false;
  }
  Serial.println("[mqtt] online");
  return true;
}

bool ShelfLink::publishStatus() {
  char payload[128];
  const String ip = WiFi.localIP().toString();
  if (shelf::buildStatusPayload(true, FIRMWARE_VERSION, ip.c_str(), WiFi.RSSI(), payload, sizeof(payload)) == 0) return false;
  return mqtt_.publish(statusTopic_, payload, true, 1);
}

bool ShelfLink::publishFsr(uint8_t channel, bool occupied, uint16_t raw) {
  char payload[64];
  if (shelf::buildFsrPayload(channel, occupied, raw, payload, sizeof(payload)) == 0) return false;
  return publish(shelf::Topic::Fsr, payload, false);
}

bool ShelfLink::publishRfid(const char* uidHex) {
  char payload[48];
  if (shelf::buildRfidPayload(uidHex, payload, sizeof(payload)) == 0) return false;
  return publish(shelf::Topic::Rfid, payload, false);
}

bool ShelfLink::publish(shelf::Topic kind, const char* payload, bool retained) {
  if (state_ != State::Online) return false;
  char topic[64];
  if (!shelf::buildTopic(config::kTopicPrefix, config::kShelfNumber, kind, topic, sizeof(topic))) return false;
  const bool ok = mqtt_.publish(topic, payload, retained, 1);
  if (!ok) Serial.printf("[mqtt] publish to %s failed (error %d)\n", topic, static_cast<int>(mqtt_.lastError()));
  return ok;
}

void ShelfLink::scheduleRetry(uint32_t nowMs) {
  nextAttemptMs_ = nowMs + retryDelayMs_;
  Serial.printf("[mqtt] next attempt in %lu ms\n", static_cast<unsigned long>(retryDelayMs_));
  retryDelayMs_ = retryDelayMs_ * 2 > config::kReconnectMaxMs ? config::kReconnectMaxMs : retryDelayMs_ * 2;
}

const char* ShelfLink::stateName() const {
  if (!started_) return "stopped";
  switch (state_) {
    case State::WifiConnecting:
      return "connecting to Wi-Fi";
    case State::MqttWaiting:
      return "Wi-Fi up, waiting for the broker";
    case State::Online:
      return "online";
  }
  return "?";
}

void ShelfLink::onMessage(MQTTClient* client, char topic[], char bytes[], int length) {
  (void)client;
  (void)topic;  // The only subscription is the LED topic.
  shelf::LedFrame frame;
  if (length <= 0 || !shelf::parseLedFrame(bytes, static_cast<size_t>(length), config::kLedCount, &frame)) {
    Serial.println("[mqtt] invalid LED frame ignored");
    return;
  }
  if (frameHandler_ != nullptr) frameHandler_(frame);
}
