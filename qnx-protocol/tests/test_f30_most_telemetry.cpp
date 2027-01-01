// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host unit tests for f30_most_telemetry.hpp using real captured frames from BMW 320i F30 (N20B20).
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "car/f30_most_telemetry.hpp"

int main() {
    using namespace nbt::car;

    F30MostTelemetryCollector col;

    // 1. Real idle RPM frame from captura-3-aceleradas: 05/00 fkt=CD0 -> 0b 10 (2832 / 4 = 708 RPM)
    const uint8_t rpmIdle[2] = { 0x0B, 0x10 };
    assert(col.feedMost(0x05, 0x00, kF30FktEngineRpm, rpmIdle, 2));
    assert(col.packet().rpm == 708);
    assert((col.packet().flags & kTelFlagRpmValid) != 0);

    // 2. Real rev peak RPM frame: 05/00 fkt=CD0 -> 22 8a (8842 / 4 = 2211 RPM)
    const uint8_t rpmRev[2] = { 0x22, 0x8A };
    assert(col.feedMost(0x05, 0x00, kF30FktEngineRpm, rpmRev, 2));
    assert(col.packet().rpm == 2211);

    // 3. Real Sport Displays peak frame during rev 3: 05/00 fkt=C7B -> 0e 10 (14*8=112 Nm, 16*2=32 kW -> 44 cv)
    const uint8_t sportRev[2] = { 0x0E, 0x10 };
    assert(col.feedMost(0x05, 0x00, kF30FktSportDisplay, sportRev, 2));
    assert(col.packet().torqueNmTenths == 1120);
    assert(col.packet().powerKwTenths == 320);
    assert(kwTenthsToCv(col.packet().powerKwTenths) == 44);
    assert((col.packet().flags & (kTelFlagTorqueValid | kTelFlagPowerValid)) == (kTelFlagTorqueValid | kTelFlagPowerValid));

    // 3b. Stage 1 WOT assertion (180 km/h): { 0x2E, 0x5C } -> 46*8=368 Nm, 92*2=184 kW -> 250 cv
    const uint8_t sportWot[2] = { 0x2E, 0x5C };
    assert(col.feedMost(0x05, 0x00, kF30FktSportDisplay, sportWot, 2));
    assert(col.packet().torqueNmTenths == 3680);
    assert(col.packet().powerKwTenths == 1840);
    assert(kwTenthsToCv(col.packet().powerKwTenths) == 250);

    // 4. Real engine temps frame: 05/00 fkt=CB8 -> 8d 87 (93 C coolant, 87 C oil)
    const uint8_t temps[2] = { 0x8D, 0x87 };
    assert(col.feedMost(0x05, 0x00, kF30FktEngineTemps, temps, 2));
    assert(col.packet().coolantTempTenthsC == 930);
    assert(col.packet().oilTempTenthsC == 870);
    assert((col.packet().flags & (kTelFlagOilCold | kTelFlagOilHot)) == 0);

    // 5. Real ZF8 gear sequence: 01=N, 02=R, 05=D2/S2
    const uint8_t gearR[1] = { 0x02 };
    assert(col.feedMost(0x05, 0x00, kF30FktGear, gearR, 1));
    assert(strcmp(gearLabel(col.packet().gearCode, kDriveModeComfort), "R") == 0);

    // 6. Real native 3-axis accelerometer frames (0x8000 = 0 mG)
    const uint8_t accZero[2] = { 0x80, 0x00 };
    const uint8_t accPos[2]  = { 0x80, 0x0E }; // +14 mG
    assert(col.feedMost(0x05, 0x00, kF30FktAccelX, accZero, 2));
    assert(col.feedMost(0x05, 0x00, kF30FktAccelY, accPos, 2));
    assert(col.packet().gLonMilli == 0);
    assert(col.packet().gLatMilli == 14);
    assert((col.packet().flags & kTelFlagGForceValid) != 0);

    // 7. Wire serialization (68 bytes, ARMv7 memcpy-safe)
    uint8_t wire[kTelemetryPacketBytes];
    encodeTelemetryPacket(col.packet(), wire);
    NbtTelemetryPacket out;
    assert(decodeTelemetryPacket(wire, sizeof(wire), out));
    assert(out.rpm == 2211);
    assert(out.oilTempTenthsC == 870);

    printf("test_f30_most_telemetry: ALL PASSED\n");
    return 0;
}
