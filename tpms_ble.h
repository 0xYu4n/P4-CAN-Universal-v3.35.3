#pragma once
#include "tpms_pure.h"
#ifdef ARDUINO
#include <Preferences.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEClient.h>
#include <BLERemoteCharacteristic.h>
#endif

// ─────────────────────────────────────────────────────────────
// Tesla BLE & CAN TPMS 运行时 + 网页 API (/api/tpms/*)
// - 被动监听 Tesla OEM / Autel MX-Sensor BLE (Company ID 0x022B) 与 0x0100 传感器广播
// - 兼顾 CAN 0x31F 兜底；支持驻车态主动 GATT 读取 (VCSEC 00000211/0212/0213)
// - 与 s3xy_ble.h 共享 ESP32-C6 单一 BLE 主机，默认关闭被动扫描，开启时安全仲裁
// ─────────────────────────────────────────────────────────────

static constexpr uint8_t TPMS_MAX_SENSORS = 12u;
static constexpr uint32_t TPMS_SENSOR_STALE_MS = 180000u;

#define TPMS_TESLA_SVC_UUID "00000211-b2d1-43f0-9b88-960cebf8b91e"
#define TPMS_TESLA_CHR_TX   "00000212-b2d1-43f0-9b88-960cebf8b91e"
#define TPMS_TESLA_CHR_RX   "00000213-b2d1-43f0-9b88-960cebf8b91e"

struct TpmsBleSensorRecord {
  bool used = false;
  char mac[18] = {};
  int8_t rssi = -127;
  uint8_t addrType = 0;
  uint8_t protocol = TPMS_PROTO_NONE;
  bool awake = false;
  bool hasMeasurement = false;
  bool hasBattery = false;
  uint8_t status = 0;
  int32_t pressureKpaX10 = 0;
  int16_t tempC = 0;
  uint16_t batteryMv = 0;
  uint8_t batteryPct = 0;
  uint32_t lastSeenMs = 0;
  uint32_t lastMeasMs = 0;
  uint32_t advCount = 0;
};

static portMUX_TYPE tpmsMux = portMUX_INITIALIZER_UNLOCKED;
static bool tpmsBleEnabled = false;
static char tpmsBoundMac[4][18] = {}; // FL, FR, RL, RR
static TpmsBleSensorRecord tpmsSensors[TPMS_MAX_SENSORS] = {};
static volatile bool tpmsScanActive = false;
static volatile bool tpmsOneShotScanPending = false;
static volatile bool tpmsGattPollPending = false;
static volatile uint32_t tpmsTotalAdvHits = 0;
static volatile uint32_t tpmsGattReadsOk = 0;
static volatile uint32_t tpmsGattReadsFail = 0;
static char tpmsLastError[64] = "";

static inline int tpmsFindOrAllocSlotLocked(const char *mac, uint32_t nowMs) {
  int freeIdx = -1;
  int oldestIdx = 0;
  uint32_t oldestMs = UINT32_MAX;
  for (uint8_t i = 0; i < TPMS_MAX_SENSORS; ++i) {
    if (tpmsSensors[i].used && strcasecmp(tpmsSensors[i].mac, mac) == 0) return i;
    if (!tpmsSensors[i].used && freeIdx < 0) freeIdx = i;
    if (tpmsSensors[i].used && tpmsSensors[i].lastSeenMs < oldestMs) {
      oldestMs = tpmsSensors[i].lastSeenMs;
      oldestIdx = i;
    }
  }
  const int idx = (freeIdx >= 0) ? freeIdx : oldestIdx;
  tpmsSensors[idx] = TpmsBleSensorRecord{};
  tpmsSensors[idx].used = true;
  strncpy(tpmsSensors[idx].mac, mac, 17);
  tpmsSensors[idx].mac[17] = '\0';
  tpmsSensors[idx].lastSeenMs = nowMs;
  return idx;
}

#ifdef ARDUINO
static void tpmsBleObserveAdvertised(BLEAdvertisedDevice *dev);
#endif

static inline void tpmsLoadConfig() {
#ifdef ARDUINO
  Preferences p;
  if (!p.begin("tpms", true)) return;
  const bool en = p.getBool("bleOn", false);
  String m0 = p.getString("fl", "");
  String m1 = p.getString("fr", "");
  String m2 = p.getString("rl", "");
  String m3 = p.getString("rr", "");
  p.end();
  portENTER_CRITICAL(&tpmsMux);
  tpmsBleEnabled = en;
  snprintf(tpmsBoundMac[0], sizeof(tpmsBoundMac[0]), "%s", m0.c_str());
  snprintf(tpmsBoundMac[1], sizeof(tpmsBoundMac[1]), "%s", m1.c_str());
  snprintf(tpmsBoundMac[2], sizeof(tpmsBoundMac[2]), "%s", m2.c_str());
  snprintf(tpmsBoundMac[3], sizeof(tpmsBoundMac[3]), "%s", m3.c_str());
  portEXIT_CRITICAL(&tpmsMux);
  p4TpmsBleAdvHook = tpmsBleObserveAdvertised;
#endif
}

