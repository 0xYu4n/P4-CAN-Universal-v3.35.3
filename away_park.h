#pragma once
#ifdef ARDUINO
#include <Arduino.h>
#endif
#include <stdint.h>
#include <string.h>

#include "auto_lane_change_enable_pure.h"
#include "json_writer_arduino.h"

// ─────────────────────────────────────────────────────────────
// 离车泊入（实验）· Away-Park (Experimental)
//
// 仅限台架诊断。模块可模拟座椅和车门状态，发送成功无法确认车已接管或停稳。
// 120 秒从开启时计时。中止不受开始条件限制。
#include "away_park_gate_pure.h"

static constexpr uint16_t AWAY_PARK_ID_293 = 0x293u;
static constexpr uint16_t AWAY_PARK_ID_30A = 0x30Au;
static constexpr uint16_t AWAY_PARK_ID_3A1 = 0x3A1u;
static constexpr uint16_t AWAY_PARK_ID_3C2 = 0x3C2u;

static constexpr uint32_t AWAY_PARK_SIM_PERIOD_MS = 100u;
static constexpr uint8_t AWAY_PARK_TX_RETRY_MAX = 12u;
static constexpr uint8_t AWAY_PARK_REQ_START = 12u;
static constexpr uint8_t AWAY_PARK_REQ_ABORT = 7u;

enum AwayParkPhase : uint8_t {
  AWAY_PARK_OFF = 0,
  AWAY_PARK_ARMED = 1,
  AWAY_PARK_BEGIN = 2,
  AWAY_PARK_PARKING = 3,
  AWAY_PARK_ABORTING = 4,
  AWAY_PARK_DONE = 5,
  AWAY_PARK_FAULT = 6
};

static portMUX_TYPE awayParkMux = portMUX_INITIALIZER_UNLOCKED;
static bool awayParkEnabled = false;
static AwayParkPhase awayParkPhase = AWAY_PARK_OFF;
static uint32_t awayParkEnabledAtMs = 0u;
static uint32_t awayParkLastSimTxMs = 0u;
static uint8_t awayParkRequest = 0u;
static uint32_t awayParkRequestAtMs = 0u;
static uint8_t awayParkActiveDirection = 0u;
static uint32_t awayParkBeginCount = 0u;
static uint32_t awayParkAbortCount = 0u;
static uint32_t awayParkSession = 0u;
static uint32_t awayParkTxOk = 0u;
static uint32_t awayParkTxFail = 0u;
static int32_t awayParkLastTxErr = 0;

// 0x293 stock templates per bus index (0=BODY on A, 1=CAN B)
static bool awayPark293Valid[2] = {false, false};
static uint8_t awayPark293Raw[2][8] = {};
static uint32_t awayPark293Ms[2] = {0u, 0u};
static uint8_t awayParkStockBus = 0u;
static uint8_t awayParkStockReq = 0u;
static uint8_t awayParkSlotType = 0xFFu;
static uint32_t awayParkSlotMs = 0u;
static uint32_t awayParkSlotRx = 0u;

// Simulation templates (0x30A, 0x3A1, 0x3C2)
static bool awayPark30aValid = false;
static uint8_t awayPark30aRaw[8] = {};
static uint8_t awayPark30aDlc = 8u;
static uint8_t awayPark30aBus = 0u;

static bool awayPark3a1Valid = false;
static uint8_t awayPark3a1Raw[8] = {};
static uint8_t awayPark3a1Bus = 0u;

static bool awayPark3c2Valid = false;
static uint8_t awayPark3c2Raw[8] = {};
static uint8_t awayPark3c2Bus = 0u;

static bool awayParkSimActive = false;
static bool awayParkSimInjected = false;
static uint32_t awayParkSimTxOk = 0u;
static uint32_t awayParkSimTxFail = 0u;
static uint32_t awayParkSimBlocked = 0u;
static uint16_t awayParkSimLastId = 0u;
static uint8_t awayParkSimLastBus = 0u;

// 座椅在位保持（独立于离车泊入，挂载在「关闭驾驶员监控」面板下）
static bool seatOccHoldEnabled = false;
static bool seatOccHoldActive = false;
static uint8_t seatOccHoldDelaySec = 0u;
static uint32_t seatOccHoldLastTxMs = 0u;
static uint32_t seatOccHoldTxOk = 0u;
static uint32_t seatOccHoldTxFail = 0u;

