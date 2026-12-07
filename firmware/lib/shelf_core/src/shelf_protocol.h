/**
 * @file shelf_protocol.h
 * @brief MQTT topics, payloads and the LED frame of `docs/mqtt-protocol.md`.
 *
 * Hardware-independent (only ArduinoJson), so it is covered by native unit tests.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace shelf {

/** @brief Highest number of LEDs a frame may drive. */
constexpr size_t kMaxLeds = 64;

/** @brief Blink half-period in ms: the colour is on for 500 ms, then off for 500 ms (same as the web app). */
constexpr uint32_t kBlinkHalfPeriodMs = 500;

/** @brief Message kinds; the value is the last topic segment. */
enum class Topic { Status, Fsr, Rfid, Leds };

/**
 * @brief Builds a topic name: `<prefix>/shelf/<n>/<kind>`.
 *
 * @param prefix Topic prefix (`MQTT_TOPIC_PREFIX` of the backend).
 * @param shelfNumber Shelf number (1 on the prototype).
 * @param kind Message kind.
 * @param out Output buffer.
 * @param outSize Size of @p out.
 * @return `true` if the topic fitted into the buffer.
 */
bool buildTopic(const char* prefix, uint16_t shelfNumber, Topic kind, char* out, size_t outSize);

/**
 * @brief Serializes a `status` payload.
 *
 * @param online Device state.
 * @param firmware Firmware version, or `nullptr` to omit it.
 * @param ip IPv4 address as text, or `nullptr` to omit it.
 * @param rssi Wi-Fi signal in dBm; values outside -120…0 are omitted.
 * @param out Output buffer.
 * @param outSize Size of @p out.
 * @return Payload length, or 0 if it did not fit.
 */
size_t buildStatusPayload(bool online, const char* firmware, const char* ip, int rssi, char* out, size_t outSize);

/**
 * @brief Serializes an `fsr` payload.
 *
 * @param channel FSR channel 0–4.
 * @param occupied Debounced state.
 * @param raw Smoothed ADC value (clamped to 0–4095).
 * @param out Output buffer.
 * @param outSize Size of @p out.
 * @return Payload length, or 0 if it did not fit.
 */
size_t buildFsrPayload(uint8_t channel, bool occupied, uint16_t raw, char* out, size_t outSize);

/**
 * @brief Serializes an `rfid` payload.
 *
 * @param uidHex UID as upper-case hex.
 * @param out Output buffer.
 * @param outSize Size of @p out.
 * @return Payload length, or 0 if it did not fit.
 */
size_t buildRfidPayload(const char* uidHex, char* out, size_t outSize);

/** @brief One LED of a frame. */
struct Pixel {
  /** @brief Colour as 0xRRGGBB; 0 = off. */
  uint32_t rgb;
  /** @brief `true` = blink, `false` = solid. */
  bool blink;
};

/**
 * @brief Complete state of the LED strip, as received on the `leds` topic.
 */
struct LedFrame {
  /** @brief Number of valid entries in @ref pixels. */
  size_t count = 0;
  /** @brief LED states, index 0 first. */
  Pixel pixels[kMaxLeds] = {};

  /** @brief Whether any pixel blinks (then the strip must be refreshed periodically). */
  bool hasBlink() const;
};

/**
 * @brief Parses a `#RRGGBB` colour.
 *
 * @param text Colour text.
 * @param rgb Output colour as 0xRRGGBB.
 * @return `true` on success.
 */
bool parseColor(const char* text, uint32_t* rgb);

/**
 * @brief Parses a `leds` payload.
 *
 * Only `version: 1` is accepted. Pixels beyond @p ledCount are ignored;
 * missing pixels are off. A pixel with an invalid colour or effect makes
 * the whole frame invalid, so a broken message never shows half a state.
 *
 * @param json Payload bytes (need not be zero-terminated).
 * @param length Payload length.
 * @param ledCount Number of LEDs on the strip (at most @ref kMaxLeds).
 * @param frame Output frame; unchanged on failure.
 * @return `true` if the frame is valid.
 */
bool parseLedFrame(const char* json, size_t length, size_t ledCount, LedFrame* frame);

/**
 * @brief Default frame shown before the server sends one: walls white, slots off.
 *
 * Even indexes are walls (`WALL | SLOT1 | WALL | … | SLOT5 | WALL`).
 *
 * @param ledCount Number of LEDs.
 * @param wallRgb Colour of the wall LEDs.
 * @return The frame.
 */
LedFrame defaultFrame(size_t ledCount, uint32_t wallRgb);

/**
 * @brief Colour an LED shows at a given time.
 *
 * @param pixel LED state.
 * @param nowMs Current time; blinking pixels are on during the first half of every period.
 * @return Colour as 0xRRGGBB.
 */
uint32_t colorAt(const Pixel& pixel, uint32_t nowMs);

}  // namespace shelf
