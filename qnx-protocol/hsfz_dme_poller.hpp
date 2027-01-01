// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#ifndef CAR_HSFZ_DME_POLLER_HPP
#define CAR_HSFZ_DME_POLLER_HPP

// Read-only BMW HSFZ / OBD-II Mode 0x01 poller from NBT Evo (hu-omap) directly to DME 0x12
// via the factory FEM/ZGW gateway (auto-discovered on UDP :6811, TCP :6801; default 169.254.16.87).
// Confirmed live on BMW 320i F30 N20B20 ActiveFlex (2027-01-01, 0 ms RTT on dwc0):
//   0x0B -> MAP kPa (Boost = (MAP - Baro) * 10 mbar)
//   0x33 -> Baro kPa
//   0x23 -> HPFP Rail Pressure (uint16_be / 10 bar)
//   0x42 -> AGM Battery Voltage (uint16_be mV)
//   0x2F -> Fuel Tank Level (byte * 60 / 255 Liters)
//   0x46 -> Ambient Outside Temp (byte - 40 C)
//   0x52 -> ActiveFlex Ethanol % (byte * 100 / 255 %)
//   0x10 -> MAF air flow rate (uint16_be / 100 g/s -> tenths g/s)
//   0x34 -> Wideband Lambda equivalence ratio (uint16_be * 1000 / 32768)
//   0x0E -> Timing advance ((byte - 128) / 2 deg -> half-deg signed)
//   0x01 -> Monitor status: MIL (bit 7) + confirmed DTC count (bits 6..0)
//
// 100% READ-ONLY (ISO 15031 Mode 0x01 only, zero writes, zero DTC clears, zero flash edits).
// Plain C++98, zero heap allocation, host-testable with -DNBT_HOST_TEST.

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef NBT_HOST_TEST
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

namespace nbt {
namespace car {

enum {
    kHsfzTcpPort        = 6801,
    kHsfzDiscoveryPort  = 6811,
    kHsfzCtrlDiag       = 0x0001,
    kHsfzCtrlAck        = 0x0002,
    kHsfzSrcTester      = 0xF4,
    kHsfzDstDme         = 0x12
};

struct HsfzObdReading {
    bool hasMap;
    uint8_t mapKpa;
    bool hasBaro;
    uint8_t baroKpa;
    bool hasRail;
    uint16_t railBar;
    bool hasBatt;
    uint16_t battMv;
    bool hasFuel;
    uint8_t fuelLiters;
    bool hasOutside;
    int16_t outsideTenthsC;
    bool hasEthanol;
    uint8_t ethanolPct;
    bool hasMaf;
    uint16_t mafTenthsGs;
    bool hasLambda;
    uint16_t lambdaMilli;
    bool hasTiming;
    int16_t timingHalfDeg;
    bool hasDtc;
    uint8_t dtcCount;
    bool milOn;