static inline bool awayParkSupported() {
  return !vehicleProfileSetupMode && !vehicleProfileNvsError && twaiReady;
}

static inline const char *awayParkPhaseName(AwayParkPhase p) {
  switch (p) {
    case AWAY_PARK_ARMED: return "armed";
    case AWAY_PARK_BEGIN: return "begin";
    case AWAY_PARK_PARKING: return "parking";
    case AWAY_PARK_ABORTING: return "aborting";
    case AWAY_PARK_DONE: return "done";
    case AWAY_PARK_FAULT: return "fault";
    default: return "off";
  }
}

static inline bool awayParkBuild293Pure(uint8_t buf[8], uint8_t req, uint8_t activeDir) {
  if (!buf) return false;
  if (req != AWAY_PARK_REQ_START && req != AWAY_PARK_REQ_ABORT) return false;
  uint8_t effectiveReq = req;
  if (req == AWAY_PARK_REQ_START && activeDir >= 1u && activeDir <= 4u) {
    effectiveReq = activeDir;
  }
  buf[3] = (uint8_t)((buf[3] & 0x0Fu) | ((effectiveReq & 0x0Fu) << 4));
  const uint8_t counter = (uint8_t)((((buf[6] >> 4) + 1u) & 0x0Fu));
  buf[6] = (uint8_t)((buf[6] & 0x0Fu) | (uint8_t)(counter << 4));
  buf[7] = ui293ChecksumPure(buf);
  return true;
}

static inline esp_err_t awayParkSendRaw(uint8_t bus, uint16_t id, uint8_t dlc, const uint8_t *data) {
  if (!data || dlc == 0u || dlc > 8u) return ESP_ERR_INVALID_ARG;
  if (p4MasterKill || canTxAdministrativeHold || canUsbPassive()) return ESP_ERR_INVALID_STATE;
  if (bus == p4CanBusB()) {
    twai_message_t out = {};
    out.identifier = id;
    out.data_length_code = dlc;
    memcpy(out.data, data, dlc);
    return p4CanSendB(&out, 0);
  }
  CanFrame out = {};
  out.bus = bus;
  out.can_id = id;
  out.can_dlc = dlc;
  memcpy(out.data, data, dlc);
  return p4CanSendFrame(&out);
}

static inline void awayParkObserveFrame(uint8_t bus, uint32_t id, uint8_t dlc, const uint8_t *data, uint32_t nowMs) {
  if (!data || dlc != 8u || !awayParkSupported()) return;
  const uint32_t ts = nowMs ? nowMs : 1u;
  if (id == AWAY_PARK_ID_293) {
    // Never transfer an unrelated extra-bus template to BODY.
    if ((bus != P4_BODY && bus != p4CanBusB()) || data[7] != ui293ChecksumPure(data)) return;
    const uint8_t idx = (bus == p4CanBusB()) ? 1u : 0u;
    const uint8_t req = (uint8_t)((data[3] >> 4) & 0x0Fu);
    const uint8_t slot = (uint8_t)(data[2] & 0x03u);
    portENTER_CRITICAL(&awayParkMux);
    awayPark293Valid[idx] = true;
    memcpy(awayPark293Raw[idx], data, 8u);
    awayPark293Ms[idx] = ts;
    awayParkStockBus = bus;
    awayParkStockReq = req;
    awayParkActiveDirection = (req >= 1u && req <= 4u) ? req : 0u;
    awayParkSlotType = slot;
    awayParkSlotMs = ts;
    if (awayParkSlotRx != UINT32_MAX) ++awayParkSlotRx;
    if (awayParkPhase == AWAY_PARK_BEGIN && req == AWAY_PARK_REQ_START) {
      awayParkPhase = AWAY_PARK_PARKING;
    }
    portEXIT_CRITICAL(&awayParkMux);
    return;
  }

  // Only capture stock occupant/door templates while not actively injecting simulation frames.
  portENTER_CRITICAL(&awayParkMux);
  const bool captureAllowed = !awayParkSimActive && !seatOccHoldActive;
  portEXIT_CRITICAL(&awayParkMux);
  if (!captureAllowed) return;

  if (id == AWAY_PARK_ID_30A) {
    portENTER_CRITICAL(&awayParkMux);
    awayPark30aValid = true;
    awayPark30aDlc = dlc;
    awayPark30aBus = bus;
    memcpy(awayPark30aRaw, data, 8u);
    portEXIT_CRITICAL(&awayParkMux);
  } else if (id == AWAY_PARK_ID_3A1) {
    if ((data[3] & 0x0Fu) == 2u && data[7] == teslaAdditiveChecksumPure(AWAY_PARK_ID_3A1, data)) {
      portENTER_CRITICAL(&awayParkMux);
      awayPark3a1Valid = true;
      awayPark3a1Bus = bus;
      memcpy(awayPark3a1Raw, data, 8u);
      portEXIT_CRITICAL(&awayParkMux);
    }
  } else if (id == AWAY_PARK_ID_3C2) {
    // Seat/parking keepalives must never replay a captured horn, hazard, beam or turn press.
    bool mux0=false,mux1=false;
    const bool horn=lightingVcleftHornPressedPure(data,dlc,mux0);
    const bool hazardBtn=mux0&&((data[0]&LIGHTING_3C2_HAZARD_BTN_MASK)!=0u);
    const bool beam=lightingVcleftHighBeamBtnPure(data,dlc,mux1);
    const bool turnBtn=mux1&&(((data[3]>>6)&0x03u)==2u||((data[5]>>4)&0x03u)==2u);
    portENTER_CRITICAL(&awayParkMux);
    awayPark3c2Valid = !horn && !hazardBtn && !beam && !turnBtn;
    if (awayPark3c2Valid) {
      awayPark3c2Bus = bus;
      memcpy(awayPark3c2Raw, data, 8u);
    }
    portEXIT_CRITICAL(&awayParkMux);
  }
}

