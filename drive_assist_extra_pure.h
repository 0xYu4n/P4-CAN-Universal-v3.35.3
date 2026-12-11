#pragma once
// ─────────────────────────────────────────────────────────────
// 驾驶扩展纯逻辑模块（零 Arduino / ESP-IDF 依赖，可直接宿主单测）
//   1. 多挡动能回收调节（0x334 byte[2]: 原厂 / 0% / 25% / 50% / 75% / 100%）
//   2. 地板油自动切运动（0x118 data[4] 油门开度 -> 0x334 加速模式瞬切）
//   3. 0-100 km/h 零百计时器 + 前/后电机功率表（0x266 / 0x2E5 / 0x132 纯只读）
// ─────────────────────────────────────────────────────────────
#include <stdint.h>

static constexpr uint16_t DRIVE_EXTRA_ID_DI_SYS       = 0x118u; // DI_systemStatus (油门踏板 data[4])
static constexpr uint16_t DRIVE_EXTRA_ID_REAR_POWER   = 0x266u; // ID266RearInverterPower
static constexpr uint16_t DRIVE_EXTRA_ID_FRONT_POWER  = 0x2E5u; // ID2E5FrontInverterPower

// 自定义动能回收原始值（与 0x334 byte[2] 实车标定一致：20=100% 标准，10=50% 低，0=0% 滑行）
static constexpr uint8_t DRIVE_REGEN_RAW_STOCK = 0xFFu;
// 「0%」用 raw=1：与上游 AP 驾驶策略 MINIMAL 同值（实车验证）；raw=0 未经验证，可能被 DI 视为无效。
static constexpr uint8_t DRIVE_REGEN_RAW_0     = 1u;
static constexpr uint8_t DRIVE_REGEN_RAW_0_LEGACY = 0u; // custom.1~10 保存的旧值，读取时迁移为 1
static constexpr uint8_t DRIVE_REGEN_RAW_25    = 5u;
static constexpr uint8_t DRIVE_REGEN_RAW_50    = 10u;
static constexpr uint8_t DRIVE_REGEN_RAW_75    = 15u;
static constexpr uint8_t DRIVE_REGEN_RAW_100   = 20u;

static inline bool driveExtraRegenSelectablePure(uint8_t raw) {
  return raw == DRIVE_REGEN_RAW_STOCK || raw == DRIVE_REGEN_RAW_0 ||
         raw == DRIVE_REGEN_RAW_25 || raw == DRIVE_REGEN_RAW_50 ||
         raw == DRIVE_REGEN_RAW_75 || raw == DRIVE_REGEN_RAW_100;
}

static inline uint8_t driveExtraRegenSanitizePure(uint8_t raw) {
  if (raw == DRIVE_REGEN_RAW_0_LEGACY) return DRIVE_REGEN_RAW_0;
  return driveExtraRegenSelectablePure(raw) ? raw : DRIVE_REGEN_RAW_STOCK;
}

static inline const char *driveExtraRegenNamePure(uint8_t raw) {
  switch (raw) {
    case DRIVE_REGEN_RAW_0:   return "0%";
    case DRIVE_REGEN_RAW_25:  return "25%";
    case DRIVE_REGEN_RAW_50:  return "50%";
    case DRIVE_REGEN_RAW_75:  return "75%";
    case DRIVE_REGEN_RAW_100: return "100%";
    default:                  return "STOCK";
  }
}

// 解码 0x118 data[4] DI_accelPedalPos (0.4%/LSB, 0..250 -> 0..100%)
static inline uint8_t driveExtraDecodeAccelPedalPctPure(const uint8_t *data, uint8_t dlc) {
  if (!data || dlc < 5u) return 0u;
  const uint32_t pct = ((uint32_t)data[4] * 4u + 5u) / 10u;
  return (pct > 100u) ? 100u : (uint8_t)pct;
}

// 解码 0x266 / 0x2E5 电驱逆变器功率：0|11@1- (0.5 kW/LSB) -> 0.1 kW 有符号整数
static inline int16_t driveExtraDecodeInverterPowerKwX10Pure(const uint8_t *data, uint8_t dlc) {
  if (!data || dlc < 2u) return 0;
  uint16_t raw = (uint16_t)data[0] | ((uint16_t)(data[1] & 0x07u) << 8);
  if (raw & 0x0400u) raw |= 0xF800u; // 11-bit sign extend
  const int16_t signedRaw = (int16_t)raw;
  return (int16_t)(signedRaw * 5); // 0.5 kW = 5 * 0.1 kW
}

