/**
 * @file rfid_filter.cpp
 * @brief Implementation of @ref shelf::formatUid and @ref shelf::RfidRepeatFilter.
 */
#include "rfid_filter.h"

#include <string.h>

namespace shelf {

bool formatUid(const uint8_t* bytes, size_t length, char* out, size_t outSize) {
  if (length != 4 && length != 7 && length != 10) return false;
  if (out == nullptr || outSize < length * 2 + 1) return false;
  static const char kHex[] = "0123456789ABCDEF";
  for (size_t i = 0; i < length; ++i) {
    out[i * 2] = kHex[bytes[i] >> 4];
    out[i * 2 + 1] = kHex[bytes[i] & 0x0F];
  }
  out[length * 2] = '\0';
  return true;
}

RfidRepeatFilter::RfidRepeatFilter(uint32_t windowMs) : windowMs_(windowMs) {}

bool RfidRepeatFilter::accept(const char* uidHex, uint32_t nowMs) {
  const bool same = hasLast_ && strncmp(lastUid_, uidHex, kUidHexSize) == 0;
  const bool recent = same && nowMs - lastSeenMs_ < windowMs_;
  // Every read refreshes the timer, so a tag left on the reader stays silent.
  lastSeenMs_ = nowMs;
  if (recent) return false;
  strncpy(lastUid_, uidHex, kUidHexSize - 1);
  lastUid_[kUidHexSize - 1] = '\0';
  hasLast_ = true;
  return true;
}

}  // namespace shelf
