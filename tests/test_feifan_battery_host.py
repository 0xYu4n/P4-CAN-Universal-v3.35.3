"""Host regression for the 0x3B6 odometer acceptance filter (home-card jumps).

DBC (joshwardell/model3dbc): BO_ 950 ID3B6odometer is 4 bytes, Odometer3B6
0|32@1+ scale 0.001 km, VAL_ 950 Odometer3B6 4294967 "SNA". The filter must
reject SNA / all-ones / wrong-DLC frames and >1 km spikes, yet re-lock after
50 consecutive identical rejects (cluster replacement).
"""
import os
import shlex
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

FREERTOS = """#pragma once
#include "portmacro.h"
"""
PORTMACRO = """#pragma once
using portMUX_TYPE = int;
constexpr int portMUX_INITIALIZER_UNLOCKED = 0;
inline void portENTER_CRITICAL(portMUX_TYPE *) {}
inline void portEXIT_CRITICAL(portMUX_TYPE *) {}
"""

SOURCE = r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include "feifan_battery.h"
constexpr uint8_t P4_BODY = 0;
#include "feifan_body_state.h"

static uint32_t nowMs = 100;
static void odo(uint32_t rawM, uint8_t dlc = 4, uint8_t bus = 1) {
  uint8_t d[8] = {};
  for (uint8_t i = 0; i < 4; ++i) d[i] = (uint8_t)(rawM >> (8 * i));
  nowMs += 10;
  feifanBatteryObserve(bus, FF_BATT_ID_ODO, dlc, d, nowMs);
}
static FeifanBatterySnapshot snap() { return feifanBatterySnapshot(); }

int main() {
  // Genuine 4-byte frame locks the display: 24 810 000 m = 24 810.0 km.
  odo(24810000u);
  auto s = snap();
  assert(s.odoValid && s.odometerKmX10 == 248100u && s.odoBus == 1 && s.odoRejected == 0);
  // DBC SNA raw value must not reach the home card (would show 4 295 km).
  odo(4294967u);
  s = snap();
  assert(s.odometerKmX10 == 248100u && s.odoRejected == 1);
  // Same ID with a longer DLC on another bus is a different message.
  odo(24810000u, 8, 0);
  s = snap();
  assert(s.odometerKmX10 == 248100u && s.odoRejected == 1);
  // All-ones invalid.
  odo(0xFFFFFFFFu);
  s = snap();
  assert(s.odometerKmX10 == 248100u && s.odoRejected == 2);
  // +2 km spike rejected, +150 m accepted, -500 m (within 1 km) accepted.
  odo(24812000u);
  s = snap();
  assert(s.odometerKmX10 == 248100u && s.odoRejected == 3);
  odo(24810150u);
  s = snap();
  assert(s.odometerKmX10 == 248101u && s.odoRejected == 3);
  odo(24809650u);
  s = snap();
  assert(s.odometerKmX10 == 248096u && s.odoRejected == 3);
  // Alternating garbage never rebases: 49 identical rejects keep the old value.
  for (int i = 0; i < 49; ++i) odo(90000000u);
  s = snap();
  assert(s.odometerKmX10 == 248096u && s.odoRejected == 3 + 49);
  // The 50th identical reject is a genuine baseline change (cluster swap).
  odo(90000000u);
  s = snap();
  assert(s.odoValid && s.odometerKmX10 == 900000u);
  odo(90000100u);
  s = snap();
  assert(s.odometerKmX10 == 900001u);
  // When only 0x33A is present, its second SOC must replace the first.
  uint8_t range[8] = {100};
  range[6] = 60;
  feifanBatteryObserve(1, FF_BATT_ID_RANGE, 8, range, nowMs);
  range[6] = 59;
  feifanBatteryObserve(1, FF_BATT_ID_RANGE, 8, range, ++nowMs);
  assert(snap().socTenths == 590 && snap().lastSocMs == nowMs);

  // SOC path untouched by the odometer filter.
  uint8_t soc[8] = {};
  soc[3] = (uint8_t)((500u & 3u) << 6);
  soc[4] = (uint8_t)(500u >> 2);
  feifanBatteryObserve(1, FF_BATT_ID_SOC, 8, soc, nowMs);
  s = snap();
  assert(s.socValid && s.socTenths == 500);
  // A fresh 0x292 wins. Fallback resumes after timeout and yields on recovery.
  feifanBatteryObserve(1, FF_BATT_ID_RANGE, 8, range, nowMs + 5000u);
  assert(snap().socTenths == 500);
  feifanBatteryObserve(1, FF_BATT_ID_RANGE, 8, range, nowMs + 5001u);
  assert(snap().socTenths == 590);
  feifanBatteryObserve(1, FF_BATT_ID_SOC, 8, soc, nowMs + 6000u);
  s = snap();
  feifanBatteryExpire(s, nowMs + 10500u);
  assert(s.socValid && s.socTenths == 500 && !s.rangeValid);
  feifanBatteryExpire(s, nowMs + 11001u);
  assert(!s.socValid && snap().socValid);

  uint8_t doors[8] = {0x22,0,0,0,0,0,0,2};
  uint8_t frunk[8] = {2u << 3};
  const uint32_t stamp = UINT32_MAX - 100u;
  feifanBodyObserve(0, 0x102, 8, doors, stamp);
  assert(!feifanBodyAllClosed(feifanBodySnapshot()));
  feifanBodyObserve(0, 0x103, 8, doors, stamp);
  feifanBodyObserve(0, 0x2E1, 8, frunk, stamp);
  feifanBodyObserve(0, 0x25D, 8, doors, stamp);
  auto body = feifanBodySnapshot();
  feifanBodyExpire(body, 50);
  assert(feifanBodyAllClosed(body));
  doors[0] = 0x20; // unknown is not closed
  feifanBodyObserve(0, 0x102, 8, doors, 51);
  assert(!feifanBodyAllClosed(feifanBodySnapshot()));
  doors[0] = 0x21;
  feifanBodyObserve(0, 0x102, 8, doors, 1000);
  body = feifanBodySnapshot();
  feifanBodyExpire(body, 5000);
  assert(body.flOpen && !body.valid103 && !body.valid2E1 && !body.valid25D);
  feifanBodyExpire(body, 6001);
  assert(!body.flOpen && !body.valid102 && feifanBodySnapshot().flOpen);
  return 0;
}
'''


class FeifanBatteryHostTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        work = Path(cls.temp.name)
        (work / "freertos").mkdir()
        (work / "freertos" / "FreeRTOS.h").write_text(FREERTOS)
        (work / "freertos" / "portmacro.h").write_text(PORTMACRO)
        (work / "main.cpp").write_text(SOURCE)
        cls.binary = work / "test_feifan_battery"
        command = shlex.split(os.environ.get("CXX", "/usr/bin/g++"))
        command += ["-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", str(work), "-I", str(ROOT), str(work / "main.cpp"), "-o", str(cls.binary)]
        result = subprocess.run(command, capture_output=True, text=True)
        if result.returncode:
            raise AssertionError("Battery host compile failed:\n" + result.stdout + result.stderr)

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_odometer_filter_rejects_sna_spikes_and_rebases(self):
        subprocess.run([str(self.binary)], check=True, timeout=10)


if __name__ == "__main__":
    unittest.main()