static inline void awayParkObserveTwai(const twai_message_t &f, uint32_t nowMs) {
  if (f.extd || f.rtr) return;
  awayParkObserveFrame(p4CanBusB(), f.identifier, f.data_length_code, f.data, nowMs);
}

static AwayParkGate awayParkGateSnapshot(uint8_t &dasState) {
  AwayParkGate g = {};
  g.supported = awayParkSupported();
  g.masterOff = p4MasterKill;
  g.passive = canUsbPassive();
  g.hold = canTxAdministrativeHold;
  portENTER_CRITICAL(&stateMux);
  g.parked = gateParked || gear118Raw == TESLA_GEAR_P;
  g.gearMs = gear118Ms;
  g.dasValid = dasAutopilotStateValid;
  g.dasMs = lastDASStatusMillis;
  dasState = dasAutopilotState4;
  portEXIT_CRITICAL(&stateMux);
  portENTER_CRITICAL(&awayParkMux);
  g.enabled = awayParkEnabled;
  g.armed = awayParkPhase == AWAY_PARK_ARMED;
  g.enabledAt = awayParkEnabledAtMs;
  g.slotMs = awayParkSlotMs;
  g.slotType = awayParkSlotType;
  const bool useB = awayPark293Valid[1] && (!awayPark293Valid[0] ||
      (int32_t)(awayPark293Ms[1] - awayPark293Ms[0]) >= 0);
  g.stockMs = useB ? awayPark293Ms[1] : (awayPark293Valid[0] ? awayPark293Ms[0] : 0u);
  portEXIT_CRITICAL(&awayParkMux);
  return g;
}

static inline bool awayParkSetEnabled(bool enabled) {
  if (enabled && (!awayParkSupported() || p4MasterKill || canTxAdministrativeHold || canUsbPassive())) return false;
  const uint32_t now = (uint32_t)millis();
  const uint32_t ts = now ? now : 1u;
  portENTER_CRITICAL(&awayParkMux);
  if (enabled && awayParkEnabled) {
    portEXIT_CRITICAL(&awayParkMux);
    return true;  // Repeated HTTP requests cannot restart the timer or re-arm.
  }
  if (enabled) {
    awayParkEnabled = true;
    awayParkEnabledAtMs = ts;
    awayParkPhase = AWAY_PARK_ARMED;
    awayParkRequest = 0u;
    awayParkRequestAtMs = 0u;
    awayParkSession++;
  } else {
    awayParkEnabled = false;
    awayParkEnabledAtMs = 0u;
    awayParkPhase = AWAY_PARK_OFF;
    awayParkSimActive = false;
    awayParkRequest = 0u;
    awayParkRequestAtMs = 0u;
  }
  portEXIT_CRITICAL(&awayParkMux);
  return true;
}

