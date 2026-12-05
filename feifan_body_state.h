// ─────────────────────────────────────────────────────────────
// 车身门盖状态、转向角与 CAN 胎压只读解析 (Model3CAN.dbc)
//   - 0x102 ID102VCLEFT_doorStatus  : 主驾门/左后门/后视镜折叠 (P4_BODY)
//   - 0x103 ID103VCRIGHT_doorStatus : 副驾门/右后门/后备箱 (P4_BODY)
//   - 0x2E1 ID2E1VCFRONT_status     : 前备箱锁扣状态 Mux0 (P4_BODY / CHASSIS)
//   - 0x25D ID25DCP_status          : 充电口盖 (仅 P4_BODY，避免与 PARTY 0x25D 混淆)
//   - 0x3F5 ID3F5VCFRONT_lighting   : 前照灯/前后雾灯/双闪指示只读状态 (P4_BODY)
//   - 0x129 ID129SteeringAngle      : 方向盘转角 (0.1° 有符号) (CHASSIS / PARTY)
//   - 0x31F ID31FTPMSsensors        : 车端 CAN 四轮胎压/温度兜底 (CHASSIS)
//
// 安全边界：本模块严格只读，不发任何 CAN 帧。
// ─────────────────────────────────────────────────────────────
#pragma once
#include <stdint.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"

struct FeifanBodySnapshot {
  bool valid102, valid103, valid2E1, valid25D, valid3F5, valid129, valid31F;
  uint32_t last102Ms, last103Ms, last2E1Ms, last25DMs, last3F5Ms, last129Ms, last31FMs;
  bool flOpen, frOpen, rlOpen, rrOpen;
  bool frunkOpen, trunkOpen, chargePortOpen;
  bool mirrorsFolded;
  uint8_t mirrorFoldRaw;
  bool lowBeamOn, highBeamOn, frontFogOn, hazardOn;
  bool turnLeftOn, turnRightOn;
  int16_t steeringDeciDeg; // 0.1 deg, +left or +right per car calibration (magnitude used for cornering)
  // CAN 0x219 / 0x31F TPMS [FL, FR, RL, RR]
  uint16_t canTpmsKpa[4];    // 0.1 kPa * 10 stored as kPa x 10 (raw * 25 -> 0.025 bar = 2.5 kPa)
  int16_t canTpmsTempC[4];
  uint16_t canTpmsBattMv[4];
};

static portMUX_TYPE ffBodyMux = portMUX_INITIALIZER_UNLOCKED;
static FeifanBodySnapshot ffBodyState = {};

static inline bool ffLatchIsOpen(uint8_t latch) {
  // DBC: 1=OPENED, 3=CLOSING, 4=OPENING, 5=AJAR; 2=CLOSED, 0=SNA, 7=DEFAULT, 8=FAULT
  return latch == 1u || latch == 3u || latch == 4u || latch == 5u;
}

