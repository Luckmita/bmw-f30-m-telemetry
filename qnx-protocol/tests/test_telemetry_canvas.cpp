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

static void savePpm(const char* path, const uint32_t* px, int w, int h) {
    FILE* f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "savePpm: cannot open %s\n", path);
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    unsigned char rgb[3];
    for (int i = 0; i < w * h; ++i) {
        const uint32_t c = px[i];
        const unsigned a = (c >> 24) & 0xFFu;
        const unsigned r = (c >> 16) & 0xFFu;
        const unsigned g = (c >> 8) & 0xFFu;
        const unsigned b = c & 0xFFu;
        // Composite over dark #0B0D10 backdrop for realistic screen inspection
        rgb[0] = (unsigned char)((r * a + 0x0Bu * (255u - a)) / 255u);
        rgb[1] = (unsigned char)((g * a + 0x0Du * (255u - a)) / 255u);
        rgb[2] = (unsigned char)((b * a + 0x10u * (255u - a)) / 255u);
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

int main(int argc, char** argv) {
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

    // Peak hold decay check after >= 3500 ms, while tripPeak* MUST remain permanently preserved!
    assert(peaks.peakPowerCv < 184);
    assert(peaks.peakTorqueNm < 270);
    assert(peaks.peakRpm < 4200);
    assert(peaks.tripPeakPowerCv == 184);
    assert(peaks.tripPeakTorqueNm == 270);
    assert(peaks.tripPeakRpm == 4200);
    assert(peaks.tripPeakSpeedKmh == 98);

    // Smooth 20 Hz boost easing + Stage 1 trip peak boost
    NbtTelemetryPacket boostPkt = pkt;
    boostPkt.flags |= kTelFlagBoostValid;
    boostPkt.boostMbar = -50;
    peaks.update(boostPkt, 7100u);
    assert(peaks.hasDispBoost && peaks.dispBoostMbar == -50);
    boostPkt.boostMbar = 1450;
    peaks.update(boostPkt, 7150u); // 50 ms step: eased, NOT snapped straight to 1450!
    assert(peaks.dispBoostMbar > -50 && peaks.dispBoostMbar < 1450);
    assert(peaks.hasTripPeakBoost && peaks.tripPeakBoostMbar == 1450);
    for (uint32_t t = 7200u; t <= 8200u; t += 50u) peaks.update(boostPkt, t);
    assert(peaks.dispBoostMbar == 1450);

    // Restore full values for visual checks
    peaks.update(pkt, 8300u);

    // 1. kTelemetryOff and kTelemetryCoolwalkCard -> 100% transparent when no toast
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryOff, true);
    assert(countNonZeroRect(buf, 0, 0, kW, kH) == 0);
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryCoolwalkCard, true);
    assert(countNonZeroRect(buf, 0, 0, kW, kH) == 0);
    // Floating toast renders even when mode is OFF
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryOff, true, 0, 0, false, NULL, "MODO: DESLIGADO", 0);
    assert(countNonZeroRect(buf, 410, 18, 870, 66) > 15000);
    assert(countNonZeroRect(buf, 0, 100, kW, kH) == 0);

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

    // 6. kTelemetryFullCockpit: 100% opaque (alpha == 0xFF) + left 128 px AA dock clear when aaActive=true
    TelemetryExtras ex;
    ex.hasEthanol = true; ex.ethanolPct = 27;
    ex.hasLambda = true;  ex.lambdaMilli = 980;
    ex.hasMaf = true;     ex.mafTenthsGs = 185;
    ex.hasTiming = true;  ex.timingHalfDeg = 22;
    ex.hasDtc = true;     ex.dtcCount = 0; ex.milOn = false;

    telemetryPaint(cv, boostPkt, peaks, (uint8_t)kTelemetryFullCockpit, true, 0, 0, false, &ex);
    assert(countNonZeroRect(buf, 0, 0, 128, kH) == 0);
    assert(((buf[200 * kW + 160] >> 24) & 0xFFu) == 0xFFu); // opaque background!
    // Pages 1 (Chassi + DME extras + wide tires) and 2 (Diag + Trip Peaks) render cleanly
    telemetryPaint(cv, boostPkt, peaks, (uint8_t)kTelemetryFullCockpit, true, 1, 0, false, &ex); // C1..C4 invalid -> '--'
    assert(countNonZeroRect(buf, 0, 0, 128, kH) == 0);
    assert(countNonZeroRect(buf, 128, 0, kW, kH) > 400000);
    ex.hasCylKnock = true;
    ex.cylKnockTenthsDeg[0] = 0;
    ex.cylKnockTenthsDeg[1] = -15;
    ex.cylKnockTenthsDeg[2] = -35;
    ex.cylKnockTenthsDeg[3] = 0;
    ex.hasCylMisfire = true;
    telemetryPaint(cv, boostPkt, peaks, (uint8_t)kTelemetryFullCockpit, true, 1, 0, false, &ex); // C1..C4 active
    assert(countNonZeroRect(buf, 128, 0, kW, kH) > 400000);
    telemetryPaint(cv, boostPkt, peaks, (uint8_t)kTelemetryFullCockpit, false, 2, 0, false, &ex);
    assert(countNonZeroRect(buf, 0, 0, 128, kH) > 10000);

    // 7. Thermal phase views (WARMUP, COOLDOWN, READY_OFF) + Reverse override
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryFullCockpit, true, 0, 1, false); // WARMUP preview
    assert(countNonZeroRect(buf, 128, 68, kW, kH) > 300000);
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryFullCockpit, true, 0, 2, false); // COOLDOWN preview
    assert(countNonZeroRect(buf, 128, 68, kW, kH) > 300000);
    telemetryPaint(cv, pkt, peaks, (uint8_t)kTelemetryFullCockpit, true, 0, 3, true);  // READY_OFF preview
    assert(countNonZeroRect(buf, 128, 68, kW, kH) > 300000);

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

    if (argc >= 3 && strcmp(argv[1], "--dump") == 0) {
        char p[512];
        NbtTelemetryPacket demo;
        initTelemetryPacket(demo);
        demo.rpm = 5394;
        demo.gearCode = 17; // S5
        demo.driveMode = (uint8_t)kDriveModeSportPlus;
        demo.speedKmhTenths = 1520;
        demo.powerKwTenths = 1375; // 187 cv
        demo.torqueNmTenths = 3390; // 339 Nm
        demo.boostMbar = 960;
        demo.oilPressureKpa = 390; // 3.9 bar
        demo.oilTempTenthsC = 980;
        demo.coolantTempTenthsC = 910;
        demo.outsideTempTenthsC = 240;
        demo.railPressureBar = 147;
        demo.fuelLiters = 43;
        demo.rangeKm = 478;
        demo.batteryMv = 14400;
        demo.gLatMilli = 180;
        demo.gLonMilli = 260;
        demo.flags = (uint32_t)(kTelFlagRpmValid | kTelFlagGearValid | kTelFlagSpeedValid |
                                kTelFlagPowerValid | kTelFlagTorqueValid | kTelFlagBoostValid |
                                kTelFlagOilPressValid | kTelFlagOilValid | kTelFlagCoolantValid |
                                kTelFlagOutsideValid | kTelFlagRailPressValid | kTelFlagFuelValid |
                                kTelFlagVoltageValid | kTelFlagGForceValid | kTelFlagRpaValid);

        TelemetryExtras dex;
        dex.hasEthanol = true; dex.ethanolPct = 25;
        dex.hasLambda = true;  dex.lambdaMilli = 1000;
        dex.hasMaf = true;     dex.mafTenthsGs = 185;
        dex.hasTiming = true;  dex.timingHalfDeg = 22;
        dex.hasDtc = true;     dex.dtcCount = 0; dex.milOn = false;
        dex.hasCylKnock = true;
        dex.cylKnockTenthsDeg[0] = 0;
        dex.cylKnockTenthsDeg[1] = -15;
        dex.cylKnockTenthsDeg[2] = -35;
        dex.cylKnockTenthsDeg[3] = 0;
        dex.hasCylMisfire = true;

        TelemetryPeakTracker dpeaks;
        NbtTelemetryPacket peakPkt = demo;
        peakPkt.boostMbar = 1450;
        peakPkt.powerKwTenths = 1824; // 248 cv
        peakPkt.torqueNmTenths = 3680; // 368 Nm
        peakPkt.speedKmhTenths = 1800; // 180 km/h
        peakPkt.rpm = 6420;
        dpeaks.update(peakPkt, 1000u);
        NbtTelemetryPacket minPkt = demo;
        minPkt.boostMbar = -50;
        dpeaks.update(minPkt, 2000u);
        for (uint32_t t = 2050u; t <= 4000u; t += 50u) dpeaks.update(demo, t);
        // Set crisp live bar display values matching screen-1..4.png
        dpeaks.dispPowerCv = 187;
        dpeaks.dispTorqueNm = 339;
        dpeaks.dispBoostMbar = 960;

        telemetryPaint(cv, demo, dpeaks, (uint8_t)kTelemetryFullCockpit, true, 0, 0, false, &dex);
        snprintf(p, sizeof(p), "%s/page1_perf.ppm", argv[2]); savePpm(p, buf, kW, kH);

        telemetryPaint(cv, demo, dpeaks, (uint8_t)kTelemetryFullCockpit, true, 1, 0, false, &dex);
        snprintf(p, sizeof(p), "%s/page2_chassis.ppm", argv[2]); savePpm(p, buf, kW, kH);

        telemetryPaint(cv, demo, dpeaks, (uint8_t)kTelemetryFullCockpit, true, 2, 0, false, &dex);
        snprintf(p, sizeof(p), "%s/page3_diag.ppm", argv[2]); savePpm(p, buf, kW, kH);

        telemetryPaint(cv, demo, dpeaks, (uint8_t)kTelemetryIdriveSplit, false, 0, 0, false, &dex);
        snprintf(p, sizeof(p), "%s/split_idrive.ppm", argv[2]); savePpm(p, buf, kW, kH);

        telemetryPaint(cv, demo, dpeaks, (uint8_t)kTelemetrySplitScreen, true, 0, 0, false, &dex, "MODO: AA SPLIT", 0);
        snprintf(p, sizeof(p), "%s/aa_split_toast.ppm", argv[2]); savePpm(p, buf, kW, kH);

        // Crimson shift-glow + SHIFT! badge + typographic Hero Gear + Boost Red at 6350 RPM
        NbtTelemetryPacket sh = demo;
        sh.rpm = 6350;
        sh.speedKmhTenths = 1800;
        sh.powerKwTenths = 1824;
        sh.torqueNmTenths = 3680;
        sh.boostMbar = 1450;
        sh.oilPressureKpa = 460; // 4.6 bar
        TelemetryPeakTracker speaks = dpeaks;
        speaks.dispPowerCv = 248;
        speaks.dispTorqueNm = 368;
        speaks.dispBoostMbar = 1450;
        telemetryPaint(cv, sh, speaks, (uint8_t)kTelemetryFullCockpit, true, 0, 0, false, &dex);
        snprintf(p, sizeof(p), "%s/page1_senna_shift.ppm", argv[2]); savePpm(p, buf, kW, kH);

        // Persistent Cool-down countdown pill in OFF mode
        telemetryPaint(cv, demo, dpeaks, (uint8_t)kTelemetryOff, true, 0, 0, false, &dex,
                       "COOL-DOWN TURBINA: 42s  ~  AGUARDE EM P", 2);
        snprintf(p, sizeof(p), "%s/cooldown_auto_pill.ppm", argv[2]); savePpm(p, buf, kW, kH);

        // Warm-up screen preview (oil = 48 C)
        NbtTelemetryPacket wu = demo;
        wu.oilTempTenthsC = 480;
        wu.rpm = 1850;
        telemetryPaint(cv, wu, dpeaks, (uint8_t)kTelemetryFullCockpit, true, 0, 1, false, &dex);
        snprintf(p, sizeof(p), "%s/warmup_view.ppm", argv[2]); savePpm(p, buf, kW, kH);
    }

    free(buf);
    printf("test_telemetry_canvas: ALL PASSED\n");
    return 0;
}