static inline bool awayParkSend293Command(uint8_t req, const char *&errText) {
  errText = "ok";
  if (!awayParkSupported() || p4MasterKill || canTxAdministrativeHold || canUsbPassive()) {
    errText = "TX barrier unavailable";
    return false;
  }
  const uint32_t now = (uint32_t)millis();
  uint8_t buf[8] = {};
  uint8_t targetBus = p4CanBusB();
  uint8_t activeDir = 0u;
  bool templateFound = false;

  portENTER_CRITICAL(&awayParkMux);

  const bool bFresh = awayPark293Valid[1] && awayPark293Ms[1] != 0u &&
      (uint32_t)(now - awayPark293Ms[1]) <= AWAY_PARK_STOCK_FRESH_MS;
  const bool aFresh = awayPark293Valid[0] && awayPark293Ms[0] != 0u &&
      (uint32_t)(now - awayPark293Ms[0]) <= AWAY_PARK_STOCK_FRESH_MS;
  if (bFresh && (!aFresh || (int32_t)(awayPark293Ms[1] - awayPark293Ms[0]) >= 0)) {
    memcpy(buf, awayPark293Raw[1], 8u);
    targetBus = p4CanBusB();
    templateFound = true;
  } else if (aFresh) {
    memcpy(buf, awayPark293Raw[0], 8u);
    targetBus = P4_BODY;
    templateFound = true;
  }
  portEXIT_CRITICAL(&awayParkMux);

  if (!templateFound) {
    errText = "no fresh 0x293";
    return false;
  }
  // Use only a direction carried by this same fresh template.
  activeDir = (uint8_t)(buf[3] >> 4);
  if (!awayParkBuild293Pure(buf, req, activeDir)) {
    errText = "invalid request";
    return false;
  }

  esp_err_t err = ESP_FAIL;
  for (uint8_t attempt = 0; attempt < AWAY_PARK_TX_RETRY_MAX; ++attempt) {
    err = awayParkSendRaw(targetBus, AWAY_PARK_ID_293, 8u, buf);
    if (err != ESP_ERR_TIMEOUT) break;
    vTaskDelay(pdMS_TO_TICKS(1));
  }

  portENTER_CRITICAL(&awayParkMux);
  awayParkLastTxErr = (int32_t)err;
  if (err == ESP_OK) {
    awayParkTxOk++;
    awayParkRequest = req;
    awayParkRequestAtMs = now ? now : 1u;
  } else {
    awayParkTxFail++;
  }
  portEXIT_CRITICAL(&awayParkMux);

  if (err != ESP_OK) {
    errText = esp_err_to_name(err);
    return false;
  }
  return true;
}

static inline bool awayParkBegin(const char *&errText) {
  uint8_t state;
  const AwayParkGate gate = awayParkGateSnapshot(state);
  if (const char *reason = gate.beginBlock((uint32_t)millis())) {
    errText = reason;
    return false;
  }
  if (!awayParkSend293Command(AWAY_PARK_REQ_START, errText)) return false;
  portENTER_CRITICAL(&awayParkMux);
  awayParkBeginCount++;
  if (awayParkEnabled && awayParkPhase == AWAY_PARK_ARMED) awayParkPhase = AWAY_PARK_BEGIN;
  portEXIT_CRITICAL(&awayParkMux);
  return true;
}

static inline bool awayParkAbort(const char *&errText) {
  portENTER_CRITICAL(&awayParkMux);
  const bool en = awayParkEnabled;
  const AwayParkPhase p = awayParkPhase;
  portEXIT_CRITICAL(&awayParkMux);
  if (!en || (p != AWAY_PARK_ARMED && p != AWAY_PARK_BEGIN &&
              p != AWAY_PARK_PARKING && p != AWAY_PARK_FAULT)) {
    errText = "abort blocked: not active";
    return false;
  }
  if (p == AWAY_PARK_ARMED) {
    awayParkSetEnabled(false);
    errText = "disarmed";
    return true;
  }
  const bool ok = awayParkSend293Command(AWAY_PARK_REQ_ABORT, errText);
  portENTER_CRITICAL(&awayParkMux);
  awayParkAbortCount++;
  awayParkEnabled = false;
  awayParkEnabledAtMs = 0u;
  awayParkSimActive = false;
  awayParkPhase = ok ? AWAY_PARK_ABORTING : AWAY_PARK_FAULT;
  portEXIT_CRITICAL(&awayParkMux);
  return ok;
}

