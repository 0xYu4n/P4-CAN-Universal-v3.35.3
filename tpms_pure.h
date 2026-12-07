#pragma once
#include <stdint.h>
#include <string.h>

// Tesla BLE TPMS (0x022B) & Aftermarket BLE TPMS (0x0100) pure parser.
// Reference protocol: anufryieu/tesla-tpms-ble (Tesla / Autel MX-Sensor BLE)
// & ra6070/BLE-TPMS (Manufacturer ID 0x0100).

enum TpmsProtocolPure : uint8_t {
  TPMS_PROTO_NONE = 0,
  TPMS_PROTO_TESLA_BLE = 1,
  TPMS_PROTO_GENERIC_0100 = 2,
  TPMS_PROTO_TESLA_GATT = 3,
  TPMS_PROTO_CAN_31F = 4,
};

struct TpmsParsedReadingPure {
  uint8_t protocol;
  bool awake;
  bool hasMeasurement;
  bool hasBattery;
  uint8_t status;
  int32_t pressureKpaX10; // gauge kPa x 10 (e.g. 2900 = 290.0 kPa = 2.90 bar)
  int16_t tempC;          // degC
  uint16_t batteryMv;     // mV (if available)
  uint8_t batteryPct;     // 0..100
};

static inline uint16_t tpmsLe16Pure(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t tpmsLe32Pure(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline uint8_t tpmsBatteryPctFromMvPure(uint16_t mv) {
  static constexpr struct { uint16_t mv; uint8_t pct; } kCurve[] = {
      {3300u, 100u}, {3050u, 97u}, {2940u, 91u}, {2900u, 75u},
      {2850u, 25u},  {2800u, 17u}, {2600u, 0u},
  };
  if (mv >= kCurve[0].mv) return 100u;
  if (mv < kCurve[6].mv) return 0u;
  for (uint8_t i = 0u; i < 6u; ++i) {
    if (mv > kCurve[i + 1u].mv && mv <= kCurve[i].mv) {
      const uint32_t dv = (uint32_t)(kCurve[i].mv - kCurve[i + 1u].mv);
      const uint32_t dp = (uint32_t)(kCurve[i].pct - kCurve[i + 1u].pct);
      return (uint8_t)(kCurve[i + 1u].pct + (((uint32_t)(mv - kCurve[i + 1u].mv) * dp + dv / 2u) / dv));
    }
  }
  return 0u;
}

static inline bool tpmsParseMfrDataPure(const uint8_t *mfrData, uint16_t len,
                                        TpmsParsedReadingPure &out) {
  out = TpmsParsedReadingPure{};
  if (!mfrData || len < 5u) return false;

  // 1) Tesla / Autel MX-Sensor BLE: Company ID 0x022B (little-endian bytes 2B 02)
  // Matches upstream anufryieu/tesla-tpms-ble decoder.py layout:
  //   p = mfrData + 2 (plen = len - 2)
  //   Sleep adv (plen >= 3, e.g. 2B 02 01 FE 03): p[2] = status (< 0x05)
  //   Awake adv (plen >= 8): p[2] = status, p+3..4 = kPaAbs LE, p[5] = tempC+50, p+6..7 = mv LE
  if (mfrData[0] == 0x2Bu && mfrData[1] == 0x02u) {
    const uint8_t *p = mfrData + 2;
    const uint16_t plen = (uint16_t)(len - 2u);
    if (plen < 3u) return false;
    const uint8_t status = p[2];
    if (status < 0x05u) {
      if (plen < 8u || plen > 16u) return false;
      const uint16_t mv = tpmsLe16Pure(p + 6);
      if (mv < 1500u || mv > 4300u) return false; // 过滤无有效电池电压的车体 0x022B 广播
      out.protocol = TPMS_PROTO_TESLA_BLE;
      out.awake = false;
      out.status = status;
      out.hasBattery = true;
      out.batteryMv = mv;
      out.batteryPct = tpmsBatteryPctFromMvPure(mv);
      return true;
    }

    if (plen < 8u) return false;
    const uint16_t mv = tpmsLe16Pure(p + 6);
    if (mv < 1500u || mv > 4300u) return false; // distinguish TPMS from Tesla cars
    const int32_t rawKpaAbs = (int32_t)tpmsLe16Pure(p + 3);
    int32_t kpaX10 = (rawKpaAbs - 100) * 10;
    if (kpaX10 < -500 || kpaX10 > 10000) return false;
    if (kpaX10 > -200 && kpaX10 < 0) kpaX10 = 0;
    const int16_t tempC = (int16_t)p[5] - 50;
    if (tempC < -50 || tempC > 125) return false;

    out.protocol = TPMS_PROTO_TESLA_BLE;
    out.awake = true;
    out.hasMeasurement = true;
    out.hasBattery = true;
    out.status = status;
    out.pressureKpaX10 = kpaX10;
    out.tempC = tempC;
    out.batteryMv = mv;
    out.batteryPct = tpmsBatteryPctFromMvPure(mv);
    return true;
  }

  // 2) Generic aftermarket BLE TPMS: Company ID 0x0001 (bytes 00 01 / 01 00, 18+ bytes)
  if (((mfrData[0] == 0x00u && mfrData[1] == 0x01u) ||
       (mfrData[0] == 0x01u && mfrData[1] == 0x00u)) && len >= 18u) {
    const uint32_t pMilliKpa = tpmsLe32Pure(mfrData + 8);
    int32_t kpaX10 = (int32_t)(pMilliKpa / 100u);
    if (kpaX10 < 0 || kpaX10 > 10000) return false;
    const int16_t tempC = (int16_t)((int16_t)tpmsLe16Pure(mfrData + 12) / 100);
    if (tempC < -50 || tempC > 125) return false;
    out.protocol = TPMS_PROTO_GENERIC_0100;
    out.awake = true;
    out.hasMeasurement = true;
    out.hasBattery = (mfrData[16] <= 100u);
    out.batteryPct = mfrData[16] <= 100u ? mfrData[16] : 0u;
    out.status = 0x05u;
    out.pressureKpaX10 = kpaX10;
    out.tempC = tempC;
    return true;
  }

  return false;
}

static inline bool tpmsReadVarintPure(const uint8_t *buf, uint16_t len, uint16_t &idx, uint64_t &val) {
  val = 0u;
  uint8_t shift = 0u;
  while (idx < len && shift <= 56u) {
    const uint8_t b = buf[idx++];
    val |= (uint64_t)(b & 0x7Fu) << shift;
    if ((b & 0x80u) == 0u) return true;
    shift += 7u;
  }
  return false;
}

static inline int32_t tpmsUnzigzagPure(uint64_t v) {
  return (int32_t)((v >> 1) ^ (~(v & 1u) + 1u));
}

// Recursive protobuf finder matching anufryieu/tesla-tpms-ble decode_tpdata()
static inline bool tpmsDecodeGattTpDataPure(const uint8_t *buf, uint16_t len,
                                            int32_t &pressureKpaX10Out, int16_t &tempCOut,
                                            bool &hasTempOut, uint8_t depth = 0u) {
  if (!buf || len == 0u || depth > 5u) return false;
  bool hasF1 = false, hasF2 = false;
  uint64_t f1 = 0u, f2 = 0u;
  uint16_t i = 0u;
  while (i < len) {
    uint64_t tag = 0u;
    if (!tpmsReadVarintPure(buf, len, i, tag)) break;
    const uint32_t fn = (uint32_t)(tag >> 3);
    const uint8_t wt = (uint8_t)(tag & 0x07u);
    if (wt == 0u) {
      uint64_t v = 0u;
      if (!tpmsReadVarintPure(buf, len, i, v)) break;
      if (fn == 1u) { f1 = v; hasF1 = true; }
      else if (fn == 2u) { f2 = v; hasF2 = true; }
    } else if (wt == 2u) {
      uint64_t slen = 0u;
      if (!tpmsReadVarintPure(buf, len, i, slen)) break;
      if (slen > (uint64_t)(len - i)) break;
      if (tpmsDecodeGattTpDataPure(buf + i, (uint16_t)slen, pressureKpaX10Out, tempCOut, hasTempOut, (uint8_t)(depth + 1u))) {
        return true;
      }
      i = (uint16_t)(i + (uint16_t)slen);
    } else if (wt == 5u) {
      if (i + 4u > len) break;
      i += 4u;
    } else if (wt == 1u) {
      if (i + 8u > len) break;
      i += 8u;
    } else {
      break;
    }
  }
  if (hasF1) {
    int32_t kpaX10 = (int32_t)((int64_t)f1 * 10LL - 1013LL);
    if (kpaX10 >= -500 && kpaX10 <= 10000) {
      if (kpaX10 > -200 && kpaX10 < 0) kpaX10 = 0;
      int16_t tc = 0;
      if (hasF2) {
        const int32_t z = tpmsUnzigzagPure(f2);
        if (z < -50 || z > 125) return false;
        tc = (int16_t)z;
      }
      pressureKpaX10Out = kpaX10;
      tempCOut = tc;
      hasTempOut = hasF2;
      return true;
    }
  }
  return false;
}
