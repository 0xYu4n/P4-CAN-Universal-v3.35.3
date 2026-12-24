#pragma once
#include <stdint.h>

// Only module-owned, non-emergency requests can be cancelled by a turn.
// Keep independent latches so a new reverse event can warn after a door event.
constexpr uint8_t LIGHTING_HAZARD_DOOR = 1u;
constexpr uint8_t LIGHTING_HAZARD_REVERSE = 2u;
constexpr uint32_t LIGHTING_TURN_CLEAR_MS = 1200u;

struct LightingHazardPriority {
  uint8_t cancelled = 0;
  bool waiting = false;
  bool clearing = false;
  uint32_t clearSinceMs = 0, lastIdleMs = 0;
};

// End cancellation when its source clears, even if the lamp bus goes quiet.
static inline uint8_t lightingHazardStepPure(LightingHazardPriority &s,
    uint8_t sources, uint8_t mode, bool turn, bool lightsOff,
    uint32_t now) {
  if (!sources || (mode != 1u && mode != 2u)) {
    s = {};
    return sources;
  }
  if (mode == 1u) {
    s.cancelled = turn ? sources : uint8_t(s.cancelled & sources);
    return uint8_t(sources & ~s.cancelled);
  }
  if (turn) {
    s.waiting = true;
    s.clearing = false;
  } else if (s.waiting) {
    // A dark blink interval is not the end of the turn. Require continuous
    // fresh idle feedback. Missing feedback cannot authorize a restart.
    if (!lightsOff) {
      s.clearing = false;
    } else if (!s.clearing || now - s.lastIdleMs > 500u) {
      s.clearing = true;
      s.clearSinceMs = now;
    } else if (now - s.clearSinceMs >= LIGHTING_TURN_CLEAR_MS) {
      s.waiting = s.clearing = false;
    }
  }
  if (lightsOff) s.lastIdleMs = now;
  return s.waiting ? 0u : sources;
}