static inline bool tpmsPersistConfig(bool bleOn, const char bound[4][18]) {
#ifdef ARDUINO
  Preferences p;
  if (!p.begin("tpms", false)) return false;
  bool ok = (p.putBool("bleOn", bleOn) == 1);
  if (ok) ok = (p.putString("fl", bound[0]) >= 0 || bound[0][0] == '\0');
  if (ok) ok = (p.putString("fr", bound[1]) >= 0 || bound[1][0] == '\0');
  if (ok) ok = (p.putString("rl", bound[2]) >= 0 || bound[2][0] == '\0');
  if (ok) ok = (p.putString("rr", bound[3]) >= 0 || bound[3][0] == '\0');
  p.end();
  return ok;
#else
  (void)bleOn; (void)bound; return false;
#endif
}

#ifdef ARDUINO
static void tpmsBleObserveAdvertised(BLEAdvertisedDevice *dev) {
  if (!dev) return;
  TpmsParsedReadingPure parsed = {};
  bool matched = false;
  if (dev->haveManufacturerData()) {
    const auto md = dev->getManufacturerData();
    const uint8_t *raw = (const uint8_t *)md.c_str();
    const uint16_t len = (uint16_t)md.length();
    matched = tpmsParseMfrDataPure(raw, len, parsed);
  }
  if (!matched) {
    // 仅放行名称明确为 tsTPMS 的传感器广播；不单独凭 0x1122 UUID 放行，避免把车机 VCSEC 蓝牙误判为胎压传感器
    const bool nameMatch = dev->haveName() && dev->getName().indexOf("tsTPMS") >= 0;
    if (!nameMatch) return;
    parsed.protocol = TPMS_PROTO_TESLA_BLE;
    parsed.awake = false;
  }

  char mac[18] = {};
  snprintf(mac, sizeof(mac), "%s", dev->getAddress().toString().c_str());
  const uint32_t now = (uint32_t)millis();
  const int8_t rssi = (int8_t)dev->getRSSI();
  const uint8_t addrType = (uint8_t)dev->getAddressType();

  portENTER_CRITICAL(&tpmsMux);
  const int idx = tpmsFindOrAllocSlotLocked(mac, now);
  auto &rec = tpmsSensors[idx];
  rec.rssi = rssi;
  rec.addrType = addrType;
  rec.protocol = parsed.protocol;
  rec.awake = parsed.awake;
  rec.status = parsed.status;
  rec.lastSeenMs = now ? now : 1u;
  rec.advCount++;
  if (parsed.hasMeasurement) {
    rec.hasMeasurement = true;
    rec.pressureKpaX10 = parsed.pressureKpaX10;
    rec.tempC = parsed.tempC;
    rec.lastMeasMs = rec.lastSeenMs;
  }
  if (parsed.hasBattery) {
    rec.hasBattery = true;
    rec.batteryMv = parsed.batteryMv;
    rec.batteryPct = parsed.batteryPct;
  }
  tpmsTotalAdvHits++;
  portEXIT_CRITICAL(&tpmsMux);
}

class TpmsScanCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice dev) override {
    tpmsBleObserveAdvertised(&dev);
  }
};
static TpmsScanCallbacks tpmsScanCallbacks;

static volatile bool tpmsGattWaiting = false;
static int32_t tpmsGattP = 0;
static int16_t tpmsGattT = 0;
static bool tpmsGattHasT = false;
static bool tpmsGattGot = false;

static void tpmsGattNotifyCb(BLERemoteCharacteristic *, uint8_t *pData, size_t length, bool) {
  if (!pData || length == 0) return;
  int32_t pX10 = 0;
  int16_t tC = 0;
  bool hasT = false;
  if (tpmsDecodeGattTpDataPure(pData, (uint16_t)length, pX10, tC, hasT)) {
    tpmsGattP = pX10;
    tpmsGattT = tC;
    tpmsGattHasT = hasT;
    tpmsGattGot = true;
  }
}

static BLEClient *tpmsGattClient = nullptr;

