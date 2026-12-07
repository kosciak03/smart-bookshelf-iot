/**
 * @file fsr_bank.h
 * @brief Samples the five FSR pressure sensors and reports debounced slot changes.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "fsr_channel.h"

/**
 * @brief Called when a channel changes its debounced state.
 * @param channel FSR channel 0–4.
 * @param occupied New state.
 * @param raw Smoothed ADC value.
 */
using FsrChangeHandler = void (*)(uint8_t channel, bool occupied, uint16_t raw);

/**
 * @brief All FSR channels of the shelf.
 */
class FsrBank {
 public:
  /** @brief Creates the channels with the thresholds of `config.h`. */
  FsrBank();

  /** @brief Configures the ADC (12 bit, 0–3.3 V range). */
  void begin();

  /**
   * @brief Samples all channels when the sample interval has elapsed; call from `loop()`.
   * @param nowMs Current `millis()`.
   * @param onChange Called for every channel whose state changed (may be `nullptr`).
   */
  void tick(uint32_t nowMs, FsrChangeHandler onChange);

  /**
   * @brief Debounced state of a channel.
   * @param channel FSR channel 0–4.
   */
  bool occupied(size_t channel) const { return channels_[channel].occupied(); }

  /**
   * @brief Smoothed ADC value of a channel.
   * @param channel FSR channel 0–4.
   */
  uint16_t filtered(size_t channel) const { return channels_[channel].filtered(); }

  /** @brief Whether every channel has been sampled at least once. */
  bool ready() const { return channels_[0].initialized(); }

 private:
  shelf::FsrChannel channels_[config::kFsrCount];
  uint32_t lastSampleMs_ = 0;
  bool sampled_ = false;
};
