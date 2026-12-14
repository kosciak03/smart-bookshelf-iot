/**
 * @file settings_store.h
 * @brief Network settings kept in the ESP32 flash (NVS, survives power-off and firmware updates).
 */
#pragma once

#include "network_settings.h"

namespace settings_store {

/**
 * @brief Loads the saved settings.
 *
 * Without saved settings the values of `secrets.h` (if present) are used, and
 * the device password falls back to `config::kDefaultDevicePassword`.
 */
shelf::NetworkSettings load();

/** @brief Saves the settings. @return `false` if writing the flash failed. */
bool save(const shelf::NetworkSettings& settings);

/** @brief Whether settings were ever saved (from the portal). */
bool hasSaved();

}  // namespace settings_store
