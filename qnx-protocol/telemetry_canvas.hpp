// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#ifndef NBT_TELEMETRY_CANVAS_HPP
#define NBT_TELEMETRY_CANVAS_HPP

// Pure C++98 OEM software rasterizer for BMW F30 (N20) M Telemetry overlays on QNX Surface 1285.
// Free of QNX headers and heap allocation so it is host-testable (tests/test_telemetry_canvas.cpp).
//
// LayerManager surface allocation (never collides with existing surfaces):
//   256  - native iDrive HMI
//   1280 - factory CarPlay
//   1281 - VolumeOsd (volume pill)
//   1282 - Android Auto (NBT_AA_SURFACE default)
//   1283 - Favourites live strip
//   1284 - UsbOfferOsd ("switch to USB?" popup)
//   1285 - TelemetryOsd (this renderer: Split-Screen, iDrive Split, HUD Pill, Full Cockpit 3 pages + phases)

#include "car/telemetry_protocol.hpp"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace nbt {

// QNX ARM little-endian SCREEN_FORMAT_RGBA8888 reads memory words as 0xAARRGGBB (R in bits 16..23, B in bits 0..7).
// Car-verified on BMW 320i F30 NBT Evo (2026-12-31): putting R in bits 0..7 swapped red/blue in M Tricolore.
inline uint32_t telRgba(int r, int g, int b, int a) {
    return ((uint32_t)(a & 0xFF) << 24) |
           ((uint32_t)(r & 0xFF) << 16) |
           ((uint32_t)(g & 0xFF) << 8) |
           (uint32_t)(b & 0xFF);
}

// Night dimmer (~72% RGB luminance, 184/256), preserving alpha byte untouched.
inline uint32_t telDimColor(uint32_t c, bool night) {
    if (!night) return c;
    const uint32_t a = c & 0xFF000000u;
    const uint32_t r = (((c >> 16) & 0x000000FFu) * 184u) >> 8;
    const uint32_t g = (((c >> 8) & 0x000000FFu) * 184u) >> 8;
    const uint32_t b = ((c & 0x000000FFu) * 184u) >> 8;
    return a | (r << 16) | (g << 8) | b;
}

struct TelemetryCanvas {
    uint32_t* px;
    int w;
    int h;
    int stride;
};

enum TelemetryThermalPhase {
    kTelPhaseWarmup   = 0,
    kTelPhaseActive   = 1,
    kTelPhaseCooldown = 2,
    kTelPhaseReadyOff = 3
};

// Pure thermal phase resolver calibrated for BMW 320i F30 (N20B20 + ZF8).
// Reverse (R) always takes absolute priority (no thermal overlay over camera/PDC).
inline TelemetryThermalPhase computeThermalPhase(const nbt::car::NbtTelemetryPacket& p,
                                                 bool readyOff = false,
                                                 uint8_t phasePreview = 0) {
    if ((p.flags & nbt::car::kTelFlagGearValid) != 0 && p.gearCode == 2u) {
        return kTelPhaseActive;
    }
    if (phasePreview == 1u) return kTelPhaseWarmup;
    if (phasePreview == 2u) return kTelPhaseCooldown;
    if (phasePreview == 3u) return kTelPhaseReadyOff;

    if ((p.flags & nbt::car::kTelFlagGearValid) != 0 && p.gearCode == 3u &&
        (p.flags & nbt::car::kTelFlagRpmValid) != 0 && p.rpm >= 400u &&
        p.turboCooldownSec > 0u) {
        return kTelPhaseCooldown;
    }
    if ((p.flags & nbt::car::kTelFlagGearValid) != 0 && p.gearCode == 3u && readyOff) {
        return kTelPhaseReadyOff;
    }
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 &&
        p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone &&
        p.oilTempTenthsC < 750) {
        return kTelPhaseWarmup;
    }
    return kTelPhaseActive;
}

// Tracks live Peak Hold (3.5 s hold + smooth decay) AND 1.8 s lift-off hold + smooth glide-down
// for displayed Power (cv) and Torque (Nm) numbers and segmented bars (raw CSV stays 100% unmodified).
struct TelemetryPeakTracker {
    enum {
        kHoldMs     = 3500, // peak marker hold before decay
        kLiftHoldMs = 1800  // hold displayed cv/Nm after throttle lift-off before gliding to 0
    };

    int maxPowerCv;
    int maxTorqueNm;
    int maxRpm;

    int peakPowerCv;
    uint32_t peakPowerAtMs;
    int peakTorqueNm;
    uint32_t peakTorqueAtMs;
    int peakRpm;
    uint32_t peakRpmAtMs;

    int dispPowerCv;
    int dispTorqueNm;
    uint32_t powerDropAtMs;
    uint32_t torqueDropAtMs;
    uint32_t lastUpdateMs;
    bool powerDropping;
    bool torqueDropping;

    int peakOilC;
    bool hasPeakOil;
    int peakCoolantC;
    bool hasPeakCoolant;

