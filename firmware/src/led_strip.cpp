/**
 * @file led_strip.cpp
 * @brief Implementation of @ref LedStrip.
 */
#include "led_strip.h"

#include "config.h"

namespace {

/** @brief Colours shown by the whole strip at the end of the test. */
constexpr uint32_t kTestColors[] = {0xFF0000, 0x00FF00, 0x0000FF};
/** @brief Number of whole-strip colour steps. */
constexpr int kTestColorSteps = sizeof(kTestColors) / sizeof(kTestColors[0]);
/** @brief Duration of one whole-strip colour step, in ms. */
constexpr uint32_t kTestColorStepMs = 400;

}  // namespace

LedStrip::LedStrip()
    : strip_(config::kLedCount, config::kLedPin, NEO_GRB + NEO_KHZ800),
      frame_(shelf::defaultFrame(config::kLedCount, config::kWallColor)) {}

void LedStrip::begin() {
  strip_.begin();
  strip_.setBrightness(config::kLedBrightness);
  strip_.clear();
  strip_.show();
  startTest();
}

void LedStrip::setFrame(const shelf::LedFrame& frame) {
  frame_ = frame;
  dirty_ = true;
}

void LedStrip::startTest() {
  testStep_ = 0;
  testStepStartMs_ = millis();
  renderTestStep();
}

void LedStrip::showProgress(unsigned percent, uint32_t rgb) {
  const size_t lit = (static_cast<size_t>(percent > 100 ? 100 : percent) * config::kLedCount + 50) / 100;
  testStep_ = -1;
  strip_.clear();
  for (size_t i = 0; i < lit; ++i) strip_.setPixelColor(i, rgb);
  strip_.show();
  dirty_ = true;  // The frame comes back on the next tick (e.g. after a failed update).
}

void LedStrip::tick(uint32_t nowMs) {
  if (testStep_ >= 0) {
    const int ledSteps = static_cast<int>(config::kLedCount);
    const uint32_t stepMs = testStep_ < ledSteps ? config::kLedTestStepMs : kTestColorStepMs;
    if (nowMs - testStepStartMs_ < stepMs) return;
    testStepStartMs_ = nowMs;
    ++testStep_;
    if (testStep_ >= ledSteps + kTestColorSteps) {
      testStep_ = -1;
      dirty_ = true;
    } else {
      renderTestStep();
      return;
    }
  }

  const bool blinkOn = (nowMs / shelf::kBlinkHalfPeriodMs) % 2 == 0;
  if (frame_.hasBlink() && blinkOn != lastBlinkOn_) dirty_ = true;
  lastBlinkOn_ = blinkOn;
  if (dirty_) renderFrame(nowMs);
}

void LedStrip::renderFrame(uint32_t nowMs) {
  for (size_t i = 0; i < config::kLedCount; ++i) {
    const uint32_t rgb = i < frame_.count ? shelf::colorAt(frame_.pixels[i], nowMs) : 0;
    strip_.setPixelColor(i, rgb);
  }
  strip_.show();
  dirty_ = false;
}

void LedStrip::renderTestStep() {
  const int ledSteps = static_cast<int>(config::kLedCount);
  strip_.clear();
  if (testStep_ < ledSteps) {
    strip_.setPixelColor(testStep_, 0xFFFFFF);
  } else {
    strip_.fill(kTestColors[testStep_ - ledSteps]);
  }
  strip_.show();
}
