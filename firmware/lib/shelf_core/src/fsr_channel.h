/**
 * @file fsr_channel.h
 * @brief Debounced occupancy detection for one force-sensitive resistor (FSR).
 *
 * Hardware-independent: the caller passes raw ADC samples and the current time,
 * so the logic runs both on the ESP32 and in native unit tests.
 */
#pragma once

#include <stdint.h>

namespace shelf {

/**
 * @brief Thresholds and timing of an FSR channel.
 *
 * Pressing the sensor raises the ADC value. A channel becomes occupied when
 * the filtered value reaches @ref onThreshold and empty again only when it
 * falls to @ref offThreshold or below (hysteresis), and every change must be
 * stable for @ref debounceMs.
 */
struct FsrConfig {
  /** @brief Filtered ADC value (0–4095) at or above which a slot counts as occupied. */
  uint16_t onThreshold;
  /** @brief Filtered ADC value at or below which an occupied slot becomes empty. Must be lower than @ref onThreshold. */
  uint16_t offThreshold;
  /** @brief Time a new state must persist before it is accepted, in milliseconds. */
  uint32_t debounceMs;
};

/**
 * @brief State machine of one FSR channel: smoothing, hysteresis and debounce.
 */
class FsrChannel {
 public:
  /**
   * @brief Creates a channel.
   * @param config Thresholds and debounce time.
   */
  explicit FsrChannel(const FsrConfig& config);

  /**
   * @brief Feeds one raw ADC sample.
   *
   * The first sample sets the state directly (no debounce), so a book lying
   * on the shelf at power-up is reported as present right away.
   *
   * @param raw Raw 12-bit ADC value (0–4095).
   * @param nowMs Current time in milliseconds (wrap-around safe).
   * @return `true` when the debounced state changed with this sample.
   */
  bool update(uint16_t raw, uint32_t nowMs);

  /** @brief Debounced state: `true` = a book is in the slot. */
  bool occupied() const { return occupied_; }

  /** @brief Smoothed ADC value (exponential moving average, 0–4095). */
  uint16_t filtered() const { return filtered_; }

  /** @brief Whether at least one sample was received. */
  bool initialized() const { return initialized_; }

 private:
  FsrConfig config_;
  bool initialized_ = false;
  bool occupied_ = false;
  uint16_t filtered_ = 0;
  bool pending_ = false;
  uint32_t pendingSinceMs_ = 0;
};

}  // namespace shelf
