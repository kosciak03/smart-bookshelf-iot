/**
 * @file test_main.cpp
 * @brief Native unit tests of the hardware-independent firmware logic (`pio test -e native`).
 */
#include <string.h>
#include <unity.h>

#include "fsr_channel.h"
#include "network_settings.h"
#include "rfid_filter.h"
#include "shelf_protocol.h"

using namespace shelf;

namespace {

/** @brief Thresholds used by the FSR tests. */
constexpr FsrConfig kConfig{1500, 900, 300};

/** @brief Feeds the same raw value every 20 ms for @p durationMs; returns the number of reported changes. */
int feed(FsrChannel& channel, uint16_t raw, uint32_t& nowMs, uint32_t durationMs) {
  int changes = 0;
  for (uint32_t elapsed = 0; elapsed < durationMs; elapsed += 20, nowMs += 20) {
    if (channel.update(raw, nowMs)) ++changes;
  }
  return changes;
}

}  // namespace

void setUp() {}
void tearDown() {}

// ------------------------------------------------------------------ FSR ----

/** @brief The first sample sets the state without debounce. */
void test_fsr_first_sample_sets_state() {
  FsrChannel empty(kConfig);
  TEST_ASSERT_FALSE(empty.update(100, 0));
  TEST_ASSERT_FALSE(empty.occupied());

  FsrChannel loaded(kConfig);
  TEST_ASSERT_FALSE(loaded.update(3000, 0));
  TEST_ASSERT_TRUE(loaded.occupied());
}

/** @brief A press is reported once, only after the debounce time. */
void test_fsr_press_is_debounced() {
  FsrChannel channel(kConfig);
  uint32_t now = 0;
  feed(channel, 100, now, 100);
  TEST_ASSERT_EQUAL(0, feed(channel, 3000, now, 200));
  TEST_ASSERT_FALSE(channel.occupied());
  TEST_ASSERT_EQUAL(1, feed(channel, 3000, now, 1000));
  TEST_ASSERT_TRUE(channel.occupied());
}

/** @brief A short spike (shorter than the debounce time) is ignored. */
void test_fsr_short_spike_ignored() {
  FsrChannel channel(kConfig);
  uint32_t now = 0;
  feed(channel, 100, now, 100);
  TEST_ASSERT_EQUAL(0, feed(channel, 4095, now, 120));
  TEST_ASSERT_EQUAL(0, feed(channel, 100, now, 1000));
  TEST_ASSERT_FALSE(channel.occupied());
}

/** @brief Values between the thresholds keep the current state (hysteresis). */
void test_fsr_hysteresis() {
  FsrChannel channel(kConfig);
  uint32_t now = 0;
  channel.update(3000, now);
  TEST_ASSERT_TRUE(channel.occupied());
  TEST_ASSERT_EQUAL(0, feed(channel, 1200, now, 2000));  // between off (900) and on (1500)
  TEST_ASSERT_TRUE(channel.occupied());
  TEST_ASSERT_EQUAL(1, feed(channel, 500, now, 2000));
  TEST_ASSERT_FALSE(channel.occupied());
  TEST_ASSERT_EQUAL(0, feed(channel, 1200, now, 2000));
  TEST_ASSERT_FALSE(channel.occupied());
}

/** @brief Debounce works across the 32-bit millis() wrap-around. */
void test_fsr_millis_wraparound() {
  FsrChannel channel(kConfig);
  uint32_t now = 0xFFFFFF00u;
  feed(channel, 100, now, 60);
  TEST_ASSERT_EQUAL(1, feed(channel, 3000, now, 1000));
  TEST_ASSERT_TRUE(channel.occupied());
}

// ----------------------------------------------------------------- RFID ----

