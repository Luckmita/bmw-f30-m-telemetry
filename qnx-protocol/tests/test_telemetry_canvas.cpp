// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host unit tests for telemetry_canvas.{hpp,cpp} (QNX Surface 1285 renderer)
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
    pkt.gearCode = 7; // 4th forward gear
    pkt.driveMode = (uint8_t)kDriveModeSport;
    pkt.gLatMilli = 350;
    pkt.gLonMilli = -210;
    pkt.flags = (uint32_t)(kTelFlagPowerValid | kTelFlagTorqueValid |
                         kTelFlagOilValid | kTelFlagCoolantValid |
                         kTelFlagOutsideValid | kTelFlagSpeedValid |
                         kTelFlagGearValid | kTelFlagRpmValid |
                         kTelFlagGForceValid);

    TelemetryPeakTracker peaks;
    peaks.update(pkt, 1000u);
    assert(peaks.peakPowerCv == 184);
    assert(peaks.peakTorqueNm == 270);
    assert(peaks.peakRpm == 4200);

    // Peak hold test: stays at peak for < 3500 ms, decays after >= 3500 ms
    NbtTelemetryPacket lowPkt = pkt;
    lowPkt.powerKwTenths = 500;
    lowPkt.torqueNmTenths = 1000;
    lowPkt.rpm = 1500;
    peaks.update(lowPkt, 4000u); // dt = 3000 ms < 3500 ms
    assert(peaks.peakPowerCv == 184);
    assert(peaks.peakTorqueNm == 270);
    assert(peaks.peakRpm == 4200);
    peaks.update(lowPkt, 4600u); // dt = 3600 ms >= 3500 ms
    assert(peaks.peakPowerCv < 184);
    assert(peaks.peakTorqueNm < 270);
    assert(peaks.peakRpm < 4200);

    // Restore peak for visual checks
    peaks.update(pkt, 5000u);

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

    // 6. kTelemetryFullCockpit: aaActive=true keeps 0..71 rail clear; false fills 0..1279
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryFullCockpit, true);
    assert(countNonZeroRect(buf, 0, 0, 72, kH) == 0);
    assert(countNonZeroRect(buf, 72, 0, kW, kH) > 400000);
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryFullCockpit, false);
    assert(countNonZeroRect(buf, 0, 0, 72, kH) > 10000);

    // 7. Thermal phase resolver (WARMUP / ACTIVE / COOLDOWN / Reverse override)
    NbtTelemetryPacket th = pkt;
    th.oilTempTenthsC = 550; // < 75 C
    assert(computeThermalPhase(th) == kTelPhaseWarmup);
    th.oilTempTenthsC = 950;
    assert(computeThermalPhase(th) == kTelPhaseActive);
    th.gearCode = 3u; // P
    th.rpm = 720;
    th.turboCooldownSec = 45;
    assert(computeThermalPhase(th) == kTelPhaseCooldown);
    th.gearCode = 2u; // R always overrides to ACTIVE (never covers camera)
    assert(computeThermalPhase(th) == kTelPhaseActive);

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
