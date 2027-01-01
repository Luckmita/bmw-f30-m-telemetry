// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host unit tests for telemetry_protocol.hpp (v3, 68 bytes naturally aligned)
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "car/telemetry_protocol.hpp"

int main() {
    using namespace nbt::car;

    NbtTelemetryPacket p;
    initTelemetryPacket(p);
    assert(sizeof(NbtTelemetryPacket) == 68);
    assert(kTelemetryUdpPort == 52780);
    assert(kTelemetrySyncTcpPort == 52790);
    assert(p.magic == kTelemetryMagic);
    assert(p.version == 3);
    assert(p.displayMode == kTelemetrySplitScreen);
    assert(p.fuelType == kFuelGasoline);
    assert(p.driveMode == kDriveModeUnknown);
    assert(p.cockpitFocused == 0);
    assert(p.turboCooldownSec == 0);
    assert(p.rpm == 0);
    assert(p.boostMbar == (int16_t)kTelemetryBoostNone);
    assert(p.oilPressureKpa == 0);
    assert(p.railPressureBar == 0);
    assert(p.gLatMilli == (int16_t)kTelemetryGForceNone);
    assert(p.gLonMilli == (int16_t)kTelemetryGForceNone);

    // 135.3 kW (~184 cv), 270.0 Nm, 9.6 L/100km (~10.4 km/L)
    p.powerKwTenths = 1353;
    p.torqueNmTenths = 2700;
    p.avgConsL100KmTenths = 96;
    p.oilTempTenthsC = 640;
    p.coolantTempTenthsC = 1060; // Normal N20 comfort operating temp
    p.outsideTempTenthsC = 240;
    p.speedKmhTenths = 1180;
    p.gearCode = 7; // 4th forward gear
    p.driveMode = (uint8_t)kDriveModeSport;
    p.fuelType = (uint8_t)kFuelEthanol;
    p.fuelLiters = 43;
    p.rangeKm = 340;
    p.batteryMv = 14400;
    p.tireKpa[0] = 224; // ~32.5 psi
    p.tireKpa[1] = 224;
    p.tireKpa[2] = 241; // ~35.0 psi
    p.tireKpa[3] = 241;
    p.tireStatusMask = packTireStatuses(kTireOk, kTireOk, kTireWarn, kTireOk);
    p.cockpitFocused = 1;
    p.turboCooldownSec = 45;
    p.rpm = 4850;
    p.boostMbar = 1180; // +1.18 bar
    p.oilPressureKpa = 340; // 3.4 bar
    p.railPressureBar = 145; // 145 bar N20 HPFP
    p.gLatMilli = -320; // -0.32 G
    p.gLonMilli = 410;  // +0.41 G
    p.flags = (uint32_t)(kTelFlagPowerValid | kTelFlagTorqueValid | kTelFlagConsValid |
                         kTelFlagOilValid | kTelFlagCoolantValid | kTelFlagOutsideValid |
                         kTelFlagSpeedValid | kTelFlagGearValid | kTelFlagFuelValid |
                         kTelFlagVoltageValid | kTelFlagTpmsRdcValid |
                         kTelFlagRpmValid | kTelFlagBoostValid |
                         kTelFlagOilPressValid | kTelFlagRailPressValid |
                         kTelFlagGForceValid | kTelFlagNightMode);
    updateOilThermalFlags(p);

    // Round-trip ARMv7-safe encode/decode via memcpy
    uint8_t wire[kTelemetryPacketBytes];
    encodeTelemetryPacket(p, wire);
    NbtTelemetryPacket decoded;
    assert(decodeTelemetryPacket(wire, sizeof(wire), decoded));
    assert(decoded.powerKwTenths == 1353);
    assert(decoded.flags == p.flags);
    assert(decoded.turboCooldownSec == 45);
    assert((decoded.flags & kTelFlagNightMode) != 0);
    assert((decoded.flags & kTelFlagOilPressValid) != 0);

    assert(mbarToBarHundredths(1180) == 118);
    assert(mbarToBarHundredths(-450) == -45);
    assert(kwTenthsToCv(p.powerKwTenths) == 184);
    assert(l100KmTenthsToKmLTenths(p.avgConsL100KmTenths) == 104);
    assert(kpaToPsiTenths(224) == 325);
    assert(strcmp(gearLabel(4, kDriveModeSport), "D") == 0);
    assert(strcmp(gearLabel(8, kDriveModeSport), "D4") == 0);
    assert(strcmp(gearLabel(8, kDriveModeComfort), "D4") == 0);
    assert(strcmp(gearLabel(16, kDriveModeComfort), "S4") == 0);
    assert(strcmp(gearLabel(24, kDriveModeComfort), "M4") == 0);
    assert(strcmp(gearLabel(p.gearCode, kDriveModeSport), "D3") == 0);
    assert(strcmp(gearLabel(p.gearCode, kDriveModeComfort), "D3") == 0);
    assert(tireWheelStatus(p.tireStatusMask, 0) == kTireOk);
    assert(tireWheelStatus(p.tireStatusMask, 2) == kTireWarn);
    assert((p.flags & kTelFlagOilCold) != 0);

    // Oil ideal (118 C) clears cold/hot flags on N20
    p.oilTempTenthsC = 1180;
    updateOilThermalFlags(p);
    assert((p.flags & (kTelFlagOilCold | kTelFlagOilHot)) == 0);

    // Oil >= 122 C sets hot flag
    p.oilTempTenthsC = 1220;
    updateOilThermalFlags(p);
    assert((p.flags & kTelFlagOilHot) != 0);

    char json[512];
    const int n = serializeTelemetryJson(p, json, sizeof(json));
    assert(n > 0);
    assert(strstr(json, "\"v\":3") != NULL);
    assert(strstr(json, "\"night\":1") != NULL);
    assert(strstr(json, "\"cdSec\":45") != NULL);
    assert(strstr(json, "\"cv\":184") != NULL);
    assert(strstr(json, "\"nm\":270") != NULL);
    assert(strstr(json, "\"gear\":\"D3\"") != NULL);
    assert(strstr(json, "\"driveMode\":\"SPORT\"") != NULL);
    assert(strstr(json, "\"batt\":14.4") != NULL);
    assert(strstr(json, "\"flPsi\":32.5") != NULL);
    assert(strstr(json, "\"rpm\":4850") != NULL);
    assert(strstr(json, "\"boost\":1.18") != NULL);
    assert(strstr(json, "\"oilBar\":3.4") != NULL);
    assert(strstr(json, "\"railBar\":145") != NULL);
    assert(strstr(json, "\"gLat\":-0.32") != NULL);
    assert(strstr(json, "\"gLon\":0.41") != NULL);

    // Negative vacuum formatting check (-0.45 bar)
    p.boostMbar = -450;
    assert(serializeTelemetryJson(p, json, sizeof(json)) > 0);
    assert(strstr(json, "\"boost\":-0.45") != NULL);

    // Command validation including kTelemetryIdriveSplit
    NbtTelemetryCmd cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.magic = kTelemetryMagic;
    cmd.version = kTelemetryVersion;
    cmd.cmdType = kTelCmdSetCockpitFocus;
    cmd.cockpitFocused = 1;
    assert(isValidTelemetryCmd(cmd));
    cmd.cmdType = kTelCmdSetDisplayMode;
    cmd.displayMode = kTelemetryIdriveSplit;
    assert(isValidTelemetryCmd(cmd));
    cmd.displayMode = 99;
    assert(!isValidTelemetryCmd(cmd));
    cmd.cmdType = kTelCmdSetPage;
    cmd.displayMode = 2; // page 3 (Diagnostics)
    cmd.cockpitFocused = 3; // phase preview READY_OFF
    assert(isValidTelemetryCmd(cmd));
    cmd.displayMode = 5;
    assert(!isValidTelemetryCmd(cmd));

    printf("test_telemetry_protocol: ALL PASSED\n");
    return 0;
}