static inline void feifanBodyObserve(uint8_t bus, uint16_t id, uint8_t dlc,
                                     const uint8_t *data, uint32_t nowMs) {
  if (!data || dlc > 8u || id > 0x7FFu) return;
  const uint32_t stamp = nowMs ? nowMs : 1u;

  if (bus == P4_BODY) {
    if (id == 0x102u && dlc >= 7u) {
      const uint8_t fl = data[0] & 0x0Fu;
      const uint8_t rl = (data[0] >> 4) & 0x0Fu;
      const uint8_t fold = (data[6] >> 4) & 0x07u;
      portENTER_CRITICAL(&ffBodyMux);
      ffBodyState.valid102 = true;
      ffBodyState.last102Ms = stamp;
      ffBodyState.flOpen = ffLatchIsOpen(fl);
      ffBodyState.rlOpen = ffLatchIsOpen(rl);
      ffBodyState.mirrorFoldRaw = fold;
      ffBodyState.mirrorsFolded = (fold == 1u);
      portEXIT_CRITICAL(&ffBodyMux);
      return;
    }
    if (id == 0x103u && dlc >= 8u) {
      const uint8_t fr = data[0] & 0x0Fu;
      const uint8_t rr = (data[0] >> 4) & 0x0Fu;
      const uint8_t tr = data[7] & 0x0Fu;
      portENTER_CRITICAL(&ffBodyMux);
      ffBodyState.valid103 = true;
      ffBodyState.last103Ms = stamp;
      ffBodyState.frOpen = ffLatchIsOpen(fr);
      ffBodyState.rrOpen = ffLatchIsOpen(rr);
      ffBodyState.trunkOpen = ffLatchIsOpen(tr);
      portEXIT_CRITICAL(&ffBodyMux);
      return;
    }
    if (id == 0x25Du && dlc >= 2u) {
      const bool chgOpen = (data[1] & 0x04u) != 0u;
      portENTER_CRITICAL(&ffBodyMux);
      ffBodyState.valid25D = true;
      ffBodyState.last25DMs = stamp;
      ffBodyState.chargePortOpen = chgOpen;
      portEXIT_CRITICAL(&ffBodyMux);
      return;
    }
    if (id == 0x3F5u && dlc >= 6u) {
      const uint8_t indL = data[0] & 0x03u;
      const uint8_t indR = (data[0] >> 2) & 0x03u;
      const bool haz = ((data[0] >> 4) & 0x0Fu) != 0u;
      const bool lowOn = ((data[3] >> 6) & 0x03u) == 1u;
      const bool hiOn = (data[4] & 0x30u) != 0u;
      // 注意：实车静止关灯时 data[5] 稳态常为 0x04（bit2=1），避免将 ((data[5]>>2)&3)==1 误判为前雾灯开启
      const bool fogOn = (data[5] & 0x03u) == 1u;
      portENTER_CRITICAL(&ffBodyMux);
      ffBodyState.valid3F5 = true;
      ffBodyState.last3F5Ms = stamp;
      ffBodyState.turnLeftOn = (indL != 0u);
      ffBodyState.turnRightOn = (indR != 0u);
      ffBodyState.hazardOn = haz;
      ffBodyState.lowBeamOn = lowOn;
      ffBodyState.highBeamOn = hiOn;
      ffBodyState.frontFogOn = fogOn;
      portEXIT_CRITICAL(&ffBodyMux);
      return;
    }
  }

  if (id == 0x2E1u && dlc >= 2u && (data[0] & 0x07u) == 0u) {
    const uint8_t frk = (data[0] >> 3) & 0x0Fu;
    portENTER_CRITICAL(&ffBodyMux);
    ffBodyState.valid2E1 = true;
    ffBodyState.last2E1Ms = stamp;
    ffBodyState.frunkOpen = ffLatchIsOpen(frk);
    portEXIT_CRITICAL(&ffBodyMux);
    return;
  }

  if (bus != P4_BODY && id == 0x129u && dlc >= 5u) {
    const uint32_t raw14 = ((uint32_t)data[2]) | (((uint32_t)(data[3] & 0x3Fu)) << 8);
    if (raw14 != 0x3FFFu) {
      const int16_t deciDeg = (int16_t)((int32_t)raw14 - 8192);
      portENTER_CRITICAL(&ffBodyMux);
      ffBodyState.valid129 = true;
      ffBodyState.last129Ms = stamp;
      ffBodyState.steeringDeciDeg = deciDeg;
      portEXIT_CRITICAL(&ffBodyMux);
    }
    return;
  }

  if (bus != P4_PARTY && id == 0x219u && dlc >= 5u) {
    const uint8_t loc = data[4] & 0x07u;
    const uint8_t idx = data[0] & 0x03u;
    const uint8_t w = (loc < 4u) ? loc : idx;
    const uint8_t pr = data[1];
    const uint8_t tr = data[2];
    const uint8_t vb = data[3];
    if (w < 4u && (pr > 0u && pr < 0xFFu)) {
      portENTER_CRITICAL(&ffBodyMux);
      ffBodyState.valid31F = true;
      ffBodyState.last31FMs = stamp;
      ffBodyState.canTpmsKpa[w] = (uint16_t)pr * 25u;
      if (tr < 0xFFu) ffBodyState.canTpmsTempC[w] = (int16_t)tr - 40;
      if (vb < 0xFFu) ffBodyState.canTpmsBattMv[w] = (uint16_t)(1500u + (uint16_t)vb * 10u);
      portEXIT_CRITICAL(&ffBodyMux);
    }
    return;
  }

  if (bus == P4_CHASSIS && id == 0x31Fu && dlc == 8u) {
    bool anyPlausible = false;
    uint16_t kpa10[4] = {};
    int16_t tc[4] = {};
    for (uint8_t w = 0; w < 4u; ++w) {
      const uint8_t pr = data[w * 2u];
      const uint8_t tr = data[w * 2u + 1u];
      if (pr > 0u && pr < 0xFFu) {
        kpa10[w] = (uint16_t)pr * 25u; // pr * 0.025 bar = pr * 2.5 kPa = pr * 25 (0.1 kPa)
        anyPlausible = true;
      }
      tc[w] = (int16_t)tr - 40;
    }
    if (anyPlausible) {
      portENTER_CRITICAL(&ffBodyMux);
      ffBodyState.valid31F = true;
      ffBodyState.last31FMs = stamp;
      for (uint8_t w = 0; w < 4u; ++w) {
        ffBodyState.canTpmsKpa[w] = kpa10[w];
        ffBodyState.canTpmsTempC[w] = tc[w];
      }
      portEXIT_CRITICAL(&ffBodyMux);
    }
    return;
  }
}

static inline FeifanBodySnapshot feifanBodySnapshot() {
  portENTER_CRITICAL(&ffBodyMux);
  const FeifanBodySnapshot snap = ffBodyState;
  portEXIT_CRITICAL(&ffBodyMux);
  return snap;
}
