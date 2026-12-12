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
  // SOC path untouched by the odometer filter.
  uint8_t soc[8] = {};
  soc[3] = (uint8_t)((500u & 3u) << 6);
  soc[4] = (uint8_t)(500u >> 2);
  feifanBatteryObserve(1, FF_BATT_ID_SOC, 8, soc, nowMs);
  s = snap();
  assert(s.socValid && s.socTenths == 500);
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