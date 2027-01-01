// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#include "telemetry_osd.hpp"
#include "screen_video.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

namespace nbt {

namespace {

uint32_t osdNowMs() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)t.tv_sec * 1000u + (uint32_t)(t.tv_nsec / 1000000u);
}

void nap(const volatile bool& running, int ms) {
    for (int done = 0; done < ms; done += 20) {
        if (!running) return;
        usleep(20 * 1000);
    }
}

int postFrame(screen_window_t win, void* const* bufs, void* const* ptrs, int& frame,
              int pw, int ph, const nbt::car::NbtTelemetryPacket* pkt,
              const TelemetryPeakTracker* peaks, uint8_t mode, bool aaActive,
              uint8_t page, uint8_t phasePreview, bool readyOff,
              const nbt::car::TelemetryExtras* extras = NULL,
              const char* toastText = NULL, uint8_t toastSev = 0) {
    TelemetryCanvas cv;
    cv.px = (uint32_t*)ptrs[frame % 2];
    cv.w = pw;
    cv.h = ph;
    cv.stride = pw;
    if (pkt && peaks) telemetryPaint(cv, *pkt, *peaks, mode, aaActive, page, phasePreview, readyOff,
                                     extras, toastText, toastSev);
    else telemetryClear(cv);
    int rect[4] = { 0, 0, pw, ph };
    const int rc = screen_post_window(win, (screen_buffer_t)bufs[frame % 2], 1, rect, 0);
    ++frame;
    return rc;
}

long long lmSetupSurface(int id, int w, int h) {
    const char* const L = "/opt/sys/bin/LayerManagerControl";
    char cmd[640];
    snprintf(cmd, sizeof(cmd),
             "%s set surface %d source region 0 0 %d %d 2>/dev/null; "
             "%s set surface %d destination region 0 0 %d %d 2>/dev/null; "
             "%s set surface %d visibility 1 2>/dev/null; "
             "%s get surface %d 2>&1",
             L, id, w, h, L, id, w, h, L, id, L, id);
    FILE* p = popen(cmd, "r");
    if (!p) return -1;
    char line[256];
    long long native = -1;
    while (fgets(line, sizeof(line), p)) {
        const char* k = strstr(line, "native surface:");
        if (k) native = strtoll(k + 15, NULL, 10);
    }
    pclose(p);
    return native;
}

} // namespace

const int TelemetryOsd::kDefaultSurfaceId;

int TelemetryOsd::surfaceId() {
    static int s_id = 0;
    if (s_id == 0) {
        const char* e = getenv("NBT_TEL_SURFACE");
        int v = (e && *e) ? atoi(e) : kDefaultSurfaceId;
        if (v < kDefaultSurfaceId || v > 65535) {
            printf("[TelOsd] NBT_TEL_SURFACE=%d rejected (must be %d..65535): using %d\n",
                   v, kDefaultSurfaceId, kDefaultSurfaceId);
            v = kDefaultSurfaceId;
        }
        s_id = v;
    }
    return s_id;
}

TelemetryOsd::TelemetryOsd()
    : server_(NULL),
      parent_(NULL),
      defaultW_(1280),
      defaultH_(480),
      running_(false),
      ready_(false),
      surfaceReady_(false),
      statePacked_(0),
      threadAlive_(false) {
    memset(&thread_, 0, sizeof(thread_));
}

TelemetryOsd::~TelemetryOsd() { stop(); }

void* TelemetryOsd::threadThunk(void* self) {
    static_cast<TelemetryOsd*>(self)->loop();
    return 0;
}

bool TelemetryOsd::start(nbt::car::TelemetryServer* server, void* parentWindow, int defaultW, int defaultH) {
    if (threadAlive_) stop();
    server_ = server;
    parent_ = parentWindow;
    defaultW_ = defaultW > 0 ? defaultW : 1280;
    defaultH_ = defaultH > 0 ? defaultH : 480;
    surfaceReady_ = false;
    ready_ = false;
    running_ = true;
    if (pthread_create(&thread_, NULL, &TelemetryOsd::threadThunk, this) != 0) {
        running_ = false;
        printf("[TelOsd] could not start drawing thread\n");
        return false;
    }
    threadAlive_ = true;
    for (int i = 0; i < 50 && !ready_ && running_; ++i) usleep(10 * 1000);
    printf("[TelOsd] %s (LayerManager surface %d)\n",
           ready_ ? "window up (panel-sized, transparent)" : "no window: telemetry OSD disabled",
           surfaceId());
    return ready_;
}

void TelemetryOsd::stop() {
    running_ = false;
    if (!threadAlive_) return;
    if (!pthread_equal(pthread_self(), thread_)) {
        pthread_join(thread_, NULL);
        threadAlive_ = false;
    }
    ready_ = false;
    surfaceReady_ = false;
}

void TelemetryOsd::setDisplayState(bool visible, bool aaActive, uint8_t mode) {
    const int packed = (visible ? 1 : 0) | (aaActive ? 2 : 0) | ((int)mode << 8);
    statePacked_ = packed;
}