static inline void seatOccHoldLoad() {
  Preferences p;
  bool en = false;
  uint8_t dly = 0u;
  if (p.begin("dms_seat", true)) {
    en = p.getBool("hold", false);
    dly = driverMonitoringDelaySanitizePure((int32_t)p.getUChar("delay", 0u));
    p.end();
  }
  portENTER_CRITICAL(&awayParkMux);
  seatOccHoldEnabled = en;
  seatOccHoldDelaySec = dly;
  seatOccHoldActive = false;
  portEXIT_CRITICAL(&awayParkMux);
}

static inline bool seatOccHoldSetEnabled(bool enabled) {
  if (enabled && (!awayParkSupported() || p4MasterKill)) return false;
  Preferences p;
  if (!p.begin("dms_seat", false)) return false;
  const bool ok = p.putBool("hold", enabled) == 1u;
  p.end();
  if (!ok) return false;
  portENTER_CRITICAL(&awayParkMux);
  seatOccHoldEnabled = enabled;
  if (!enabled) seatOccHoldActive = false;
  portEXIT_CRITICAL(&awayParkMux);
  return true;
}

static inline bool seatOccHoldSetDelay(uint8_t delaySec) {
  const uint8_t sanitized = driverMonitoringDelaySanitizePure((int32_t)delaySec);
  Preferences p;
  if (!p.begin("dms_seat", false)) return false;
  const bool ok = p.putUChar("delay", sanitized) == 1u;
  p.end();
  if (!ok) return false;
  portENTER_CRITICAL(&awayParkMux);
  seatOccHoldDelaySec = sanitized;
  portEXIT_CRITICAL(&awayParkMux);
  return true;
}

static inline uint32_t seatOccHoldDelayRemainingMs(uint32_t nowMs, bool &waitingForAp) {
  waitingForAp = false;
  portENTER_CRITICAL(&awayParkMux);
  const bool en = seatOccHoldEnabled;
  const uint8_t dly = seatOccHoldDelaySec;
  portEXIT_CRITICAL(&awayParkMux);
  if (!en || dly == 0u) return 0u;
  bool apActive = false;
  uint32_t enteredMs = 0u;
  portENTER_CRITICAL(&stateMux);
  apActive = gateAPActive;
  portEXIT_CRITICAL(&stateMux);
  enteredMs = driverMonitoringApEnteredMs;
  if (!apActive) {
    waitingForAp = true;
    return (uint32_t)dly * 1000u;
  }
  return driverMonitoringDelayRemainingMsPure(dly, apActive, enteredMs, nowMs);
}

// Do not mask real door and seat changes while parked or after loss of gear data.
static bool awayParkOccupancyAllowed(uint32_t now, bool &parkedNow) {
  portENTER_CRITICAL(&stateMux);
  parkedNow = gateParked || gear118Raw == TESLA_GEAR_P;
  const uint32_t gearStamp = gear118Ms;
  portEXIT_CRITICAL(&stateMux);
  return AwayParkGate::allowOccupancyReplay(parkedNow, gearStamp, now);
}

