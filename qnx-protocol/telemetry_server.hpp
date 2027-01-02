// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#ifndef CAR_TELEMETRY_SERVER_HPP
#define CAR_TELEMETRY_SERVER_HPP

// BMW F30 M Telemetry UDP backend (port 52780/udp, inside factory-open uap0 range 49512:65535).
// - Observe-only MOST consumer on g_most (FBlock 0x05 inst 0x00):
//     0xCD0 (RPM), 0xC7B (Torque/Power Sport Displays), 0xCB8 (Coolant/Oil),
//     0x228 (ZF8 Gear), 0x621 (CarSpeed2), 0x622/0x623 (3-axis G-Meter), 0xC73 (FES).
// - Zero heap allocation in DSI callback thread; non-blocking UDP worker at 10 Hz.
// - Learns phone DHCP IP dynamically from incoming NbtTelemetryCmd (PING / SET_*).
// - Safe circular RAM log (/dev/shmem/nbt-tel-live.csv) flushed to /mnt/share/aa-logs/ on Park
//   only if /mnt/share is writable (never touches /fs/sda0).
// - Plain C++98 for QNX 6.5.0 ARMv7 (GCC 4.4.2).

#include "car/f30_most_telemetry.hpp"
#include "car/hsfz_dme_poller.hpp"
#include "car/telemetry_protocol.hpp"
#include "most/client.hpp"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

namespace nbt {
namespace car {

class TelemetryServer {
public:
    enum {
        kSendIntervalMs   = 100,   // 10 Hz telemetry stream to connected phone
        kPeerTimeoutMs    = 15000, // stop streaming if no PING/CMD for 15 s
        kRamLogMaxRows    = 600    // 10 min @ 1 Hz in /dev/shmem
    };

    TelemetryServer()
        : sock_(-1),
          running_(false),
          peerValid_(false),
          peerLastSeenMs_(0),
          seq_(0),
          hardPullHeatScore_(0),
          cooldownRemainingSec_(0),
          lastSecMs_(0),
          wasPark_(false),
          ramRows_(0),
          hasRemoteMode_(false),
          remoteDisplayMode_((uint8_t)kTelemetryOff),
          remoteCockpitFocus_(false),
          cooldownCompletedInPark_(false),
          activePage_(0),
          phasePreview_(0),
          toastUntilMs_(0),
          toastSeverity_(0),
          lastHealthToastMs_(0),
          engineWasRunning_(false),
          coolDecayTicks_(0),
          oilWasCold_(false),
          lastColdRevToastMs_(0) {
        pthread_mutex_init(&lock_, NULL);
        memset(&peerAddr_, 0, sizeof(peerAddr_));
        toastText_[0] = 0;
    }

    ~TelemetryServer() {
        stop();
        pthread_mutex_destroy(&lock_);
    }

    // Registers observe-only MOST routes on g_most (must be called before g_most.start()).
    bool attach(nbt::most::Client& most) {
        static const uint16_t kFkts[] = {
            (uint16_t)kF30FktEngineRpm,
            (uint16_t)kF30FktSportDisplay,
            (uint16_t)kF30FktEngineTemps,
            (uint16_t)kF30FktGear,
            0x621u, // CarSpeed2 (1/64 km/h)
            (uint16_t)kF30FktAccelX,
            (uint16_t)kF30FktAccelY,
            (uint16_t)kF30FktFesMode
        };
        bool ok = true;
        for (size_t i = 0; i < sizeof(kFkts) / sizeof(kFkts[0]); ++i) {
            if (!most.addRoute((uint8_t)kF30VehicleFBlock, (int)kF30VehicleInst,
                               (int)kFkts[i], (int)nbt::most::kOpStatus,
                               &TelemetryServer::onMostTramp, this)) {
                ok = false;
            }
        }
        // E0/00 fkt 0x518 (len=6, big-endian uint16 km in bytes 0..1): real fuel Range (km)
        if (!most.addRoute(0xE0u, 0x00, 0x518, (int)nbt::most::kOpStatus,
                           &TelemetryServer::onMostTramp, this)) {
            ok = false;
        }
        return ok;
    }

