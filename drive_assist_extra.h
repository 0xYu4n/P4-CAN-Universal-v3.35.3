#pragma once
// ─────────────────────────────────────────────────────────────
// 驾驶扩展运行时（NVS 持久化 + CAN 观察 + HTTP 接口）
//   - 多挡动能回收（0x334 byte[2]）
//   - 地板油自动切运动（0x118 -> 0x334）
//   - 0-100 km/h 零百计时器 + 前/后电机功率表（只读）
// ─────────────────────────────────────────────────────────────
#include "drive_assist_extra_pure.h"
#define DRIVE_EXTRA_RUNTIME_READY 1

struct DriveExtraRuntime {
  uint8_t customRegenRaw = DRIVE_REGEN_RAW_STOCK; // 0xFF=原厂, 0/5/10/15/20
  bool kickdownEnabled = false;
  uint8_t kickdownThresholdPct = DRIVE_KICKDOWN_DEFAULT_THRESHOLD;
  uint8_t kickdownTargetRaw = 1u; // 1=SPORT, 2=PERFORMANCE
  uint8_t accelPedalPct = 0u;
  uint32_t accelPedalMs = 0u;
  int16_t rearPowerKwX10 = 0;
  uint32_t rearPowerMs = 0u;
  int16_t frontPowerKwX10 = 0;
  uint32_t frontPowerMs = 0u;
  DriveKickdownPure kickdown = {};
  DriveDragTimerPure drag = {};
};

static portMUX_TYPE driveExtraMux = portMUX_INITIALIZER_UNLOCKED;
static DriveExtraRuntime driveExtraState;

static void driveExtraSettingsLoad() {
  Preferences p;
  uint32_t raw = 0u;
  if (p.begin("features", true)) {
    raw = p.getUInt("drive_extra", 0u);
    p.end();
  }
  if ((raw & 0x80000000u) != 0u) {
    const uint8_t regen = driveExtraRegenSanitizePure((uint8_t)(raw & 0xFFu));
    const bool kdEn = (raw & 0x100u) != 0u;
    const uint8_t kdThr = driveKickdownThresholdSanitizePure((uint8_t)((raw >> 16) & 0xFFu));
    const uint8_t kdTgt = ((raw >> 9) & 1u) ? 2u : 1u;
    portENTER_CRITICAL(&driveExtraMux);
    driveExtraState.customRegenRaw = regen;
    driveExtraState.kickdownEnabled = kdEn;
    driveExtraState.kickdownThresholdPct = kdThr;
    driveExtraState.kickdownTargetRaw = kdTgt;
    portEXIT_CRITICAL(&driveExtraMux);
  }
}

static bool driveExtraSettingsSave(uint8_t regenRaw, bool kickdownEnabled,
                                   uint8_t thresholdPct, uint8_t targetRaw) {
  regenRaw = driveExtraRegenSanitizePure(regenRaw);
  thresholdPct = driveKickdownThresholdSanitizePure(thresholdPct);
  targetRaw = (targetRaw == 2u) ? 2u : 1u;
  const uint32_t packed = 0x80000000u |
                          (uint32_t)regenRaw |
                          (kickdownEnabled ? 0x100u : 0u) |
                          ((targetRaw == 2u) ? 0x200u : 0u) |
                          ((uint32_t)thresholdPct << 16);
  Preferences p;
  bool saved = false;
  if (p.begin("features", false)) {
    saved = p.putUInt("drive_extra", packed) == sizeof(uint32_t) &&
            p.getUInt("drive_extra", 0u) == packed;
    p.end();
  }
  if (saved) {
    portENTER_CRITICAL(&driveExtraMux);
    driveExtraState.customRegenRaw = regenRaw;
    driveExtraState.kickdownEnabled = kickdownEnabled;
    driveExtraState.kickdownThresholdPct = thresholdPct;
    driveExtraState.kickdownTargetRaw = targetRaw;
    if (!kickdownEnabled) driveKickdownResetPure(driveExtraState.kickdown);
    portEXIT_CRITICAL(&driveExtraMux);
  }
  return saved;
}

static inline uint8_t driveExtraCustomRegenSnapshot() {
  portENTER_CRITICAL(&driveExtraMux);
  const uint8_t r = driveExtraState.customRegenRaw;
  portEXIT_CRITICAL(&driveExtraMux);
  return r;
}

static inline bool driveExtraKickdownSnapshot(uint8_t &targetRawOut) {
  portENTER_CRITICAL(&driveExtraMux);
  const bool active = driveExtraState.kickdownEnabled && driveExtraState.kickdown.active;
  targetRawOut = driveExtraState.kickdownTargetRaw;
  portEXIT_CRITICAL(&driveExtraMux);
  return active;
}

