/**
 * @file rfid_reader.h
 * @brief MFRC522 (RC522) reader: polls for tags and reports each presentation once.
 */
#pragma once

#include <MFRC522.h>

#include "rfid_filter.h"

/**
 * @brief Called for a newly presented tag.
 * @param uidHex UID as upper-case hex without separators.
 */
using RfidTagHandler = void (*)(const char* uidHex);

/**
 * @brief RC522 reader on the VSPI bus.
 */
class RfidReader {
 public:
  /** @brief Creates the reader for the pins of `config.h`. */
  RfidReader();

  /** @brief Starts SPI and initialises the reader. */
  void begin();

  /**
   * @brief Polls for a tag and checks the reader health; call from `loop()`.
   * @param nowMs Current `millis()`.
   * @param onTag Called for every reported tag (may be `nullptr`).
   */
  void tick(uint32_t nowMs, RfidTagHandler onTag);

  /** @brief Whether the reader answered the last version check. */
  bool present() const { return present_; }

  /** @brief Chip version register: 0x91/0x92 for a genuine MFRC522, other values for clones, 0x00/0xFF = no answer. */
  uint8_t version() const { return version_; }

 private:
  /** @brief Reads the version register and updates @ref present_. */
  void checkVersion();

  MFRC522 mfrc522_;
  shelf::RfidRepeatFilter filter_;
  bool present_ = false;
  uint8_t version_ = 0;
  uint32_t lastPollMs_ = 0;
  uint32_t lastHealthCheckMs_ = 0;
};
