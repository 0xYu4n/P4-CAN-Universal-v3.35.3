#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static constexpr uint16_t SUMMON_RANGE_CAR_POS_ID = 0x309u;
static constexpr uint16_t SUMMON_RANGE_PHONE_POS_ID = 0x3DBu;
static constexpr uint16_t SUMMON_RANGE_GOAL_POS_ID = 0x3DCu;
static constexpr uint32_t SUMMON_RANGE_CAR_FRESH_MS = 5000u;
static constexpr uint32_t SUMMON_RANGE_STALE_MS = 15000u;
static constexpr uint32_t SUMMON_RANGE_WAKE_CACHE_MS = 30000u;
static constexpr uint32_t SUMMON_RANGE_PERIOD_MS = 107u;  // 质数周期，打破与原车整百/整秒周期的锁相共振
static constexpr uint32_t SUMMON_RANGE_GUARD_BEFORE_MS = 45u;
static constexpr uint32_t SUMMON_RANGE_GUARD_AFTER_MS = 35u;
static constexpr uint32_t SUMMON_RANGE_ERROR_BACKOFF_MS = 250u;
static constexpr uint32_t SUMMON_RANGE_MIN_PERIOD_MS = 200u;
static constexpr uint32_t SUMMON_RANGE_MAX_PERIOD_MS = 15000u;

static inline bool summonRangePeriodicSafePure(uint32_t nowMs,
                                               uint32_t stockMs,
                                               uint32_t stockPeriodMs,
                                               uint32_t backoffUntilMs) {
  if (backoffUntilMs != 0u && (int32_t)(nowMs - backoffUntilMs) < 0) return false;
  if (stockMs == 0u) return false;
  const uint32_t age = (uint32_t)(nowMs - stockMs);
  if (age < 15u) return false;
  if (stockPeriodMs >= SUMMON_RANGE_MIN_PERIOD_MS &&
      stockPeriodMs <= SUMMON_RANGE_MAX_PERIOD_MS) {
    const uint32_t phase = age % stockPeriodMs;
    if (phase >= (stockPeriodMs - SUMMON_RANGE_GUARD_BEFORE_MS) ||
        phase <= SUMMON_RANGE_GUARD_AFTER_MS) {
      return false;
    }
  } else if (age >= 955u) {
    const uint32_t secPhase = age % 1000u;
    if (secPhase >= 955u || secPhase <= SUMMON_RANGE_GUARD_AFTER_MS) {
      return false;
    }
  }
  return true;
}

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

// Decode 0x309 / 0x3DB / 0x3DC signed LE coordinates (1e-6 deg):
// lat = bits 0..27 (28-bit two's complement), lon = bits 28..56 (29-bit two's complement).
static inline bool summonRangeCoordsDecodePure(const uint8_t data[8],
                                               int32_t &latE6,
                                               int32_t &lonE6) {
  if (!data) return false;
  uint64_t raw = 0u;
  for (uint8_t i = 0u; i < 8u; ++i) {
    raw |= ((uint64_t)data[i]) << (8u * i);
  }
  uint32_t latRaw = (uint32_t)(raw & 0x0FFFFFFFull);
  if ((latRaw & 0x08000000u) != 0u) latRaw |= 0xF0000000u;
  uint32_t lonRaw = (uint32_t)((raw >> 28u) & 0x1FFFFFFFull);
  if ((lonRaw & 0x10000000u) != 0u) lonRaw |= 0xE0000000u;
  latE6 = (int32_t)latRaw;
  lonE6 = (int32_t)lonRaw;
  return true;
}

// Planar equirectangular distance in meters for 1e-6 deg coordinates, capped at 20000 m.
static inline int32_t summonRangeDistanceMPure(int32_t lat1E6,
                                               int32_t lon1E6,
                                               int32_t lat2E6,
                                               int32_t lon2E6) {
  constexpr float kDegToRad = 0.0174532925f;
  const float dLat = (float)(lat2E6 - lat1E6) * 1e-6f;
  const float dLon = (float)(lon2E6 - lon1E6) * 1e-6f;
  const float cosLat = cosf((float)lat1E6 * 1e-6f * kDegToRad);
  const float mLat = dLat * 111320.0f;
  const float mLon = dLon * 111320.0f * cosLat;
  const float dist = sqrtf(mLat * mLat + mLon * mLon);
  if (dist > 20000.0f) return 20000;
  return (int32_t)(dist + 0.5f);
}

static inline void summonRangeFormatHexPure(const uint8_t data[8],
                                            bool valid,
                                            char out[17]) {
  if (!out) return;
  if (!valid || !data) {
    out[0] = '\0';
    return;
  }
  for (uint8_t i = 0u; i < 8u; ++i) {
    snprintf(out + (i * 2u), 3u, "%02X", data[i]);
  }
  out[16] = '\0';
}