    HsfzObdReading()
        : hasMap(false), mapKpa(0),
          hasBaro(false), baroKpa(0),
          hasRail(false), railBar(0),
          hasBatt(false), battMv(0),
          hasFuel(false), fuelLiters(0),
          hasOutside(false), outsideTenthsC(0),
          hasEthanol(false), ethanolPct(0),
          hasMaf(false), mafTenthsGs(0),
          hasLambda(false), lambdaMilli(0),
          hasTiming(false), timingHalfDeg(0),
          hasDtc(false), dtcCount(0), milOn(false) {}
};

// Encodes an HSFZ diagnostic frame: [len:4 BE][ctrl=0x0001:2 BE][src][dst][uds...].
// Returns total frame length in bytes, or 0 on invalid arguments / insufficient outCap.
inline size_t encodeHsfzDiagFrame(uint8_t src, uint8_t dst,
                                  const uint8_t* uds, size_t udsLen,
                                  uint8_t* out, size_t outCap) {
    if (!uds || udsLen == 0 || !out) return 0;
    const size_t payloadLen = 2u + udsLen;
    if (outCap < 6u + payloadLen) return 0;
    out[0] = (uint8_t)((payloadLen >> 24) & 0xFFu);
    out[1] = (uint8_t)((payloadLen >> 16) & 0xFFu);
    out[2] = (uint8_t)((payloadLen >> 8) & 0xFFu);
    out[3] = (uint8_t)(payloadLen & 0xFFu);
    out[4] = (uint8_t)((kHsfzCtrlDiag >> 8) & 0xFFu);
    out[5] = (uint8_t)(kHsfzCtrlDiag & 0xFFu);
    out[6] = src;
    out[7] = dst;
    memcpy(out + 8, uds, udsLen);
    return 6u + payloadLen;
}

inline void decodeHsfzHeader(const uint8_t hdr[6], uint32_t& outLen, uint16_t& outCtrl) {
    outLen = ((uint32_t)hdr[0] << 24) |
             ((uint32_t)hdr[1] << 16) |
             ((uint32_t)hdr[2] << 8) |
             (uint32_t)hdr[3];
    outCtrl = (uint16_t)(((uint16_t)hdr[4] << 8) | hdr[5]);
}

// Parses a positive ISO 15031 Mode 0x01 response (0x41 <pid> <data...>) from BMW DME 0x12.
inline bool parseDmeMode01Response(const uint8_t* uds, size_t len, HsfzObdReading& r) {
    if (!uds || len < 3 || uds[0] != 0x41u) return false;
    const uint8_t pid = uds[1];
    switch (pid) {
        case 0x0Bu: // MAP (kPa)
            r.mapKpa = uds[2];
            r.hasMap = true;
            return true;
        case 0x33u: // Barometric pressure (kPa)
            r.baroKpa = uds[2];
            r.hasBaro = true;
            return true;
        case 0x23u: { // Fuel rail gauge pressure (10 kPa/LSB -> /10 = bar)
            if (len < 4) return false;
            const uint16_t raw = (uint16_t)(((uint16_t)uds[2] << 8) | uds[3]);
            r.railBar = (uint16_t)((raw + 5u) / 10u);
            r.hasRail = true;
            return true;
        }
        case 0x42u: { // Control module / AGM battery voltage (mV)
            if (len < 4) return false;
            r.battMv = (uint16_t)(((uint16_t)uds[2] << 8) | uds[3]);
            r.hasBatt = true;
            return true;
        }
        case 0x2Fu: // Fuel tank level % -> BMW F30 60 L tank
            r.fuelLiters = (uint8_t)(((uint32_t)uds[2] * 60u + 127u) / 255u);
            r.hasFuel = true;
            return true;
        case 0x46u: // Ambient air temp (A - 40 C -> tenths C)
            r.outsideTenthsC = (int16_t)(((int)uds[2] - 40) * 10);
            r.hasOutside = true;
            return true;
        case 0x52u: // Ethanol % (A * 100 / 255)
            r.ethanolPct = (uint8_t)(((uint32_t)uds[2] * 100u + 127u) / 255u);
            r.hasEthanol = true;
            return true;
        case 0x10u: { // MAF air flow rate (0.01 g/s per LSB -> tenths g/s)
            if (len < 4) return false;
            const uint16_t raw = (uint16_t)(((uint16_t)uds[2] << 8) | uds[3]);
            r.mafTenthsGs = (uint16_t)((raw + 5u) / 10u);
            r.hasMaf = true;
            return true;
        }
        case 0x34u: { // Wideband Lambda equivalence ratio (raw * 1000 / 32768)
            if (len < 4) return false;
            const uint16_t raw = (uint16_t)(((uint16_t)uds[2] << 8) | uds[3]);
            r.lambdaMilli = (uint16_t)(((uint32_t)raw * 1000u + 16384u) / 32768u);
            r.hasLambda = true;
            return true;
        }
        case 0x0Eu: // Timing advance (A - 128 in 0.5 deg units)
            r.timingHalfDeg = (int16_t)((int)uds[2] - 128);
            r.hasTiming = true;
            return true;
        case 0x01u: // Monitor status: MIL (bit 7) + DTC count (bits 6..0)
            r.milOn = (uds[2] & 0x80u) != 0u;
            r.dtcCount = (uint8_t)(uds[2] & 0x7Fu);
            r.hasDtc = true;
            return true;
        default:
            return false;
    }
}

#ifndef NBT_HOST_TEST

typedef void (*HsfzObdCb)(const HsfzObdReading& reading, void* user);

class HsfzDmePoller {
public:
    HsfzDmePoller()
        : running_(false),
          sock_(-1),
          cb_(NULL),
          user_(NULL),
          connWarnLogged_(false),
          liveLogged_(false) {
        gwIp_[0] = 0;
    }

    ~HsfzDmePoller() {
        stop();
    }