    int dispBoostMbar;
    bool hasDispBoost;
    int tripPeakPowerCv;
    int tripPeakTorqueNm;
    int tripPeakRpm;
    int tripPeakSpeedKmh;
    int tripPeakBoostMbar;
    int tripMinBoostMbar;
    bool hasTripPeakBoost;

    TelemetryPeakTracker()
        : maxPowerCv(260),
          maxTorqueNm(400),
          maxRpm(7000),
          peakPowerCv(0),
          peakPowerAtMs(0),
          peakTorqueNm(0),
          peakTorqueAtMs(0),
          peakRpm(0),
          peakRpmAtMs(0),
          dispPowerCv(0),
          dispTorqueNm(0),
          powerDropAtMs(0),
          torqueDropAtMs(0),
          lastUpdateMs(0),
          powerDropping(false),
          torqueDropping(false),
          peakOilC(0),
          hasPeakOil(false),
          peakCoolantC(0),
          hasPeakCoolant(false),
          dispBoostMbar(0),
          hasDispBoost(false),
          tripPeakPowerCv(0),
          tripPeakTorqueNm(0),
          tripPeakRpm(0),
          tripPeakSpeedKmh(0),
          tripPeakBoostMbar(-2000),
          tripMinBoostMbar(2000),
          hasTripPeakBoost(false) {}

    void reset() {
        maxPowerCv = 260;
        maxTorqueNm = 400;
        peakPowerCv = 0;
        peakPowerAtMs = 0;
        peakTorqueNm = 0;
        peakTorqueAtMs = 0;
        peakRpm = 0;
        peakRpmAtMs = 0;
        dispPowerCv = 0;
        dispTorqueNm = 0;
        powerDropAtMs = 0;
        torqueDropAtMs = 0;
        lastUpdateMs = 0;
        powerDropping = false;
        torqueDropping = false;
        peakOilC = 0;
        hasPeakOil = false;
        peakCoolantC = 0;
        hasPeakCoolant = false;
        dispBoostMbar = 0;
        hasDispBoost = false;
        tripPeakPowerCv = 0;
        tripPeakTorqueNm = 0;
        tripPeakRpm = 0;
        tripPeakSpeedKmh = 0;
        tripPeakBoostMbar = -2000;
        tripMinBoostMbar = 2000;
        hasTripPeakBoost = false;
    }

    static void updateSmoothValue(int raw, int maxVal, uint32_t nowMs, uint32_t dtMs,
                                  int& disp, bool& dropping, uint32_t& dropAtMs) {
        if (raw >= disp) {
            disp = raw;
            dropping = false;
            return;
        }
        if (!dropping) {
            dropping = true;
            dropAtMs = nowMs;
            return;
        }
        if ((uint32_t)(nowMs - dropAtMs) < (uint32_t)kLiftHoldMs) {
            return; // hold value steady after lift-off
        }
        int step = ((disp - raw) * (int)dtMs) / 320;
        int minStep = (maxVal * (int)dtMs) / 1400;
        if (minStep < 1) minStep = 1;
        if (step < minStep) step = minStep;
        disp -= step;
        if (disp <= raw) {
            disp = raw;
            dropping = false;
        }
    }

