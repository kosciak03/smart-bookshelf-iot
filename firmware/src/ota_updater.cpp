/**
 * @file ota_updater.cpp
 * @brief ArduinoOTA wrapper: password, mDNS name, LED progress bar and serial log.
 */
#include "ota_updater.h"

#include <ArduinoOTA.h>

#include "config.h"
#include "led_strip.h"

namespace ota_updater {

namespace {

const char* otaHostname = nullptr;
const char* otaPassword = nullptr;
LedStrip* progressLeds = nullptr;
bool started = false;
/** @brief Last progress step written, to log and redraw only every 10 %. */
unsigned lastStep = 0;

/** @brief Name of an OTA error for the log. */
const char* errorName(ota_error_t error) {
  switch (error) {
    case OTA_AUTH_ERROR:
      return "wrong device password";
    case OTA_BEGIN_ERROR:
      return "begin failed (image too large?)";
    case OTA_CONNECT_ERROR:
      return "connect failed";
    case OTA_RECEIVE_ERROR:
      return "receive failed";
    case OTA_END_ERROR:
      return "end failed";
  }
  return "unknown";
}

}  // namespace

void configure(const char* hostname, const char* password, LedStrip* leds) {
  otaHostname = hostname;
  otaPassword = password;
  progressLeds = leds;
}

void tick(bool networkUp) {
  if (started) {
    ArduinoOTA.handle();
    return;
  }
  if (!networkUp || otaHostname == nullptr) return;

  ArduinoOTA.setHostname(otaHostname);
  ArduinoOTA.setPassword(otaPassword);
  ArduinoOTA.onStart([] {
    lastStep = 0;
    Serial.println("[ota] update started");
    if (progressLeds != nullptr) progressLeds->showProgress(0, config::kSetupColor);
  });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    const unsigned step = total == 0 ? 0 : static_cast<unsigned>(static_cast<uint64_t>(done) * 10 / total);
    if (step == lastStep) return;
    lastStep = step;
    Serial.printf("[ota] %u%%\n", step * 10);
    if (progressLeds != nullptr) progressLeds->showProgress(step * 10, config::kSetupColor);
  });
  ArduinoOTA.onEnd([] { Serial.println("[ota] done, restarting"); });
  ArduinoOTA.onError([](ota_error_t error) { Serial.printf("[ota] failed: %s\n", errorName(error)); });
  ArduinoOTA.begin();
  started = true;
  Serial.printf("[ota] ready at %s.local\n", otaHostname);
}

bool running() { return started; }

}  // namespace ota_updater
