/**
 * @file fsr_bank.cpp
 * @brief Implementation of @ref FsrBank.
 */
#include "fsr_bank.h"

#include <Arduino.h>

namespace {

/** @brief Thresholds shared by all channels. */
constexpr shelf::FsrConfig kFsrConfig{config::kFsrOnThreshold, config::kFsrOffThreshold, config::kFsrDebounceMs};

}  // namespace

FsrBank::FsrBank()
    : channels_{shelf::FsrChannel(kFsrConfig), shelf::FsrChannel(kFsrConfig), shelf::FsrChannel(kFsrConfig),
                shelf::FsrChannel(kFsrConfig), shelf::FsrChannel(kFsrConfig)} {
  static_assert(config::kFsrCount == 5, "update the channel initialiser list");
}

void FsrBank::begin() {
  analogReadResolution(12);
  for (uint8_t pin : config::kFsrPins) {
    // 11 dB attenuation: the full 0–3.3 V range of the voltage divider.
    analogSetPinAttenuation(pin, ADC_11db);
  }
}

void FsrBank::tick(uint32_t nowMs, FsrChangeHandler onChange) {
  if (sampled_ && nowMs - lastSampleMs_ < config::kFsrSampleMs) return;
  sampled_ = true;
  lastSampleMs_ = nowMs;
  for (size_t channel = 0; channel < config::kFsrCount; ++channel) {
    const uint16_t raw = static_cast<uint16_t>(analogRead(config::kFsrPins[channel]));
    if (channels_[channel].update(raw, nowMs) && onChange != nullptr) {
      onChange(static_cast<uint8_t>(channel), channels_[channel].occupied(), channels_[channel].filtered());
    }
  }
}
