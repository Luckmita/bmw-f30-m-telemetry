// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host unit tests for ZbeGestureSynthesizer (zbe_gestures.hpp)
#include <assert.h>
#include <stdio.h>
#include "car/zbe_gestures.hpp"

int main() {
    using namespace nbt;
    using namespace nbt::car;

    ZbeGestureSynthesizer syn;
    TouchContact out[4];

    // 1. 1-finger movement inside deadzone emits nothing
    ZbeTouchSample s = { 1, 500, 500, 0, 0, 100 };
    assert(syn.feed(s, out, 4) == 0);
    assert(syn.mode() == ZbeGestureSynthesizer::kDeadzone1D);
    s.x0 = 515; s.y0 = 510; s.nowMs = 120;
    assert(syn.feed(s, out, 4) == 0);

    // 2. Exiting deadzone engages pan and re-anchors origin (no deadzone jump!)
    s.x0 = 600; s.y0 = 500; s.nowMs = 140;
    assert(syn.feed(s, out, 4) == 1);
    assert(syn.mode() == ZbeGestureSynthesizer::kPan1D);
    assert(out[0].state == 1 && out[0].id == 0 && out[0].x == 640 && out[0].y == 240);

    // Same point right after engagement must stay at centre (0 px jump)
    s.nowMs = 150;
    assert(syn.feed(s, out, 4) == 1);
    assert(out[0].state == 2 && out[0].x == 640 && out[0].y == 240);

    // Subsequent move shifts smoothly from re-anchored origin
    s.x0 = 700; s.y0 = 550; s.nowMs = 160;
    assert(syn.feed(s, out, 4) == 1);
    assert(out[0].state == 2 && out[0].x > 640 && out[0].y > 240);

    // 3. Transition 1 -> 2 fingers releases finger 0 and starts symmetric pinch
    s.fingers = 2; s.x0 = 400; s.y0 = 500; s.x1 = 600; s.y1 = 500; s.nowMs = 200;
    int n = syn.feed(s, out, 4);
    assert(n == 3);
    assert(out[0].state == 3 && out[0].id == 0); // old pan released
    assert(out[1].state == 1 && out[1].id == 0); // pinch finger 0 down
    assert(out[2].state == 1 && out[2].id == 1); // pinch finger 1 down
    const int initSep = out[2].x - out[1].x;

    // 4. Spread fingers -> zoom in (larger separation)
    s.x0 = 250; s.x1 = 750; s.nowMs = 220;
    n = syn.feed(s, out, 4);
    assert(n == 2);
    assert(out[0].state == 2 && out[1].state == 2);
    assert((out[1].x - out[0].x) > initSep);

    // 5. Transition 2 -> 1 finger releases both contacts and respects 150 ms cooldown
    s.fingers = 1; s.x0 = 250; s.y0 = 500; s.nowMs = 240;
    n = syn.feed(s, out, 4);
    assert(n == 2);
    assert(out[0].state == 3 && out[1].state == 3);
    assert(syn.activeContacts() == 0);
    assert(syn.mode() == ZbeGestureSynthesizer::kIdle);

    // Stray 1-finger contact during cooldown (240 + 150 = 390 ms) must be ignored
    s.nowMs = 300;
    assert(syn.feed(s, out, 4) == 0);
    assert(syn.mode() == ZbeGestureSynthesizer::kIdle);

    // After cooldown expires, 1-finger contact re-arms deadzone cleanly
    s.nowMs = 400;
    assert(syn.feed(s, out, 4) == 0);
    assert(syn.mode() == ZbeGestureSynthesizer::kDeadzone1D);

    // 6. Configurable Coolwalk map centre (440) avoids touching right-hand Spotify/Telemetry card
    ZbeGestureConfig cwCfg;
    cwCfg.mapCenterX = 440;
    cwCfg.mapCenterY = 240;
    syn.reset();
    syn.setConfig(cwCfg);
    s.fingers = 2; s.x0 = 400; s.y0 = 500; s.x1 = 600; s.y1 = 500; s.nowMs = 500;
    n = syn.feed(s, out, 4);
    assert(n == 2);
    assert(out[0].x == 440 - cwCfg.basePinchHalfPx);
    assert(out[1].x == 440 + cwCfg.basePinchHalfPx);

    // Release all fingers -> both virtual contacts released
    s.fingers = 0; s.nowMs = 540;
    n = syn.feed(s, out, 4);
    assert(n == 2);
    assert(out[0].state == 3 && out[1].state == 3);
    assert(syn.activeContacts() == 0);

    printf("test_zbe_gestures: ALL PASSED\n");
    return 0;
}