// ---------------------------------------------------------------------------
// 地板油自动切运动状态机（Kickdown）
// ---------------------------------------------------------------------------
static constexpr uint32_t DRIVE_KICKDOWN_TRIGGER_DEBOUNCE_MS = 80u;
static constexpr uint32_t DRIVE_KICKDOWN_HOLD_MS             = 4000u;
static constexpr uint8_t  DRIVE_KICKDOWN_RELEASE_PCT         = 50u;
static constexpr uint8_t  DRIVE_KICKDOWN_DEFAULT_THRESHOLD   = 85u;

struct DriveKickdownPure {
  bool active;
  uint32_t highSinceMs;
  uint32_t lowSinceMs;
  uint32_t triggerCount;
};

static inline void driveKickdownResetPure(DriveKickdownPure &s) {
  s.active = false;
  s.highSinceMs = 0u;
  s.lowSinceMs = 0u;
}

static inline uint8_t driveKickdownThresholdSanitizePure(uint8_t pct) {
  if (pct < 70u) return 70u;
  if (pct > 95u) return 95u;
  return pct;
}

// 返回 true 表示本次状态刚刚发生跳变（进入或退出 Kickdown，便于调用方立即触发 0x334 速发）
static inline bool driveKickdownStepPure(DriveKickdownPure &s,
                                         bool enabled,
                                         bool eligible,
                                         uint8_t pedalPct,
                                         uint8_t thresholdPct,
                                         uint32_t nowMs) {
  const uint32_t stamp = nowMs ? nowMs : 1u;
  const uint8_t thr = driveKickdownThresholdSanitizePure(thresholdPct);
  if (!enabled || !eligible) {
    const bool wasActive = s.active;
    driveKickdownResetPure(s);
    return wasActive;
  }
  if (!s.active) {
    if (pedalPct >= thr) {
      if (s.highSinceMs == 0u) s.highSinceMs = stamp;
      if ((uint32_t)(stamp - s.highSinceMs) >= DRIVE_KICKDOWN_TRIGGER_DEBOUNCE_MS) {
        s.active = true;
        s.lowSinceMs = 0u;
        s.triggerCount++;
        return true;
      }
    } else {
      s.highSinceMs = 0u;
    }
    return false;
  }
  // 已处于 Kickdown 运动模式：油门低于 50% 持续 4 秒后自动切回舒适
  if (pedalPct < DRIVE_KICKDOWN_RELEASE_PCT) {
    if (s.lowSinceMs == 0u) s.lowSinceMs = stamp;
    if ((uint32_t)(stamp - s.lowSinceMs) >= DRIVE_KICKDOWN_HOLD_MS) {
      driveKickdownResetPure(s);
      return true;
    }
  } else {
    s.lowSinceMs = 0u;
  }
  return false;
}

// ---------------------------------------------------------------------------
// 0-100 km/h 零百计时器 + 峰值功率记录（纯只读）
// ---------------------------------------------------------------------------
enum DriveDragStatePure : uint8_t {
  DRIVE_DRAG_IDLE     = 0u, // 移动中，等待刹停归零
  DRIVE_DRAG_READY    = 1u, // 已停稳，踩电门起步即自动计时
  DRIVE_DRAG_RUNNING  = 2u, // 计时中
  DRIVE_DRAG_FINISHED = 3u  // 本次完成（刹停后自动回到 READY）
};

static constexpr int32_t  DRIVE_DRAG_STOP_KPH_X100    = 100;   // <= 1.00 km/h 视为静止
static constexpr int32_t  DRIVE_DRAG_LAUNCH_KPH_X100  = 150;   // >= 1.50 km/h 视为起步
static constexpr int32_t  DRIVE_DRAG_60_KPH_X100      = 6000;  // 60.00 km/h
static constexpr int32_t  DRIVE_DRAG_100_KPH_X100     = 10000; // 100.00 km/h
static constexpr uint32_t DRIVE_DRAG_READY_HOLD_MS    = 300u;
static constexpr uint32_t DRIVE_DRAG_MAX_RUN_MS       = 30000u;

