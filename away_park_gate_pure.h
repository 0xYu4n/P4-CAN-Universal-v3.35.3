#pragma once
#include <stdint.h>

static constexpr uint32_t AWAY_PARK_ENABLE_TIMEOUT_MS = 120000u;
static constexpr uint32_t AWAY_PARK_STOCK_FRESH_MS = 500u;
static constexpr uint32_t AWAY_PARK_DAS_FRESH_MS = 800u;

struct AwayParkGate {
  bool supported, masterOff, passive, hold;
  bool enabled, armed, parked, dasValid;
  uint32_t enabledAt, gearMs, dasMs, stockMs, slotMs;
  uint8_t slotType;

  static bool fresh(uint32_t now, uint32_t stamp, uint32_t limit) {
    return stamp != 0u && now - stamp <= limit;
  }
  static bool allowOccupancyReplay(bool parked, uint32_t gearStamp, uint32_t now) {
    return !parked && fresh(now, gearStamp, 800u);
  }
  bool dasFresh(uint32_t now) const {
    return dasValid && fresh(now, dasMs, AWAY_PARK_DAS_FRESH_MS);
  }
  bool stockFresh(uint32_t now) const {
    return fresh(now, stockMs, AWAY_PARK_STOCK_FRESH_MS);
  }
  const char *enableBlock() const {
    if (!supported) return "can-unavailable";
    if (masterOff) return "master-off";
    if (passive) return "passive";
    if (hold) return "tx-hold";
    return nullptr;
  }
  // A current request template only proves that the module can send.
  // It cannot prove that the car has selected a space or accepted a request.
  const char *beginBlock(uint32_t now) const {
    if (const char *reason = enableBlock()) return reason;
    if (!enabled) return "disabled";
    if (!armed) return "not-armed";
    if (!fresh(now, enabledAt, AWAY_PARK_ENABLE_TIMEOUT_MS - 1u)) return "expired";
    if (!fresh(now, gearMs, 800u)) return "waiting-gear";
    if (parked) return "parked";
    if (!dasFresh(now)) return "waiting-das";
    if (!stockFresh(now)) return "no fresh 0x293";
    if (!fresh(now, slotMs, 2000u) || slotType > 3u) return "waiting-slot";
    return nullptr;
  }
};
