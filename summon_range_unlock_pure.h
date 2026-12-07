#pragma once
#include <stdint.h>
#include <string.h>

static constexpr uint16_t SUMMON_RANGE_CAR_POS_ID = 0x309u;
static constexpr uint16_t SUMMON_RANGE_PHONE_POS_ID = 0x3DBu;
static constexpr uint16_t SUMMON_RANGE_GOAL_POS_ID = 0x3DCu;
static constexpr uint32_t SUMMON_RANGE_STALE_MS = 5000u;
static constexpr uint32_t SUMMON_RANGE_PERIOD_MS = 100u;

// C6-OTA zero-coordinate guard: reject 0x309 payloads whose 57-bit coordinate
// field (bytes 0..6 + byte 7 bit 0) is all zero so uninitialized GPS never
// overwrites the phone position.
static inline bool summonRangeCoordsNonZeroPure(const uint8_t data[8]) {
  if (!data) return false;
  for (uint8_t i = 0; i < 7u; ++i) {
    if (data[i] != 0u) return true;
  }
  return (data[7] & 0x01u) != 0u;
}

// P4can-No-Reboot v3.29.3 0x309 -> 0x3DB payload transform:
// Copies bits 0..56 (bytes 0..6 and byte 7 bit 0) from carPos (0x309) into
// stockPhone (0x3DB), preserving bits 57..63 (data[7] & 0xFE) of stockPhone.
static inline bool summonRangeApplyPure(const uint8_t carPos[8],
                                          const uint8_t stockPhone[8],
                                          uint8_t out[8]) {
  if (!carPos || !stockPhone || !out) return false;
  if (!summonRangeCoordsNonZeroPure(carPos)) return false;
  memcpy(out, carPos, 7u);
  out[7] = (uint8_t)((stockPhone[7] & 0xFEu) | (carPos[7] & 0x01u));
  return true;
}
