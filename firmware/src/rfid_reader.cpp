/**
 * @file rfid_reader.cpp
 * @brief Implementation of @ref RfidReader.
 */
#include "rfid_reader.h"

#include <SPI.h>

#include "config.h"

RfidReader::RfidReader()
    : mfrc522_(config::kRfidSsPin, config::kRfidRstPin), filter_(config::kRfidRepeatWindowMs) {}

void RfidReader::begin() {
  SPI.begin(config::kRfidSckPin, config::kRfidMisoPin, config::kRfidMosiPin, config::kRfidSsPin);
  mfrc522_.PCD_Init();
  checkVersion();
  lastHealthCheckMs_ = millis();
  if (present_) {
    Serial.printf("[rfid] RC522 ready (version 0x%02X)\n", version_);
  } else {
    Serial.println("[rfid] RC522 not responding - check J4 wiring and 3.3 V");
  }
}

void RfidReader::checkVersion() {
  version_ = mfrc522_.PCD_ReadRegister(MFRC522::VersionReg);
  present_ = version_ != 0x00 && version_ != 0xFF;
}

void RfidReader::tick(uint32_t nowMs, RfidTagHandler onTag) {
  // RC522 modules occasionally stop answering (supply dips, long wires):
  // re-initialise when the version register no longer reads back.
  if (nowMs - lastHealthCheckMs_ >= config::kRfidHealthCheckMs) {
    lastHealthCheckMs_ = nowMs;
    const bool wasPresent = present_;
    checkVersion();
    if (!present_) {
      mfrc522_.PCD_Init();
      checkVersion();
    }
    if (present_ != wasPresent) {
      Serial.printf("[rfid] RC522 %s\n", present_ ? "recovered" : "lost");
    }
  }

  if (!present_ || nowMs - lastPollMs_ < config::kRfidPollMs) return;
  lastPollMs_ = nowMs;

  if (!mfrc522_.PICC_IsNewCardPresent() || !mfrc522_.PICC_ReadCardSerial()) return;

  char uid[shelf::kUidHexSize];
  const bool valid = shelf::formatUid(mfrc522_.uid.uidByte, mfrc522_.uid.size, uid, sizeof(uid));
  mfrc522_.PICC_HaltA();
  if (!valid) return;
  if (filter_.accept(uid, nowMs) && onTag != nullptr) onTag(uid);
}