static bool tpmsPollSingleSensorGatt(const char *mac, uint8_t addrType) {
  if (!mac || !mac[0]) return false;
  if (!tpmsGattClient) tpmsGattClient = BLEDevice::createClient();
  BLEClient *client = tpmsGattClient;
  if (!client) return false;
  bool ok = false;
  BLEAddress addr(mac, addrType);
  if (client->connect(addr, addrType)) {
    BLERemoteService *svc = client->getService(BLEUUID(TPMS_TESLA_SVC_UUID));
    if (svc) {
      BLERemoteCharacteristic *rxChr = svc->getCharacteristic(BLEUUID(TPMS_TESLA_CHR_RX));
      BLERemoteCharacteristic *txChr = svc->getCharacteristic(BLEUUID(TPMS_TESLA_CHR_TX));
      if (rxChr && rxChr->canIndicate()) {
        tpmsGattGot = false;
        rxChr->registerForNotify(tpmsGattNotifyCb, false);
        if (txChr && txChr->canWrite()) {
          static const uint8_t req1[] = {0x08, 0x01};
          static const uint8_t req2[] = {0x12, 0x02, 0x08, 0x01};
          txChr->writeValue((uint8_t *)req1, sizeof(req1), false);
          for (uint8_t w = 0; w < 12u && !tpmsGattGot; ++w) delay(100);
          if (!tpmsGattGot) {
            txChr->writeValue((uint8_t *)req2, sizeof(req2), false);
            for (uint8_t w = 0; w < 12u && !tpmsGattGot; ++w) delay(100);
          }
        } else {
          for (uint8_t w = 0; w < 15u && !tpmsGattGot; ++w) delay(100);
        }
        if (tpmsGattGot) {
          const uint32_t now = (uint32_t)millis();
          portENTER_CRITICAL(&tpmsMux);
          const int idx = tpmsFindOrAllocSlotLocked(mac, now);
          tpmsSensors[idx].protocol = TPMS_PROTO_TESLA_GATT;
          tpmsSensors[idx].awake = true;
          tpmsSensors[idx].hasMeasurement = true;
          tpmsSensors[idx].pressureKpaX10 = tpmsGattP;
          if (tpmsGattHasT) tpmsSensors[idx].tempC = tpmsGattT;
          tpmsSensors[idx].lastSeenMs = now ? now : 1u;
          tpmsSensors[idx].lastMeasMs = tpmsSensors[idx].lastSeenMs;
          portEXIT_CRITICAL(&tpmsMux);
          ok = true;
        }
      }
    }
    client->disconnect();
  }
  // Keep client lifecycle safe under ESP32 BLEDevice::createClient
  if (ok) tpmsGattReadsOk++;
  else tpmsGattReadsFail++;
  return ok;
}

static void tpmsBleTask(void *) {
  uint32_t lastScanMs = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(500));
    portENTER_CRITICAL(&tpmsMux);
    const bool enabled = tpmsBleEnabled;
    const bool oneShot = tpmsOneShotScanPending;
    const bool gattReq = tpmsGattPollPending;
    portEXIT_CRITICAL(&tpmsMux);

    if (!enabled && !oneShot && !gattReq) continue;
    if (!p4NetworkAllowsBle()) continue;

    // Arbitrate safely with S3XY & TSL owners on ESP32-C6 single BLE host
    if (s3xyScanMode != S3XY_SCAN_NONE || tslScanRequested) continue;
    if (s3xyBluetoothEnabled || tslEnabled) {
      if (!s3xyBleInitialized && !BLEDevice::getInitialized()) continue;
    } else if (!BLEDevice::getInitialized()) {
      if (!BLEDevice::init("P4-CAN_TPMS")) {
        snprintf(tpmsLastError, sizeof(tpmsLastError), "BLEDevice::init failed");
        vTaskDelay(pdMS_TO_TICKS(3000));
        continue;
      }
    }

    if (gattReq) {
      portENTER_CRITICAL(&tpmsMux);
      tpmsGattPollPending = false;
      TpmsBleSensorRecord copy[TPMS_MAX_SENSORS];
      memcpy(copy, tpmsSensors, sizeof(copy));
      portEXIT_CRITICAL(&tpmsMux);
      for (uint8_t i = 0; i < TPMS_MAX_SENSORS; ++i) {
        if (!copy[i].used || copy[i].protocol != TPMS_PROTO_TESLA_BLE) continue;
        tpmsPollSingleSensorGatt(copy[i].mac, copy[i].addrType);
      }
    }

    const uint32_t now = (uint32_t)millis();
    if (oneShot || (enabled && (lastScanMs == 0u || (uint32_t)(now - lastScanMs) >= 12000u))) {
      BLEScan *scan = BLEDevice::getScan();
      if (scan) {
        portENTER_CRITICAL(&tpmsMux);
        tpmsScanActive = true;
        tpmsOneShotScanPending = false;
        portEXIT_CRITICAL(&tpmsMux);
        scan->setAdvertisedDeviceCallbacks(&tpmsScanCallbacks, true);
        scan->setActiveScan(true);
        scan->setInterval(100);
        scan->setWindow(80);
        scan->start(oneShot ? 6 : 4, false);
        scan->clearResults();
        // Restore S3XY callbacks if S3XY is active
        if (s3xyBluetoothEnabled && s3xyBleInitialized) {
          scan->setAdvertisedDeviceCallbacks(&s3xyAdvertisedCallbacks);
        }
        lastScanMs = (uint32_t)millis();
        portENTER_CRITICAL(&tpmsMux);
        tpmsScanActive = false;
        portEXIT_CRITICAL(&tpmsMux);
      }
    }
  }
}

