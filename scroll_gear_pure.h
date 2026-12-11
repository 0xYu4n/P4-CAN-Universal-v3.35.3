#pragma once
// ─────────────────────────────────────────────────────────────
// 滚轮换挡安全判定（纯逻辑，零 Arduino 依赖，可宿主单测）
//
// 右滚轮向上滚 -> D，向下滚 -> R。仅当以下条件全部满足才允许发换挡帧：
//   1. 对应方向开关已开启；
//   2. 滚轮动作是最近 SCROLL_GEAR_REQ_TTL_MS 内发生的（旧动作不会延迟生效）；
//   3. 挡位（0x118）、车速（0x257）、刹车（0x145）三路数据都在
//      SCROLL_GEAR_FRESH_MS 内刷新过，任一路过期/无效一律拒绝；
//   4. 车速为 0（|v| ≤ 1 个 LSB = 0.08 km/h）；
//   5. 驾驶员正在踩刹车（0x145 ESP_driverBrakeApply == 2，与 SmartShift 同源）；
//   6. Autopilot 未接管（DAS 状态有效且非手动时拒绝）；
//   7. 目标挡位与当前挡位不同。
// ─────────────────────────────────────────────────────────────
#include <stdint.h>

static constexpr uint32_t SCROLL_GEAR_FRESH_MS = 500u;
static constexpr uint32_t SCROLL_GEAR_REQ_TTL_MS = 400u;
static constexpr int32_t SCROLL_GEAR_STOP_CENTI_KPH = 8;  // 0.08 km/h = DI_vehicleSpeed 1 LSB
static constexpr uint8_t SCROLL_GEAR_BRAKE_APPLIED = 2u;  // ESP_driverBrakeApply: 2 = APPLIED

enum ScrollGearReqPure : uint8_t {
  SCROLL_GEAR_REQ_NONE = 0u,
  SCROLL_GEAR_REQ_D = 1u,  // 右滚轮向上
  SCROLL_GEAR_REQ_R = 2u,  // 右滚轮向下
};

enum ScrollGearTargetPure : uint8_t {
  SCROLL_GEAR_TARGET_NONE = 0u,
  SCROLL_GEAR_TARGET_D = 1u,
  SCROLL_GEAR_TARGET_R = 2u,
};

enum ScrollGearBlockPure : uint8_t {
  SCROLL_GEAR_OK = 0u,
  SCROLL_GEAR_BLOCK_NO_REQ,
  SCROLL_GEAR_BLOCK_DISABLED,
  SCROLL_GEAR_BLOCK_REQ_STALE,
  SCROLL_GEAR_BLOCK_GEAR_STALE,
  SCROLL_GEAR_BLOCK_SPEED_STALE,
  SCROLL_GEAR_BLOCK_BRAKE_STALE,
  SCROLL_GEAR_BLOCK_MOVING,
  SCROLL_GEAR_BLOCK_NO_BRAKE,
  SCROLL_GEAR_BLOCK_AP_ACTIVE,
  SCROLL_GEAR_BLOCK_SAME_GEAR,
};

struct ScrollGearInputsPure {
  bool upDEnabled;
  bool downREnabled;
  uint8_t req;          // ScrollGearReqPure
  uint32_t reqMs;
  uint8_t gear;         // 0x118 DI_gear：1=P 2=R 3=N 4=D
  uint32_t gearMs;      // 0 = 从未收到
  bool speedValid;      // 0x257 非 SNA
  int32_t speedCentiKph;
  uint32_t speedMs;
  uint8_t driverBrake;  // 0x145 ESP_driverBrakeApply
  uint32_t brakeMs;
  bool apStateValid;
  bool apManual;        // DAS 处于手动驾驶
};

static inline bool scrollGearFreshPure(uint32_t stampMs, uint32_t nowMs, uint32_t maxAgeMs) {
  return stampMs != 0u && (uint32_t)(nowMs - stampMs) <= maxAgeMs;
}

static inline const char *scrollGearBlockNamePure(uint8_t b) {
  switch (b) {
    case SCROLL_GEAR_OK: return "ok";
    case SCROLL_GEAR_BLOCK_NO_REQ: return "no-request";
    case SCROLL_GEAR_BLOCK_DISABLED: return "disabled";
    case SCROLL_GEAR_BLOCK_REQ_STALE: return "request-stale";
    case SCROLL_GEAR_BLOCK_GEAR_STALE: return "gear-stale";
    case SCROLL_GEAR_BLOCK_SPEED_STALE: return "speed-stale";
    case SCROLL_GEAR_BLOCK_BRAKE_STALE: return "brake-stale";
    case SCROLL_GEAR_BLOCK_MOVING: return "moving";
    case SCROLL_GEAR_BLOCK_NO_BRAKE: return "brake-not-pressed";
    case SCROLL_GEAR_BLOCK_AP_ACTIVE: return "ap-active";
    case SCROLL_GEAR_BLOCK_SAME_GEAR: return "same-gear";
    default: return "unknown";
  }
}

static inline uint8_t scrollGearDecidePure(const ScrollGearInputsPure &in, uint32_t nowMs,
                                           uint8_t &targetOut) {
  targetOut = SCROLL_GEAR_TARGET_NONE;
  if (in.req != SCROLL_GEAR_REQ_D && in.req != SCROLL_GEAR_REQ_R) return SCROLL_GEAR_BLOCK_NO_REQ;
  if ((in.req == SCROLL_GEAR_REQ_D && !in.upDEnabled) ||
      (in.req == SCROLL_GEAR_REQ_R && !in.downREnabled)) return SCROLL_GEAR_BLOCK_DISABLED;
  if (!scrollGearFreshPure(in.reqMs, nowMs, SCROLL_GEAR_REQ_TTL_MS)) return SCROLL_GEAR_BLOCK_REQ_STALE;
  if (!scrollGearFreshPure(in.gearMs, nowMs, SCROLL_GEAR_FRESH_MS) || in.gear < 1u || in.gear > 4u)
    return SCROLL_GEAR_BLOCK_GEAR_STALE;
  if (!in.speedValid || !scrollGearFreshPure(in.speedMs, nowMs, SCROLL_GEAR_FRESH_MS))
    return SCROLL_GEAR_BLOCK_SPEED_STALE;
  if (!scrollGearFreshPure(in.brakeMs, nowMs, SCROLL_GEAR_FRESH_MS)) return SCROLL_GEAR_BLOCK_BRAKE_STALE;
  const int32_t absSpeed = in.speedCentiKph < 0 ? -in.speedCentiKph : in.speedCentiKph;
  if (absSpeed > SCROLL_GEAR_STOP_CENTI_KPH) return SCROLL_GEAR_BLOCK_MOVING;
  if (in.driverBrake != SCROLL_GEAR_BRAKE_APPLIED) return SCROLL_GEAR_BLOCK_NO_BRAKE;
  if (in.apStateValid && !in.apManual) return SCROLL_GEAR_BLOCK_AP_ACTIVE;
  const uint8_t target = (in.req == SCROLL_GEAR_REQ_D) ? SCROLL_GEAR_TARGET_D : SCROLL_GEAR_TARGET_R;
  if ((target == SCROLL_GEAR_TARGET_D && in.gear == 4u) ||
      (target == SCROLL_GEAR_TARGET_R && in.gear == 2u)) return SCROLL_GEAR_BLOCK_SAME_GEAR;
  targetOut = target;
  return SCROLL_GEAR_OK;
}