static void awayParkServiceTick() {
  const uint32_t now = (uint32_t)millis();
  bool parkedNow = false;
  const bool allowReplay = awayParkOccupancyAllowed(now, parkedNow);

  bool seatWaitAp = false;
  const uint32_t seatRemainMs = seatOccHoldDelayRemainingMs(now, seatWaitAp);
  const bool seatDelayReady = (seatRemainMs == 0u && !seatWaitAp);

  bool needSimTx = false;
  bool simForAwayPark = false;
  bool simForSeatHold = false;
  bool s30a = false, s3a1 = false, s3c2 = false;
  uint8_t d30a[8] = {}, d3a1[8] = {}, d3c2[8] = {};
  uint8_t b30a = 0u, b3a1 = 0u, b3c2 = 0u, l30a = 8u;

  portENTER_CRITICAL(&awayParkMux);
  const bool hasAnyTmpl = (awayPark30aValid || awayPark3a1Valid || awayPark3c2Valid);
  const bool txBlocked = (p4MasterKill || canTxAdministrativeHold || canUsbPassive());
  if (awayParkEnabled) {
    if (txBlocked) {
      awayParkEnabled = false;
      awayParkSimActive = false;
      awayParkPhase = AWAY_PARK_OFF;
      awayParkSimBlocked++;
    } else if (parkedNow && (awayParkPhase == AWAY_PARK_BEGIN || awayParkPhase == AWAY_PARK_PARKING ||
                             awayParkPhase == AWAY_PARK_ABORTING)) {
      awayParkEnabled = false;
      awayParkEnabledAtMs = 0u;
      awayParkSimActive = false;
      awayParkPhase = AWAY_PARK_DONE;
      awayParkRequest = 0u;
      awayParkRequestAtMs = 0u;
    } else if (awayParkEnabledAtMs != 0u &&
               (uint32_t)(now - awayParkEnabledAtMs) >= AWAY_PARK_ENABLE_TIMEOUT_MS) {
      awayParkEnabled = false;
      awayParkEnabledAtMs = 0u;
      awayParkSimActive = false;
      awayParkPhase = AWAY_PARK_OFF;
      awayParkRequest = 0u;
    } else if (!allowReplay) {
      awayParkSimActive = false;
    } else if ((uint32_t)(now - awayParkLastSimTxMs) >= AWAY_PARK_SIM_PERIOD_MS) {
      awayParkLastSimTxMs = now;
      awayParkSimActive = hasAnyTmpl;
      simForAwayPark = awayParkSimActive;
      needSimTx = needSimTx || simForAwayPark;
    }
  } else {
    awayParkSimActive = false;
  }

  // 独立「座椅在位保持」重放：复用同一组 0x30A/0x3A1/0x3C2 模板（10 Hz），支持 0~30s 延迟启动
  if (seatOccHoldEnabled && seatDelayReady && allowReplay && !txBlocked && hasAnyTmpl) {
    seatOccHoldActive = true;
    if (!simForAwayPark && (uint32_t)(now - seatOccHoldLastTxMs) >= AWAY_PARK_SIM_PERIOD_MS) {
      seatOccHoldLastTxMs = now;
      simForSeatHold = true;
      needSimTx = true;
    }
  } else {
    seatOccHoldActive = false;
  }

  if (!allowReplay && hasAnyTmpl) {
    // Require new samples after leaving Park. Never carry parked state into a drive.
    awayPark30aValid = awayPark3a1Valid = awayPark3c2Valid = false;
  }
  if (needSimTx) {
    s30a = awayPark30aValid;
    if (s30a) { memcpy(d30a, awayPark30aRaw, 8u); b30a = awayPark30aBus; l30a = awayPark30aDlc; }
    s3a1 = awayPark3a1Valid;
    if (s3a1) { memcpy(d3a1, awayPark3a1Raw, 8u); b3a1 = awayPark3a1Bus; }
    s3c2 = awayPark3c2Valid;
    if (s3c2) { memcpy(d3c2, awayPark3c2Raw, 8u); b3c2 = awayPark3c2Bus; }
  }
  portEXIT_CRITICAL(&awayParkMux);

  if (!needSimTx) return;

  auto sendSim = [&](uint8_t bus, uint16_t id, uint8_t dlc, const uint8_t *raw) {
    const esp_err_t err = awayParkSendRaw(bus, id, dlc, raw);
    portENTER_CRITICAL(&awayParkMux);
    awayParkSimLastId = id;
    awayParkSimLastBus = bus;
    if (simForAwayPark) {
      if (err == ESP_OK) {
        awayParkSimInjected = true;
        awayParkSimTxOk++;
      } else {
        awayParkSimTxFail++;
      }
    }
    if (simForSeatHold) {
      if (err == ESP_OK) seatOccHoldTxOk++;
      else seatOccHoldTxFail++;
    }
    portEXIT_CRITICAL(&awayParkMux);
  };

  if (s30a) sendSim(b30a, AWAY_PARK_ID_30A, l30a, d30a);
  if (s3a1) sendSim(b3a1, AWAY_PARK_ID_3A1, 8u, d3a1);
  if (s3c2) sendSim(b3c2, AWAY_PARK_ID_3C2, 8u, d3c2);
}

