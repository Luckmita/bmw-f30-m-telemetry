// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#ifndef CAR_TELEMETRY_PROTOCOL_HPP
#define CAR_TELEMETRY_PROTOCOL_HPP

// Wire protocol v3 (68 bytes, naturally aligned for ARMv7) between nbt-aad (hu-omap, 172.16.224.1:52780)
// and the BMW M Telemetry Android app.
// Ports 52780/udp and 52790/tcp fall inside the factory-open uap0 range 49512:65535 in pf.conf.
// Plain C++98, zero heap allocation, safe memcpy encode/decode for ARMv7 QNX 6.5.0 (GCC 4.4.2).

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace nbt {
namespace car {

enum {
    kTelemetryUdpPort     = 52780,
    kTelemetrySyncTcpPort = 52790,
    kTelemetryMagic       = 0x424D574Du, // 'BMWM'
    kTelemetryVersion     = 3,
    kTelemetryPacketBytes = 68,
    kTelemetryTempNone    = -32768,
    kTelemetryBoostNone   = -32768,
    kTelemetryGForceNone  = -32768
};

enum TelemetryDisplayMode {
    kTelemetryOff          = 0,
    kTelemetryCoolwalkCard = 1,
    kTelemetrySplitScreen  = 2,
    kTelemetryHudPill      = 3,
    kTelemetryFullCockpit  = 4,
    kTelemetryIdriveSplit  = 5
};

enum TelemetryFuelType {
    kFuelFlexAuto = 0,
    kFuelGasoline = 1,
    kFuelEthanol  = 2
};

enum TelemetryDriveMode {
    kDriveModeUnknown        = 0,
    kDriveModeComfort        = 1,
    kDriveModeEcoPro         = 2,
    kDriveModeSport          = 3,
    kDriveModeSportPlus      = 4,
    kDriveModeTractionDscOff = 5
};

enum TelemetryTireStatus {
    kTireOk      = 0,
    kTireWarn    = 1,
    kTireFlat    = 2,
    kTireUnknown = 3
};

enum TelemetryFlags {
    kTelFlagPowerValid      = 1u << 0,
    kTelFlagTorqueValid     = 1u << 1,
    kTelFlagConsValid       = 1u << 2,
    kTelFlagOilValid        = 1u << 3,
    kTelFlagCoolantValid    = 1u << 4,
    kTelFlagOutsideValid    = 1u << 5,
    kTelFlagOilCold         = 1u << 6,  // < 75.0 C
    kTelFlagOilHot          = 1u << 7,  // >= 122.0 C (N20 real operating threshold)
    kTelFlagSpeedValid      = 1u << 8,
    kTelFlagGearValid       = 1u << 9,
    kTelFlagFuelValid       = 1u << 10,
    kTelFlagVoltageValid    = 1u << 11,
    kTelFlagTpmsRdcValid    = 1u << 12, // Individual psi + temp sensors (S2VB)
    kTelFlagRpaValid        = 1u << 13, // ABS/DSC wheel circumference monitoring
    kTelFlagRpmValid        = 1u << 14, // CDS engine.RPMSpeed
    kTelFlagBoostValid      = 1u << 15, // DME turbo charging pressure
    kTelFlagOilPressValid   = 1u << 16, // oilPressureKpa valid
    kTelFlagRailPressValid  = 1u << 17, // railPressureBar (HPFP) valid
    kTelFlagGForceValid     = 1u << 18, // gLatMilli / gLonMilli valid
    kTelFlagNightMode       = 1u << 19  // headlights on -> dimmer 70-72%
};

enum TelemetryCmdType {
    kTelCmdSetDisplayMode  = 1,
    kTelCmdSetZbeGains     = 2,
    kTelCmdPing            = 3,
    kTelCmdSetCockpitFocus = 4,
    kTelCmdSetPage         = 5
};

#pragma pack(push, 1)
// Exact 68-byte little-endian layout (mirrored byte-for-byte in UdpTelemetryBridge.kt).
// Every 32-bit field is 4-byte aligned and every 16-bit field is 2-byte aligned (ARMv7 safe).
struct NbtTelemetryPacket {
    uint32_t magic;               //  0..3
    uint8_t  version;             //  4     (3)
    uint8_t  displayMode;         //  5     (0..5)
    uint8_t  fuelType;            //  6     (TelemetryFuelType: 0=flex, 1=gas, 2=eta)
    uint8_t  cockpitFocused;      //  7     (1 when full-screen M Cockpit is open)
    uint32_t flags;               //  8..11 (TelemetryFlags bits 0..31)
    int32_t  powerKwTenths;       // 12..15 (kW * 10)
    int32_t  torqueNmTenths;      // 16..19 (Nm * 10)
    int32_t  avgConsL100KmTenths; // 20..23 (L/100km * 10)
    int16_t  oilTempTenthsC;      // 24..25 (C * 10, or kTelemetryTempNone)
    int16_t  coolantTempTenthsC;  // 26..27 (C * 10, or kTelemetryTempNone)
    int16_t  outsideTempTenthsC;  // 28..29 (C * 10, or kTelemetryTempNone)
    uint16_t speedKmhTenths;      // 30..31 (km/h * 10)
    uint8_t  gearCode;            // 32     (1=N, 2=R, 3=P, 4..11=forward 1..8)
    uint8_t  driveMode;           // 33     (TelemetryDriveMode)
    uint8_t  dscMode;             // 34     (0=ON, 1=MDM/Traction, 2=OFF)
    uint8_t  fuelLiters;          // 35     (0..65 L)
    uint16_t rangeKm;             // 36..37 (0..1500 km)
    uint16_t batteryMv;           // 38..39 (e.g. 14400 = 14.4 V)
    uint16_t tireKpa[4];          // 40..47 (FL, FR, RL, RR in kPa; 0 = unavailable)
    int8_t   tireTempC[4];        // 48..51 (FL, FR, RL, RR in C; -128 = unavailable)
    uint8_t  tireStatusMask;      // 52     (2 bits per wheel: FL[1:0], FR[3:2], RL[5:4], RR[7:6])
    uint8_t  turboCooldownSec;    // 53     (0..255 s recommended idle cooldown after hard pull)
    uint16_t rpm;                 // 54..55 (0..8000 RPM)
    int16_t  boostMbar;           // 56..57 (relative mbar, or kTelemetryBoostNone)
    uint16_t oilPressureKpa;      // 58..59 (kPa; check kTelFlagOilPressValid)
    uint16_t railPressureBar;     // 60..61 (HPFP bar; check kTelFlagRailPressValid)
    int16_t  gLatMilli;           // 62..63 (lateral G * 1000, or kTelemetryGForceNone)
    int16_t  gLonMilli;           // 64..65 (longitudinal G * 1000, or kTelemetryGForceNone)
    uint16_t seq;                 // 66..67
};

struct NbtTelemetryCmd {
    uint32_t magic;
    uint8_t  version;
    uint8_t  cmdType;        // TelemetryCmdType
    uint8_t  displayMode;    // TelemetryDisplayMode
    uint8_t  zbeEnabled;     // 0 = off, 1 = on
    uint16_t zbePanGain;     // percentage (default 100)
    uint16_t zbeZoomGain;    // percentage (default 100)
    uint16_t zbeDeadzone;    // normalized units (0..1000)
    uint8_t  cockpitFocused; // 0 = return to map, 1 = expand full cockpit
    uint8_t  reserved;
};
#pragma pack(pop)

// Extra local-only DME/OBD telemetry fields kept outside the 68-byte v3 wire packet
// so Android wire compatibility remains intact while QNX Surface 1285 renders rich diagnostics.
struct TelemetryExtras {
    uint8_t  ethanolPct;
    bool     hasEthanol;
    uint16_t mafTenthsGs;   // OBD 0x10: g/s * 10
    bool     hasMaf;
    uint16_t lambdaMilli;   // OBD 0x34: equivalence ratio * 1000 (1000 = 1.000)
    bool     hasLambda;
    int16_t  timingHalfDeg; // OBD 0x0E: degrees * 2 (signed, e.g. +24 = +12.0 deg)
    bool     hasTiming;
    uint8_t  dtcCount;             // OBD 0x01: byte0 & 0x7F
    bool     milOn;                // OBD 0x01: (byte0 & 0x80) != 0
    bool     hasDtc;
    int16_t  cylKnockTenthsDeg[4]; // per-cylinder knock timing retard in 0.1 deg (e.g. -35 = -3.5 deg)
    bool     hasCylKnock;
    uint16_t cylMisfire[4];        // per-cylinder trip misfire counter
    bool     hasCylMisfire;

    TelemetryExtras()
        : ethanolPct(0), hasEthanol(false),
          mafTenthsGs(0), hasMaf(false),
          lambdaMilli(0), hasLambda(false),
          timingHalfDeg(0), hasTiming(false),
          dtcCount(0), milOn(false), hasDtc(false),
          hasCylKnock(false), hasCylMisfire(false) {
        for (int i = 0; i < 4; ++i) {
            cylKnockTenthsDeg[i] = 0;
            cylMisfire[i] = 0u;
        }
    }
};

// Safe ARMv7 serialization helpers (avoid unaligned dereferences on raw socket buffers).
inline void encodeTelemetryPacket(const NbtTelemetryPacket& p, uint8_t out[kTelemetryPacketBytes]) {
    memcpy(out, &p, kTelemetryPacketBytes);
}

inline bool decodeTelemetryPacket(const uint8_t* in, size_t len, NbtTelemetryPacket& out) {
    if (!in || len < (size_t)kTelemetryPacketBytes) return false;
    memcpy(&out, in, kTelemetryPacketBytes);
    if (out.magic != (uint32_t)kTelemetryMagic || out.version != (uint8_t)kTelemetryVersion) return false;
    return true;
}

inline const char* driveModeLabel(uint8_t mode) {
    switch (mode) {
        case kDriveModeComfort:        return "COMFORT";
        case kDriveModeEcoPro:         return "ECO PRO";
        case kDriveModeSport:          return "SPORT";
        case kDriveModeSportPlus:      return "SPORT+";
        case kDriveModeTractionDscOff: return "DSC OFF";
        default:                       return "--";
    }
}

// Formats ZF8 gearCode (car/vehicle.hpp & real F30 0x228 capture:
//   1=N, 2=R, 3=P, 4=D, 5..12=D1..D8, 13..20=S1..S8, 21..28=M1..M8).
// Never fakes S from driveMode (shifter state must come from the gearbox itself).
inline const char* gearLabel(uint8_t gearCode, uint8_t /*driveMode*/) {
    switch (gearCode) {
        case 1:  return "N";
        case 2:  return "R";
        case 3:  return "P";
        case 4:  return "D";
        case 5:  return "D1";
        case 6:  return "D2";
        case 7:  return "D3";
        case 8:  return "D4";
        case 9:  return "D5";
        case 10: return "D6";
        case 11: return "D7";
        case 12: return "D8";
        case 13: return "S1";
        case 14: return "S2";
        case 15: return "S3";
        case 16: return "S4";
        case 17: return "S5";
        case 18: return "S6";
        case 19: return "S7";
        case 20: return "S8";
        case 21: return "M1";
        case 22: return "M2";
        case 23: return "M3";
        case 24: return "M4";
        case 25: return "M5";
        case 26: return "M6";
        case 27: return "M7";
        case 28: return "M8";
        default: return "--";
    }
}

inline uint8_t tireWheelStatus(uint8_t mask, int wheelIdx) {
    if (wheelIdx < 0 || wheelIdx > 3) return (uint8_t)kTireUnknown;
    return (uint8_t)((mask >> (wheelIdx * 2)) & 0x03u);
}

inline uint8_t packTireStatuses(uint8_t fl, uint8_t fr, uint8_t rl, uint8_t rr) {
    return (uint8_t)((fl & 0x03u) | ((fr & 0x03u) << 2) | ((rl & 0x03u) << 4) | ((rr & 0x03u) << 6));
}

// Converts kPa to psi * 10 (1 kPa = 0.1450377 psi). E.g. 224 kPa -> 325 (32.5 psi).
inline int32_t kpaToPsiTenths(uint16_t kpa) {
    if (kpa == 0) return 0;
    return (int32_t)(((uint32_t)kpa * 14504u + 5000u) / 10000u);
}

// Metric horsepower (cv / PS): 1 kW = 1.3596216 cv -> integer rounded cv.
inline int32_t kwTenthsToCv(int32_t kwTenths) {
    if (kwTenths <= 0) return 0;
    return (int32_t)(((int64_t)kwTenths * 13596 + 50000) / 100000);
}

// Converts L/100km * 10 to km/L * 10 (e.g. 96 -> 9.6 L/100km -> 104 -> 10.4 km/L).
inline int32_t l100KmTenthsToKmLTenths(int32_t l100Tenths) {
    if (l100Tenths <= 0) return 0;
    return (int32_t)((10000 + l100Tenths / 2) / l100Tenths);
}

inline void initTelemetryPacket(NbtTelemetryPacket& p) {
    memset(&p, 0, sizeof(p));
    p.magic = (uint32_t)kTelemetryMagic;
    p.version = (uint8_t)kTelemetryVersion;
    p.displayMode = (uint8_t)kTelemetrySplitScreen;
    p.fuelType = (uint8_t)kFuelGasoline;
    p.oilTempTenthsC = (int16_t)kTelemetryTempNone;
    p.coolantTempTenthsC = (int16_t)kTelemetryTempNone;
    p.outsideTempTenthsC = (int16_t)kTelemetryTempNone;
    p.driveMode = (uint8_t)kDriveModeUnknown;
    for (int i = 0; i < 4; ++i) {
        p.tireTempC[i] = (int8_t)-128;
    }
    p.tireStatusMask = packTireStatuses(kTireUnknown, kTireUnknown, kTireUnknown, kTireUnknown);
    p.boostMbar = (int16_t)kTelemetryBoostNone;
    p.gLatMilli = (int16_t)kTelemetryGForceNone;
    p.gLonMilli = (int16_t)kTelemetryGForceNone;
}

// Real BMW N20 oil thresholds: cold < 75.0 C, ideal 80..118 C, elevated/hot >= 122.0 C.
inline void updateOilThermalFlags(NbtTelemetryPacket& p) {
    p.flags = (uint32_t)(p.flags & ~(kTelFlagOilCold | kTelFlagOilHot));
    if ((p.flags & kTelFlagOilValid) == 0 || p.oilTempTenthsC == (int16_t)kTelemetryTempNone) return;
    if (p.oilTempTenthsC < 750) p.flags = (uint32_t)(p.flags | kTelFlagOilCold);
    else if (p.oilTempTenthsC >= 1220) p.flags = (uint32_t)(p.flags | kTelFlagOilHot);
}

inline bool isValidTelemetryCmd(const NbtTelemetryCmd& cmd) {
    if (cmd.magic != (uint32_t)kTelemetryMagic || cmd.version != (uint8_t)kTelemetryVersion) return false;
    if (cmd.cmdType < kTelCmdSetDisplayMode || cmd.cmdType > kTelCmdSetPage) return false;
    if (cmd.cmdType == kTelCmdSetDisplayMode && cmd.displayMode > kTelemetryIdriveSplit) return false;
    if (cmd.cmdType == kTelCmdSetPage && (cmd.displayMode > 2 || cmd.cockpitFocused > 3)) return false;
    return true;
}

// Converts mbar to bar * 100 (e.g. 1180 mbar -> 118 = 1.18 bar; -450 -> -45 = -0.45 bar).
inline int32_t mbarToBarHundredths(int16_t mbar) {
    if (mbar == (int16_t)kTelemetryBoostNone) return 0;
    const int32_t v = (int32_t)mbar;
    return v >= 0 ? (v + 5) / 10 : -(((-v) + 5) / 10);
}

// Serializes a telemetry snapshot to compact JSON for debugging or Android UDP inspection.
inline int serializeTelemetryJson(const NbtTelemetryPacket& p, char* out, size_t outSize) {
    if (!out || outSize == 0) return -1;
    const int32_t cv = kwTenthsToCv(p.powerKwTenths);
    const int32_t nm = (p.torqueNmTenths + 5) / 10;
    const int32_t kmLTenths = l100KmTenthsToKmLTenths(p.avgConsL100KmTenths);
    const int oilC = (p.flags & kTelFlagOilValid) ? (p.oilTempTenthsC / 10) : -999;
    const int coolC = (p.flags & kTelFlagCoolantValid) ? (p.coolantTempTenthsC / 10) : -999;
    const int outC = (p.flags & kTelFlagOutsideValid) ? (p.outsideTempTenthsC / 10) : -999;
    const int spd = (p.flags & kTelFlagSpeedValid) ? (p.speedKmhTenths / 10) : -1;
    const int flPsi10 = kpaToPsiTenths(p.tireKpa[0]);
    const int batt10 = (p.flags & kTelFlagVoltageValid) ? (p.batteryMv / 100) : 0;
    const unsigned rpmOut = (p.flags & kTelFlagRpmValid) ? (unsigned)p.rpm : 0u;
    const int32_t boostH = (p.flags & kTelFlagBoostValid && p.boostMbar != (int16_t)kTelemetryBoostNone)
        ? mbarToBarHundredths(p.boostMbar) : 0;
    const char* boostSign = (boostH < 0) ? "-" : "";
    const int32_t boostAbs = (boostH < 0) ? -boostH : boostH;
    const int oilBar10 = (p.flags & kTelFlagOilPressValid) ? (p.oilPressureKpa / 100) : 0;
    const int oilBarDec = (p.flags & kTelFlagOilPressValid) ? ((p.oilPressureKpa % 100) / 10) : 0;
    const unsigned railOut = (p.flags & kTelFlagRailPressValid) ? (unsigned)p.railPressureBar : 0u;
    const int gLatH = (p.flags & kTelFlagGForceValid && p.gLatMilli != (int16_t)kTelemetryGForceNone) ? (p.gLatMilli / 10) : 0;
    const int gLonH = (p.flags & kTelFlagGForceValid && p.gLonMilli != (int16_t)kTelemetryGForceNone) ? (p.gLonMilli / 10) : 0;
    const char* gLatSign = (gLatH < 0) ? "-" : "";
    const char* gLonSign = (gLonH < 0) ? "-" : "";
    const int gLatAbs = (gLatH < 0) ? -gLatH : gLatH;
    const int gLonAbs = (gLonH < 0) ? -gLonH : gLonH;
    const int night = (p.flags & kTelFlagNightMode) ? 1 : 0;

    const int n = snprintf(
        out, outSize,
        "{\"v\":%u,\"mode\":%u,\"focus\":%u,\"fuel\":%u,\"night\":%d,\"cdSec\":%u,"
        "\"driveMode\":\"%s\",\"gear\":\"%s\",\"spd\":%d,\"rpm\":%u,"
        "\"boost\":%s%ld.%02ld,\"cv\":%ld,\"nm\":%ld,\"kml\":%ld.%ld,"
        "\"oil\":%d,\"cool\":%d,\"out\":%d,\"fuelL\":%u,\"rngKm\":%u,"
        "\"batt\":%d.%d,\"flPsi\":%d.%d,\"oilBar\":%d.%d,\"railBar\":%u,"
        "\"gLat\":%s%d.%02d,\"gLon\":%s%d.%02d,\"seq\":%u}",
        (unsigned)p.version, (unsigned)p.displayMode, (unsigned)p.cockpitFocused,
        (unsigned)p.fuelType, night, (unsigned)p.turboCooldownSec,
        driveModeLabel(p.driveMode), gearLabel(p.gearCode, p.driveMode), spd,
        rpmOut, boostSign, (long)(boostAbs / 100), (long)(boostAbs % 100),
        (long)cv, (long)nm, (long)(kmLTenths / 10), (long)(kmLTenths % 10),
        oilC, coolC, outC, (unsigned)p.fuelLiters, (unsigned)p.rangeKm,
        batt10 / 10, batt10 % 10, flPsi10 / 10, flPsi10 % 10,
        oilBar10, oilBarDec, railOut,
        gLatSign, gLatAbs / 100, gLatAbs % 100,
        gLonSign, gLonAbs / 100, gLonAbs % 100, (unsigned)p.seq
    );
    if (n < 0 || (size_t)n >= outSize) return -1;
    return n;
}

} // namespace car
} // namespace nbt

#endif
