// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#ifndef CAR_ZBE_GESTURES_HPP
#define CAR_ZBE_GESTURES_HPP

// Pure state machine translating BMW iDrive ZBE touchpad finger readings (0..2 fingers, normalized 0..1000)
// into synthetic multi-touch TouchContact events (compatible with touch_frame.hpp) for Waze / Google Maps:
//   - 1 finger drag (after deadzone, re-anchored to avoid pan jump) -> single-finger pan around map centre
//   - 2 finger pinch/spread -> symmetric 2-finger pinch-to-zoom around configurable map centre (Coolwalk-safe)
//   - 2 -> 1 finger release cooldown (default 150 ms) prevents accidental drag when lifting a pinch
// Plain C++98, zero heap allocation, host-testable in tests/test_zbe_gestures.cpp.

#include "touch_frame.hpp"
#include <math.h>
#include <stdint.h>

namespace nbt {
namespace car {

struct ZbeTouchSample {
    int fingers;   // 0, 1, or 2
    int x0;        // normalized 0..1000
    int y0;        // normalized 0..1000
    int x1;        // normalized 0..1000 (used when fingers == 2)
    int y1;        // normalized 0..1000 (used when fingers == 2)
    uint32_t nowMs;
};

struct ZbeGestureConfig {
    int canvasW;                  // target AA canvas width (e.g. 1280 or 1036)
    int canvasH;                  // target AA canvas height (e.g. 480)
    int mapCenterX;               // 0 = canvasW/2; set ~440 in Coolwalk split so pinch never hits right card
    int mapCenterY;               // 0 = canvasH/2
    int deadzone;                 // normalized units before 1-finger pan engages (default 35)
    int panGainPct;               // 100 = 1.0x
    int zoomGainPct;              // 100 = 1.0x
    int basePinchHalfPx;          // half-separation of the two virtual fingers at pinch start (default 90)
    int maxPinchHalfPx;           // clamp maximum half-separation (default 210)
    int minPinchHalfPx;           // clamp minimum half-separation (default 25)
    uint32_t pinchReleaseCooldownMs; // ignore stray 1-finger contact after leaving pinch (default 150 ms)

    ZbeGestureConfig()
        : canvasW(1280), canvasH(480), mapCenterX(0), mapCenterY(0), deadzone(35),
          panGainPct(100), zoomGainPct(100),
          basePinchHalfPx(90), maxPinchHalfPx(210), minPinchHalfPx(25),
          pinchReleaseCooldownMs(150) {}
};

class ZbeGestureSynthesizer {
public:
    enum Mode { kIdle = 0, kDeadzone1D = 1, kPan1D = 2, kPinch2D = 3 };

    ZbeGestureSynthesizer() : mode_(kIdle), startX_(0), startY_(0), startDist_(0),
                              lastX0_(0), lastY0_(0), lastX1_(0), lastY1_(0),
                              activeCount_(0), pinchReleaseUntilMs_(0) {}

    void setConfig(const ZbeGestureConfig& cfg) { cfg_ = cfg; }
    Mode mode() const { return mode_; }
    int activeContacts() const { return activeCount_; }

    void reset() {
        mode_ = kIdle;
        activeCount_ = 0;
        pinchReleaseUntilMs_ = 0;
    }

