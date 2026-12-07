#include <cassert>
#include <cstdint>
#include <cstring>

// Minimal host fakes for freertos primitives included by feifan_battery.h / feifan_body_state.h
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x) (void)(x)
#define portEXIT_CRITICAL(x) (void)(x)

static constexpr uint8_t P4_BODY = 0;
static constexpr uint8_t P4_CHASSIS = 1;
static constexpr uint8_t P4_PARTY = 2;

#include "../tpms_pure.h"
#include "../lighting/lighting_reference_pure.h"

int main() {
  // 1. Tesla BLE TPMS Manufacturer Data (0x022B) - asleep vs awake
  {
    const uint8_t asleep5[5] = {0x2B, 0x02, 0x01, 0xFE, 0x03};
    TpmsParsedReadingPure r{};
    assert(tpmsParseMfrDataPure(asleep5, sizeof(asleep5), r));
    assert(r.protocol == TPMS_PROTO_TESLA_BLE && !r.awake && !r.hasMeasurement && !r.hasBattery);

    const uint8_t asleep10[10] = {0x2B, 0x02, 0x01, 0xFE, 0x04, 0x00, 0x00, 0x00, 0xB8, 0x0B}; // 3000 mV
    r = {};
    assert(tpmsParseMfrDataPure(asleep10, sizeof(asleep10), r));
    assert(r.protocol == TPMS_PROTO_TESLA_BLE && !r.awake && !r.hasMeasurement);
    assert(r.hasBattery && r.batteryMv == 3000 && r.batteryPct > 0);

    // 350 abs kPa (250 gauge kPa = 2.50 bar), 75 raw -> 25 C, 2900 mV
    const uint16_t rawAbs = 350u;
    const uint16_t mv = 2900u;
    const uint8_t awake[10] = {
      0x2B, 0x02, 0x01, 0xFE, 0x07,
      (uint8_t)(rawAbs & 0xFFu), (uint8_t)(rawAbs >> 8),
      75u,
      (uint8_t)(mv & 0xFFu), (uint8_t)(mv >> 8)
    };
    r = {};
    assert(tpmsParseMfrDataPure(awake, sizeof(awake), r));
    assert(r.awake && r.hasMeasurement);
    assert(r.pressureKpaX10 == 2500 && r.tempC == 25 && r.batteryMv == 2900);
  }

  // 2. Tesla GATT TPData protobuf decode (field 1 float kPa, field 2 zigzag temp)
  {
    // Encoded in 12 07 0D [float32 LE] 10 [zigzag(24)=48=0x30]
    // 250.0 kPa gauge = 351.325 abs kPa -> 0x43AFAA66 (351.3312)
    float pAbs = 351.325f;
    uint8_t pBytes[4];
    memcpy(pBytes, &pAbs, 4);
    const uint8_t gattPayload[] = {
      0x12, 0x07,
      0x0D, pBytes[0], pBytes[1], pBytes[2], pBytes[3],
      0x10, 0x30 // zigzag(48) == +24 C
    };
    int32_t kpaX10 = 0;
    int16_t tC = 0;
    bool hasT = false;
    assert(tpmsDecodeGattTpDataPure(gattPayload, sizeof(gattPayload), kpaX10, tC, hasT));
    assert(kpaX10 >= 2499 && kpaX10 <= 2501);
    assert(hasT && tC == 24);
  }

  // 3. Stalkless gesture FSM: 1.5s latch, two-step 0.5s hold strobe, double-press fixed burst
  {
    LightingExtGesturePure g{};
    uint8_t dHold[8] = {};
    dHold[0] = 0x01; // mux 1
    dHold[5] = 0x80; // d5[7:6] == 2 (HIGH BEAM)
    assert(lightingVcleftHighBeamBtnPure(dHold, 8));

    // Long press >= 1500 ms toggles latch ON
    assert(lightingExtGestureFeedPure(g, true, true, 0u, 1000u) == 0u);
    assert(!g.latchedHighBeam);
    assert(lightingExtGestureStepPure(g, true, 0u, 2500u) == 0u);
    assert(g.latchedHighBeam);
    // Release does not clear latch
    assert(lightingExtGestureFeedPure(g, false, true, 0u, 2600u) == 0u);
    assert(g.latchedHighBeam);
    // Short press later clears latch
    assert(lightingExtGestureFeedPure(g, true, true, 0u, 3000u) == 0u);
    assert(!g.latchedHighBeam);
    assert(lightingExtGestureFeedPure(g, false, true, 0u, 3150u) == 0u);

    // Double press triggers fixed N-flash count (e.g. 3)
    assert(lightingExtGestureFeedPure(g, true, false, 3u, 5000u) == 0u);
    assert(lightingExtGestureFeedPure(g, false, false, 3u, 5120u) == 0u);
    assert(lightingExtGestureFeedPure(g, true, false, 3u, 5350u) == 3u);
    assert(lightingExtGestureFeedPure(g, false, false, 3u, 5450u) == 0u);

    // Two-step press-then-hold >= 500ms activates holdStrobeActive until release
    assert(lightingExtGestureFeedPure(g, true, true, 0u, 7000u) == 0u);
    assert(lightingExtGestureFeedPure(g, false, true, 0u, 7120u) == 0u);
    assert(lightingExtGestureFeedPure(g, true, true, 0u, 7350u) == 0u);
    assert(!g.holdStrobeActive);
    assert(lightingExtGestureStepPure(g, true, 0u, 7860u) == 0u);
    assert(g.holdStrobeActive);
    assert(lightingExtGestureFeedPure(g, false, true, 0u, 8500u) == 0u);
    assert(!g.holdStrobeActive);
  }

  // 4. Cornering fog & 0x3E9 low-beam follow helper
  {
    LightingCorneringPure c{};
    // Under 45 km/h (800 -> ~32 km/h), steer +360 (36.0 deg) -> turn fog ON
    assert(lightingCorneringWantPure(c, true, true, 800u, 4u, false, false, true, 360, 1000u));
    // Hysteresis at 25 deg stays ON
    assert(lightingCorneringWantPure(c, true, true, 800u, 4u, false, false, true, 250, 1500u));
    // Centered at 10 deg keeps tail-hold for 2500ms then drops
    assert(lightingCorneringWantPure(c, true, true, 800u, 4u, false, false, true, 100, 2000u));
    assert(!lightingCorneringWantPure(c, true, true, 800u, 4u, false, false, true, 100, 4600u));
    // High speed >= 45 km/h disables immediately
    assert(!lightingCorneringWantPure(c, true, true, 1200u, 4u, false, false, true, 400, 5000u));
  }

  return 0;
}
