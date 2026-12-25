#pragma once
#include <stdint.h>

// Extra vetoes only. Never grant access to the bus or restart a send window.
struct ParkingReplayGuard {
  bool freshGear;
  bool parked;
  bool freshAssist;
  bool assistActive;
  bool summoning;
  uint32_t lastVehicleMs;

  const char *block(uint32_t now, uint32_t freshnessMs) const {
    if (!freshGear) return "gear-unknown";
    if (!parked) return "not-parked";
    if (summoning) return "summoning";
    if (!freshAssist) return "assist-unknown";
    if (assistActive) return "assist-active";
    // RX may have run after the service tick sampled millis().
    if (lastVehicleMs && (int32_t)(now - lastVehicleMs) < (int32_t)freshnessMs)
      return "vehicle-active";
    return nullptr;
  }
};

// Record a quiet interval before the first new RX timestamp replaces the old
// one. No implication about MCU resets, vehicle sleep or Sentry mode.
static inline uint32_t parkingLongGapMs(uint32_t previous, uint32_t now) {
  const uint32_t gap = now - previous;
  return previous && gap >= 60000u && gap <= INT32_MAX ? gap : 0u;
}