static inline void tpmsCollectFourWheels(int32_t outKpaX10[4], int16_t outTempC[4],
                                         bool outValid[4], uint8_t outProto[4],
                                         uint16_t outBattMv[4]) {
  for (uint8_t w = 0; w < 4u; ++w) {
    outKpaX10[w] = 0; outTempC[w] = 0; outValid[w] = false; outProto[w] = 0; outBattMv[w] = 0;
  }
  const FeifanBodySnapshot body = feifanBodySnapshot();
  const uint32_t now = (uint32_t)millis();

  portENTER_CRITICAL(&tpmsMux);
  for (uint8_t w = 0; w < 4u; ++w) {
    if (tpmsBoundMac[w][0]) {
      for (uint8_t i = 0; i < TPMS_MAX_SENSORS; ++i) {
        if (tpmsSensors[i].used && strcasecmp(tpmsSensors[i].mac, tpmsBoundMac[w]) == 0) {
          outProto[w] = tpmsSensors[i].protocol;
          outBattMv[w] = tpmsSensors[i].batteryMv;
          if (tpmsSensors[i].hasMeasurement &&
              (uint32_t)(now - tpmsSensors[i].lastMeasMs) <= TPMS_SENSOR_STALE_MS) {
            outValid[w] = true;
            outKpaX10[w] = tpmsSensors[i].pressureKpaX10;
            outTempC[w] = tpmsSensors[i].tempC;
          }
          break;
        }
      }
    }
    if (!outValid[w] && body.valid31F && body.canTpmsKpa[w] > 0u) {
      outValid[w] = true;
      outKpaX10[w] = (int32_t)body.canTpmsKpa[w];
      outTempC[w] = body.canTpmsTempC[w];
      outProto[w] = TPMS_PROTO_CAN_31F;
      if (body.canTpmsBattMv[w] > 0u) outBattMv[w] = body.canTpmsBattMv[w];
    }
  }
  portEXIT_CRITICAL(&tpmsMux);
}

