// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#ifndef CAR_F30_MOST_TELEMETRY_HPP
#define CAR_F30_MOST_TELEMETRY_HPP

// Verified BMW F30 (320i N20B20, NBT Evo ID6) MOST FBlock 0x05 inst 0x00 telemetry decoders.
// Grounded in live bus captures from the vehicle (observe-only, zero bus writes):
//   05/00 fkt 0xCD0 (len=2, 10 Hz) : Engine RPM = uint16_be / 4 (0.25 rpm/LSB; idle ~708 RPM -> 0x0B10)
//   05/00 fkt 0xC7B (len=2, 10 Hz) : Sport Displays (byte0 = Torque, byte1 = Power; default 8 Nm/LSB & 2 kW/LSB)
//   05/00 fkt 0xCB8 (len=2)        : Coolant & Oil temp (raw - 48 C; 0xFF = invalid; matches engine_temps.hpp)
//   05/00 fkt 0x228 (len=1)        : ZF8 Gear (1=N, 2=R, 3=P, 4..11=forward gears)
//   05/00 fkt 0x622/623/624 (len=2): Native 3-axis accelerometer/IMU centred at 0x8000 (10-20 Hz)
//   05/00 fkt 0xC73 (len=4)        : Driving Experience Control (FES) raw state
//
// Plain C++98, zero heap allocation, host-tested in tests/test_f30_most_telemetry.cpp.

#include "car/telemetry_protocol.hpp"
#include <stdint.h>
#include <stddef.h>

namespace nbt {
namespace car {

enum {
    kF30VehicleFBlock   = 0x05,
    kF30VehicleInst     = 0x00,
    kF30FktGear         = 0x228,
    kF30FktAccelX       = 0x622,
    kF30FktAccelY       = 0x623,
    kF30FktAccelZ       = 0x624,
    kF30FktFesMode      = 0xC73,
    kF30FktSportDisplay = 0xC7B,
    kF30FktEngineTemps  = 0xCB8,
    kF30FktEngineRpm    = 0xCD0
};

struct F30ScaleConfig {
    int32_t torqueNmTenthsPerLsb; // default 80 (8.0 Nm per LSB in fkt 0xC7B byte 0; calibrated on F30 Stage 1)
    int32_t powerKwTenthsPerLsb;  // default 20 (2.0 kW per LSB in fkt 0xC7B byte 1; b1~=92 -> 184 kW = 250 cv)
    int32_t accelMilliGPerLsb;    // default 1  (1 mG per LSB offset from 0x8000 in 0x622..0x624)