/** @brief UIDs are formatted as upper-case hex; invalid lengths are rejected. */
void test_format_uid() {
  const uint8_t bytes[] = {0x04, 0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0x01};
  char out[kUidHexSize];
  TEST_ASSERT_TRUE(formatUid(bytes, 7, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("04A1B2C3D4E501", out);
  TEST_ASSERT_TRUE(formatUid(bytes, 4, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("04A1B2C3", out);
  TEST_ASSERT_FALSE(formatUid(bytes, 5, out, sizeof(out)));
  TEST_ASSERT_FALSE(formatUid(bytes, 7, out, 10));
}

/** @brief The same tag is reported once per presentation; another tag at once. */
void test_rfid_repeat_filter() {
  RfidRepeatFilter filter(2000);
  TEST_ASSERT_TRUE(filter.accept("04A1B2C3D4E501", 0));
  TEST_ASSERT_FALSE(filter.accept("04A1B2C3D4E501", 500));
  TEST_ASSERT_FALSE(filter.accept("04A1B2C3D4E501", 2400));  // still on the reader: timer refreshed
  TEST_ASSERT_TRUE(filter.accept("04A1B2C3D4E502", 2500));
  TEST_ASSERT_TRUE(filter.accept("04A1B2C3D4E501", 2600));
  TEST_ASSERT_TRUE(filter.accept("04A1B2C3D4E501", 5000));  // presented again after a pause
}

// ------------------------------------------------------------- Protocol ----

/** @brief Topics follow `<prefix>/shelf/<n>/<kind>`. */
void test_build_topic() {
  char topic[64];
  TEST_ASSERT_TRUE(buildTopic("smartbookshelf", 1, Topic::Leds, topic, sizeof(topic)));
  TEST_ASSERT_EQUAL_STRING("smartbookshelf/shelf/1/leds", topic);
  TEST_ASSERT_TRUE(buildTopic("smartbookshelf", 12, Topic::Fsr, topic, sizeof(topic)));
  TEST_ASSERT_EQUAL_STRING("smartbookshelf/shelf/12/fsr", topic);
  TEST_ASSERT_FALSE(buildTopic("smartbookshelf", 1, Topic::Status, topic, 10));
}

/** @brief Device → server payloads match the backend zod schemas. */
void test_payloads() {
  char out[128];
  TEST_ASSERT_GREATER_THAN(0, buildStatusPayload(true, "1.0.0", "192.168.1.50", -61, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("{\"online\":true,\"firmware\":\"1.0.0\",\"ip\":\"192.168.1.50\",\"rssi\":-61}", out);
  TEST_ASSERT_GREATER_THAN(0, buildStatusPayload(false, nullptr, nullptr, 1, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("{\"online\":false}", out);
  TEST_ASSERT_GREATER_THAN(0, buildFsrPayload(2, true, 2310, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("{\"channel\":2,\"occupied\":true,\"raw\":2310}", out);
  TEST_ASSERT_GREATER_THAN(0, buildRfidPayload("04A1B2C3D4E501", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("{\"uid\":\"04A1B2C3D4E501\"}", out);
  TEST_ASSERT_EQUAL(0, buildRfidPayload("04A1B2C3D4E501", out, 8));
}

/** @brief Colours are parsed from `#RRGGBB` only. */
void test_parse_color() {
  uint32_t rgb = 0;
  TEST_ASSERT_TRUE(parseColor("#0091EA", &rgb));
  TEST_ASSERT_EQUAL_HEX32(0x0091EA, rgb);
  TEST_ASSERT_TRUE(parseColor("#ff1744", &rgb));
  TEST_ASSERT_EQUAL_HEX32(0xFF1744, rgb);
  TEST_ASSERT_FALSE(parseColor("0091EA", &rgb));
  TEST_ASSERT_FALSE(parseColor("#0091E", &rgb));
  TEST_ASSERT_FALSE(parseColor("#0091EG", &rgb));
  TEST_ASSERT_FALSE(parseColor(nullptr, &rgb));
}

/** @brief A frame as published by the backend is parsed; missing pixels are off. */
void test_parse_led_frame() {
  const char* json =
      "{\"version\":1,\"pixels\":[{\"color\":\"#FFFFFF\",\"effect\":\"solid\"},"
      "{\"color\":\"#00C853\",\"effect\":\"blink\"},{\"color\":\"#FFFFFF\",\"effect\":\"solid\"}]}";
  LedFrame frame;
  TEST_ASSERT_TRUE(parseLedFrame(json, strlen(json), 11, &frame));
  TEST_ASSERT_EQUAL(11, frame.count);
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, frame.pixels[0].rgb);
  TEST_ASSERT_FALSE(frame.pixels[0].blink);
  TEST_ASSERT_EQUAL_HEX32(0x00C853, frame.pixels[1].rgb);
  TEST_ASSERT_TRUE(frame.pixels[1].blink);
  TEST_ASSERT_EQUAL_HEX32(0, frame.pixels[10].rgb);
  TEST_ASSERT_TRUE(frame.hasBlink());
}

/** @brief Extra pixels are ignored; invalid frames leave the previous one unchanged. */
void test_parse_led_frame_rejects_invalid() {
  LedFrame frame = defaultFrame(3, 0xFFFFFF);
  const char* extra =
      "{\"version\":1,\"pixels\":[{\"color\":\"#000001\",\"effect\":\"solid\"},{\"color\":\"#000002\",\"effect\":\"solid\"},"
      "{\"color\":\"#000003\",\"effect\":\"solid\"}]}";
  TEST_ASSERT_TRUE(parseLedFrame(extra, strlen(extra), 2, &frame));
  TEST_ASSERT_EQUAL(2, frame.count);
  TEST_ASSERT_EQUAL_HEX32(0x000002, frame.pixels[1].rgb);

  const LedFrame before = frame;
  const char* invalid[] = {
      "{\"version\":2,\"pixels\":[]}",
      "{\"version\":1}",
      "{\"version\":1,\"pixels\":[{\"color\":\"red\",\"effect\":\"solid\"}]}",
      "{\"version\":1,\"pixels\":[{\"color\":\"#FF0000\",\"effect\":\"pulse\"}]}",
      "not json",
  };
  for (const char* json : invalid) {
    TEST_ASSERT_FALSE(parseLedFrame(json, strlen(json), 11, &frame));
  }
  TEST_ASSERT_EQUAL(before.count, frame.count);
  TEST_ASSERT_EQUAL_HEX32(before.pixels[1].rgb, frame.pixels[1].rgb);
}

/** @brief Default frame: walls on even indexes, slots off. */
void test_default_frame() {
  const LedFrame frame = defaultFrame(11, 0xFFFFFF);
  TEST_ASSERT_EQUAL(11, frame.count);
  for (size_t i = 0; i < 11; ++i) {
    TEST_ASSERT_EQUAL_HEX32(i % 2 == 0 ? 0xFFFFFF : 0, frame.pixels[i].rgb);
  }
  TEST_ASSERT_FALSE(frame.hasBlink());
}

/** @brief Blinking pixels alternate every half period; solid ones never change. */
void test_color_at() {
  const Pixel blink{0x0091EA, true};
  const Pixel solid{0x00C853, false};
  TEST_ASSERT_EQUAL_HEX32(0x0091EA, colorAt(blink, 0));
  TEST_ASSERT_EQUAL_HEX32(0x0091EA, colorAt(blink, kBlinkHalfPeriodMs - 1));
  TEST_ASSERT_EQUAL_HEX32(0, colorAt(blink, kBlinkHalfPeriodMs));
  TEST_ASSERT_EQUAL_HEX32(0x0091EA, colorAt(blink, 2 * kBlinkHalfPeriodMs));
  TEST_ASSERT_EQUAL_HEX32(0x00C853, colorAt(solid, kBlinkHalfPeriodMs));
}

/** @brief Test runner entry point. */
/** @brief A complete, valid set of settings. */
static shelf::NetworkSettings validSettings() {
  shelf::NetworkSettings settings;
  strcpy(settings.wifiSsid, "Home");
  strcpy(settings.wifiPassword, "password1");
  strcpy(settings.mqttHost, "192.168.1.10");
  strcpy(settings.devicePassword, "smartshelf");
  return settings;
}

/** @brief Each field is checked; an open network (empty password) is allowed. */
void test_validate_settings() {
  shelf::NetworkSettings settings = validSettings();
  TEST_ASSERT_EQUAL(shelf::SettingsError::None, shelf::validateSettings(settings));
  settings.wifiPassword[0] = '\0';
  TEST_ASSERT_EQUAL(shelf::SettingsError::None, shelf::validateSettings(settings));
  strcpy(settings.wifiPassword, "short");
  TEST_ASSERT_EQUAL(shelf::SettingsError::WifiPassword, shelf::validateSettings(settings));

  settings = validSettings();
  settings.wifiSsid[0] = '\0';
  TEST_ASSERT_EQUAL(shelf::SettingsError::WifiSsid, shelf::validateSettings(settings));

  settings = validSettings();
  strcpy(settings.mqttHost, "my-pc.local");
  TEST_ASSERT_EQUAL(shelf::SettingsError::None, shelf::validateSettings(settings));
  strcpy(settings.mqttHost, "http://pc");
  TEST_ASSERT_EQUAL(shelf::SettingsError::MqttHost, shelf::validateSettings(settings));
  settings.mqttHost[0] = '\0';
  TEST_ASSERT_EQUAL(shelf::SettingsError::MqttHost, shelf::validateSettings(settings));

  settings = validSettings();
  settings.mqttPort = 0;
  TEST_ASSERT_EQUAL(shelf::SettingsError::MqttPort, shelf::validateSettings(settings));

  settings = validSettings();
  strcpy(settings.devicePassword, "1234567");
  TEST_ASSERT_EQUAL(shelf::SettingsError::DevicePassword, shelf::validateSettings(settings));

  TEST_ASSERT_TRUE(shelf::isConfigured(validSettings()));
  TEST_ASSERT_FALSE(shelf::isConfigured(shelf::NetworkSettings{}));
}

/** @brief Values that do not fit are rejected and leave the buffer unchanged. */
void test_copy_setting() {
  char buffer[5] = "abc";
  TEST_ASSERT_TRUE(shelf::copySetting(buffer, sizeof(buffer), "wxyz"));
  TEST_ASSERT_EQUAL_STRING("wxyz", buffer);
  TEST_ASSERT_FALSE(shelf::copySetting(buffer, sizeof(buffer), "toolong"));
  TEST_ASSERT_EQUAL_STRING("wxyz", buffer);
  TEST_ASSERT_FALSE(shelf::copySetting(buffer, sizeof(buffer), nullptr));
}

/** @brief Only plain numbers 1–65535 are ports. */
void test_parse_port() {
  uint16_t port = 0;
  TEST_ASSERT_TRUE(shelf::parsePort("1883", &port));
  TEST_ASSERT_EQUAL_UINT16(1883, port);
  TEST_ASSERT_TRUE(shelf::parsePort("65535", &port));
  TEST_ASSERT_EQUAL_UINT16(65535, port);
  TEST_ASSERT_FALSE(shelf::parsePort("0", &port));
  TEST_ASSERT_FALSE(shelf::parsePort("65536", &port));
  TEST_ASSERT_FALSE(shelf::parsePort("99999", &port));
  TEST_ASSERT_FALSE(shelf::parsePort("18 83", &port));
  TEST_ASSERT_FALSE(shelf::parsePort("-1", &port));
  TEST_ASSERT_FALSE(shelf::parsePort("", &port));
  TEST_ASSERT_EQUAL_UINT16(65535, port);
}

/** @brief Markup characters are escaped; an overflow is reported and the output stays terminated. */
void test_html_escape() {
  char out[64];
  TEST_ASSERT_TRUE(shelf::htmlEscape("<a href=\"x\">Tom & Jerry's</a>", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("&lt;a href=&quot;x&quot;&gt;Tom &amp; Jerry&#39;s&lt;/a&gt;", out);
  char small[8];
  TEST_ASSERT_FALSE(shelf::htmlEscape("abc&def", small, sizeof(small)));
  TEST_ASSERT_EQUAL_STRING("abc", small);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_fsr_first_sample_sets_state);
  RUN_TEST(test_fsr_press_is_debounced);
  RUN_TEST(test_fsr_short_spike_ignored);
  RUN_TEST(test_fsr_hysteresis);
  RUN_TEST(test_fsr_millis_wraparound);
  RUN_TEST(test_format_uid);
  RUN_TEST(test_rfid_repeat_filter);
  RUN_TEST(test_build_topic);
  RUN_TEST(test_payloads);
  RUN_TEST(test_parse_color);
  RUN_TEST(test_parse_led_frame);
  RUN_TEST(test_parse_led_frame_rejects_invalid);
  RUN_TEST(test_default_frame);
  RUN_TEST(test_color_at);
  RUN_TEST(test_validate_settings);
  RUN_TEST(test_copy_setting);
  RUN_TEST(test_parse_port);
  RUN_TEST(test_html_escape);
  return UNITY_END();
}