struct DriveDragTimerPure {
  uint8_t state;
  bool runHit60;
  uint32_t stoppedSinceMs;
  uint32_t startMs;
  uint32_t elapsedMs;
  uint32_t last0To60Ms;
  uint32_t best0To60Ms;
  uint32_t last0To100Ms;
  uint32_t best0To100Ms;
  int32_t lastPeakSpeedKphX100;
  int16_t runPeakPowerKwX10;
  int16_t sessionPeakPowerKwX10;
  int16_t peakRearKwX10;
  int16_t peakFrontKwX10;
};

static inline void driveDragTimerResetAllPure(DriveDragTimerPure &s) {
  s = DriveDragTimerPure{};
}

static inline void driveDragTimerUpdatePowerPure(DriveDragTimerPure &s,
                                                 int16_t totalKwX10,
                                                 int16_t rearKwX10,
                                                 int16_t frontKwX10) {
  if (totalKwX10 > s.sessionPeakPowerKwX10) s.sessionPeakPowerKwX10 = totalKwX10;
  if (rearKwX10 > s.peakRearKwX10) s.peakRearKwX10 = rearKwX10;
  if (frontKwX10 > s.peakFrontKwX10) s.peakFrontKwX10 = frontKwX10;
  if (s.state == DRIVE_DRAG_RUNNING && totalKwX10 > s.runPeakPowerKwX10) {
    s.runPeakPowerKwX10 = totalKwX10;
  }
}

static inline void driveDragTimerStepPure(DriveDragTimerPure &s,
                                          bool speedValid,
                                          int32_t speedKphX100,
                                          int16_t totalKwX10,
                                          uint32_t nowMs) {
  const uint32_t stamp = nowMs ? nowMs : 1u;
  if (!speedValid || speedKphX100 < 0) return;

  if (s.state == DRIVE_DRAG_IDLE || s.state == DRIVE_DRAG_FINISHED) {
    if (speedKphX100 <= DRIVE_DRAG_STOP_KPH_X100) {
      if (s.stoppedSinceMs == 0u) s.stoppedSinceMs = stamp;
      if ((uint32_t)(stamp - s.stoppedSinceMs) >= DRIVE_DRAG_READY_HOLD_MS) {
        s.state = DRIVE_DRAG_READY;
      }
    } else {
      s.stoppedSinceMs = 0u;
    }
    return;
  }

  if (s.state == DRIVE_DRAG_READY) {
    if (speedKphX100 >= DRIVE_DRAG_LAUNCH_KPH_X100) {
      // 起步时不清空上一次已完成的 last0To60Ms / last0To100Ms，避免轻挪车就把成绩抹掉
      s.state = DRIVE_DRAG_RUNNING;
      s.runHit60 = false;
      s.startMs = stamp;
      s.elapsedMs = 0u;
      s.lastPeakSpeedKphX100 = speedKphX100;
      s.runPeakPowerKwX10 = (totalKwX10 > 0) ? totalKwX10 : 0;
    }
    return;
  }

  if (s.state == DRIVE_DRAG_RUNNING) {
    const uint32_t dt = (uint32_t)(stamp - s.startMs);
    s.elapsedMs = dt;
    if (speedKphX100 > s.lastPeakSpeedKphX100) s.lastPeakSpeedKphX100 = speedKphX100;
    if (totalKwX10 > s.runPeakPowerKwX10) s.runPeakPowerKwX10 = totalKwX10;
    if (!s.runHit60 && speedKphX100 >= DRIVE_DRAG_60_KPH_X100) {
      s.runHit60 = true;
      s.last0To60Ms = dt;
      if (s.best0To60Ms == 0u || dt < s.best0To60Ms) {
        s.best0To60Ms = dt;
      }
    }
    if (speedKphX100 >= DRIVE_DRAG_100_KPH_X100) {
      s.last0To100Ms = dt;
      if (s.best0To100Ms == 0u || dt < s.best0To100Ms) {
        s.best0To100Ms = dt;
      }
      s.state = DRIVE_DRAG_FINISHED;
      s.stoppedSinceMs = 0u;
      return;
    }
    if (dt >= DRIVE_DRAG_MAX_RUN_MS || speedKphX100 <= DRIVE_DRAG_STOP_KPH_X100) {
      // 如果本次已破 60 km/h 但没到 100 km/h 就减速停下，仍标记为 FINISHED 保留结果
      s.state = s.runHit60 ? DRIVE_DRAG_FINISHED : DRIVE_DRAG_IDLE;
      s.stoppedSinceMs = (speedKphX100 <= DRIVE_DRAG_STOP_KPH_X100) ? stamp : 0u;
    }
  }
}