    // Starts non-blocking UDP server on port 52780 (or NBT_TELEMETRY_PORT).
    bool start() {
        if (running_) return true;
        // Optional runtime overrides for C7B Sport Displays scaling (tenths of Nm / kW per LSB)
        {
            F30ScaleConfig cfg;
            bool changed = false;
            const char* envNm = getenv("NBT_TEL_SCALE_NM10");
            if (envNm && *envNm) {
                int v = atoi(envNm);
                if (v >= 1 && v <= 200) { cfg.torqueNmTenthsPerLsb = v; changed = true; }
            }
            const char* envKw = getenv("NBT_TEL_SCALE_KW10");
            if (envKw && *envKw) {
                int v = atoi(envKw);
                if (v >= 1 && v <= 200) { cfg.powerKwTenthsPerLsb = v; changed = true; }
            }
            if (changed) {
                pthread_mutex_lock(&lock_);
                collector_.setScale(cfg);
                pthread_mutex_unlock(&lock_);
                printf("[Telemetry] C7B scale override: torque=%d Nm10/LSB, power=%d kW10/LSB\n",
                       (int)cfg.torqueNmTenthsPerLsb, (int)cfg.powerKwTenthsPerLsb);
            }
        }
        int port = kTelemetryUdpPort;
        const char* envPort = getenv("NBT_TELEMETRY_PORT");
        if (envPort && *envPort) {
            int p = atoi(envPort);
            if (p >= 1024 && p <= 65535) port = p;
        }
        int fd = socket(AF_INET, SOCK_DGRAM, 0);
        if (fd < 0) {
            printf("[Telemetry] socket() failed (errno %d)\n", errno);
            return false;
        }
        int yes = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
        int fl = fcntl(fd, F_GETFL, 0);
        if (fl >= 0) fcntl(fd, F_SETFL, fl | O_NONBLOCK);

        struct sockaddr_in addr;
        memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons((uint16_t)port);
        if (bind(fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
            printf("[Telemetry] bind(:%d/udp) failed (errno %d)\n", port, errno);
            close(fd);
            return false;
        }
        sock_ = fd;
        running_ = true;
        lastSecMs_ = nowMs();
        if (pthread_create(&thread_, NULL, &TelemetryServer::threadMain, this) != 0) {
            printf("[Telemetry] pthread_create failed (errno %d)\n", errno);
            running_ = false;
            close(sock_);
            sock_ = -1;
            return false;
        }
        pthread_detach(thread_);
        printf("[Telemetry] BMW F30 M Telemetry UDP server listening on :%d/udp (v%d, %d B)\n",
               port, (int)kTelemetryVersion, (int)kTelemetryPacketBytes);
        hsfzPoller_.start(&TelemetryServer::onHsfzObdTramp, this);
        return true;
    }

    void stop() {
        if (!running_) return;
        running_ = false;
        hsfzPoller_.stop();
        if (sock_ >= 0) {
            close(sock_);
            sock_ = -1;
        }
        flushRamLogToShare();
    }

    // Called from HsfzDmePoller thread (read-only ISO 15031 Mode 0x01 via FEM/ZGW 169.254.16.87:6801 -> DME 0x12).
    void setDmeObdReading(const HsfzObdReading& r) {
        pthread_mutex_lock(&lock_);
        NbtTelemetryPacket& p = collector_.mutablePacket();
        if (r.hasMap) {
            const int baro = r.hasBaro ? (int)r.baroKpa : 98;
            p.boostMbar = (int16_t)(((int)r.mapKpa - baro) * 10);
            p.flags |= kTelFlagBoostValid;
        }
        if (r.hasRail) {
            p.railPressureBar = r.railBar;
            p.flags |= kTelFlagRailPressValid;
        }
        if (r.hasBatt) {
            p.batteryMv = r.battMv;
            p.flags |= kTelFlagVoltageValid;
        }
        if (r.hasFuel) {
            p.fuelLiters = r.fuelLiters;
            p.flags |= kTelFlagFuelValid;
        }
        if (r.hasOutside) {
            p.outsideTempTenthsC = r.outsideTenthsC;
            p.flags |= kTelFlagOutsideValid;
        }
        if (r.hasEthanol) {
            extras_.ethanolPct = r.ethanolPct;
            extras_.hasEthanol = true;
            p.fuelType = (r.ethanolPct >= 65)
                ? (uint8_t)kFuelEthanol
                : ((r.ethanolPct <= 35) ? (uint8_t)kFuelGasoline : (uint8_t)kFuelFlexAuto);
        }
        if (r.hasMaf) {
            extras_.mafTenthsGs = r.mafTenthsGs;
            extras_.hasMaf = true;
        }
        if (r.hasLambda) {
            extras_.lambdaMilli = r.lambdaMilli;
            extras_.hasLambda = true;
        }
        if (r.hasTiming) {
            extras_.timingHalfDeg = r.timingHalfDeg;
            extras_.hasTiming = true;
        }
        if (r.hasDtc) {
            extras_.dtcCount = r.dtcCount;
            extras_.milOn = r.milOn;
            extras_.hasDtc = true;
        }
        // Confirmed on this BMW 320i F30: no RDC (0x20); uses DSC (0x29) indirect RPA monitor.
        p.flags |= kTelFlagRpaValid;
        pthread_mutex_unlock(&lock_);
    }

    // Thread-safe snapshot of local-only DME extras (Ethanol %, MAF, Lambda, Timing, MIL/DTC).
    TelemetryExtras extrasSnapshot() {
        pthread_mutex_lock(&lock_);
        TelemetryExtras copy = extras_;
        pthread_mutex_unlock(&lock_);
        return copy;
    }

    // Floating toast notification (severity: 0=info/blue, 1=ok/green, 2=warn/amber, 3=alert/red).
    void setToast(const char* text, uint32_t durationMs, uint8_t severity = 0) {
        if (!text || !text[0]) return;
        const uint32_t now = nowMs();
        pthread_mutex_lock(&lock_);
        snprintf(toastText_, sizeof(toastText_), "%s", text);
        toastUntilMs_ = now + durationMs;
        toastSeverity_ = severity;
        pthread_mutex_unlock(&lock_);
    }

    void setModeToast(uint8_t mode) {
        switch (mode) {
            case kTelemetryOff:         setToast("M TELEMETRY: DESLIGADO", 2200u, 0); break;
            case kTelemetrySplitScreen: setToast("MODO: AA SPLIT",         2200u, 0); break;
            case kTelemetryHudPill:     setToast("MODO: HUD PILULA",       2200u, 0); break;
            case kTelemetryFullCockpit: setToast("MODO: FULL COCKPIT",     2200u, 0); break;
            case kTelemetryIdriveSplit: setToast("MODO: IDRIVE SPLIT",     2200u, 0); break;
            default: break;
        }
    }

    bool getActiveToast(char* outText, size_t cap, uint8_t& outSeverity,
                        bool suppressAutoCooldown = false) {
        if (!outText || cap == 0) return false;
        const uint32_t now = nowMs();
        pthread_mutex_lock(&lock_);
        const bool timedActive = (toastText_[0] != 0 && (int32_t)(toastUntilMs_ - now) > 0);
        bool active = false;
        if (timedActive) {
            snprintf(outText, cap, "%s", toastText_);
            outSeverity = toastSeverity_;
            active = true;
        } else if (!suppressAutoCooldown && cooldownRemainingSec_ > 0) {
            snprintf(outText, cap, "COOL-DOWN TURBINA: %ds  ~  AGUARDE EM P", cooldownRemainingSec_);
            outSeverity = 2;
            active = true;
        } else {
            outText[0] = 0;
            outSeverity = 0;
        }
        pthread_mutex_unlock(&lock_);
        return active;
    }

    bool hasActiveToast() {
        const uint32_t now = nowMs();
        pthread_mutex_lock(&lock_);
        const bool active = (toastText_[0] != 0 && (int32_t)(toastUntilMs_ - now) > 0) ||
                            (cooldownRemainingSec_ > 0);
        pthread_mutex_unlock(&lock_);
        return active;
    }

    // Called from main.cpp when outside temperature or engine temps arrive via EngineTempsObserver.
    void setOutsideTempTenths(int16_t tenthsC) {
        if (tenthsC == (int16_t)kTelemetryTempNone) return;
        pthread_mutex_lock(&lock_);
        NbtTelemetryPacket& p = collector_.mutablePacket();
        p.outsideTempTenthsC = tenthsC;
        p.flags |= kTelFlagOutsideValid;
        pthread_mutex_unlock(&lock_);
    }

    // Called from main.cpp when CDS driving.mode changes.
    // Verified on BMW 320i F30 live log (2027-01-01): 4 -> 3 = SPORT -> COMFORT.
    //   1/4 = SPORT, 3 = COMFORT, 2/5 = SPORT+, 6 = DSC OFF, 7 = ECO PRO.
    void setDriveMode(int cdsMode) {
        uint8_t mapped = (uint8_t)kDriveModeUnknown;
        switch (cdsMode) {
            case 1: mapped = (uint8_t)kDriveModeSport; break;
            case 2: mapped = (uint8_t)kDriveModeSportPlus; break;
            case 3: mapped = (uint8_t)kDriveModeComfort; break;
            case 4: mapped = (uint8_t)kDriveModeSport; break;
            case 5: mapped = (uint8_t)kDriveModeSportPlus; break;
            case 6: mapped = (uint8_t)kDriveModeTractionDscOff; break;
            case 7: mapped = (uint8_t)kDriveModeEcoPro; break;
            default: break;
        }
        if (mapped == (uint8_t)kDriveModeUnknown) return;
        bool changed = false;
        pthread_mutex_lock(&lock_);
        if (collector_.mutablePacket().driveMode != mapped) {
            collector_.mutablePacket().driveMode = mapped;
            changed = true;
        }
        pthread_mutex_unlock(&lock_);
        if (changed) {
            printf("[Telemetry] CDS driveMode raw=%d -> mapped=%u (%s)\n",
                   cdsMode, (unsigned)mapped, driveModeLabel(mapped));
        }
    }

    // Thread-safe page/phase UI controls for Full-Screen Cockpit (pages 0..2, phasePreview 0=auto,1=warmup,2=cooldown,3=ready_off).
    void setPage(uint8_t page) {
        if (page > 2) return;
        pthread_mutex_lock(&lock_);
        activePage_ = page;
        phasePreview_ = 0;
        pthread_mutex_unlock(&lock_);
    }

    void cyclePage(int delta) {
        pthread_mutex_lock(&lock_);
        int p = (int)activePage_ + (delta >= 0 ? 1 : -1);
        if (p < 0) p = 2;
        if (p > 2) p = 0;
        activePage_ = (uint8_t)p;
        phasePreview_ = 0;
        pthread_mutex_unlock(&lock_);
        printf("[TelOsd] Cockpit page -> %d\n", p + 1);
    }

    void getOsdUiState(uint8_t& outPage, uint8_t& outPhasePreview, bool& outReadyOff) {
        pthread_mutex_lock(&lock_);
        outPage = activePage_;
        outPhasePreview = phasePreview_;
        outReadyOff = cooldownCompletedInPark_;
        pthread_mutex_unlock(&lock_);
    }

    // Called from main.cpp when gear is loaded from /dev/shmem/nbt-aad-gear or CDS ctl message.
    void setGear(int g) {
        if (g < 1 || g > 12) return;
        pthread_mutex_lock(&lock_);
        NbtTelemetryPacket& p = collector_.mutablePacket();
        p.gearCode = (uint8_t)g;
        p.flags |= kTelFlagGearValid;
        pthread_mutex_unlock(&lock_);
    }

    // Called from main.cpp for physical hotkeys (OPTION 1.2s hold cycle, MENU auto-clear in iDrive).
    void setLocalOsdMode(uint8_t mode) {
        if (mode > (uint8_t)kTelemetryIdriveSplit) return;
        pthread_mutex_lock(&lock_);
        NbtTelemetryPacket& p = collector_.mutablePacket();
        p.displayMode = mode;
        p.cockpitFocused = (mode == (uint8_t)kTelemetryFullCockpit) ? 1 : 0;
        remoteDisplayMode_ = mode;
        remoteCockpitFocus_ = (mode == (uint8_t)kTelemetryFullCockpit);
        hasRemoteMode_ = true;
        pthread_mutex_unlock(&lock_);
    }

    // Called from main.cpp when headlights day/night state updates.
    void setNightMode(bool night) {
        pthread_mutex_lock(&lock_);
        NbtTelemetryPacket& p = collector_.mutablePacket();
        if (night) p.flags |= kTelFlagNightMode;
        else       p.flags &= ~(uint32_t)kTelFlagNightMode;
        pthread_mutex_unlock(&lock_);
    }

    // Thread-safe snapshot for native QNX Surface 1285 OSD renderer.
    NbtTelemetryPacket snapshot() {
        pthread_mutex_lock(&lock_);
        NbtTelemetryPacket copy = collector_.packet();
        pthread_mutex_unlock(&lock_);
        return copy;
    }

    // Thread-safe accessor for last display mode / cockpit focus command received over UDP.
    bool getRemoteOsdRequest(uint8_t& outMode, bool& outCockpitFocus) {
        pthread_mutex_lock(&lock_);
        const bool has = hasRemoteMode_;
        outMode = remoteDisplayMode_;
        outCockpitFocus = remoteCockpitFocus_;
        pthread_mutex_unlock(&lock_);
        return has;
    }

private:
    static uint32_t nowMs() {
        struct timespec t;
        clock_gettime(CLOCK_MONOTONIC, &t);
        return (uint32_t)t.tv_sec * 1000u + (uint32_t)(t.tv_nsec / 1000000u);
    }

    static void onHsfzObdTramp(const HsfzObdReading& r, void* self) {
        ((TelemetryServer*)self)->setDmeObdReading(r);
    }

    // DSI callback thread: MUST NEVER block or allocate heap.
    static void onMostTramp(const nbt::most::View& m, void* self) {
        ((TelemetryServer*)self)->onMost(m);
    }

    void onMost(const nbt::most::View& m) {
        pthread_mutex_lock(&lock_);
        if (m.fblock == 0xE0u && m.inst == 0x00u && m.fkt == 0x518u && m.len >= 2) {
            const uint16_t km = (uint16_t)(((uint16_t)m.data[0] << 8) | m.data[1]);
            if (km != 0xFFFFu && km <= 2000u) {
                NbtTelemetryPacket& p = collector_.mutablePacket();
                p.rangeKm = km;
                p.flags |= kTelFlagFuelValid;
            }
        } else if (m.fkt == 0x621u && m.len >= 2) {
            const uint16_t raw = (uint16_t)(((uint16_t)m.data[0] << 8) | m.data[1]);
            if (raw != 0xFFFFu) {
                // 1/64 km/h -> km/h * 10 = raw * 10 / 64
                const uint32_t kmh10 = ((uint32_t)raw * 10u + 32u) / 64u;
                NbtTelemetryPacket& p = collector_.mutablePacket();
                p.speedKmhTenths = (kmh10 > 65535u) ? (uint16_t)65535u : (uint16_t)kmh10;
                p.flags |= kTelFlagSpeedValid;
            }
        } else {
            collector_.feedMost(m.fblock, m.inst, m.fkt, m.data, m.len);
        }
        pthread_mutex_unlock(&lock_);
    }

    static void* threadMain(void* self) {
        ((TelemetryServer*)self)->run();
        return NULL;
    }

    void drainCommands(uint32_t now) {
        uint8_t buf[64];
        struct sockaddr_in from;
        socklen_t fromLen = sizeof(from);
        for (int i = 0; i < 8; ++i) {
            ssize_t n = recvfrom(sock_, buf, sizeof(buf), 0, (struct sockaddr*)&from, &fromLen);
            if (n <= 0) break;
            if ((size_t)n < sizeof(NbtTelemetryCmd)) continue;
            NbtTelemetryCmd cmd;
            memcpy(&cmd, buf, sizeof(cmd));
            if (!isValidTelemetryCmd(cmd)) continue;

            pthread_mutex_lock(&lock_);
            const bool newPeer = (!peerValid_ ||
                                  peerAddr_.sin_addr.s_addr != from.sin_addr.s_addr ||
                                  peerAddr_.sin_port != from.sin_port);
            peerAddr_ = from;
            peerValid_ = true;
            peerLastSeenMs_ = now;
            NbtTelemetryPacket& p = collector_.mutablePacket();
            if (cmd.cmdType == kTelCmdSetDisplayMode) {
                p.displayMode = cmd.displayMode;
                remoteDisplayMode_ = cmd.displayMode;
                hasRemoteMode_ = true;
                if (cmd.displayMode != (uint8_t)kTelemetryFullCockpit) {
                    remoteCockpitFocus_ = false;
                    p.cockpitFocused = 0;
                }
            } else if (cmd.cmdType == kTelCmdSetCockpitFocus) {
                p.cockpitFocused = cmd.cockpitFocused ? 1 : 0;
                remoteCockpitFocus_ = (cmd.cockpitFocused != 0);
                hasRemoteMode_ = true;
            } else if (cmd.cmdType == kTelCmdSetPage) {
                activePage_ = (cmd.displayMode <= 2) ? cmd.displayMode : 0;
                phasePreview_ = (cmd.cockpitFocused <= 3) ? cmd.cockpitFocused : 0;
            }
            pthread_mutex_unlock(&lock_);

            if (newPeer) {
                char ipStr[32];
                snprintf(ipStr, sizeof(ipStr), "%s", inet_ntoa(from.sin_addr));
                printf("[Telemetry] Android peer connected: %s:%u (cmd=%u)\n",
                       ipStr, (unsigned)ntohs(from.sin_port), (unsigned)cmd.cmdType);
            }
        }
    }

    // Updates N20 turbo cooldown estimate, warm-start banner, smart health alerts & 1 Hz RAM circular log.
    void stepOneSecond() {
        const uint32_t now = nowMs();
        char pendingToast[64];
        pendingToast[0] = 0;
        uint32_t pendingDurMs = 0;
        uint8_t pendingSev = 0;

        pthread_mutex_lock(&lock_);
        NbtTelemetryPacket& p = collector_.mutablePacket();
        const bool boostHot = ((p.flags & kTelFlagBoostValid) != 0 && p.boostMbar >= 450);
        const bool rpmHigh  = ((p.flags & kTelFlagRpmValid) != 0 && p.rpm >= 3000u);
        const bool oilValid = ((p.flags & kTelFlagOilValid) != 0 &&
                               p.oilTempTenthsC != (int16_t)kTelemetryTempNone);
        const bool oilWarm  = (oilValid && p.oilTempTenthsC >= 980);
        const bool coolValid = ((p.flags & kTelFlagCoolantValid) != 0 &&
                                p.coolantTempTenthsC != (int16_t)kTelemetryTempNone);
        const bool inPark  = ((p.flags & kTelFlagGearValid) != 0 && p.gearCode == 3u);
        const bool engineRunning = ((p.flags & kTelFlagRpmValid) != 0 && p.rpm >= 400u);

        // Warm-start / cold-start brief toast on engine transition 0 -> running
        if (!engineWasRunning_ && engineRunning && oilValid) {
            if (p.oilTempTenthsC >= 750) {
                snprintf(pendingToast, sizeof(pendingToast), "MOTOR AQUECIDO (%d*C)  ~  LIBERADO",
                         (int)(p.oilTempTenthsC / 10));
                pendingDurMs = 5000u;
                pendingSev = 1;
                oilWasCold_ = false;
            } else {
                snprintf(pendingToast, sizeof(pendingToast), "AQUECENDO N20: %d*C / 75*C  ~  MAX 3.500 RPM",
                         (int)(p.oilTempTenthsC / 10));
                pendingDurMs = 12000u;
                pendingSev = 0;
                oilWasCold_ = true;
            }
        } else if (engineRunning && oilValid) {
            if (p.oilTempTenthsC < 750) {
                oilWasCold_ = true;
                if ((p.flags & kTelFlagRpmValid) != 0 && p.rpm >= 3500u &&
                    (lastColdRevToastMs_ == 0u || (uint32_t)(now - lastColdRevToastMs_) >= 10000u)) {
                    snprintf(pendingToast, sizeof(pendingToast), "OLEO FRIO (%d*C)! REDUZA O GIRO",
                             (int)(p.oilTempTenthsC / 10));
                    pendingDurMs = 4000u;
                    pendingSev = 3;
                    lastColdRevToastMs_ = now;
                }
            } else if (oilWasCold_) {
                oilWasCold_ = false;
                snprintf(pendingToast, sizeof(pendingToast), "OLEO 75*C  ~  MOTOR LIBERADO!");
                pendingDurMs = 5000u;
                pendingSev = 1;
            }
        }
        engineWasRunning_ = engineRunning;

        if (boostHot || rpmHigh) {
            int add = boostHot ? 6 : 3;
            hardPullHeatScore_ += add;
            if (hardPullHeatScore_ > 180) hardPullHeatScore_ = 180;
            coolDecayTicks_ = 0;
        } else if (oilWarm && !inPark) {
            ++coolDecayTicks_;
            if (coolDecayTicks_ >= 3) {
                coolDecayTicks_ = 0;
                if (hardPullHeatScore_ < 90) hardPullHeatScore_ += 1;
            }
        } else if (hardPullHeatScore_ > 0 && !inPark) {
            ++coolDecayTicks_;
            if (coolDecayTicks_ >= 6) {
                coolDecayTicks_ = 0;
                hardPullHeatScore_ -= 1;
            }
        }

        if (inPark && engineRunning) {
            if (!wasPark_) {
                if (hardPullHeatScore_ >= 20) {
                    int sec = hardPullHeatScore_ / 2;
                    if (sec < 30) sec = 30;
                    if (sec > 90) sec = 90;
                    cooldownRemainingSec_ = sec;
                    cooldownCompletedInPark_ = false;
                    snprintf(pendingToast, sizeof(pendingToast), "COOL-DOWN TURBINA ATIVO");
                    pendingDurMs = 3500u;
                    pendingSev = 2;
                } else {
                    cooldownRemainingSec_ = 0;
                    cooldownCompletedInPark_ = false;
                }
            } else if (cooldownRemainingSec_ > 0) {
                --cooldownRemainingSec_;
                if (cooldownRemainingSec_ == 0) {
                    cooldownCompletedInPark_ = true;
                    snprintf(pendingToast, sizeof(pendingToast), "OK PARA DESLIGAR O MOTOR");
                    pendingDurMs = 8000u;
                    pendingSev = 1;
                }
            }
        } else {
            cooldownRemainingSec_ = 0;
            cooldownCompletedInPark_ = false;
        }
        p.turboCooldownSec = (uint8_t)(cooldownRemainingSec_ > 255 ? 255 : cooldownRemainingSec_);

        // Smart health alerts (rate-limited every 20 s, only when no higher-priority toast is active)
        const bool toastBusy = (toastText_[0] != 0 && (int32_t)(toastUntilMs_ - now) > 0);
        if (pendingToast[0] == 0 && (!toastBusy || toastSeverity_ < 2) &&
            (lastHealthToastMs_ == 0u || (uint32_t)(now - lastHealthToastMs_) >= 20000u)) {
            if (extras_.hasDtc && (extras_.dtcCount > 0u || extras_.milOn)) {
                snprintf(pendingToast, sizeof(pendingToast), "ALERTA DME: %u DTC(S) ATIVO(S)!",
                         (unsigned)extras_.dtcCount);
                pendingDurMs = 4500u;
                pendingSev = 3;
                lastHealthToastMs_ = now;
            }
            if (pendingToast[0] == 0 && extras_.hasCylMisfire) {
                int bestCyl = 0;
                uint16_t bestMf = 0u;
                for (int ci = 0; ci < 4; ++ci) {
                    if (extras_.cylMisfire[ci] > bestMf) {
                        bestMf = extras_.cylMisfire[ci];
                        bestCyl = ci;
                    }
                }
                if (bestMf > 0u) {
                    snprintf(pendingToast, sizeof(pendingToast), "MISFIRE CILINDRO %d (%ux)  ~  CONFERIR!",
                             bestCyl + 1, (unsigned)bestMf);
                    pendingDurMs = 5000u;
                    pendingSev = 3;
                    lastHealthToastMs_ = now;
                }
            }
            if (pendingToast[0] == 0 && extras_.hasCylKnock) {
                int worstCyl = 0;
                int worstKnock = 0;
                for (int ci = 0; ci < 4; ++ci) {
                    if ((int)extras_.cylKnockTenthsDeg[ci] < worstKnock) {
                        worstKnock = (int)extras_.cylKnockTenthsDeg[ci];
                        worstCyl = ci;
                    }
                }
                if (worstKnock <= -30) {
                    const int abs10 = -worstKnock;
                    snprintf(pendingToast, sizeof(pendingToast), "CORRECAO CIL %d (-%d.%d*)  ~  CONFERIR!",
                             worstCyl + 1, abs10 / 10, abs10 % 10);
                    pendingDurMs = 4500u;
                    pendingSev = (worstKnock <= -45) ? 3 : 2;
                    lastHealthToastMs_ = now;
                }
            }
            if (pendingToast[0] == 0 && extras_.hasLambda && (p.flags & kTelFlagBoostValid) != 0 &&
                p.boostMbar >= 500 && extras_.lambdaMilli > 1050u) {
                snprintf(pendingToast, sizeof(pendingToast), "MISTURA POBRE SOB BOOST (L %u.%02u)!",
                         (unsigned)(extras_.lambdaMilli / 1000u),
                         (unsigned)((extras_.lambdaMilli % 1000u) / 10u));
                pendingDurMs = 4500u;
                pendingSev = 3;
                lastHealthToastMs_ = now;
            } else if (oilValid && p.oilTempTenthsC >= 1220) {
                snprintf(pendingToast, sizeof(pendingToast), "OLEO QUENTE: %d*C - REDUZA CARGA",
                         (int)(p.oilTempTenthsC / 10));
                pendingDurMs = 4500u;
                pendingSev = 3;
                lastHealthToastMs_ = now;
            } else if (coolValid && p.coolantTempTenthsC >= 1140) {
                snprintf(pendingToast, sizeof(pendingToast), "AGUA QUENTE: %d*C - VERIFICAR",
                         (int)(p.coolantTempTenthsC / 10));
                pendingDurMs = 4500u;
                pendingSev = 3;
                lastHealthToastMs_ = now;
            } else if (engineRunning && (p.flags & kTelFlagVoltageValid) != 0 &&
                       p.batteryMv > 0u && p.batteryMv < 11800u) {
                snprintf(pendingToast, sizeof(pendingToast), "BATERIA/ALT BAIXO: %u.%uV",
                         (unsigned)(p.batteryMv / 1000u),
                         (unsigned)((p.batteryMv % 1000u) / 100u));
                pendingDurMs = 4500u;
                pendingSev = 2;
                lastHealthToastMs_ = now;
            }
        }

        if (pendingToast[0] != 0) {
            snprintf(toastText_, sizeof(toastText_), "%s", pendingToast);
            toastUntilMs_ = now + pendingDurMs;
            toastSeverity_ = pendingSev;
        }

        const bool flushNow = (inPark && !wasPark_ && ramRows_ > 10);
        wasPark_ = inPark;
        NbtTelemetryPacket snap = p;
        pthread_mutex_unlock(&lock_);

        appendRamLogRow(snap);
        if (flushNow) flushRamLogToShare();
    }

    void appendRamLogRow(const NbtTelemetryPacket& p) {
        const char* mode = (ramRows_ == 0 || ramRows_ >= kRamLogMaxRows) ? "w" : "a";
        FILE* f = fopen("/dev/shmem/nbt-tel-live.csv", mode);
        if (!f) return;
        if (mode[0] == 'w') {
            ramRows_ = 0;
            fprintf(f, "seq,rpm,speed_kmh10,torque_nm10,power_kw10,coolant_c10,oil_c10,gear,drive_mode,glat_mg,glon_mg,cooldown_s,boost_mbar,rail_bar,batt_mv,fuel_l,range_km\n");
        }
        fprintf(f, "%u,%u,%u,%d,%d,%d,%d,%u,%u,%d,%d,%u,%d,%u,%u,%u,%u\n",
                (unsigned)p.seq, (unsigned)p.rpm, (unsigned)p.speedKmhTenths,
                (int)p.torqueNmTenths, (int)p.powerKwTenths,
                (int)p.coolantTempTenthsC, (int)p.oilTempTenthsC,
                (unsigned)p.gearCode, (unsigned)p.driveMode,
                (int)p.gLatMilli, (int)p.gLonMilli, (unsigned)p.turboCooldownSec,
                (int)p.boostMbar, (unsigned)p.railPressureBar, (unsigned)p.batteryMv,
                (unsigned)p.fuelLiters, (unsigned)p.rangeKm);
        fclose(f);
        ++ramRows_;
    }

    void flushRamLogToShare() {
        // Only write to /mnt/share/aa-logs (confirmed rw partition; never /fs/sda0).
        if (access("/mnt/share", W_OK) != 0) return;
        mkdir("/mnt/share/aa-logs", 0755);
        FILE* src = fopen("/dev/shmem/nbt-tel-live.csv", "rb");
        if (!src) return;
        FILE* dst = fopen("/mnt/share/aa-logs/trip-latest.csv", "wb");
        if (dst) {
            char buf[2048];
            size_t n;
            while ((n = fread(buf, 1, sizeof(buf), src)) > 0) {
                fwrite(buf, 1, n, dst);
            }
            fclose(dst);
            printf("[Telemetry] flushed %u RAM log rows to /mnt/share/aa-logs/trip-latest.csv\n", ramRows_);
        }
        fclose(src);
    }

    void run() {
        while (running_) {
            const uint32_t now = nowMs();
            drainCommands(now);

            if ((uint32_t)(now - lastSecMs_) >= 1000u) {
                lastSecMs_ = now;
                stepOneSecond();
            }

            uint8_t wire[kTelemetryPacketBytes];
            struct sockaddr_in dst;
            bool shouldSend = false;

            pthread_mutex_lock(&lock_);
            if (peerValid_ && (uint32_t)(now - peerLastSeenMs_) <= (uint32_t)kPeerTimeoutMs) {
                NbtTelemetryPacket& p = collector_.mutablePacket();
                p.seq = ++seq_;
                encodeTelemetryPacket(p, wire);
                dst = peerAddr_;
                shouldSend = true;
            } else if (peerValid_) {
                peerValid_ = false;
                printf("[Telemetry] Android peer timed out (no ping for 15 s)\n");
            }
            pthread_mutex_unlock(&lock_);

            if (shouldSend && sock_ >= 0) {
                sendto(sock_, wire, sizeof(wire), 0, (struct sockaddr*)&dst, sizeof(dst));
            }

            usleep((useconds_t)kSendIntervalMs * 1000u);
        }
    }

    int sock_;
    volatile bool running_;
    pthread_t thread_;
    pthread_mutex_t lock_;
    F30MostTelemetryCollector collector_;
    HsfzDmePoller hsfzPoller_;
    struct sockaddr_in peerAddr_;
    bool peerValid_;
    uint32_t peerLastSeenMs_;
    uint16_t seq_;
    int hardPullHeatScore_;
    int cooldownRemainingSec_;
    uint32_t lastSecMs_;
    bool wasPark_;
    uint32_t ramRows_;
    bool hasRemoteMode_;
    uint8_t remoteDisplayMode_;
    bool remoteCockpitFocus_;
    bool cooldownCompletedInPark_;
    uint8_t activePage_;
    uint8_t phasePreview_;
    TelemetryExtras extras_;
    char toastText_[64];
    uint32_t toastUntilMs_;
    uint8_t toastSeverity_;
    uint32_t lastHealthToastMs_;
    bool engineWasRunning_;
    int coolDecayTicks_;
    bool oilWasCold_;
    uint32_t lastColdRevToastMs_;
};

} // namespace car
} // namespace nbt

#endif