static void awayParkTask(void *param) {
  (void)param;
  for (;;) {
    awayParkServiceTick();
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

static String awayParkStatsJson() {
  uint8_t dasState;
  const AwayParkGate gate = awayParkGateSnapshot(dasState);
  const uint32_t now = (uint32_t)millis();
  const char *reason = gate.beginBlock(now);
  portENTER_CRITICAL(&awayParkMux);
  const bool enabled = awayParkEnabled;
  const AwayParkPhase phase = awayParkPhase;
  const uint32_t enabledAt = awayParkEnabledAtMs;
  const bool simActive = awayParkSimActive;
  const bool simInj = awayParkSimInjected;
  const bool s30a = awayPark30aValid;
  const bool s3a1 = awayPark3a1Valid;
  const uint8_t d30aLen = awayPark30aDlc;
  const uint32_t simOk = awayParkSimTxOk;
  const uint32_t simFail = awayParkSimTxFail;
  const uint32_t simBlk = awayParkSimBlocked;
  const uint16_t simId = awayParkSimLastId;
  const uint8_t simBus = awayParkSimLastBus;
  const uint8_t req = awayParkRequest;
  const uint32_t reqAt = awayParkRequestAtMs;
  const uint8_t stockBus = awayParkStockBus;
  const uint8_t stockReq = awayParkStockReq;
  const uint8_t slotType = awayParkSlotType;
  const uint32_t slotMs = awayParkSlotMs;
  const uint32_t slotRx = awayParkSlotRx;
  const uint8_t activeDir = awayParkActiveDirection;
  const uint32_t beginCnt = awayParkBeginCount;
  const uint32_t abortCnt = awayParkAbortCount;
  const uint32_t session = awayParkSession;
  const uint32_t txOk = awayParkTxOk;
  const uint32_t txFail = awayParkTxFail;
  const int32_t lastErr = awayParkLastTxErr;
  portEXIT_CRITICAL(&awayParkMux);

  uint32_t enableRemainMs = 0u;
  if (enabled && enabledAt != 0u) {
    const uint32_t elapsed = (uint32_t)(now - enabledAt);
    enableRemainMs = (elapsed >= AWAY_PARK_ENABLE_TIMEOUT_MS) ? 0u : (AWAY_PARK_ENABLE_TIMEOUT_MS - elapsed);
  }
  const bool slotFresh = (slotMs != 0u) && ((uint32_t)(now - slotMs) <= 2000u);
  const uint32_t slotAgeMs = slotMs ? (uint32_t)(now - slotMs) : 0u;
  const uint32_t remMs = (req != 0u && reqAt != 0u && (uint32_t)(now - reqAt) < 15000u)
      ? (15000u - (uint32_t)(now - reqAt)) : 0u;

  String json;
  JsonWriterArduino jw(json);
  jw.boolean("ok", true);
  jw.boolean("supported", gate.supported);
  jw.boolean("canEnable", !gate.enableBlock());
  jw.string("blockReason", reason ? reason : "");
  jw.boolean("enabled", enabled);
  jw.string("phase", awayParkPhaseName(phase));
  jw.u32("state", dasState);
  jw.boolean("simulationActive", simActive);
  jw.boolean("simulationInjected", simInj);
  jw.boolean("simulation30aValid", s30a);
  jw.boolean("simulation3a1Valid", s3a1);
  jw.u32("simulation30aDlc", d30aLen);
  jw.u32("simulationTxOk", simOk);
  jw.u32("simulationTxFail", simFail);
  jw.u32("simulationBlocked", simBlk);
  jw.u32("simulationLastId", simId);
  jw.u32("simulationLastBus", simBus);
  jw.boolean("parked", gate.parked);
  jw.boolean("ready", reason == nullptr);
  jw.boolean("waitBrake", false);
  jw.boolean("dasFresh", gate.dasFresh(now));
  jw.boolean("stockFresh", gate.stockFresh(now));
  jw.u32("stockBus", stockBus);
  jw.u32("stockReq", stockReq);
  jw.boolean("slotFresh", slotFresh);
  jw.u32("slotType", slotType);
  jw.u32("slotAgeMs", slotAgeMs);
  jw.u32("slotRx", slotRx);
  jw.u32("activeDirection", activeDir);
  jw.u32("request", req);
  jw.u32("remainingMs", remMs);
  jw.u32("enableRemainMs", enableRemainMs);
  jw.u32("beginCount", beginCnt);
  jw.u32("abortCount", abortCnt);
  jw.u32("session", session);
  jw.u32("txOk", txOk);
  jw.u32("txFail", txFail);
  jw.i32("lastTxErr", lastErr);
  jw.string("lastTxErrText", lastErr == 0 ? "OK" : esp_err_to_name((esp_err_t)lastErr));
  jw.finish();
  return json;
}
