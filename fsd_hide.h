#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <stdint.h>
#include <string.h>

// ─────────────────────────────────────────────────────────────
// 隐藏高阶辅助界面 / 权益等级（fsd_hide.h）
// 移植自 P4CAN-PureEdition v3.29.3（原版反汇编自 P4can-No-Reboot v3.29.3）：
//   - 仅在 P 挡停稳（车速 raw 500..508，0.00~0.64 km/h）且非 AP/非召唤时，
//     改写 0x7FF (mux2, data[0]==0x02) 的 data[5] bit4..2 权益等级（2=EAP / 3=FSD）。
//   - 250 ms 节流，召唤/AP 期间硬停发并挂 30 秒冷却。
//   - 可选 rewriteGrade：开启后 0x331 目标码跟随 grade（3→0x1B, 2→0x12）。
// ─────────────────────────────────────────────────────────────

#define FSD_HIDE_NS             "fsdhide"
#define FSD_HIDE_KEY_CFG        "cfg_v1"

#define FSD_HIDE_TIER_FSD       3u
#define FSD_HIDE_TIER_EAP       2u
#define FSD_HIDE_THROTTLE_MS    250u
#define FSD_HIDE_COOLDOWN_MS    30000u
#define FSD_HIDE_SPEED_RAW_MIN  500u
#define FSD_HIDE_SPEED_RAW_MAX  508u
#define FSD_HIDE_SPEED_FRESH_MS 2000u

static volatile bool    fsdHideEnabled = false;
static volatile bool    fsdHideRewrite = false;
static volatile uint8_t fsdHideGrade   = FSD_HIDE_TIER_EAP;

static volatile uint32_t fsdHideRxA = 0;
static volatile uint32_t fsdHideRxB = 0;
static volatile uint32_t fsdHideTxA = 0;
static volatile uint32_t fsdHideTxB = 0;
static volatile uint32_t fsdHideTxFail = 0;
static volatile uint32_t fsdHideSkipSummon = 0;
static volatile uint32_t fsdHideSkipContext = 0;
static volatile uint32_t fsdHideSkipQueue = 0;
static volatile uint32_t fsdHideSkipThrottle = 0;
static volatile uint32_t fsdHideLastOkMs = 0;
static volatile uint32_t fsdHideCooldownUntil = 0;
static volatile uint32_t fsdHideLastRewriteA = 0;
static volatile uint32_t fsdHideLastRewriteB = 0;
static volatile uint8_t  fsdHideLastTier = 0;
static volatile uint8_t  fsdHideRaw5 = 0;

static inline uint8_t fsdHideTierOf(uint8_t grade) {
  return grade == FSD_HIDE_TIER_FSD ? 3u : 2u;
}

static inline uint8_t fsdHideGradeTo331(uint8_t tier) {
  return tier == FSD_HIDE_TIER_FSD ? 0x1Bu : 0x12u;
}

static uint8_t fsdHideGradeFor331() {
  return fsdHideRewrite ? fsdHideGradeTo331(fsdHideGrade) : 0x1Bu;
}

static void fsdHideLoad() {
  uint8_t buf[3] = { 0u, 0u, FSD_HIDE_TIER_EAP };
  Preferences p;
  if (p.begin(FSD_HIDE_NS, true)) {
    if (p.getBytesLength(FSD_HIDE_KEY_CFG) == 3u) {
      p.getBytes(FSD_HIDE_KEY_CFG, buf, 3u);
    }
    p.end();
  }
  if (buf[2] != FSD_HIDE_TIER_FSD && buf[2] != FSD_HIDE_TIER_EAP) buf[2] = FSD_HIDE_TIER_EAP;
  fsdHideEnabled = buf[0] != 0u;
  fsdHideRewrite = buf[1] != 0u;
  fsdHideGrade   = buf[2];
}

static bool fsdHideCommit(bool en, bool rw, uint8_t gr) {
  if (gr != FSD_HIDE_TIER_FSD && gr != FSD_HIDE_TIER_EAP) return false;
  const uint8_t buf[3] = {
    (uint8_t)(en ? 1u : 0u),
    (uint8_t)(rw ? 1u : 0u),
    gr
  };
  Preferences p;
  if (!p.begin(FSD_HIDE_NS, false)) return false;
  const bool ok = (p.putBytes(FSD_HIDE_KEY_CFG, buf, 3u) == 3u);
  p.end();
  if (!ok) return false;
  fsdHideEnabled = en;
  fsdHideRewrite = rw;
  fsdHideGrade   = gr;
  return true;
}