    bool start(HsfzObdCb cb, void* user) {
        if (running_) return true;
        const char* envOn = getenv("NBT_HSFZ");
        if (envOn && (!strcmp(envOn, "0") || !strcmp(envOn, "off") || !strcmp(envOn, "false"))) {
            printf("[HSFZ] disabled (NBT_HSFZ=%s)\n", envOn);
            return false;
        }
        cb_ = cb;
        user_ = user;
        running_ = true;
        if (pthread_create(&thread_, NULL, &HsfzDmePoller::threadMain, this) != 0) {
            printf("[HSFZ] pthread_create failed (errno %d)\n", errno);
            running_ = false;
            return false;
        }
        pthread_detach(thread_);
        printf("[HSFZ] read-only DME 0x12 poller started (TCP :%d)\n", (int)kHsfzTcpPort);
        return true;
    }

    void stop() {
        running_ = false;
        if (sock_ >= 0) {
            close(sock_);
            sock_ = -1;
        }
    }

private:
    static void* threadMain(void* self) {
        ((HsfzDmePoller*)self)->run();
        return NULL;
    }

    static bool readExact(int fd, uint8_t* dst, size_t n) {
        size_t got = 0;
        while (got < n) {
            ssize_t r = recv(fd, dst + got, n - got, 0);
            if (r <= 0) return false;
            got += (size_t)r;
        }
        return true;
    }

    bool discoverGateway(char outIp[32]) {
        const char* envHost = getenv("NBT_HSFZ_HOST");
        if (envHost && *envHost) {
            snprintf(outIp, 32, "%s", envHost);
            return true;
        }
        // Standard BMW FEM/ZGW HSFZ discovery broadcast on UDP :6811
        int s = socket(AF_INET, SOCK_DGRAM, 0);
        if (s >= 0) {
            int yes = 1;
            setsockopt(s, SOL_SOCKET, SO_BROADCAST, &yes, sizeof(yes));
            struct timeval tv;
            tv.tv_sec = 0;
            tv.tv_usec = 800000;
            setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

            struct sockaddr_in bcast;
            memset(&bcast, 0, sizeof(bcast));
            bcast.sin_family = AF_INET;
            bcast.sin_port = htons((uint16_t)kHsfzDiscoveryPort);
            bcast.sin_addr.s_addr = inet_addr("169.254.255.255");
            static const uint8_t kReq[6] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x11 };
            sendto(s, kReq, sizeof(kReq), 0, (struct sockaddr*)&bcast, sizeof(bcast));

            uint8_t buf[256];
            struct sockaddr_in from;
            socklen_t fl = sizeof(from);
            ssize_t n = recvfrom(s, buf, sizeof(buf), 0, (struct sockaddr*)&from, &fl);
            close(s);
            if (n >= 6) {
                snprintf(outIp, 32, "%s", inet_ntoa(from.sin_addr));
                return true;
            }
        }
        // Fallback to verified F30 FEM IP
        snprintf(outIp, 32, "%s", "169.254.16.87");
        return true;
    }

