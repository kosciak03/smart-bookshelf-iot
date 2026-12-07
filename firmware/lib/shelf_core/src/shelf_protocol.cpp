/**
 * @file shelf_protocol.cpp
 * @brief Implementation of the MQTT protocol helpers.
 */
#include "shelf_protocol.h"

#include <ArduinoJson.h>
#include <stdio.h>
#include <string.h>

namespace shelf {

namespace {

/** @brief Last topic segment of a message kind. */
const char* topicSuffix(Topic kind) {
  switch (kind) {
    case Topic::Status:
      return "status";
    case Topic::Fsr:
      return "fsr";
    case Topic::Rfid:
      return "rfid";
    case Topic::Leds:
      return "leds";
  }
  return "";
}

/** @brief Value of one hex digit, or -1. */
int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

/** @brief Serializes a document; returns 0 if it did not fit. */
size_t serialize(const JsonDocument& doc, char* out, size_t outSize) {
  if (out == nullptr || outSize == 0) return 0;
  if (measureJson(doc) + 1 > outSize) return 0;
  return serializeJson(doc, out, outSize);
}

}  // namespace

bool buildTopic(const char* prefix, uint16_t shelfNumber, Topic kind, char* out, size_t outSize) {
  const int written = snprintf(out, outSize, "%s/shelf/%u/%s", prefix, static_cast<unsigned>(shelfNumber), topicSuffix(kind));
  return written > 0 && static_cast<size_t>(written) < outSize;
}

size_t buildStatusPayload(bool online, const char* firmware, const char* ip, int rssi, char* out, size_t outSize) {
  JsonDocument doc;
  doc["online"] = online;
  if (firmware != nullptr) doc["firmware"] = firmware;
  if (ip != nullptr) doc["ip"] = ip;
  if (rssi >= -120 && rssi <= 0) doc["rssi"] = rssi;
  return serialize(doc, out, outSize);
}

size_t buildFsrPayload(uint8_t channel, bool occupied, uint16_t raw, char* out, size_t outSize) {
  JsonDocument doc;
  doc["channel"] = channel;
  doc["occupied"] = occupied;
  doc["raw"] = raw > 4095 ? 4095 : raw;
  return serialize(doc, out, outSize);
}

size_t buildRfidPayload(const char* uidHex, char* out, size_t outSize) {
  JsonDocument doc;
  doc["uid"] = uidHex;
  return serialize(doc, out, outSize);
}

bool LedFrame::hasBlink() const {
  for (size_t i = 0; i < count; ++i) {
    if (pixels[i].blink && pixels[i].rgb != 0) return true;
  }
  return false;
}

bool parseColor(const char* text, uint32_t* rgb) {
  if (text == nullptr || strlen(text) != 7 || text[0] != '#') return false;
  uint32_t value = 0;
  for (int i = 1; i < 7; ++i) {
    const int digit = hexValue(text[i]);
    if (digit < 0) return false;
    value = (value << 4) | static_cast<uint32_t>(digit);
  }
  *rgb = value;
  return true;
}

bool parseLedFrame(const char* json, size_t length, size_t ledCount, LedFrame* frame) {
  if (frame == nullptr || ledCount > kMaxLeds) return false;
  JsonDocument doc;
  if (deserializeJson(doc, json, length) != DeserializationError::Ok) return false;
  if (doc["version"].as<int>() != 1) return false;
  JsonArrayConst pixels = doc["pixels"].as<JsonArrayConst>();
  if (pixels.isNull()) return false;

  LedFrame parsed;
  parsed.count = ledCount;
  size_t index = 0;
  for (JsonObjectConst pixel : pixels) {
    if (index >= ledCount) break;
    uint32_t rgb = 0;
    if (!parseColor(pixel["color"].as<const char*>(), &rgb)) return false;
    const char* effect = pixel["effect"].as<const char*>();
    if (effect == nullptr) return false;
    bool blink = false;
    if (strcmp(effect, "blink") == 0) {
      blink = true;
    } else if (strcmp(effect, "solid") != 0) {
      return false;
    }
    parsed.pixels[index] = Pixel{rgb, blink};
    ++index;
  }
  *frame = parsed;
  return true;
}

LedFrame defaultFrame(size_t ledCount, uint32_t wallRgb) {
  LedFrame frame;
  frame.count = ledCount > kMaxLeds ? kMaxLeds : ledCount;
  for (size_t i = 0; i < frame.count; ++i) {
    frame.pixels[i] = Pixel{i % 2 == 0 ? wallRgb : 0, false};
  }
  return frame;
}

uint32_t colorAt(const Pixel& pixel, uint32_t nowMs) {
  if (!pixel.blink) return pixel.rgb;
  return (nowMs / kBlinkHalfPeriodMs) % 2 == 0 ? pixel.rgb : 0;
}

}  // namespace shelf