static inline void driveExtraObserve(uint8_t bus, uint16_t id, uint8_t dlc,
                                     const uint8_t *data, uint32_t nowMs) {
  (void)bus;
  if (!data || dlc == 0u) return;
  const uint32_t stamp = nowMs ? nowMs : 1u;

  if (id == DRIVE_EXTRA_ID_DI_SYS && dlc >= 5u) {
    const uint8_t pedalPct = driveExtraDecodeAccelPedalPctPure(data, dlc);
    bool kickdownEdge = false;
    bool kickdownNowActive = false;
    uint8_t kickdownTarget = 1u;

    portENTER_CRITICAL(&stateMux);
    const uint8_t gear = gear118Raw;
    portEXIT_CRITICAL(&stateMux);

    portENTER_CRITICAL(&pedalMapMux);
    const bool stockChill = pedalMapStockValid && pedalMapStockRaw == 0u;
    portEXIT_CRITICAL(&pedalMapMux);

    const bool eligible = (gear == TESLA_GEAR_D) && stockChill &&
                          manualDrivingGateOpen(stamp) && !apDriveProfileGateOpen();

    portENTER_CRITICAL(&driveExtraMux);
    driveExtraState.accelPedalPct = pedalPct;
    driveExtraState.accelPedalMs = stamp;
    kickdownEdge = driveKickdownStepPure(driveExtraState.kickdown,
                                         driveExtraState.kickdownEnabled,
                                         eligible, pedalPct,
                                         driveExtraState.kickdownThresholdPct, stamp);
    kickdownNowActive = driveExtraState.kickdown.active;
    kickdownTarget = driveExtraState.kickdownTargetRaw;
    portEXIT_CRITICAL(&driveExtraMux);

    if (kickdownEdge) {
      (void)pedalMapTransmitImmediateFromCache(kickdownNowActive ? kickdownTarget : PEDAL_MAP_RAW_STOCK);
    }
    return;
  }

  if (id == DRIVE_EXTRA_ID_REAR_POWER && dlc >= 2u) {
    const int16_t kw10 = driveExtraDecodeInverterPowerKwX10Pure(data, dlc);
    portENTER_CRITICAL(&driveExtraMux);
    driveExtraState.rearPowerKwX10 = kw10;
    driveExtraState.rearPowerMs = stamp;
    const int16_t front10 = (driveExtraState.frontPowerMs != 0u &&
                             (uint32_t)(stamp - driveExtraState.frontPowerMs) <= 1000u)
                                ? driveExtraState.frontPowerKwX10
                                : 0;
    driveDragTimerUpdatePowerPure(driveExtraState.drag, (int16_t)(kw10 + front10), kw10, front10);
    portEXIT_CRITICAL(&driveExtraMux);
    return;
  }

  if (id == DRIVE_EXTRA_ID_FRONT_POWER && dlc >= 2u) {
    const int16_t kw10 = driveExtraDecodeInverterPowerKwX10Pure(data, dlc);
    portENTER_CRITICAL(&driveExtraMux);
    driveExtraState.frontPowerKwX10 = kw10;
    driveExtraState.frontPowerMs = stamp;
    const int16_t rear10 = (driveExtraState.rearPowerMs != 0u &&
                            (uint32_t)(stamp - driveExtraState.rearPowerMs) <= 1000u)
                               ? driveExtraState.rearPowerKwX10
                               : 0;
    driveDragTimerUpdatePowerPure(driveExtraState.drag, (int16_t)(rear10 + kw10), rear10, kw10);
    portEXIT_CRITICAL(&driveExtraMux);
    return;
  }
}

static inline void driveExtraStepDragFromTelemetry(uint32_t nowMs) {
  portENTER_CRITICAL(&nagCtxMux);
  const bool speedValid = nagCtx.vehicleSpeedValid &&
                          (uint32_t)(nowMs - nagCtx.lastVehicleSpeedMs) <= 1500u;
  const int32_t speedX100 = speedValid ? nagPartySpeedKphX100Pure(nagCtx.vehicleSpeedRaw) : 0;
  portEXIT_CRITICAL(&nagCtxMux);

  const FeifanBatterySnapshot batt = feifanBatterySnapshot();
  const bool battFresh = batt.hvValid && (uint32_t)(nowMs - batt.lastHvMs) <= 1500u;

  portENTER_CRITICAL(&driveExtraMux);
  const bool rearFresh = driveExtraState.rearPowerMs != 0u &&
                         (uint32_t)(nowMs - driveExtraState.rearPowerMs) <= 1000u;
  const bool frontFresh = driveExtraState.frontPowerMs != 0u &&
                          (uint32_t)(nowMs - driveExtraState.frontPowerMs) <= 1000u;
  const int16_t rear10 = rearFresh ? driveExtraState.rearPowerKwX10 : 0;
  const int16_t front10 = frontFresh ? driveExtraState.frontPowerKwX10 : 0;
  const int16_t total10 = (rearFresh || frontFresh)
                              ? (int16_t)(rear10 + front10)
                              : (battFresh ? batt.packPowerKwX10 : 0);
  driveDragTimerUpdatePowerPure(driveExtraState.drag, total10, rear10, front10);
  driveDragTimerStepPure(driveExtraState.drag, speedValid, speedX100, total10, nowMs);
  portEXIT_CRITICAL(&driveExtraMux);
}