    // Processes one touchpad sample and writes 0..maxOut TouchContact events to out.
    int feed(const ZbeTouchSample& s, TouchContact* out, int maxOut) {
        if (!out || maxOut < 2) return 0;
        int n = 0;
        const int cx = cfg_.mapCenterX > 0 ? cfg_.mapCenterX : (cfg_.canvasW / 2);
        const int cy = cfg_.mapCenterY > 0 ? cfg_.mapCenterY : (cfg_.canvasH / 2);

        if (s.fingers <= 0) {
            n += releaseAll(out, maxOut);
            mode_ = kIdle;
            pinchReleaseUntilMs_ = 0;
            return n;
        }

        if (s.fingers == 1) {
            if (mode_ == kPinch2D) {
                // Transition 2 -> 1: release both virtual contacts and engage cooldown so lifting one finger
                // slightly before the other does not accidentally drag the map.
                n += releaseAll(out, maxOut);
                mode_ = kIdle;
                pinchReleaseUntilMs_ = s.nowMs + cfg_.pinchReleaseCooldownMs;
                return n;
            }
            if (pinchReleaseUntilMs_ != 0) {
                if ((int32_t)(s.nowMs - pinchReleaseUntilMs_) < 0) return n;
                pinchReleaseUntilMs_ = 0;
            }
            if (mode_ == kIdle) {
                startX_ = s.x0;
                startY_ = s.y0;
                mode_ = kDeadzone1D;
                return n;
            }
            if (mode_ == kDeadzone1D) {
                const int dx = s.x0 - startX_;
                const int dy = s.y0 - startY_;
                if (absInt(dx) < cfg_.deadzone && absInt(dy) < cfg_.deadzone) return n;
                // Re-anchor origin on pan engagement so the first move does not jump by deadzone size.
                startX_ = s.x0;
                startY_ = s.y0;
                mode_ = kPan1D;
                lastX0_ = clamp(cx, 0, cfg_.canvasW - 1);
                lastY0_ = clamp(cy, 0, cfg_.canvasH - 1);
                activeCount_ = 1;
                out[n++] = makeContact(0, 1, lastX0_, lastY0_); // down at map centre
                return n;
            }
            if (mode_ == kPan1D) {
                const int dxPx = ((s.x0 - startX_) * cfg_.canvasW * cfg_.panGainPct) / 100000;
                const int dyPx = ((s.y0 - startY_) * cfg_.canvasH * cfg_.panGainPct) / 100000;
                const int nx = clamp(cx + dxPx, 0, cfg_.canvasW - 1);
                const int ny = clamp(cy + dyPx, 0, cfg_.canvasH - 1);
                lastX0_ = nx;
                lastY0_ = ny;
                out[n++] = makeContact(0, 2, nx, ny); // move
                return n;
            }
            return n;
        }

        // s.fingers >= 2 -> pinch-to-zoom mode (always allowed even during cooldown)
        pinchReleaseUntilMs_ = 0;
        const int dist = fingerDistance(s.x0, s.y0, s.x1, s.y1);
        if (mode_ != kPinch2D) {
            if (activeCount_ > 0) n += releaseAll(out, maxOut);
            startDist_ = dist > 1 ? dist : 1;
            mode_ = kPinch2D;
            lastX0_ = clamp(cx - cfg_.basePinchHalfPx, 0, cfg_.canvasW - 1);
            lastY0_ = clamp(cy, 0, cfg_.canvasH - 1);
            lastX1_ = clamp(cx + cfg_.basePinchHalfPx, 0, cfg_.canvasW - 1);
            lastY1_ = clamp(cy, 0, cfg_.canvasH - 1);
            activeCount_ = 2;
            if (n + 2 <= maxOut) {
                out[n++] = makeContact(0, 1, lastX0_, lastY0_); // down finger 0
                out[n++] = makeContact(1, 1, lastX1_, lastY1_); // down finger 1
            }
            return n;
        }

        const int delta = dist - startDist_;
        const int deltaPx = (delta * cfg_.canvasH * cfg_.zoomGainPct) / 100000;
        const int halfSep = clamp(cfg_.basePinchHalfPx + deltaPx, cfg_.minPinchHalfPx, cfg_.maxPinchHalfPx);
        lastX0_ = clamp(cx - halfSep, 0, cfg_.canvasW - 1);
        lastY0_ = clamp(cy, 0, cfg_.canvasH - 1);
        lastX1_ = clamp(cx + halfSep, 0, cfg_.canvasW - 1);
        lastY1_ = clamp(cy, 0, cfg_.canvasH - 1);
        if (n + 2 <= maxOut) {
            out[n++] = makeContact(0, 2, lastX0_, lastY0_);
            out[n++] = makeContact(1, 2, lastX1_, lastY1_);
        }
        return n;
    }

private:
    static int absInt(int v) { return v < 0 ? -v : v; }

    static int clamp(int v, int lo, int hi) {
        if (v < lo) return lo;
        if (v > hi) return hi;
        return v;
    }

    static int fingerDistance(int x0, int y0, int x1, int y1) {
        const double dx = (double)(x1 - x0);
        const double dy = (double)(y1 - y0);
        return (int)(sqrt(dx * dx + dy * dy) + 0.5);
    }

    static TouchContact makeContact(int id, int state, int x, int y) {
        TouchContact c;
        c.id = id;
        c.state = state; // 1 down, 2 move, 3 up
        c.x = x;
        c.y = y;
        c.size = 16;
        return c;
    }

    int releaseAll(TouchContact* out, int maxOut) {
        int n = 0;
        if (activeCount_ >= 1 && n < maxOut) out[n++] = makeContact(0, 3, lastX0_, lastY0_);
        if (activeCount_ >= 2 && n < maxOut) out[n++] = makeContact(1, 3, lastX1_, lastY1_);
        activeCount_ = 0;
        return n;
    }

    ZbeGestureConfig cfg_;
    Mode mode_;
    int startX_, startY_;
    int startDist_;
    int lastX0_, lastY0_, lastX1_, lastY1_;
    int activeCount_;
    uint32_t pinchReleaseUntilMs_;
};

} // namespace car
} // namespace nbt

#endif