void TelemetryOsd::loop() {
    int pw = defaultW_;
    int ph = defaultH_;
    if (parent_) {
        int sz[2] = { 0, 0 };
        if (screen_get_window_property_iv((screen_window_t)parent_, SCREEN_PROPERTY_SOURCE_SIZE, sz) == 0 &&
            sz[0] > 0 && sz[1] > 0) {
            pw = sz[0];
            ph = sz[1];
        }
    }
    const int sid = surfaceId();
    printf("[TelOsd] panel %dx%d on LayerManager surface %d\n", pw, ph, sid);

    screen_context_t ctx = 0;
    screen_window_t win = 0;
    if (screen_create_context(&ctx, SCREEN_APPLICATION_CONTEXT) != 0) {
        printf("[TelOsd] screen_create_context failed errno=%d\n", errno);
        running_ = false;
        return;
    }
    if (screen_create_window_type(&win, ctx, SCREEN_APPLICATION_WINDOW) != 0) {
        printf("[TelOsd] screen_create_window_type failed errno=%d\n", errno);
        screen_destroy_context(ctx);
        running_ = false;
        return;
    }

    char idstr[12];
    snprintf(idstr, sizeof(idstr), "%d", sid);
    screen_set_window_property_cv(win, SCREEN_PROPERTY_ID_STRING, (int)strlen(idstr), idstr);
    int usage = SCREEN_USAGE_NATIVE | SCREEN_USAGE_WRITE;
    screen_set_window_property_iv(win, SCREEN_PROPERTY_USAGE, &usage);
    int format = SCREEN_FORMAT_RGBA8888;
    screen_set_window_property_iv(win, SCREEN_PROPERTY_FORMAT, &format);
    int size[2] = { pw, ph };
    screen_set_window_property_iv(win, SCREEN_PROPERTY_SOURCE_SIZE, size);
    int pos[2] = { 0, 0 };
    screen_set_window_property_iv(win, SCREEN_PROPERTY_POSITION, pos);

    void* bufs[2] = { 0, 0 };
    void* ptrs[2] = { 0, 0 };
    if (screen_create_window_buffers(win, 2) == 0) {
        screen_get_window_property_pv(win, SCREEN_PROPERTY_RENDER_BUFFERS, bufs);
        for (int i = 0; i < 2 && bufs[0] && bufs[1]; ++i) {
            screen_get_buffer_property_pv((screen_buffer_t)bufs[i], SCREEN_PROPERTY_POINTER, &ptrs[i]);
        }
    }
    if (!ptrs[0] || !ptrs[1]) {
        printf("[TelOsd] no window buffers (errno=%d)\n", errno);
        screen_destroy_window(win);
        screen_destroy_context(ctx);
        running_ = false;
        return;
    }
    ready_ = true;

    int frame = 0;
    const int rc = postFrame(win, bufs, ptrs, frame, pw, ph, NULL, NULL, 0, false, 0, 0, false);
    if (rc) printf("[TelOsd] first post of window \"%s\" failed (errno=%d)\n", idstr, errno);

    for (int tries = 0; running_ && !surfaceReady_ && tries < 10; ++tries) {
        nap(running_, 300);
        if (!running_) break;
        const long long native = lmSetupSurface(sid, pw, ph);
        if (native > 0 && native != 4294967295LL) {
            surfaceReady_ = true;
            printf("[TelOsd] LayerManager surface %d ready (native surface %lld, %dx%d)\n",
                   sid, native, pw, ph);
        }
    }
    if (running_ && !surfaceReady_) {
        printf("[TelOsd] LayerManager made no surface %d within 3 s: telemetry OSD cannot be shown this run\n", sid);
    }

    TelemetryPeakTracker peaks;
    bool drawn = false;
    while (running_) {
        const int st = statePacked_;
        const bool vis = (st & 1) != 0;
        const bool aaActive = (st & 2) != 0;
        const uint8_t mode = (uint8_t)((st >> 8) & 0xFF);
        uint8_t page = 0;
        uint8_t phasePreview = 0;
        bool readyOff = false;
        if (server_) server_->getOsdUiState(page, phasePreview, readyOff);
        char toastBuf[64];
        toastBuf[0] = 0;
        uint8_t toastSev = 0;
        const bool suppressAutoCd = (mode == (uint8_t)nbt::car::kTelemetryFullCockpit && page == 0u);
        const bool hasToast = (server_ != NULL) &&
                              server_->getActiveToast(toastBuf, sizeof(toastBuf), toastSev, suppressAutoCd);
        const bool wantPixels = vis && (hasToast ||
                                        (mode != (uint8_t)nbt::car::kTelemetryOff &&
                                         mode != (uint8_t)nbt::car::kTelemetryCoolwalkCard));
        if (!wantPixels) {
            if (drawn) {
                postFrame(win, bufs, ptrs, frame, pw, ph, NULL, NULL, 0, false, 0, 0, false);
                drawn = false;
            }
            nap(running_, 100);
            continue;
        }
        if (server_) {
            const nbt::car::NbtTelemetryPacket pkt = server_->snapshot();
            const nbt::car::TelemetryExtras extras = server_->extrasSnapshot();
            peaks.update(pkt, osdNowMs());
            postFrame(win, bufs, ptrs, frame, pw, ph, &pkt, &peaks, mode, aaActive,
                      page, phasePreview, readyOff, &extras,
                      hasToast ? toastBuf : NULL, toastSev);
            drawn = true;
        }
        nap(running_, 50); // 20 Hz for smooth boost & lift-off glide animations
    }

    if (drawn) postFrame(win, bufs, ptrs, frame, pw, ph, NULL, NULL, 0, false, 0, 0, false);
    surfaceReady_ = false;
    screen_destroy_window(win);
    screen_destroy_context(ctx);
    ready_ = false;
}

} // namespace nbt
