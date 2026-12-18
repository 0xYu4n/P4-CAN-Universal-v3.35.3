#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "../summon_range_unlock_pure.h"

static void encodeCoords(int32_t latE6, int32_t lonE6, uint8_t accuracy, uint8_t out[8]) {
  const uint64_t latBits = (uint64_t)((uint32_t)latE6 & 0x0FFFFFFFu);
  const uint64_t lonBits = (uint64_t)((uint32_t)lonE6 & 0x1FFFFFFFu);
  const uint64_t accBits = (uint64_t)(accuracy & 0x7Fu);
  const uint64_t raw = latBits | (lonBits << 28u) | (accBits << 57u);
  for (uint8_t i = 0; i < 8u; ++i) {
    out[i] = (uint8_t)((raw >> (8u * i)) & 0xFFu);
  }
}

int main() {
  uint8_t car[8] = {};
  uint8_t stockPhone[8] = {};
  uint8_t patched[8] = {};

  // Positive coordinates (e.g. Shanghai 31.230416, 121.473701)
  encodeCoords(31230416, 121473701, 0x2Au, car);
  // Phone ~100 m north (+0.000900 deg lat)
  encodeCoords(31231316, 121473701, 0x55u, stockPhone);

  int32_t carLat = 0, carLon = 0, phoneLat = 0, phoneLon = 0;
  assert(summonRangeCoordsDecodePure(car, carLat, carLon));
  assert(carLat == 31230416);
  assert(carLon == 121473701);

  assert(summonRangeCoordsDecodePure(stockPhone, phoneLat, phoneLon));
  assert(phoneLat == 31231316);
  assert(phoneLon == 121473701);

  const int32_t stockM = summonRangeDistanceMPure(carLat, carLon, phoneLat, phoneLon);
  assert(stockM >= 99 && stockM <= 101);

  assert(summonRangeApplyPure(car, stockPhone, patched));
  // Preserve accuracy bits (bits 57..63 -> byte 7 bits 1..7) from stockPhone
  assert((patched[7] & 0xFEu) == (stockPhone[7] & 0xFEu));

  int32_t outLat = 0, outLon = 0;
  assert(summonRangeCoordsDecodePure(patched, outLat, outLon));
  assert(outLat == carLat);
  assert(outLon == carLon);
  assert(summonRangeDistanceMPure(carLat, carLon, outLat, outLon) == 0);

  // Negative coordinates (Southern / Western hemisphere) to test 28/29-bit sign extension
  uint8_t negFrame[8] = {};
  encodeCoords(-33868820, -151209290, 0x11u, negFrame);
  int32_t negLat = 0, negLon = 0;
  assert(summonRangeCoordsDecodePure(negFrame, negLat, negLon));
  assert(negLat == -33868820);
  assert(negLon == -151209290);

  // Hex formatting
  char hex[17] = {};
  const uint8_t sample[8] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF};
  summonRangeFormatHexPure(sample, true, hex);
  assert(strcmp(hex, "0123456789ABCDEF") == 0);
  summonRangeFormatHexPure(sample, false, hex);
  assert(hex[0] == '\0');

  return 0;
}
