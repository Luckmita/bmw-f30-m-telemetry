// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#ifndef NBT_TELEMETRY_OSD_HPP
#define NBT_TELEMETRY_OSD_HPP

// Native QNX Screen overlay for BMW F30 (N20) M Telemetry on LayerManager surface 1285 (default).
// Mirrors the proven VolumeOsd (1281) / UsbOfferOsd (1284) pattern with joinable pthread and bounded stop().
// NEVER touches surface 1280 (CarPlay), 1281 (Volume), 1282 (Android Auto), 1283 (Favourites), or 1284 (USB Offer).

#include "car/telemetry_server.hpp"
#include "telemetry_canvas.hpp"

#include <pthread.h>
#include <stdint.h>

namespace nbt {

class TelemetryOsd {
public:
    static const int kDefaultSurfaceId = 1285;

    // Reads NBT_TEL_SURFACE (default 1285). Clamps/rejects < 1285 or > 65535 so it never collides with
    // existing surfaces (256, 1280..1284).
    static int surfaceId();

    TelemetryOsd();
    ~TelemetryOsd();

    // Spawns the joinable 10 Hz rendering thread. parentWindow may be NULL (native iDrive mode without AA).
    bool start(nbt::car::TelemetryServer* server, void* parentWindow, int defaultW, int defaultH);
    void stop();

    // Thread-safe atomic state packing: (visible ? 1 : 0) | (aaActive ? 2 : 0) | (mode << 8).
    void setDisplayState(bool visible, bool aaActive, uint8_t mode);

    bool surfaceReady() const { return surfaceReady_; }
    bool ready() const { return ready_; }

private:
    static void* threadThunk(void* self);
    void loop();

    nbt::car::TelemetryServer* server_;
    void* parent_;
    int defaultW_;
    int defaultH_;
    volatile bool running_;
    volatile bool ready_;
    volatile bool surfaceReady_;
    volatile int statePacked_;
    pthread_t thread_;
    bool threadAlive_;
};

} // namespace nbt

#endif // NBT_TELEMETRY_OSD_HPP
