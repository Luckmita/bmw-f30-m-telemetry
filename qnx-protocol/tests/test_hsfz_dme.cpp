// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host unit tests for hsfz_dme_poller.hpp using real BMW 320i F30 N20B20 captured hex responses
#include <assert.h>
#include <stdio.h>
#include "car/hsfz_dme_poller.hpp"

int main() {
    using namespace nbt::car;

    // 1. Frame encode/decode round-trip
    uint8_t uds[2] = { 0x01u, 0x0Bu };
    uint8_t frame[16];
    const size_t n = encodeHsfzDiagFrame(kHsfzSrcTester, kHsfzDstDme, uds, sizeof(uds), frame, sizeof(frame));
    assert(n == 10u);
    uint32_t plen = 0;
    uint16_t ctrl = 0;
    decodeHsfzHeader(frame, plen, ctrl);
    assert(plen == 4u);
    assert(ctrl == kHsfzCtrlDiag);
    assert(frame[6] == 0xF4u && frame[7] == 0x12u && frame[8] == 0x01u && frame[9] == 0x0Bu);

    // 2. Real frames captured from BMW 320i F30 N20B20 ActiveFlex (2027-01-01):
    //   MAP:   41 0b 59      -> 89 kPa
    //   Baro:  41 33 5d      -> 93 kPa (boost = -40 mbar vacuum at idle!)
    //   Rail:  41 23 06 01   -> 1537 * 10 kPa = 154 bar
    //   Batt:  41 42 37 8c   -> 14220 mV (14.2 V)
    //   Fuel:  41 2f 44      -> 68 / 255 * 60 = 16 L
    //   Eth:   41 52 55      -> 85 / 255 * 100 = 33 %
    HsfzObdReading r;
    const uint8_t mMap[]  = { 0x41, 0x0B, 0x59 };
    const uint8_t mBaro[] = { 0x41, 0x33, 0x5D };
    const uint8_t mRail[] = { 0x41, 0x23, 0x06, 0x01 };
    const uint8_t mBatt[] = { 0x41, 0x42, 0x37, 0x8C };
    const uint8_t mFuel[] = { 0x41, 0x2F, 0x44 };
    const uint8_t mOut[]  = { 0x41, 0x46, 0x40 }; // 64 - 40 = 24 C -> 240
    const uint8_t mEth[]  = { 0x41, 0x52, 0x55 };

    assert(parseDmeMode01Response(mMap, sizeof(mMap), r) && r.hasMap && r.mapKpa == 89);
    assert(parseDmeMode01Response(mBaro, sizeof(mBaro), r) && r.hasBaro && r.baroKpa == 93);
    assert(parseDmeMode01Response(mRail, sizeof(mRail), r) && r.hasRail && r.railBar == 154);
    assert(parseDmeMode01Response(mBatt, sizeof(mBatt), r) && r.hasBatt && r.battMv == 14220);
    assert(parseDmeMode01Response(mFuel, sizeof(mFuel), r) && r.hasFuel && r.fuelLiters == 16);
    assert(parseDmeMode01Response(mOut, sizeof(mOut), r) && r.hasOutside && r.outsideTenthsC == 240);
    assert(parseDmeMode01Response(mEth, sizeof(mEth), r) && r.hasEthanol && r.ethanolPct == 33);

    // 3. Extended Mode 0x01 PIDs: MAF (0x10), Wideband Lambda (0x34), Timing Advance (0x0E), MIL/DTC (0x01)
    const uint8_t mMaf[]    = { 0x41, 0x10, 0x09, 0xC4 }; // 2500 -> 25.00 g/s -> 250 tenths
    const uint8_t mLambda[] = { 0x41, 0x34, 0x80, 0x00 }; // 32768 -> 1.000 lambda
    const uint8_t mTime[]   = { 0x41, 0x0E, 0x98 };       // 152 - 128 = +24 half-deg = +12.0 deg
    const uint8_t mDtc0[]   = { 0x41, 0x01, 0x00 };       // MIL off, 0 DTCs
    const uint8_t mDtc2[]   = { 0x41, 0x01, 0x82 };       // MIL on, 2 DTCs
    assert(parseDmeMode01Response(mMaf, sizeof(mMaf), r) && r.hasMaf && r.mafTenthsGs == 250);
    assert(parseDmeMode01Response(mLambda, sizeof(mLambda), r) && r.hasLambda && r.lambdaMilli == 1000);
    assert(parseDmeMode01Response(mTime, sizeof(mTime), r) && r.hasTiming && r.timingHalfDeg == 24);
    assert(parseDmeMode01Response(mDtc0, sizeof(mDtc0), r) && r.hasDtc && !r.milOn && r.dtcCount == 0);
    assert(parseDmeMode01Response(mDtc2, sizeof(mDtc2), r) && r.hasDtc && r.milOn && r.dtcCount == 2);

    // Negative response ignored
    const uint8_t nrc[] = { 0x7F, 0x01, 0x31 };
    assert(!parseDmeMode01Response(nrc, sizeof(nrc), r));

    printf("test_hsfz_dme: ALL PASSED\n");
    return 0;
}