    F30ScaleConfig()
        : torqueNmTenthsPerLsb(80),
          powerKwTenthsPerLsb(20),
          accelMilliGPerLsb(1) {}
};

// Decodes 05/00 fkt 0xCD0 (len=2, big-endian uint16 / 4). Returns false if invalid (0xFFFF or short).
inline bool decodeF30Rpm(const uint8_t* p, size_t n, uint16_t& outRpm) {
    if (!p || n < 2) return false;
    const uint16_t raw = (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
    if (raw == 0xFFFFu) return false;
    outRpm = (uint16_t)((raw + 2u) / 4u);
    return true;
}

// Decodes 05/00 fkt 0xC7B (len=2): byte0 = torque, byte1 = power.
inline bool decodeF30SportDisplays(const uint8_t* p, size_t n,
                                   const F30ScaleConfig& cfg,
                                   int32_t& outTorqueNmTenths,
                                   int32_t& outPowerKwTenths) {
    if (!p || n < 2) return false;
    if (p[0] == 0xFFu || p[1] == 0xFFu) return false;
    outTorqueNmTenths = (int32_t)p[0] * cfg.torqueNmTenthsPerLsb;
    outPowerKwTenths  = (int32_t)p[1] * cfg.powerKwTenthsPerLsb;
    return true;
}

// Decodes 05/00 fkt 0xCB8 (len=2): byte0 = coolant, byte1 = oil (C = raw - 48; 0xFF = invalid).
inline bool decodeF30EngineTemps(const uint8_t* p, size_t n,
                                 int16_t& outCoolantTenthsC,
                                 int16_t& outOilTenthsC) {
    if (!p || n < 2) return false;
    outCoolantTenthsC = (p[0] == 0xFFu) ? (int16_t)kTelemetryTempNone : (int16_t)(((int)p[0] - 48) * 10);
    outOilTenthsC     = (p[1] == 0xFFu) ? (int16_t)kTelemetryTempNone : (int16_t)(((int)p[1] - 48) * 10);
    return true;
}

// Decodes 05/00 fkt 0x622 / 0x623 / 0x624 (len=2, offset-binary centred at 0x8000).
inline bool decodeF30AccelAxis(const uint8_t* p, size_t n,
                               const F30ScaleConfig& cfg,
                               int16_t& outMilliG) {
    if (!p || n < 2) return false;
    const uint16_t raw = (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
    if (raw == 0xFFFFu) return false;
    int32_t mg = ((int32_t)raw - 0x8000) * cfg.accelMilliGPerLsb;
    if (mg > 3000) mg = 3000;
    if (mg < -3000) mg = -3000;
    outMilliG = (int16_t)mg;
    return true;
}

// Stateful collector feeding decoded F30 MOST frames directly into NbtTelemetryPacket v3 (68 bytes).
class F30MostTelemetryCollector {
public:
    F30MostTelemetryCollector() { reset(); }

    void setScale(const F30ScaleConfig& cfg) { cfg_ = cfg; }

    void reset() {
        initTelemetryPacket(pkt_);
    }

    // Feeds a single MOST Status frame (fblock, inst, fkt, payload, len).
    // Returns true if the frame updated any telemetry field.
    bool feedMost(uint8_t fblock, uint8_t inst, uint16_t fkt,
                  const uint8_t* p, size_t n) {
        if (fblock != (uint8_t)kF30VehicleFBlock || inst != (uint8_t)kF30VehicleInst || !p) {
            return false;
        }
        switch (fkt) {
            case kF30FktEngineRpm: {
                uint16_t rpm = 0;
                if (!decodeF30Rpm(p, n, rpm)) return false;
                pkt_.rpm = rpm;
                pkt_.flags |= kTelFlagRpmValid;
                return true;
            }
            case kF30FktSportDisplay: {
                int32_t nm10 = 0, kw10 = 0;
                if (!decodeF30SportDisplays(p, n, cfg_, nm10, kw10)) return false;
                pkt_.torqueNmTenths = nm10;
                pkt_.powerKwTenths = kw10;
                pkt_.flags |= (kTelFlagTorqueValid | kTelFlagPowerValid);
                return true;
            }
            case kF30FktEngineTemps: {
                int16_t cool = (int16_t)kTelemetryTempNone;
                int16_t oil  = (int16_t)kTelemetryTempNone;
                if (!decodeF30EngineTemps(p, n, cool, oil)) return false;
                if (cool != (int16_t)kTelemetryTempNone) {
                    pkt_.coolantTempTenthsC = cool;
                    pkt_.flags |= kTelFlagCoolantValid;
                }
                if (oil != (int16_t)kTelemetryTempNone) {
                    pkt_.oilTempTenthsC = oil;
                    pkt_.flags |= kTelFlagOilValid;
                }
                updateOilThermalFlags(pkt_);
                return true;
            }
            case kF30FktGear: {
                if (n < 1 || p[0] == 0 || p[0] == 15 || p[0] > 12) return false;
                pkt_.gearCode = p[0];
                pkt_.flags |= kTelFlagGearValid;
                return true;
            }
            case kF30FktFesMode: {
                // Verified from BMW 320i F30 captura-f30-20261231-184408.log:
                //   0x07 = ECO PRO, 0x03 = COMFORT, 0x04 = SPORT, 0x02/0x05/0x06 = SPORT+
                if (n < 1) return false;
                uint8_t mapped = (uint8_t)kDriveModeUnknown;
                switch (p[0]) {
                    case 0x07: mapped = (uint8_t)kDriveModeEcoPro; break;
                    case 0x03: mapped = (uint8_t)kDriveModeComfort; break;
                    case 0x04: mapped = (uint8_t)kDriveModeSport; break;
                    case 0x02:
                    case 0x05:
                    case 0x06: mapped = (uint8_t)kDriveModeSportPlus; break;
                    default: return false;
                }
                pkt_.driveMode = mapped;
                return true;
            }
            case kF30FktAccelX: {
                int16_t mg = 0;
                if (!decodeF30AccelAxis(p, n, cfg_, mg)) return false;
                pkt_.gLonMilli = mg;
                pkt_.flags |= kTelFlagGForceValid;
                return true;
            }
            case kF30FktAccelY: {
                int16_t mg = 0;
                if (!decodeF30AccelAxis(p, n, cfg_, mg)) return false;
                pkt_.gLatMilli = mg;
                pkt_.flags |= kTelFlagGForceValid;
                return true;
            }
            default:
                return false;
        }
    }

    const NbtTelemetryPacket& packet() const { return pkt_; }
    NbtTelemetryPacket& mutablePacket() { return pkt_; }

private:
    F30ScaleConfig cfg_;
    NbtTelemetryPacket pkt_;
};

} // namespace car
} // namespace nbt

#endif
