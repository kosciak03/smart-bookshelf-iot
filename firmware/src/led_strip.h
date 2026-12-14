/**
 * @file led_strip.h
 * @brief WS2812B strip driver: shows the LED frame from the server, blinks without `delay()`.
 */
#pragma once

#include <Adafruit_NeoPixel.h>

#include "shelf_protocol.h"

/**
 * @brief Drives the LED strip.
 *
 * The strip is only rewritten when something visible changes: a new frame,
 * a blink phase change or a step of the test sequence.
 */
class LedStrip {
 public:
  /** @brief Creates the driver for the pin and LED count of `config.h`. */
  LedStrip();

  /** @brief Initialises the strip and starts the power-on test (each LED lights up in turn). */
  void begin();

  /**
   * @brief Sets the frame to show.
   * @param frame Frame received from the server or the default frame.
   */
  void setFrame(const shelf::LedFrame& frame);

  /**
   * @brief Starts the test sequence: every LED white in turn, then all red, green and blue.
   *
   * Used at power-on and by the `ledtest` console command. The normal frame
   * returns when the test ends.
   */
  void startTest();

  /**
   * @brief Shows a progress bar immediately (used during an OTA update, when `loop()` does not run).
   * @param percent 0–100.
   * @param rgb Colour of the lit part.
   */
  void showProgress(unsigned percent, uint32_t rgb);

  /**
   * @brief Updates the strip; call from `loop()`.
   * @param nowMs Current `millis()`.
   */
  void tick(uint32_t nowMs);

 private:
  /** @brief Writes the current frame to the strip. */
  void renderFrame(uint32_t nowMs);
  /** @brief Writes one step of the test sequence. */
  void renderTestStep();

  Adafruit_NeoPixel strip_;
  shelf::LedFrame frame_;
  bool dirty_ = true;
  bool lastBlinkOn_ = false;
  int testStep_ = -1;
  uint32_t testStepStartMs_ = 0;
};