static String tpmsStatusJson() {
  const uint32_t now = (uint32_t)millis();
  int32_t kpaX10[4]; int16_t tc[4]; bool val[4]; uint8_t proto[4]; uint16_t bmv[4];
  tpmsCollectFourWheels(kpaX10, tc, val, proto, bmv);

  portENTER_CRITICAL(&tpmsMux);
  const bool bleOn = tpmsBleEnabled;
  const bool scanning = tpmsScanActive;
  const uint32_t advHits = tpmsTotalAdvHits;
  const uint32_t gOk = tpmsGattReadsOk, gFail = tpmsGattReadsFail;
  char bound[4][18];
  memcpy(bound, tpmsBoundMac, sizeof(bound));
  TpmsBleSensorRecord sens[TPMS_MAX_SENSORS];
  memcpy(sens, tpmsSensors, sizeof(sens));
  portEXIT_CRITICAL(&tpmsMux);

  String j = "{\"ok\":true";
  j += ",\"bleEnabled\":"; j += bleOn ? "true" : "false";
  j += ",\"scanning\":"; j += scanning ? "true" : "false";
  j += ",\"advHits\":"; j += (unsigned long)advHits;
  j += ",\"gattOk\":"; j += (unsigned long)gOk;
  j += ",\"gattFail\":"; j += (unsigned long)gFail;
  j += ",\"wheels\":[";
  for (uint8_t w = 0; w < 4u; ++w) {
    if (w) j += ',';
    j += "{\"mac\":\""; j += bound[w];
    j += "\",\"valid\":"; j += val[w] ? "true" : "false";
    j += ",\"kpa\":"; j += String((float)kpaX10[w] / 10.0f, 1);
    j += ",\"bar\":"; j += String((float)kpaX10[w] / 1000.0f, 2);
    j += ",\"tempC\":"; j += String((int)tc[w]);
    j += ",\"proto\":"; j += String((unsigned)proto[w]);
    j += ",\"battMv\":"; j += String((unsigned)bmv[w]);
    j += '}';
  }
  j += "],\"sensors\":[";
  bool first = true;
  for (uint8_t i = 0; i < TPMS_MAX_SENSORS; ++i) {
    if (!sens[i].used) continue;
    if (!first) j += ',';
    first = false;
    j += "{\"mac\":\""; j += sens[i].mac;
    j += "\",\"rssi\":"; j += String((int)sens[i].rssi);
    j += ",\"proto\":"; j += String((unsigned)sens[i].protocol);
    j += ",\"awake\":"; j += sens[i].awake ? "true" : "false";
    j += ",\"hasMeas\":"; j += sens[i].hasMeasurement ? "true" : "false";
    j += ",\"kpa\":"; j += String((float)sens[i].pressureKpaX10 / 10.0f, 1);
    j += ",\"bar\":"; j += String((float)sens[i].pressureKpaX10 / 1000.0f, 2);
    j += ",\"tempC\":"; j += String((int)sens[i].tempC);
    j += ",\"battMv\":"; j += String((unsigned)sens[i].batteryMv);
    j += ",\"battPct\":"; j += String((unsigned)sens[i].batteryPct);
    j += ",\"ageS\":"; j += (unsigned long)((now - sens[i].lastSeenMs) / 1000UL);
    j += ",\"advCount\":"; j += (unsigned long)sens[i].advCount;
    j += '}';
  }
  j += "]}";
  return j;
}

static void httpTpmsStats() {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", tpmsStatusJson());
}

static void httpTpmsConfig() {
  bool nextOn = tpmsBleEnabled;
  char nextBound[4][18];
  portENTER_CRITICAL(&tpmsMux);
  nextOn = tpmsBleEnabled;
  memcpy(nextBound, tpmsBoundMac, sizeof(nextBound));
  portEXIT_CRITICAL(&tpmsMux);

  if (server.hasArg("bleEnabled")) {
    const String v = server.arg("bleEnabled");
    nextOn = (v == "1" || v.equalsIgnoreCase("true") || v.equalsIgnoreCase("on"));
  }
  static const char *const keys[4] = {"fl", "fr", "rl", "rr"};
  for (uint8_t w = 0; w < 4u; ++w) {
    if (server.hasArg(keys[w])) {
      String m = server.arg(keys[w]);
      m.trim();
      snprintf(nextBound[w], sizeof(nextBound[w]), "%s", m.c_str());
    }
  }
  if (!tpmsPersistConfig(nextOn, nextBound)) {
    server.send(500, "application/json", "{\"ok\":false,\"error\":\"nvs-write\"}");
    return;
  }
  portENTER_CRITICAL(&tpmsMux);
  tpmsBleEnabled = nextOn;
  memcpy(tpmsBoundMac, nextBound, sizeof(tpmsBoundMac));
  if (nextOn) tpmsOneShotScanPending = true;
  portEXIT_CRITICAL(&tpmsMux);
  server.send(200, "application/json", tpmsStatusJson());
}

static void httpTpmsAction() {
  const String act = server.hasArg("action") ? server.arg("action") : String("");
  if (act == "scan") {
    portENTER_CRITICAL(&tpmsMux);
    tpmsOneShotScanPending = true;
    portEXIT_CRITICAL(&tpmsMux);
    server.send(200, "application/json", tpmsStatusJson());
    return;
  }
  if (act == "gatt_poll") {
    portENTER_CRITICAL(&tpmsMux);
    tpmsGattPollPending = true;
    portEXIT_CRITICAL(&tpmsMux);
    server.send(200, "application/json", tpmsStatusJson());
    return;
  }
  if (act == "clear_bindings") {
    char empty[4][18] = {};
    tpmsPersistConfig(tpmsBleEnabled, empty);
    portENTER_CRITICAL(&tpmsMux);
    memcpy(tpmsBoundMac, empty, sizeof(tpmsBoundMac));
    portEXIT_CRITICAL(&tpmsMux);
    server.send(200, "application/json", tpmsStatusJson());
    return;
  }
  server.send(400, "application/json", "{\"ok\":false,\"error\":\"unknown action\"}");
}
#endif
