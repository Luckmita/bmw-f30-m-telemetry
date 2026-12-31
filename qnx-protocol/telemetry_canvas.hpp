// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#ifndef NBT_TELEMETRY_CANVAS_HPP
#define NBT_TELEMETRY_CANVAS_HPP

// Pure C++98 software rasterizer for BMW F30 (N20) M Telemetry overlays on QNX Surface 1285.
// Free of QNX headers and heap allocation so it is host-testable (tests/test_telemetry_canvas.cpp).
//
// LayerManager surface allocation (never collides with existing surfaces):
//   256  - native iDrive HMI
//   1280 - factory CarPlay
//   1281 - VolumeOsd (volume pill)
//   1282 - Android Auto (NBT_AA_SURFACE default)
//   1283 - Favourites live strip
//   1284 - UsbOfferOsd ("switch to USB?" popup)
//   1285 - TelemetryOsd (this renderer: Split-Screen, iDrive Split, HUD Pill, Full Cockpit)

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
    const uint32_t r = ((c & 0x000000FFu) * 184u) >> 8;
    const uint32_t g = (((c >> 8) & 0x000000FFu) * 184u) >> 8;
    const uint32_t b = (((c >> 16) & 0x000000FFu) * 184u) >> 8;
    return a | (b << 16) | (g << 8) | r;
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
inline TelemetryThermalPhase computeThermalPhase(const nbt::car::NbtTelemetryPacket& p) {
    // Reverse (R) always takes absolute priority (no thermal overlay over camera/PDC).
    if ((p.flags & nbt::car::kTelFlagGearValid) != 0 && p.gearCode == 2u) {
        return kTelPhaseActive;
    }
    // Park (P) with engine running and active turbo cooldown countdown.
    if ((p.flags & nbt::car::kTelFlagGearValid) != 0 && p.gearCode == 3u &&
        (p.flags & nbt::car::kTelFlagRpmValid) != 0 && p.rpm >= 400u &&
        p.turboCooldownSec > 0u) {
        return kTelPhaseCooldown;
    }
    // Cold oil warmup guard (< 75.0 C).
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 &&
        p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone &&
        p.oilTempTenthsC < 750) {
        return kTelPhaseWarmup;
    }
    return kTelPhaseActive;
}

// Tracks live Peak Hold (3.5 s hold + smooth decay) and N20 Stock F30 scale defaults.
struct TelemetryPeakTracker {
    enum { kHoldMs = 3500 };

    int maxPowerCv;
    int maxTorqueNm;
    int maxRpm;

    int peakPowerCv;
    uint32_t peakPowerAtMs;
    int peakTorqueNm;
    uint32_t peakTorqueAtMs;
    int peakRpm;
    uint32_t peakRpmAtMs;

    int peakOilC;
    bool hasPeakOil;
    int peakCoolantC;
    bool hasPeakCoolant;

    TelemetryPeakTracker()
        : maxPowerCv(184),
          maxTorqueNm(270),
          maxRpm(7000),
          peakPowerCv(0),
          peakPowerAtMs(0),
          peakTorqueNm(0),
          peakTorqueAtMs(0),
          peakRpm(0),
          peakRpmAtMs(0),
          peakOilC(0),
          hasPeakOil(false),
          peakCoolantC(0),
          hasPeakCoolant(false) {}

    void reset() {
        peakPowerCv = 0;
        peakPowerAtMs = 0;
        peakTorqueNm = 0;
        peakTorqueAtMs = 0;
        peakRpm = 0;
        peakRpmAtMs = 0;
        peakOilC = 0;
        hasPeakOil = false;
        peakCoolantC = 0;
        hasPeakCoolant = false;
    }

    void update(const nbt::car::NbtTelemetryPacket& p, uint32_t nowMs) {
        const int cv = (p.flags & nbt::car::kTelFlagPowerValid) != 0
            ? (int)nbt::car::kwTenthsToCv(p.powerKwTenths) : 0;
        const int nm = (p.flags & nbt::car::kTelFlagTorqueValid) != 0 && p.torqueNmTenths > 0
            ? (int)((p.torqueNmTenths + 5) / 10) : 0;
        const int rpm = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;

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
// aaActive=true keeps the left 72 px AA rail transparent in kTelemetryFullCockpit.
void telemetryPaint(TelemetryCanvas& cv,
                    const nbt::car::NbtTelemetryPacket& pkt,
                    const TelemetryPeakTracker& peaks,
                    uint8_t mode,
                    bool aaActive);

} // namespace nbt

#endif // NBT_TELEMETRY_CANVAS_HPP