    void update(const nbt::car::NbtTelemetryPacket& p, uint32_t nowMs) {
        uint32_t dtMs = (lastUpdateMs != 0u) ? (uint32_t)(nowMs - lastUpdateMs) : 50u;
        if (dtMs < 1u) dtMs = 1u;
        if (dtMs > 250u) dtMs = 250u;
        lastUpdateMs = nowMs;

        const int cv = (p.flags & nbt::car::kTelFlagPowerValid) != 0
            ? (int)nbt::car::kwTenthsToCv(p.powerKwTenths) : 0;
        const int nm = (p.flags & nbt::car::kTelFlagTorqueValid) != 0 && p.torqueNmTenths > 0
            ? (int)((p.torqueNmTenths + 5) / 10) : 0;
        const int rpm = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;
        const int spd = (p.flags & nbt::car::kTelFlagSpeedValid) != 0 ? (int)(p.speedKmhTenths / 10u) : 0;

        // Auto-expand max scale in multiples of 20 if tuned Stage 1+ exceeds nominal bounds
        if (cv > maxPowerCv) maxPowerCv = ((cv + 19) / 20) * 20;
        if (nm > maxTorqueNm) maxTorqueNm = ((nm + 19) / 20) * 20;

        // Permanent trip peaks (never decay during trip)
        if (cv > tripPeakPowerCv) tripPeakPowerCv = cv;
        if (nm > tripPeakTorqueNm) tripPeakTorqueNm = nm;
        if (rpm > tripPeakRpm) tripPeakRpm = rpm;
        if (spd > tripPeakSpeedKmh) tripPeakSpeedKmh = spd;

        // Smooth 20 Hz exponential easing for boost (tau ~140 ms) + trip peak boost
        if ((p.flags & nbt::car::kTelFlagBoostValid) != 0 &&
            p.boostMbar != (int16_t)nbt::car::kTelemetryBoostNone) {
            const int target = (int)p.boostMbar;
            if (!hasDispBoost) {
                dispBoostMbar = target;
                hasDispBoost = true;
            } else {
                const int diff = target - dispBoostMbar;
                if (diff != 0) {
                    int step = (diff * (int)dtMs) / 140;
                    if (step == 0) step = (diff > 0) ? 1 : -1;
                    dispBoostMbar += step;
                    if ((diff > 0 && dispBoostMbar > target) || (diff < 0 && dispBoostMbar < target)) {
                        dispBoostMbar = target;
                    }
                }
            }
            if (!hasTripPeakBoost) {
                tripPeakBoostMbar = target;
                tripMinBoostMbar = target;
                hasTripPeakBoost = true;
            } else {
                if (target > tripPeakBoostMbar) tripPeakBoostMbar = target;
                if (target < tripMinBoostMbar) tripMinBoostMbar = target;
            }
        }

        // Display lift-off hold (1.8 s) + smooth glide downward
        updateSmoothValue(cv, maxPowerCv, nowMs, dtMs, dispPowerCv, powerDropping, powerDropAtMs);
        updateSmoothValue(nm, maxTorqueNm, nowMs, dtMs, dispTorqueNm, torqueDropping, torqueDropAtMs);

        if (cv >= peakPowerCv) {
            peakPowerCv = cv;
            peakPowerAtMs = nowMs;
        } else if ((uint32_t)(nowMs - peakPowerAtMs) >= (uint32_t)kHoldMs) {
            const int dec = peakPowerCv - 2;
            peakPowerCv = dec > cv ? dec : cv;
        }

        if (nm >= peakTorqueNm) {
            peakTorqueNm = nm;
            peakTorqueAtMs = nowMs;
        } else if ((uint32_t)(nowMs - peakTorqueAtMs) >= (uint32_t)kHoldMs) {
            const int dec = peakTorqueNm - 3;
            peakTorqueNm = dec > nm ? dec : nm;
        }

        if (rpm >= peakRpm) {
            peakRpm = rpm;
            peakRpmAtMs = nowMs;
        } else if ((uint32_t)(nowMs - peakRpmAtMs) >= (uint32_t)kHoldMs) {
            const int dec = peakRpm - 50;
            peakRpm = dec > rpm ? dec : rpm;
        }

        if ((p.flags & nbt::car::kTelFlagOilValid) != 0 &&
            p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
            const int oilC = (int)(p.oilTempTenthsC / 10);
            if (!hasPeakOil || oilC > peakOilC) {
                peakOilC = oilC;
                hasPeakOil = true;
            }
        }
        if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 &&
            p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
            const int coolC = (int)(p.coolantTempTenthsC / 10);
            if (!hasPeakCoolant || coolC > peakCoolantC) {
                peakCoolantC = coolC;
                hasPeakCoolant = true;
            }
        }
    }
};

// Inserts the telemetry surface immediately after pill (1281) and offer (1284) in LayerManager's
// render order (first = top), keeping telemetry above favourites (1283) and Android Auto (1282).
inline void telemetryRenderOrder(char* out, size_t size, const char* baseOrder,
                                 int pill, int offer, int telemetry) {
    if (!out || size == 0) return;
    if (!baseOrder) baseOrder = "";
    if (telemetry <= 0) {
        snprintf(out, size, "%s", baseOrder);
        return;
    }
    int skip = 0;
    if (pill > 0) ++skip;
    if (offer > 0) ++skip;
    if (skip == 0) {
        snprintf(out, size, "0x%x,%s", (unsigned)telemetry, baseOrder);
        return;
    }
    const char* p = baseOrder;
    int seen = 0;
    while (*p && seen < skip) {
        if (*p == ',') ++seen;
        ++p;
    }
    if (seen < skip) {
        snprintf(out, size, "%s,0x%x", baseOrder, (unsigned)telemetry);
        return;
    }
    const int prefixLen = (int)(p - baseOrder) - 1;
    snprintf(out, size, "%.*s,0x%x,%s", prefixLen, baseOrder, (unsigned)telemetry, p);
}

// Clears the entire RGBA buffer to 0 (fully transparent).
void telemetryClear(TelemetryCanvas& cv);

// Paints the requested display mode on cv (clears everything outside the active region to transparent).
// aaActive=true keeps the left 128 px AA dock transparent in kTelemetryFullCockpit.
// page: 0=Performance, 1=Chassi & Motor, 2=Diagnostico & Picos.
// phasePreview: 0=auto, 1=warmup, 2=cooldown, 3=ready_off.
void telemetryPaint(TelemetryCanvas& cv,
                    const nbt::car::NbtTelemetryPacket& pkt,
                    const TelemetryPeakTracker& peaks,
                    uint8_t mode,
                    bool aaActive,
                    uint8_t page = 0,
                    uint8_t phasePreview = 0,
                    bool readyOff = false,
                    const nbt::car::TelemetryExtras* extras = NULL,
                    const char* toastText = NULL,
                    uint8_t toastSeverity = 0);

} // namespace nbt

#endif // NBT_TELEMETRY_CANVAS_HPP
