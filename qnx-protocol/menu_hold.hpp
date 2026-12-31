// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#ifndef CAR_MENU_HOLD_HPP
#define CAR_MENU_HOLD_HPP

// Pure state machine for holding the iDrive MENU hard key while iDrive owns the screen (!inputToPhone)
// to bring Android Auto back to the foreground (NBT_MENU_HOLD_MS, default 2000 ms, 0 = off).
// Plain C++98, host-testable in tests/test_menu_hold.cpp.

#include <stdint.h>

namespace nbt {
namespace car {

class MenuHoldTracker {
public:
    enum State { kIdle = 0, kHeld = 1, kFired = 2 };

    MenuHoldTracker() : state_(kIdle), downMs_(0) {}

    // Called on MENU key down/up. Returns true only if a hold was cancelled by link loss.
    void onMenuKey(bool down, bool cancel, bool inputToPhone, uint32_t holdMs, uint32_t nowMs) {
        if (holdMs == 0) {
            state_ = kIdle;
            return;
        }
        if (!down || cancel) {
            state_ = kIdle;
            return;
        }
        // Only start the hold timer when iDrive currently owns the screen (!inputToPhone).
        // Ignore auto-repeat downs while already held or already fired.
        if (!inputToPhone && state_ == kIdle) {
            downMs_ = nowMs;
            state_ = kHeld;
        }
    }

    // Polled from the main loop tick. Returns true once when MENU has been held >= holdMs while in iDrive.
    bool poll(bool inputToPhone, uint32_t holdMs, uint32_t nowMs) {
        if (holdMs == 0 || inputToPhone) {
            if (state_ == kHeld) state_ = kIdle;
            return false;
        }
        if (state_ == kHeld && (uint32_t)(nowMs - downMs_) >= holdMs) {
            state_ = kFired;
            return true;
        }
        return false;
    }

    void reset() { state_ = kIdle; }
    State state() const { return state_; }
    uint32_t downMs() const { return downMs_; }

private:
    State state_;
    uint32_t downMs_;
};

} // namespace car
} // namespace nbt

#endif
