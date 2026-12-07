/**
 * @file fsr_channel.cpp
 * @brief Implementation of @ref shelf::FsrChannel.
 */
#include "fsr_channel.h"

namespace shelf {

FsrChannel::FsrChannel(const FsrConfig& config) : config_(config) {}

bool FsrChannel::update(uint16_t raw, uint32_t nowMs) {
  if (raw > 4095) raw = 4095;

  if (!initialized_) {
    initialized_ = true;
    filtered_ = raw;
    occupied_ = raw >= config_.onThreshold;
    return false;
  }

  // Exponential moving average with weight 1/4 for the new sample: removes
  // ADC noise while still reacting within a few samples.
  filtered_ = static_cast<uint16_t>((static_cast<uint32_t>(filtered_) * 3 + raw + 2) / 4);

  const bool target = occupied_ ? filtered_ > config_.offThreshold : filtered_ >= config_.onThreshold;
  if (target == occupied_) {
    pending_ = false;
    return false;
  }
  if (!pending_) {
    pending_ = true;
    pendingSinceMs_ = nowMs;
  }
  if (nowMs - pendingSinceMs_ >= config_.debounceMs) {
    occupied_ = target;
    pending_ = false;
    return true;
  }
  return false;
}

}  // namespace shelf