static void fsdHideObserve7ffRaw(bool extd, bool rtr, uint8_t dlc,
                                 const uint8_t *data, uint8_t bus) {
  if (extd || rtr || dlc != 8u || !data) return;
  if (!fsdHideEnabled || p4MasterKill || canTxAdministrativeHold || canUsbPassive()) return;

  const uint32_t now = (uint32_t)millis();
  const bool onA = (bus == p4CanBusA());

  portENTER_CRITICAL(&stateMux);
  if (onA) fsdHideRxA++; else fsdHideRxB++;
  fsdHideRaw5 = data[5];
  const uint32_t lastRw = onA ? fsdHideLastRewriteA : fsdHideLastRewriteB;
  if ((uint32_t)(now - lastRw) < FSD_HIDE_THROTTLE_MS) {
    fsdHideSkipThrottle++;
    portEXIT_CRITICAL(&stateMux);
    return;
  }
  const bool summonActive = gateSummoning || gateAPActive;
  const uint32_t cd = fsdHideCooldownUntil;
  const bool parked = gateParked;
  const uint16_t raw = nagCtx.vehicleSpeedRaw;
  const unsigned long spdMs = nagCtx.lastVehicleSpeedMs;
  const bool speedValid = nagCtx.vehicleSpeedValid;
  portEXIT_CRITICAL(&stateMux);

  if (summonActive) {
    portENTER_CRITICAL(&stateMux);
    fsdHideCooldownUntil = now + FSD_HIDE_COOLDOWN_MS;
    fsdHideSkipSummon++;
    portEXIT_CRITICAL(&stateMux);
    return;
  }
  if (cd != 0u && (int32_t)(now - cd) < 0) {
    portENTER_CRITICAL(&stateMux);
    fsdHideSkipSummon++;
    portEXIT_CRITICAL(&stateMux);
    return;
  }

  const bool speedFresh = speedValid && spdMs != 0u &&
                          (uint32_t)(now - (uint32_t)spdMs) < FSD_HIDE_SPEED_FRESH_MS;
  const bool speedZero = speedFresh &&
                         raw >= FSD_HIDE_SPEED_RAW_MIN && raw <= FSD_HIDE_SPEED_RAW_MAX;
  if (!parked || !speedZero) {
    portENTER_CRITICAL(&stateMux);
    fsdHideSkipContext++;
    portEXIT_CRITICAL(&stateMux);
    return;
  }

  if (bus == p4CanBusB() && !twaiNonSummonAdmissionOpen()) {
    portENTER_CRITICAL(&stateMux);
    fsdHideSkipQueue++;
    portEXIT_CRITICAL(&stateMux);
    return;
  }

  if (data[0] != 0x02u) return;

  const uint8_t tier = fsdHideTierOf(fsdHideGrade);
  uint8_t d[8];
  memcpy(d, data, 8u);
  d[5] = (uint8_t)((d[5] & 0xE3u) | (uint8_t)((tier & 0x07u) << 2));

  const uint32_t txEpoch = canTxEpochSnapshot();
  bool ok = false;
  if (onA) {
    CanFrame cf = {};
    cf.can_id = 0x7FFu;
    cf.can_dlc = 8u;
    memcpy(cf.data, d, 8u);
    cf.bus = p4CanBusA();
    ok = (p4CanSendFrame(&cf) == ESP_OK);
  } else {
    twai_message_t out = {};
    out.identifier = 0x7FFu;
    out.extd = 0;
    out.rtr = 0;
    out.data_length_code = 8u;
    memcpy(out.data, d, 8u);
    ok = (canTxTwaiTransmit(&out, txEpoch) == ESP_OK);
  }

  portENTER_CRITICAL(&stateMux);
  if (ok) {
    if (onA) { fsdHideTxA++; fsdHideLastRewriteA = now; }
    else     { fsdHideTxB++; fsdHideLastRewriteB = now; }
    fsdHideLastTier = fsdHideTierOf(fsdHideGrade);
    fsdHideLastOkMs = now;
  } else {
    fsdHideTxFail++;
  }
  portEXIT_CRITICAL(&stateMux);
}

static void fsdHideObserve7ff(const twai_message_t &src, uint8_t bus) {
  fsdHideObserve7ffRaw(src.extd != 0, src.rtr != 0, src.data_length_code, src.data, bus);
}

static String fsdHideJson() {
  portENTER_CRITICAL(&stateMux);
  const bool en = fsdHideEnabled, rw = fsdHideRewrite;
  const uint8_t gr = fsdHideGrade;
  const uint32_t rxA = fsdHideRxA, rxB = fsdHideRxB;
  const uint32_t txA = fsdHideTxA, txB = fsdHideTxB;
  const uint32_t txFail = fsdHideTxFail;
  const uint32_t skSummon = fsdHideSkipSummon, skCtx = fsdHideSkipContext;
  const uint32_t skQueue = fsdHideSkipQueue, skThrottle = fsdHideSkipThrottle;
  const uint32_t lastOk = fsdHideLastOkMs, cd = fsdHideCooldownUntil;
  const uint8_t lastTier = fsdHideLastTier;
  portEXIT_CRITICAL(&stateMux);

  const uint32_t now = (uint32_t)millis();
  const uint32_t cdRemain = (cd != 0u && (int32_t)(now - cd) < 0)
      ? (uint32_t)(cd - now) : 0u;

  String j = "{";
  j += "\"ok\":true";
  j += ",\"enabled\":";        j += en ? "true" : "false";
  j += ",\"rewriteGrade\":";   j += rw ? "true" : "false";
  j += ",\"grade\":";          j += String((int)gr);
  j += ",\"gradeRaw\":";       j += String((int)fsdHideGradeTo331(gr));
  j += ",\"targetTier\":";     j += String((int)fsdHideTierOf(gr));
  j += ",\"rxA\":";            j += String(rxA);
  j += ",\"rxB\":";            j += String(rxB);
  j += ",\"txA\":";            j += String(txA);
  j += ",\"txB\":";            j += String(txB);
  j += ",\"skipSummon\":";     j += String(skSummon);
  j += ",\"skipContext\":";    j += String(skCtx);
  j += ",\"skipQueue\":";      j += String(skQueue);
  j += ",\"skipThrottle\":";   j += String(skThrottle);
  j += ",\"txFail\":";         j += String(txFail);
  j += ",\"lastTier\":";       j += String((int)lastTier);
  j += ",\"lastAgeMs\":";      j += String(lastOk ? (uint32_t)(now - lastOk) : 999999u);
  j += ",\"cooldownRemainingMs\":"; j += String(cdRemain);
  j += "}";
  return j;
}