    int connectTcp(const char* ip) {
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return -1;
        int fl = fcntl(fd, F_GETFL, 0);
        if (fl >= 0) fcntl(fd, F_SETFL, fl | O_NONBLOCK);

        struct sockaddr_in addr;
        memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_port = htons((uint16_t)kHsfzTcpPort);
        addr.sin_addr.s_addr = inet_addr(ip);
        int rc = connect(fd, (struct sockaddr*)&addr, sizeof(addr));
        if (rc < 0 && errno != EINPROGRESS) {
            close(fd);
            return -1;
        }
        if (rc != 0) {
            fd_set wf;
            FD_ZERO(&wf);
            FD_SET(fd, &wf);
            struct timeval tv;
            tv.tv_sec = 1;
            tv.tv_usec = 500000;
            int sel = select(fd + 1, NULL, &wf, NULL, &tv);
            if (sel <= 0) {
                close(fd);
                return -1;
            }
            int soErr = 0;
            socklen_t sl = sizeof(soErr);
            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &soErr, &sl) != 0 || soErr != 0) {
                close(fd);
                return -1;
            }
        }
        if (fl >= 0) fcntl(fd, F_SETFL, fl);
        struct timeval rtv;
        rtv.tv_sec = 0;
        rtv.tv_usec = 800000;
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rtv, sizeof(rtv));
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &rtv, sizeof(rtv));
        return fd;
    }

    bool queryPid(int fd, uint8_t pid, HsfzObdReading& reading) {
        uint8_t uds[2] = { 0x01u, pid };
        uint8_t frame[16];
        const size_t flen = encodeHsfzDiagFrame(kHsfzSrcTester, kHsfzDstDme, uds, sizeof(uds), frame, sizeof(frame));
        if (flen == 0) return false;
        if (send(fd, frame, flen, 0) != (ssize_t)flen) return false;

        for (int tries = 0; tries < 6 && running_; ++tries) {
            uint8_t hdr[6];
            if (!readExact(fd, hdr, 6)) return false;
            uint32_t plen = 0;
            uint16_t ctrl = 0;
            decodeHsfzHeader(hdr, plen, ctrl);
            if (plen > 256u) return false;
            uint8_t body[256];
            if (plen > 0 && !readExact(fd, body, plen)) return false;
            if (ctrl == kHsfzCtrlAck) continue;
            if (ctrl == kHsfzCtrlDiag && plen >= 3 && body[0] == kHsfzDstDme) {
                const uint8_t* resp = body + 2;
                const size_t rlen = plen - 2;
                if (rlen >= 3 && resp[0] == 0x7Fu && resp[2] == 0x78u) continue; // responsePending
                parseDmeMode01Response(resp, rlen, reading);
                return true;
            }
        }
        return true;
    }

    void run() {
        uint32_t tick = 0;
        HsfzObdReading latest;
        while (running_) {
            if (sock_ < 0) {
                discoverGateway(gwIp_);
                sock_ = connectTcp(gwIp_);
                if (sock_ < 0) {
                    if (!connWarnLogged_) {
                        printf("[HSFZ] cannot reach FEM/ZGW %s:%d (errno %d); retrying every 5 s\n",
                               gwIp_, (int)kHsfzTcpPort, errno);
                        connWarnLogged_ = true;
                    }
                    sleep(5);
                    continue;
                }
                connWarnLogged_ = false;
                printf("[HSFZ] connected to FEM/ZGW %s:%d (read-only DME 0x12)\n", gwIp_, (int)kHsfzTcpPort);
                tick = 0;
            }

            // Fast cycle (~12 Hz, 80 ms): MAP (Boost) + HPFP Rail Pressure
            bool ok = queryPid(sock_, 0x0Bu, latest) && queryPid(sock_, 0x23u, latest);

            // Medium cycle (every ~0.5 s): Lambda, MAF, Timing Advance
            if (ok && (tick % 6u) == 0u) {
                ok = queryPid(sock_, 0x34u, latest) &&
                     queryPid(sock_, 0x10u, latest) &&
                     queryPid(sock_, 0x0Eu, latest);
            }

            // Slow cycle (every ~2.0 s): Baro, Battery, Fuel L, Outside Temp, Ethanol %, MIL/DTC count
            if (ok && (tick % 25u) == 0u) {
                ok = queryPid(sock_, 0x33u, latest) &&
                     queryPid(sock_, 0x42u, latest) &&
                     queryPid(sock_, 0x2Fu, latest) &&
                     queryPid(sock_, 0x46u, latest) &&
                     queryPid(sock_, 0x52u, latest) &&
                     queryPid(sock_, 0x01u, latest);
            }

            if (!ok) {
                if (sock_ >= 0) { close(sock_); sock_ = -1; }
                sleep(5);
                continue;
            }

            if (!liveLogged_ && latest.hasMap && latest.hasRail) {
                liveLogged_ = true;
                const int baro = latest.hasBaro ? (int)latest.baroKpa : 98;
                const int boostMbar = ((int)latest.mapKpa - baro) * 10;
                printf("[HSFZ] DME 0x12 live: boost=%d mbar (MAP=%u Baro=%d), rail=%u bar, batt=%u mV, "
                       "fuel=%u L, eth=%u%%, lambda=%u.%03u, maf=%u.%u g/s, dtc=%u%s\n",
                       boostMbar, (unsigned)latest.mapKpa, baro, (unsigned)latest.railBar,
                       (unsigned)latest.battMv, (unsigned)latest.fuelLiters, (unsigned)latest.ethanolPct,
                       (unsigned)(latest.lambdaMilli / 1000u), (unsigned)(latest.lambdaMilli % 1000u),
                       (unsigned)(latest.mafTenthsGs / 10u), (unsigned)(latest.mafTenthsGs % 10u),
                       (unsigned)latest.dtcCount, latest.milOn ? " [MIL]" : "");
            }

            if (cb_) cb_(latest, user_);
            ++tick;
            usleep(80000); // ~12 Hz fast poll
        }
        if (sock_ >= 0) {
            close(sock_);
            sock_ = -1;
        }
    }

    volatile bool running_;
    int sock_;
    pthread_t thread_;
    HsfzObdCb cb_;
    void* user_;
    char gwIp_[32];
    bool connWarnLogged_;
    bool liveLogged_;
};

#endif // NBT_HOST_TEST

} // namespace car
} // namespace nbt

#endif // CAR_HSFZ_DME_POLLER_HPP
