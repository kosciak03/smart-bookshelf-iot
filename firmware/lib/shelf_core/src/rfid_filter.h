/**
 * @file rfid_filter.h
 * @brief RFID UID formatting and suppression of repeated reads.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace shelf {

/** @brief Longest UID in bytes (ISO/IEC 14443 triple size). */
constexpr size_t kMaxUidBytes = 10;
/** @brief Buffer size for a hex UID including the terminating zero. */
constexpr size_t kUidHexSize = kMaxUidBytes * 2 + 1;

/**
 * @brief Formats a tag UID as upper-case hex without separators.
 *
 * @param bytes UID bytes as read from the tag.
 * @param length Number of bytes; only 4, 7 and 10 (single, double, triple size) are valid.
 * @param out Output buffer.
 * @param outSize Size of @p out; at least `2 * length + 1`.
 * @return `true` on success; `false` for an invalid length or a too small buffer.
 */
bool formatUid(const uint8_t* bytes, size_t length, char* out, size_t outSize);

/**
 * @brief Suppresses repeated reads of the same tag.
 *
 * A tag lying on the reader is detected again and again. The same UID is
 * reported only after it has not been seen for the configured window, so one
 * presentation produces one message. A different UID is reported at once.
 */
class RfidRepeatFilter {
 public:
  /**
   * @brief Creates a filter.
   * @param windowMs Quiet time after which the same UID is reported again.
   */
  explicit RfidRepeatFilter(uint32_t windowMs);

  /**
   * @brief Registers a read.
   * @param uidHex UID as produced by @ref formatUid.
   * @param nowMs Current time in milliseconds (wrap-around safe).
   * @return `true` if the read should be reported.
   */
  bool accept(const char* uidHex, uint32_t nowMs);

 private:
  uint32_t windowMs_;
  char lastUid_[kUidHexSize] = {0};
  uint32_t lastSeenMs_ = 0;
  bool hasLast_ = false;
};

}  // namespace shelf
