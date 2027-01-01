// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host unit tests for telemetry_canvas.{hpp,cpp} (QNX Surface 1285 OEM renderer)
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "telemetry_canvas.hpp"

static const int kW = 1280;
static const int kH = 480;

static int countNonZeroRect(const uint32_t* px, int x0, int y0, int x1, int y1) {
    int count = 0;
    for (int y = y0; y < y1; ++y) {
        const uint32_t* row = px + (size_t)y * kW;
        for (int x = x0; x < x1; ++x) {
            if (row[x] != 0u) ++count;
        }
    }
    return count;
}

static unsigned long long sumRgbRect(const uint32_t* px, int x0, int y0, int x1, int y1) {
    unsigned long long sum = 0;
    for (int y = y0; y < y1; ++y) {
        const uint32_t* row = px + (size_t)y * kW;
        for (int x = x0; x < x1; ++x) {
            const uint32_t c = row[x];
            if (c != 0u) {
                sum += (c & 0xFFu) + ((c >> 8) & 0xFFu) + ((c >> 16) & 0xFFu);
            }
        }
    }
    return sum;
}

int main() {
    using namespace nbt;
    using namespace nbt::car;

    uint32_t* buf = (uint32_t*)calloc((size_t)kW * kH, sizeof(uint32_t));
    assert(buf != NULL);

    TelemetryCanvas cv;
    cv.px = buf;
    cv.w = kW;
    cv.h = kH;
    cv.stride = kW;

    NbtTelemetryPacket pkt;
    initTelemetryPacket(pkt);
    pkt.powerKwTenths = 1353; // ~184 cv
    pkt.torqueNmTenths = 2700; // 270 Nm
    pkt.rpm = 4200;
    pkt.speedKmhTenths = 980; // 98 km/h
    pkt.oilTempTenthsC = 960; // 96 C (ideal N20)
    pkt.coolantTempTenthsC = 1040; // 104 C (normal N20 comfort)
    pkt.outsideTempTenthsC = 240;
    pkt.gearCode = 8; // S4 / D4 (fixed off-by-one)
    pkt.driveMode = (uint8_t)kDriveModeSport;
    pkt.gLatMilli = 350;
    pkt.gLonMilli = -210;
    pkt.flags = (uint32_t)(kTelFlagPowerValid | kTelFlagTorqueValid |
                         kTelFlagOilValid | kTelFlagCoolantValid |
                         kTelFlagOutsideValid | kTelFlagSpeedValid |
                         kTelFlagGearValid | kTelFlagRpmValid |
                         kTelFlagGForceValid);

    // Verify 0xAARRGGBB color packing (R in bits 16..23, B in bits 0..7)
    const uint32_t pureRed = telRgba(0xE2, 0x27, 0x18, 0xFF);
    assert(((pureRed >> 24) & 0xFFu) == 0xFFu);
    assert(((pureRed >> 16) & 0xFFu) == 0xE2u);
    assert(((pureRed >> 8) & 0xFFu) == 0x27u);
    assert((pureRed & 0xFFu) == 0x18u);

    TelemetryPeakTracker peaks;
    peaks.update(pkt, 1000u);
    assert(peaks.peakPowerCv == 184);
    assert(peaks.peakTorqueNm == 270);
    assert(peaks.dispPowerCv == 184);
    assert(peaks.dispTorqueNm == 270);
    assert(peaks.peakRpm == 4200);

    // Lift-off hold (1.8 s) + smooth glide-down to 0 for displayed Power & Torque!
    NbtTelemetryPacket zeroPkt = pkt;
    zeroPkt.powerKwTenths = 0;
    zeroPkt.torqueNmTenths = 0;
    zeroPkt.rpm = 1200;
    peaks.update(zeroPkt, 2000u); // lift-off detected: dropAtMs = 2000u -> MUST stay at 184/270!
    assert(peaks.dispPowerCv == 184);
    assert(peaks.dispTorqueNm == 270);
    peaks.update(zeroPkt, 3000u); // 1000 ms after lift-off < 1800 ms -> STILL holding!
    assert(peaks.dispPowerCv == 184);
    assert(peaks.dispTorqueNm == 270);
    peaks.update(zeroPkt, 3700u); // 1700 ms after lift-off < 1800 ms -> STILL holding!
    assert(peaks.dispPowerCv == 184);
    assert(peaks.dispTorqueNm == 270);
    peaks.update(zeroPkt, 3900u); // 1900 ms after lift-off >= 1800 ms -> gliding down smoothly, NOT snapped to 0!
    assert(peaks.dispPowerCv > 0 && peaks.dispPowerCv < 184);
    assert(peaks.dispTorqueNm > 0 && peaks.dispTorqueNm < 270);
    for (uint32_t t = 3950u; t <= 7000u; t += 50u) {
        peaks.update(zeroPkt, t);
    }
    assert(peaks.dispPowerCv == 0);
    assert(peaks.dispTorqueNm == 0);

    // Peak hold decay check after >= 3500 ms
    assert(peaks.peakPowerCv < 184);
    assert(peaks.peakTorqueNm < 270);
    assert(peaks.peakRpm < 4200);

    // Restore full values for visual checks
    peaks.update(pkt, 7500u);

    // 1. kTelemetryOff and kTelemetryCoolwalkCard -> 100% transparent
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryOff, true);
    assert(countNonZeroRect(buf, 0, 0, kW, kH) == 0);
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryCoolwalkCard, true);
    assert(countNonZeroRect(buf, 0, 0, kW, kH) == 0);

    // 2. kTelemetrySplitScreen -> 0 px in 0..1035, non-zero in 1036..1279
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetrySplitScreen, true);
    assert(countNonZeroRect(buf, 0, 0, 1036, kH) == 0);
    assert(countNonZeroRect(buf, 1036, 0, kW, kH) > 50000);

    // 3. kTelemetryIdriveSplit -> 0 px in x=0..835 and y=0..53, non-zero in x=836..1279, y=54..479
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryIdriveSplit, false);
    assert(countNonZeroRect(buf, 0, 0, 836, kH) == 0);
    assert(countNonZeroRect(buf, 0, 0, kW, 54) == 0);
    assert(countNonZeroRect(buf, 836, 54, kW, kH) > 100000);

    // 4. kTelemetryHudPill -> strictly inside [794..1263] x [16..69]
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryHudPill, true);
    const int pillInside = countNonZeroRect(buf, 794, 16, 1264, 70);
    const int pillTotal = countNonZeroRect(buf, 0, 0, kW, kH);
    assert(pillInside > 15000);
    assert(pillTotal == pillInside);

    // 5. Night dimmer reduces RGB luminance vs day mode
    const unsigned long long dayRgb = sumRgbRect(buf, 794, 16, 1264, 70);
    NbtTelemetryPacket nightPkt = pkt;
    nightPkt.flags |= kTelFlagNightMode;
    telemetryPaint(cv, nightPkt, peaks, (uint8_t)kTelemetryHudPill, true);
    const unsigned long long nightRgb = sumRgbRect(buf, 794, 16, 1264, 70);
    assert(nightRgb > 0 && nightRgb < dayRgb);

    // 6. kTelemetryFullCockpit: 100% opaque (alpha == 0xFF) + left rail clear when aaActive=true
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryFullCockpit, true, 0, 0, false);
    assert(countNonZeroRect(buf, 0, 0, 72, kH) == 0);
    assert(((buf[200 * kW + 100] >> 24) & 0xFFu) == 0xFFu); // opaque background!
    // Pages 1 (Chassi) and 2 (Diag) render cleanly
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryFullCockpit, true, 1, 0, false);
    assert(countNonZeroRect(buf, 0, 0, 72, kH) == 0);
    assert(countNonZeroRect(buf, 72, 0, kW, kH) > 400000);
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryFullCockpit, false, 2, 0, false);
    assert(countNonZeroRect(buf, 0, 0, 72, kH) > 10000);

    // 7. Thermal phase views (WARMUP, COOLDOWN, READY_OFF) + Reverse override
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryFullCockpit, true, 0, 1, false); // WARMUP preview
    assert(countNonZeroRect(buf, 72, 68, kW, kH) > 300000);
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryFullCockpit, true, 0, 2, false); // COOLDOWN preview
    assert(countNonZeroRect(buf, 72, 68, kW, kH) > 300000);
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryFullCockpit, true, 0, 3, true);  // READY_OFF preview
    assert(countNonZeroRect(buf, 72, 68, kW, kH) > 300000);

    NbtTelemetryPacket th = pkt;
    th.oilTempTenthsC = 550; // < 75 C
    assert(computeThermalPhase(th, false, 0) == kTelPhaseWarmup);
    th.oilTempTenthsC = 950;
    assert(computeThermalPhase(th, false, 0) == kTelPhaseActive);
    th.gearCode = 3u; // P
    th.rpm = 720;
    th.turboCooldownSec = 45;
    assert(computeThermalPhase(th, false, 0) == kTelPhaseCooldown);
    th.turboCooldownSec = 0;
    assert(computeThermalPhase(th, true, 0) == kTelPhaseReadyOff);
    th.gearCode = 2u; // R always overrides to ACTIVE (never covers camera)
    assert(computeThermalPhase(th, true, 2) == kTelPhaseActive);

    // 8. LayerManager render order composition tests (1281 pill, 1284 offer, 1285 tel, 1283 fav, 1282 AA)
    char order[96];
    telemetryRenderOrder(order, sizeof(order), "0x502", 0, 0, 0);
    assert(strcmp(order, "0x502") == 0);
    telemetryRenderOrder(order, sizeof(order), "0x502", 0, 0, 1285);
    assert(strcmp(order, "0x505,0x502") == 0);
    telemetryRenderOrder(order, sizeof(order), "0x501,0x502", 1281, 0, 1285);
    assert(strcmp(order, "0x501,0x505,0x502") == 0);
    telemetryRenderOrder(order, sizeof(order), "0x504,0x502", 0, 1284, 1285);
    assert(strcmp(order, "0x504,0x505,0x502") == 0);
    telemetryRenderOrder(order, sizeof(order), "0x501,0x504,0x502", 1281, 1284, 1285);
    assert(strcmp(order, "0x501,0x504,0x505,0x502") == 0);
    telemetryRenderOrder(order, sizeof(order), "0x501,0x504,0x503,0x502,0x100", 1281, 1284, 1285);
    assert(strcmp(order, "0x501,0x504,0x505,0x503,0x502,0x100") == 0);

    free(buf);
    printf("test_telemetry_canvas: ALL PASSED\n");
    return 0;
}
