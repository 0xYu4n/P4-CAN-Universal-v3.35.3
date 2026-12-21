#include <cassert>
#include <cstdint>
#include <cstring>

#include "../lighting/lighting_reference_pure.h"

int main() {
  // 1. Stalkless gesture FSM: 1.5s latch, two-step 0.5s hold strobe, double-press fixed burst
  {
    LightingExtGesturePure g{};
    uint8_t dHold[8] = {};
    dHold[0] = 0x01; // mux 1
    dHold[5] = 0x80; // d5[7:6] == 2 (HIGH BEAM)
    bool valid=false;
    assert(lightingVcleftHighBeamBtnPure(dHold, 8, valid) && valid);

    // Long press >= 1500 ms toggles latch ON
    lightingExtGestureFeedPure(g, true, 0u, true, 1000u);
    assert(!g.latchedHighBeam);
    lightingExtGestureStepPure(g, true, 2500u);
    assert(g.latchedHighBeam);
    // Release does not clear latch
    lightingExtGestureFeedPure(g, true, 0u, false, 2600u);
    assert(g.latchedHighBeam);
    // Short press later clears latch
    lightingExtGestureFeedPure(g, true, 0u, true, 3000u);
    lightingExtGestureFeedPure(g, true, 0u, false, 3150u);
    assert(!g.latchedHighBeam && g.releaseNeeded);

    lightingExtGestureResetPure(g);
    // Double press triggers fixed N-flash count (e.g. 3)
    lightingExtGestureFeedPure(g, false, 3u, true, 5000u);
    lightingExtGestureFeedPure(g, false, 3u, false, 5120u);
    lightingExtGestureFeedPure(g, false, 3u, true, 5350u);
    lightingExtGestureFeedPure(g, false, 3u, false, 5450u);

    assert(g.doubleBurstPull && g.doubleBurstEdgesLeft == 5);
    lightingExtGestureResetPure(g);
    // Two-step press-then-hold >= 500ms activates holdStrobeActive until release
    lightingExtGestureFeedPure(g, true, 0u, true, 7000u);
    lightingExtGestureFeedPure(g, true, 0u, false, 7120u);
    lightingExtGestureFeedPure(g, true, 0u, true, 7350u);
    assert(!g.holdStrobeActive);
    lightingExtGestureStepPure(g, true, 7860u);
    assert(g.holdStrobeActive);
    lightingExtGestureFeedPure(g, true, 0u, false, 8500u);
    assert(!g.holdStrobeActive);
  }

  // Cornering fog requires a driving gear and uses 35/20 degree hysteresis.
  LightingCorneringPure c{};
  assert(lightingCorneringWantPure(c,true,false,360,true,true,3200));
  assert(lightingCorneringWantPure(c,true,false,250,true,true,3200));
  assert(!lightingCorneringWantPure(c,true,false,100,true,true,3200));
  assert(!lightingCorneringWantPure(c,true,false,400,true,true,5000));
  assert(!lightingCorneringWantPure(c,true,true,400,true,false,0));
  return 0;
}
