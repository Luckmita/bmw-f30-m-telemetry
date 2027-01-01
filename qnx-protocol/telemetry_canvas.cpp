// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#include "telemetry_canvas.hpp"
#include "telemetry_font_aa.hpp"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace nbt {

namespace {

// 100% opaque backgrounds on Full Cockpit, AA Split, and iDrive Split (ZERO bleed-through of Waze/iDrive).
// Translucent panelAlpha (0xE6) is used ONLY on the floating HUD Pill.
struct Palette {
    uint32_t bgBase;      // #0B0D10 alpha 0xFF
    uint32_t panel;       // #10141A alpha 0xFF
    uint32_t card;        // #12161B alpha 0xFF
    uint32_t panelAlpha;  // #12161B alpha 0xE6 (HUD Pill only)
    uint32_t border;      // #1E252E
    uint32_t borderBlue;  // #355A8A
    uint32_t textPrimary; // #E6EDF3
    uint32_t textLabel;   // #D3E4F2
    uint32_t textMuted;   // #8B98A5
    uint32_t mLightBlue;  // #008AC9
    uint32_t mMidBlue;    // #1D63B8
    uint32_t mDarkBlue;   // #003D78
    uint32_t mBlueSoft;   // #5B8EC9
    uint32_t mRed;        // #E22718
    uint32_t iceWhite;    // #D8E2EC
    uint32_t pureWhite;   // #FFFFFF
    uint32_t segOff;      // #252D38
    uint32_t segRedOff;   // #4A1C22
    uint32_t oilCold;     // #38BDF8
    uint32_t oilIdeal;    // #22C55E
    uint32_t oilAmber;    // #FF5A00
    uint32_t oilHot;      // #EF4444
};

Palette makePalette(bool night) {
    Palette p;
    p.bgBase      = telDimColor(telRgba(0x0B, 0x0D, 0x10, 0xFF), night);
    p.panel       = telDimColor(telRgba(0x10, 0x14, 0x1A, 0xFF), night);
    p.card        = telDimColor(telRgba(0x12, 0x16, 0x1B, 0xFF), night);
    p.panelAlpha  = telDimColor(telRgba(0x12, 0x16, 0x1B, 0xE6), night);
    p.border      = telDimColor(telRgba(0x1E, 0x25, 0x2E, 0xFF), night);
    p.borderBlue  = telDimColor(telRgba(0x35, 0x5A, 0x8A, 0xFF), night);
    p.textPrimary = telDimColor(telRgba(0xE6, 0xED, 0xF3, 0xFF), night);
    p.textLabel   = telDimColor(telRgba(0xD3, 0xE4, 0xF2, 0xFF), night);
    p.textMuted   = telDimColor(telRgba(0x8B, 0x98, 0xA5, 0xFF), night);
    p.mLightBlue  = telDimColor(telRgba(0x00, 0x8A, 0xC9, 0xFF), night);
    p.mMidBlue    = telDimColor(telRgba(0x1D, 0x63, 0xB8, 0xFF), night);
    p.mDarkBlue   = telDimColor(telRgba(0x00, 0x3D, 0x78, 0xFF), night);
    p.mBlueSoft   = telDimColor(telRgba(0x5B, 0x8E, 0xC9, 0xFF), night);
    p.mRed        = telDimColor(telRgba(0xE2, 0x27, 0x18, 0xFF), night);
    p.iceWhite    = telDimColor(telRgba(0xD8, 0xE2, 0xEC, 0xFF), night);
    p.pureWhite   = telDimColor(telRgba(0xFF, 0xFF, 0xFF, 0xFF), night);
    p.segOff      = telDimColor(telRgba(0x25, 0x2D, 0x38, 0xFF), night);
    p.segRedOff   = telDimColor(telRgba(0x4A, 0x1C, 0x22, 0xFF), night);
    p.oilCold     = telDimColor(telRgba(0x38, 0xBD, 0xF8, 0xFF), night);
    p.oilIdeal    = telDimColor(telRgba(0x22, 0xC5, 0x5E, 0xFF), night);
    p.oilAmber    = telDimColor(telRgba(0xFF, 0x5A, 0x00, 0xFF), night);
    p.oilHot      = telDimColor(telRgba(0xEF, 0x44, 0x44, 0xFF), night);
    return p;
}

inline int clampInt(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// Straight-alpha blend matching telRgba (0xAARRGGBB).
inline uint32_t blendOver(uint32_t top, uint32_t bottom) {
    const uint32_t ta = (top >> 24) & 0xFFu;
    if (ta == 0u) return bottom;
    if (ta == 255u) return top;
    const uint32_t ba = (bottom >> 24) & 0xFFu;
    const uint32_t inv = 255u - ta;
    const uint32_t oa = ta + (ba * inv) / 255u;
    if (oa == 0u) return 0u;
    const uint32_t tr = (top >> 16) & 0xFFu, tg = (top >> 8) & 0xFFu, tb = top & 0xFFu;
    const uint32_t br = (bottom >> 16) & 0xFFu, bg = (bottom >> 8) & 0xFFu, bb = bottom & 0xFFu;
    const uint32_t r = (tr * ta + (br * ba * inv) / 255u) / oa;
    const uint32_t g = (tg * ta + (bg * ba * inv) / 255u) / oa;
    const uint32_t b = (tb * ta + (bb * ba * inv) / 255u) / oa;
    return (oa << 24) | (r << 16) | (g << 8) | b;
}

inline void putPixel(TelemetryCanvas& cv, int x, int y, uint32_t c) {
    if (x < 0 || y < 0 || x >= cv.w || y >= cv.h) return;
    cv.px[(size_t)y * cv.stride + x] = c;
}

void fillRect(TelemetryCanvas& cv, int x0, int y0, int x1, int y1, uint32_t c) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > cv.w) x1 = cv.w;
    if (y1 > cv.h) y1 = cv.h;
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = cv.px + (size_t)y * cv.stride;
        for (int x = x0; x < x1; ++x) row[x] = c;
    }
}

void roundRect(TelemetryCanvas& cv, int x0, int y0, int x1, int y1, int r, uint32_t c) {
    if (r < 1) {
        fillRect(cv, x0, y0, x1, y1, c);
        return;
    }
    fillRect(cv, x0 + r, y0, x1 - r, y1, c);
    fillRect(cv, x0, y0 + r, x0 + r, y1 - r, c);
    fillRect(cv, x1 - r, y0 + r, x1, y1 - r, c);
    for (int dy = 0; dy < r; ++dy) {
        for (int dx = 0; dx < r; ++dx) {
            if ((r - dx) * (r - dx) + (r - dy) * (r - dy) > r * r) continue;
            putPixel(cv, x0 + dx, y0 + dy, c);
            putPixel(cv, x1 - 1 - dx, y0 + dy, c);
            putPixel(cv, x0 + dx, y1 - 1 - dy, c);
            putPixel(cv, x1 - 1 - dx, y1 - 1 - dy, c);
        }
    }
}

void strokeRect(TelemetryCanvas& cv, int x0, int y0, int x1, int y1, int thick, uint32_t c) {
    if (thick < 1) thick = 1;
    fillRect(cv, x0, y0, x1, y0 + thick, c);
    fillRect(cv, x0, y1 - thick, x1, y1, c);
    fillRect(cv, x0, y0, x0 + thick, y1, c);
    fillRect(cv, x1 - thick, y0, x1, y1, c);
}

void slantedQuad(TelemetryCanvas& cv, int xLeft, int topY, int w, int h, int skewPx, uint32_t c) {
    if (w <= 0 || h <= 0) return;
    const int denom = (h > 1) ? (h - 1) : 1;
    for (int row = 0; row < h; ++row) {
        const int py = topY + row;
        if (py < 0 || py >= cv.h) continue;
        const int shift = (skewPx * (denom - row)) / denom;
        const int rx0 = xLeft + shift;
        const int rx1 = rx0 + w;
        const int cx0 = rx0 < 0 ? 0 : rx0;
        const int cx1 = rx1 > cv.w ? cv.w : rx1;
        uint32_t* dst = cv.px + (size_t)py * cv.stride;
        for (int x = cx0; x < cx1; ++x) dst[x] = c;
    }
}

void fillCircle(TelemetryCanvas& cv, int cx, int cy, int r, uint32_t c) {
    const int r2 = r * r;
    for (int dy = -r; dy <= r; ++dy) {
        const int py = cy + dy;
        if (py < 0 || py >= cv.h) continue;
        for (int dx = -r; dx <= r; ++dx) {
            if (dx * dx + dy * dy <= r2) putPixel(cv, cx + dx, py, c);
        }
    }
}

void strokeCircle(TelemetryCanvas& cv, int cx, int cy, int r, uint32_t c) {
    const int rOuter2 = r * r;
    const int rInner2 = (r - 1) * (r - 1);
    for (int dy = -r; dy <= r; ++dy) {
        const int py = cy + dy;
        if (py < 0 || py >= cv.h) continue;
        for (int dx = -r; dx <= r; ++dx) {
            const int d2 = dx * dx + dy * dy;
            if (d2 <= rOuter2 && d2 >= rInner2) putPixel(cv, cx + dx, py, c);
        }
    }
}

void fillLine(TelemetryCanvas& cv, int x0, int y0, int x1, int y1, int thick, uint32_t c) {
    const int dx = x1 - x0;
    const int dy = y1 - y0;
    const int steps = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy)
        ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
    if (steps <= 0) {
        fillCircle(cv, x0, y0, thick / 2, c);
        return;
    }
    for (int i = 0; i <= steps; ++i) {
        const int px = x0 + (dx * i) / steps;
        const int py = y0 + (dy * i) / steps;
        if (thick <= 1) putPixel(cv, px, py, c);
        else fillRect(cv, px - thick / 2, py - thick / 2, px + (thick + 1) / 2, py + (thick + 1) / 2, c);
    }
}

// --- Anti-aliased 8-bit Segoe UI Font Rendering ---

int measureTextAA(const TelFont& font, const char* s) {
    if (!s || !*s) return 0;
    int w = 0;
    while (*s) {
        unsigned char ch = (unsigned char)*s++;
        if (ch < 32 || ch > 126) ch = ' ';
        w += font.glyphs[ch - 32].adv;
    }
    return w;
}

// yTop is the top of the line box; TelGlyph::yoff from Pillow getbbox() is already relative to yTop.
void drawTextAA(TelemetryCanvas& cv, const TelFont& font, int x, int yTop, const char* s, uint32_t color) {
    if (!s) return;
    int penX = x;
    const uint32_t baseA = (color >> 24) & 0xFFu;
    const uint32_t rgb = color & 0x00FFFFFFu;
    while (*s) {
        unsigned char ch = (unsigned char)*s++;
        if (ch < 32 || ch > 126) ch = ' ';
        const TelGlyph& g = font.glyphs[ch - 32];
        if (g.w > 0 && g.h > 0) {
            const unsigned char* src = kTelFontData + g.off;
            const int gx0 = penX + (int)g.xoff;
            const int gy0 = yTop + (int)g.yoff;
            for (int row = 0; row < (int)g.h; ++row) {
                const int py = gy0 + row;
                if (py < 0 || py >= cv.h) continue;
                uint32_t* dstRow = cv.px + (size_t)py * cv.stride;
                const unsigned char* aRow = src + (size_t)row * g.w;
                for (int col = 0; col < (int)g.w; ++col) {
                    const uint32_t cov = aRow[col];
                    if (cov == 0u) continue;
                    const int px = gx0 + col;
                    if (px < 0 || px >= cv.w) continue;
                    const uint32_t a = (baseA * cov) / 255u;
                    dstRow[px] = blendOver((a << 24) | rgb, dstRow[px]);
                }
            }
        }
        penX += g.adv;
    }
}

void drawTextRightAA(TelemetryCanvas& cv, const TelFont& font, int rightX, int yTop, const char* s, uint32_t color) {
    drawTextAA(cv, font, rightX - measureTextAA(font, s), yTop, s, color);
}

void drawTextCenterAA(TelemetryCanvas& cv, const TelFont& font, int centerX, int yTop, const char* s, uint32_t color) {
    drawTextAA(cv, font, centerX - measureTextAA(font, s) / 2, yTop, s, color);
}

void drawMLogoStripes(TelemetryCanvas& cv, int x, int y, int stripeW, int stripeH,
                      int gap, int skew, const Palette& pal) {
    slantedQuad(cv, x, y, stripeW, stripeH, skew, pal.mLightBlue);
    slantedQuad(cv, x + stripeW + gap, y, stripeW, stripeH, skew, pal.mDarkBlue);
    slantedQuad(cv, x + 2 * (stripeW + gap), y, stripeW, stripeH, skew, pal.mRed);
}

void drawTopStripe(TelemetryCanvas& cv, int x0, int x1, int y, int h, const Palette& pal) {
    const int w = x1 - x0;
    if (w <= 0) return;
    const int w1 = w / 3;
    const int w2 = (w * 2) / 3;
    fillRect(cv, x0, y, x0 + w1, y + h, pal.mLightBlue);
    fillRect(cv, x0 + w1, y, x0 + w2, y + h, pal.mDarkBlue);
    fillRect(cv, x0 + w2, y, x1, y + h, pal.mRed);
}

// Slanted M Tricolore segmented bar with Ice White start, pure white active tip, and peak marker.
void drawSegmentedBar(TelemetryCanvas& cv, int x0, int y0, int totalW, int barH,
                      int segCount, int gap, int skew,
                      int val, int peakVal, int maxVal,
                      const Palette& pal) {
    if (segCount < 2 || maxVal <= 0) return;
    const int avail = totalW - skew - gap * (segCount - 1);
    const int segW = avail / segCount;
    if (segW < 2) return;

    int activeIdx = (val > 0) ? ((val * segCount) / maxVal - 1) : -1;
    if (val > 0 && activeIdx < 0) activeIdx = 0;
    if (activeIdx >= segCount) activeIdx = segCount - 1;

    int peakIdx = (peakVal > 0) ? ((peakVal * segCount) / maxVal - 1) : -1;
    if (peakIdx >= segCount) peakIdx = segCount - 1;

    const int redIdx = (segCount * 86) / 100;
    for (int i = 0; i < segCount; ++i) {
        const int sx = x0 + i * (segW + gap);
        const int pct = (i * 100) / (segCount - 1);
        uint32_t col;
        if (i == activeIdx && val > 0) {
            col = pal.pureWhite;
        } else if (i < activeIdx && val > 0) {
            if (pct < 25) col = pal.iceWhite;
            else if (pct < 52) col = pal.mLightBlue;
            else if (pct < 76) col = pal.mMidBlue;
            else col = pal.mRed;
        } else if (i == peakIdx && peakIdx > activeIdx) {
            col = pal.textPrimary;
        } else if (i >= redIdx) {
            col = pal.segRedOff;
        } else {
            col = pal.segOff;
        }
        slantedQuad(cv, sx, y0, segW, barH, skew, col);
    }
}

void drawThermalBar(TelemetryCanvas& cv, int x0, int y0, int totalW, int barH,
                    int segCount, int gap, int skew,
                    int val, int maxVal, bool isWarmupOil,
                    const Palette& pal) {
    if (segCount < 2 || maxVal <= 0) return;
    const int avail = totalW - skew - gap * (segCount - 1);
    const int segW = avail / segCount;
    if (segW < 2) return;
    int activeIdx = (val > 0) ? ((val * segCount) / maxVal - 1) : -1;
    if (val > 0 && activeIdx < 0) activeIdx = 0;
    if (activeIdx >= segCount) activeIdx = segCount - 1;
    const int redIdx = (segCount * 82) / 100;
    for (int i = 0; i < segCount; ++i) {
        const int sx = x0 + i * (segW + gap);
        const int pct = (i * 100) / (segCount - 1);
        uint32_t col;
        if (i == activeIdx && val > 0) col = pal.pureWhite;
        else if (i < activeIdx && val > 0) {
            if (isWarmupOil) {
                col = (pct < 45) ? pal.oilCold : ((pct < 80) ? pal.iceWhite : pal.oilIdeal);
            } else {
                col = (pct < 78) ? pal.oilIdeal : ((pct < 90) ? pal.oilAmber : pal.oilHot);
            }
        } else if (i >= redIdx) col = pal.segRedOff;
        else col = pal.segOff;
        slantedQuad(cv, sx, y0, segW, barH, skew, col);
    }
}

// 270-degree segmented radial gauge matching BMW OEM Performance style.
void drawRadialGauge(TelemetryCanvas& cv, int cx, int cy, int radius, int segs,
                     int fracPct, uint32_t activeCol, uint32_t tipCol,
                     const Palette& pal) {
    if (segs < 4) return;
    const int clamped = clampInt(fracPct, 0, 100);
    const int active = (clamped * segs + 50) / 100;
    const double pi = 3.14159265358979;
    for (int i = 0; i < segs; ++i) {
        const double deg = 135.0 + (270.0 * i) / (double)(segs - 1);
        const double rad = deg * pi / 180.0;
        const int x0 = cx + (int)(cos(rad) * (radius - 10));
        const int y0 = cy + (int)(sin(rad) * (radius - 10));
        const int x1 = cx + (int)(cos(rad) * (radius + 2));
        const int y1 = cy + (int)(sin(rad) * (radius + 2));
        uint32_t col = pal.segOff;
        if (i == active - 1 && active > 0) col = tipCol;
        else if (i < active) col = activeCol;
        fillLine(cv, x0, y0, x1, y1, 5, col);
    }
}

uint32_t oilColor(const nbt::car::NbtTelemetryPacket& p, const Palette& pal) {
    if ((p.flags & nbt::car::kTelFlagOilValid) == 0 ||
        p.oilTempTenthsC == (int16_t)nbt::car::kTelemetryTempNone) {
        return pal.textMuted;
    }
    const int c = p.oilTempTenthsC / 10;
    if (c < 75) return pal.oilCold;
    if (c < 80) return pal.textLabel;
    if (c <= 118) return pal.oilIdeal;
    if (c <= 127) return pal.oilAmber;
    return pal.oilHot;
}

const char* oilTag(const nbt::car::NbtTelemetryPacket& p) {
    if ((p.flags & nbt::car::kTelFlagOilValid) == 0 ||
        p.oilTempTenthsC == (int16_t)nbt::car::kTelemetryTempNone) {
        return "--";
    }
    const int c = p.oilTempTenthsC / 10;
    if (c < 75) return "FRIO";
    if (c < 80) return "AQ.";
    if (c <= 118) return "OK";
    if (c <= 127) return "ALT";
    return "HOT";
}

uint32_t coolantColor(const nbt::car::NbtTelemetryPacket& p, const Palette& pal) {
    if ((p.flags & nbt::car::kTelFlagCoolantValid) == 0 ||
        p.coolantTempTenthsC == (int16_t)nbt::car::kTelemetryTempNone) {
        return pal.textMuted;
    }
    const int c = p.coolantTempTenthsC / 10;
    if (c < 75) return pal.oilCold;
    if (c <= 108) return pal.oilIdeal; // N20 mapped thermostat: 104-108 C in COMFORT/ECO
    if (c <= 116) return pal.oilAmber;
    return pal.oilHot;
}

void drawDriveModeBar(TelemetryCanvas& cv, int x, int y, int w, int h,
                      uint8_t mode, const Palette& pal) {
    uint32_t borderCol = pal.border;
    uint32_t seg0 = pal.segOff, seg1 = pal.segOff, seg2 = pal.segOff;
    const char* name = "--";
    const char* sub = "STANDBY";
    bool tripleBlade = false;
    uint32_t bladeCol = pal.border;

    if (mode == nbt::car::kDriveModeEcoPro) {
        name = "ECO PRO"; sub = "EFFICIENCY";
        borderCol = pal.mLightBlue; bladeCol = pal.mLightBlue;
        seg0 = pal.mLightBlue;
    } else if (mode == nbt::car::kDriveModeComfort) {
        name = "COMFORT"; sub = "BALANCED";
        borderCol = pal.borderBlue; bladeCol = pal.mBlueSoft;
        seg0 = pal.mBlueSoft; seg1 = pal.mDarkBlue;
    } else if (mode == nbt::car::kDriveModeSport) {
        name = "SPORT"; sub = "DYNAMIC";
        borderCol = pal.mRed; bladeCol = pal.mRed;
        seg0 = pal.mRed; seg1 = pal.mRed; seg2 = pal.mRed;
    } else if (mode == nbt::car::kDriveModeSportPlus || mode == nbt::car::kDriveModeTractionDscOff) {
        name = (mode == nbt::car::kDriveModeTractionDscOff) ? "DSC OFF" : "SPORT+";
        sub = "DSC MDM";
        borderCol = pal.mRed; tripleBlade = true;
        seg0 = pal.mLightBlue; seg1 = pal.mDarkBlue; seg2 = pal.mRed;
    }

    roundRect(cv, x, y, x + w, y + h, 4, pal.bgBase);
    if (tripleBlade) {
        fillRect(cv, x + 1, y + 1, x + 4, y + h - 1, pal.mLightBlue);
        fillRect(cv, x + 4, y + 1, x + 7, y + h - 1, pal.mDarkBlue);
        fillRect(cv, x + 7, y + 1, x + 10, y + h - 1, pal.mRed);
    } else {
        fillRect(cv, x + 1, y + 1, x + 8, y + h - 1, bladeCol);
    }
    strokeRect(cv, x, y, x + w, y + h, 1, borderCol);

    const TelFont& nf = (h >= 34) ? kTelFont16 : kTelFont13;
    const int ty = y + (h - (int)nf.lineH) / 2;
    drawTextAA(cv, nf, x + 15, ty, name, pal.textPrimary);
    if (w >= 260) {
        const int sxSub = x + 24 + measureTextAA(nf, name);
        drawTextAA(cv, kTelFont13, sxSub, y + (h - (int)kTelFont13.lineH) / 2, sub, pal.textMuted);
    }

    const int segH = (h >= 34) ? 18 : 14;
    const int segW = (h >= 34) ? 7 : 5;
    const int segGap = 4;
    const int segSkew = 4;
    const int segTop = y + (h - segH) / 2;
    const int sx = x + w - 12 - (3 * segW + 2 * segGap + segSkew);
    slantedQuad(cv, sx, segTop, segW, segH, segSkew, seg0);
    slantedQuad(cv, sx + segW + segGap, segTop, segW, segH, segSkew, seg1);
    slantedQuad(cv, sx + 2 * (segW + segGap), segTop, segW, segH, segSkew, seg2);
}

void drawGMeter2D(TelemetryCanvas& cv, int cx, int cy, int radius,
                  const nbt::car::NbtTelemetryPacket& p, const Palette& pal) {
    fillCircle(cv, cx, cy, radius, pal.bgBase);
    strokeCircle(cv, cx, cy, radius, pal.borderBlue);
    strokeCircle(cv, cx, cy, radius / 2, pal.border);
    fillRect(cv, cx - radius + 2, cy, cx + radius - 2, cy + 1, pal.border);
    fillRect(cv, cx, cy - radius + 2, cx + 1, cy + radius - 2, pal.border);

    int gLat = 0, gLon = 0;
    const bool valid = (p.flags & nbt::car::kTelFlagGForceValid) != 0 &&
                       p.gLatMilli != (int16_t)nbt::car::kTelemetryGForceNone &&
                       p.gLonMilli != (int16_t)nbt::car::kTelemetryGForceNone;
    if (valid) {
        gLat = clampInt((int)p.gLatMilli, -1200, 1200);
        gLon = clampInt((int)p.gLonMilli, -1200, 1200);
    }
    const int dx = (gLat * (radius - 8)) / 1200;
    const int dy = (-gLon * (radius - 8)) / 1200;
    fillCircle(cv, cx + dx, cy + dy, 7, pal.pureWhite);
    fillCircle(cv, cx + dx, cy + dy, 5, valid ? pal.mRed : pal.textMuted);
}

void drawCooldownView(TelemetryCanvas& cv, int x0, int w, int colTop, int colH,
                      const nbt::car::NbtTelemetryPacket& p, bool isReady, const Palette& pal) {
    roundRect(cv, x0 + 24, colTop, x0 + w - 24, colTop + colH, 4, pal.card);
    strokeRect(cv, x0 + 24, colTop, x0 + w - 24, colTop + colH, 1, isReady ? pal.oilIdeal : pal.oilAmber);

    const int cx = x0 + 24 + (w - 48) / 4;
    const int cy = colTop + colH / 2 + 4;
    const uint32_t ringCol = isReady ? pal.oilIdeal : pal.oilAmber;
    const int pct = isReady ? 100 : clampInt((int)(((60 - (int)p.turboCooldownSec) * 100) / 60), 5, 100);
    drawRadialGauge(cv, cx, cy, 86, 28, pct, ringCol, pal.pureWhite, pal);

    char buf[32];
    if (isReady) {
        drawTextCenterAA(cv, kTelFont34, cx, cy - 26, "OK", pal.oilIdeal);
        drawTextCenterAA(cv, kTelFont13, cx, cy + 16, "LIBERADO", pal.oilIdeal);
    } else {
        snprintf(buf, sizeof(buf), "%uS", (unsigned)p.turboCooldownSec);
        drawTextCenterAA(cv, kTelFont52, cx, cy - 34, buf, pal.textPrimary);
        drawTextCenterAA(cv, kTelFont13, cx, cy + 28, "AGUARDAR EM P", pal.oilAmber);
    }

    const int rx = x0 + w / 2 + 8;
    const int rw = w / 2 - 52;
    drawTextAA(cv, kTelFont22, rx, colTop + 34,
               isReady ? "OK PARA DESLIGAR O MOTOR" : "COOL-DOWN DA TURBINA TD04L",
               isReady ? pal.oilIdeal : pal.textPrimary);
    drawTextAA(cv, kTelFont16, rx, colTop + 72,
               isReady ? "Turbina estabilizada. Pode desligar com seguranca."
                       : "Mantenha em marcha lenta (P) para resfriar o eixo.",
               pal.textLabel);

    const int cyCard = colTop + 122;
    const int cw = (rw - 24) / 3;
    // Oil card
    roundRect(cv, rx, cyCard, rx + cw, cyCard + 96, 4, pal.bgBase);
    strokeRect(cv, rx, cyCard, rx + cw, cyCard + 96, 1, pal.border);
    drawTextAA(cv, kTelFont13, rx + 14, cyCard + 12, "OLEO N20", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone)
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.oilTempTenthsC / 10));
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont34, rx + 14, cyCard + 38, buf, oilColor(p, pal));

    // Coolant card
    const int c2 = rx + cw + 12;
    roundRect(cv, c2, cyCard, c2 + cw, cyCard + 96, 4, pal.bgBase);
    strokeRect(cv, c2, cyCard, c2 + cw, cyCard + 96, 1, pal.border);
    drawTextAA(cv, kTelFont13, c2 + 14, cyCard + 12, "AGUA N20", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone)
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.coolantTempTenthsC / 10));
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont34, c2 + 14, cyCard + 38, buf, coolantColor(p, pal));

    // RPM card
    const int c3 = c2 + cw + 12;
    roundRect(cv, c3, cyCard, c3 + cw, cyCard + 96, 4, pal.bgBase);
    strokeRect(cv, c3, cyCard, c3 + cw, cyCard + 96, 1, pal.border);
    drawTextAA(cv, kTelFont13, c3 + 14, cyCard + 12, "MARCHA LENTA", pal.textMuted);
    snprintf(buf, sizeof(buf), "%u", (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (unsigned)p.rpm : 0u);
    drawTextAA(cv, kTelFont34, c3 + 14, cyCard + 38, buf, pal.textPrimary);

    drawTextAA(cv, kTelFont13, rx, colTop + colH - 36, "Gire o knob ou engate D/R para voltar imediatamente.", pal.textMuted);
}

void drawWarmupView(TelemetryCanvas& cv, int x0, int w, int colTop, int colH,
                    const nbt::car::NbtTelemetryPacket& p, const Palette& pal) {
    roundRect(cv, x0 + 24, colTop, x0 + w - 24, colTop + colH, 4, pal.card);
    strokeRect(cv, x0 + 24, colTop, x0 + w - 24, colTop + colH, 1, pal.oilCold);

    const bool oilValid = (p.flags & nbt::car::kTelFlagOilValid) != 0 &&
                          p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone;
    const int oilC = oilValid ? (int)(p.oilTempTenthsC / 10) : 48;
    const int rpmLimit = (oilC < 55) ? 3000 : 3500;
    const int rpmVal = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;
    char buf[64];

    drawTextAA(cv, kTelFont22, x0 + 50, colTop + 26, "AQUECENDO MOTOR N20", pal.oilCold);
    snprintf(buf, sizeof(buf), "LIMITE RECOMENDADO: %d RPM", rpmLimit);
    drawTextRightAA(cv, kTelFont16, x0 + w - 50, colTop + 30, buf, pal.textLabel);

    // Oil temp big + 26-seg bar (30..85 C)
    drawTextAA(cv, kTelFont13, x0 + 50, colTop + 82, "TEMPERATURA DO OLEO (META: 75*C)", pal.textMuted);
    if (oilValid) snprintf(buf, sizeof(buf), "%d*C", oilC);
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont52, x0 + 50, colTop + 102, buf, pal.oilCold);
    drawThermalBar(cv, x0 + 50, colTop + 174, w - 100, 26, 26, 4, 7,
                   clampInt(oilC - 30, 0, 55), 55, true, pal);
    drawTextAA(cv, kTelFont13, x0 + 50, colTop + 208, "30*C", pal.textMuted);
    drawTextCenterAA(cv, kTelFont13, x0 + w / 2, colTop + 208, "55*C", pal.textMuted);
    drawTextRightAA(cv, kTelFont13, x0 + w - 50, colTop + 208, "85*C", pal.oilIdeal);

    // RPM protection bar
    drawTextAA(cv, kTelFont13, x0 + 50, colTop + 252, "PROTECAO DE GIRO (OLEO FRIO)", pal.textMuted);
    snprintf(buf, sizeof(buf), "%d RPM", rpmVal);
    drawTextRightAA(cv, kTelFont16, x0 + w - 50, colTop + 248, buf, rpmVal > rpmLimit ? pal.oilHot : pal.textPrimary);
    drawSegmentedBar(cv, x0 + 50, colTop + 278, w - 100, 18, 26, 4, 6, rpmVal, rpmLimit, 5000, pal);

    drawTextAA(cv, kTelFont13, x0 + 50, colTop + colH - 34,
               "Evite carga alta ate atingir 75*C  |  Gire o knob para pular.", pal.textMuted);
}

// Compute simple deterministic N20 health score (0..100) from live packet + session peaks.
int computeLiveHealthScore(const nbt::car::NbtTelemetryPacket& p, const TelemetryPeakTracker& peaks) {
    int score = 100;
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        const int c = p.oilTempTenthsC / 10;
        if (c >= 128) score -= 22;
        else if (c >= 122) score -= 8;
    }
    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        const int c = p.coolantTempTenthsC / 10;
        if (c >= 118) score -= 25;
        else if (c >= 112) score -= 8;
    }
    if (peaks.hasPeakOil && peaks.peakOilC >= 128) score -= 6;
    if (peaks.hasPeakCoolant && peaks.peakCoolantC >= 118) score -= 6;
    if (score < 0) score = 0;
    if (score > 100) score = 100;
    return score;
}

// Mode 2: 244 x 480 dedicated right sidebar (ZERO clipped text!).
void paintSplitScreen(TelemetryCanvas& cv, const nbt::car::NbtTelemetryPacket& p,
                      const TelemetryPeakTracker& peaks, const Palette& pal) {
    const int pw = 244;
    const int x0 = cv.w - pw;
    if (x0 < 0) return;

    fillRect(cv, x0, 0, cv.w, cv.h, pal.panel);
    fillRect(cv, x0, 0, x0 + 1, cv.h, pal.border);
    drawTopStripe(cv, x0, cv.w, 0, 6, pal);

    // Header fits neatly inside 244 px
    drawMLogoStripes(cv, x0 + 12, 18, 6, 20, 3, 5, pal);
    drawTextAA(cv, kTelFont16, x0 + 44, 17, "M TELEMETRY", pal.textPrimary);
    drawTextRightAA(cv, kTelFont13, cv.w - 12, 42, "F30 N20", pal.textMuted);

    // Drive mode bar below logo
    drawDriveModeBar(cv, x0 + 12, 62, pw - 24, 34, p.driveMode, pal);

    const int cvVal = peaks.dispPowerCv;
    const int nmVal = peaks.dispTorqueNm;
    const int rpmVal = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;
    char buf[32];

    // Power block
    drawTextAA(cv, kTelFont13, x0 + 12, 110, "POTENCIA", pal.textMuted);
    snprintf(buf, sizeof(buf), "PK %d", peaks.peakPowerCv);
    drawTextRightAA(cv, kTelFont13, cv.w - 12, 110, buf, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", cvVal);
    drawTextAA(cv, kTelFont34, x0 + 12, 128, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont16, x0 + 18 + measureTextAA(kTelFont34, buf), 144, "cv", pal.textLabel);
    drawSegmentedBar(cv, x0 + 12, 176, pw - 24, 18, 18, 3, 5, cvVal, peaks.peakPowerCv, peaks.maxPowerCv, pal);

    // Torque block
    drawTextAA(cv, kTelFont13, x0 + 12, 208, "TORQUE", pal.textMuted);
    snprintf(buf, sizeof(buf), "PK %d", peaks.peakTorqueNm);
    drawTextRightAA(cv, kTelFont13, cv.w - 12, 208, buf, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", nmVal);
    drawTextAA(cv, kTelFont34, x0 + 12, 226, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont16, x0 + 18 + measureTextAA(kTelFont34, buf), 242, "Nm", pal.textLabel);
    drawSegmentedBar(cv, x0 + 12, 274, pw - 24, 18, 18, 3, 5, nmVal, peaks.peakTorqueNm, peaks.maxTorqueNm, pal);

    // RPM & gear mini strip
    roundRect(cv, x0 + 12, 308, cv.w - 12, 376, 4, pal.bgBase);
    strokeRect(cv, x0 + 12, 308, cv.w - 12, 376, 1, pal.border);
    snprintf(buf, sizeof(buf), "%d", rpmVal);
    drawTextAA(cv, kTelFont22, x0 + 20, 316, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont13, x0 + 20, 340, "RPM", pal.textMuted);
    const char* gear = (p.flags & nbt::car::kTelFlagGearValid) != 0
        ? nbt::car::gearLabel(p.gearCode, p.driveMode) : "--";
    drawTextRightAA(cv, kTelFont22, cv.w - 20, 316, gear, pal.mLightBlue);
    drawSegmentedBar(cv, x0 + 20, 358, pw - 40, 10, 18, 2, 3, rpmVal, peaks.peakRpm, peaks.maxRpm, pal);

    // Footer cells: Oil & Coolant (compact, zero clipping)
    const int cellY = 390;
    const int cellH = 74;
    const int cellW = (pw - 30) / 2;

    roundRect(cv, x0 + 12, cellY, x0 + 12 + cellW, cellY + cellH, 4, pal.bgBase);
    strokeRect(cv, x0 + 12, cellY, x0 + 12 + cellW, cellY + cellH, 1, pal.border);
    drawTextAA(cv, kTelFont13, x0 + 18, cellY + 8, "OLEO", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone)
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.oilTempTenthsC / 10));
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont22, x0 + 18, cellY + 26, buf, oilColor(p, pal));
    drawTextAA(cv, kTelFont13, x0 + 18, cellY + 52, oilTag(p), oilColor(p, pal));

    const int cx2 = x0 + 18 + cellW;
    roundRect(cv, cx2, cellY, cx2 + cellW, cellY + cellH, 4, pal.bgBase);
    strokeRect(cv, cx2, cellY, cx2 + cellW, cellY + cellH, 1, pal.border);
    drawTextAA(cv, kTelFont13, cx2 + 8, cellY + 8, "AGUA", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone)
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.coolantTempTenthsC / 10));
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont22, cx2 + 8, cellY + 26, buf, coolantColor(p, pal));
    drawTextAA(cv, kTelFont13, cx2 + 8, cellY + 52, "N20", pal.textMuted);
}

// Mode 5: 444 x 426 right native iDrive 6 split window (left 0..835 and top 0..53 remain transparent).
void paintIdriveSplit(TelemetryCanvas& cv, const nbt::car::NbtTelemetryPacket& p,
                      const TelemetryPeakTracker& peaks, uint8_t phasePreview,
                      bool readyOff, const Palette& pal) {
    const int pw = 444;
    const int ph = 426;
    const int x0 = cv.w - pw;
    const int y0 = cv.h - ph;
    if (x0 < 0 || y0 < 0) return;

    fillRect(cv, x0, y0, cv.w, cv.h, pal.panel);
    strokeRect(cv, x0, y0, cv.w, cv.h, 1, pal.border);
    drawTopStripe(cv, x0, cv.w, y0, 6, pal);

    drawMLogoStripes(cv, x0 + 18, y0 + 18, 8, 24, 4, 7, pal);
    drawTextAA(cv, kTelFont22, x0 + 62, y0 + 16, "M TELEMETRY", pal.textPrimary);
    drawTextRightAA(cv, kTelFont13, cv.w - 18, y0 + 22, "F30 N20", pal.textMuted);

    drawDriveModeBar(cv, x0 + 18, y0 + 54, pw - 36, 38, p.driveMode, pal);

    const TelemetryThermalPhase phase = computeThermalPhase(p, readyOff, phasePreview);
    if (phase == kTelPhaseCooldown || phase == kTelPhaseReadyOff) {
        const bool isReady = (phase == kTelPhaseReadyOff);
        const int cx = x0 + pw / 2;
        const int cy = y0 + 236;
        const uint32_t col = isReady ? pal.oilIdeal : pal.oilAmber;
        const int pct = isReady ? 100 : clampInt((int)(((60 - (int)p.turboCooldownSec) * 100) / 60), 5, 100);
        drawRadialGauge(cv, cx, cy, 78, 26, pct, col, pal.pureWhite, pal);
        char cbuf[32];
        if (isReady) {
            drawTextCenterAA(cv, kTelFont34, cx, cy - 22, "OK", pal.oilIdeal);
            drawTextCenterAA(cv, kTelFont16, cx, cy + 92, "OK PARA DESLIGAR", pal.oilIdeal);
        } else {
            snprintf(cbuf, sizeof(cbuf), "%uS", (unsigned)p.turboCooldownSec);
            drawTextCenterAA(cv, kTelFont34, cx, cy - 22, cbuf, pal.textPrimary);
            drawTextCenterAA(cv, kTelFont16, cx, cy + 92, "COOL-DOWN TURBINA", pal.oilAmber);
        }
        return;
    }

    const int cvVal = peaks.dispPowerCv;
    const int nmVal = peaks.dispTorqueNm;
    const int rpmVal = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;
    char buf[32];

    // Power
    drawTextAA(cv, kTelFont13, x0 + 20, y0 + 108, "POTENCIA", pal.textMuted);
    snprintf(buf, sizeof(buf), "PK %d CV", peaks.peakPowerCv);
    drawTextRightAA(cv, kTelFont13, cv.w - 20, y0 + 108, buf, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", cvVal);
    drawTextAA(cv, kTelFont34, x0 + 20, y0 + 124, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont16, x0 + 28 + measureTextAA(kTelFont34, buf), y0 + 140, "cv", pal.textLabel);
    drawSegmentedBar(cv, x0 + 20, y0 + 170, pw - 40, 20, 24, 3, 6, cvVal, peaks.peakPowerCv, peaks.maxPowerCv, pal);

    // Torque
    drawTextAA(cv, kTelFont13, x0 + 20, y0 + 204, "TORQUE", pal.textMuted);
    snprintf(buf, sizeof(buf), "PK %d NM", peaks.peakTorqueNm);
    drawTextRightAA(cv, kTelFont13, cv.w - 20, y0 + 204, buf, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", nmVal);
    drawTextAA(cv, kTelFont34, x0 + 20, y0 + 220, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont16, x0 + 28 + measureTextAA(kTelFont34, buf), y0 + 236, "Nm", pal.textLabel);
    drawSegmentedBar(cv, x0 + 20, y0 + 266, pw - 40, 20, 24, 3, 6, nmVal, peaks.peakTorqueNm, peaks.maxTorqueNm, pal);

    // RPM strip
    snprintf(buf, sizeof(buf), "%d RPM", rpmVal);
    drawTextAA(cv, kTelFont16, x0 + 20, y0 + 300, buf, pal.textPrimary);
    const char* gear = (p.flags & nbt::car::kTelFlagGearValid) != 0
        ? nbt::car::gearLabel(p.gearCode, p.driveMode) : "--";
    drawTextRightAA(cv, kTelFont22, cv.w - 20, y0 + 298, gear, pal.mLightBlue);
    drawSegmentedBar(cv, x0 + 20, y0 + 328, pw - 40, 14, 28, 2, 4, rpmVal, peaks.peakRpm, peaks.maxRpm, pal);

    // Footer: Oil / Coolant / Speed
    const int fy = y0 + 354;
    const int fh = 58;
    const int fw = (pw - 52) / 3;
    roundRect(cv, x0 + 18, fy, x0 + 18 + fw, fy + fh, 4, pal.bgBase);
    strokeRect(cv, x0 + 18, fy, x0 + 18 + fw, fy + fh, 1, pal.border);
    drawTextAA(cv, kTelFont13, x0 + 26, fy + 6, "OLEO", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone)
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.oilTempTenthsC / 10));
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont22, x0 + 26, fy + 24, buf, oilColor(p, pal));

    const int x2 = x0 + 26 + fw;
    roundRect(cv, x2, fy, x2 + fw, fy + fh, 4, pal.bgBase);
    strokeRect(cv, x2, fy, x2 + fw, fy + fh, 1, pal.border);
    drawTextAA(cv, kTelFont13, x2 + 8, fy + 6, "AGUA", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone)
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.coolantTempTenthsC / 10));
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont22, x2 + 8, fy + 24, buf, coolantColor(p, pal));

    const int x3 = x2 + 8 + fw;
    roundRect(cv, x3, fy, x3 + fw, fy + fh, 4, pal.bgBase);
    strokeRect(cv, x3, fy, x3 + fw, fy + fh, 1, pal.border);
    drawTextAA(cv, kTelFont13, x3 + 8, fy + 6, "KM/H", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagSpeedValid) != 0)
        snprintf(buf, sizeof(buf), "%d", (int)(p.speedKmhTenths / 10));
    else snprintf(buf, sizeof(buf), "--");
    drawTextAA(cv, kTelFont22, x3 + 8, fy + 24, buf, pal.textPrimary);
}

// Mode 3: 470 x 54 floating HUD pill at x = cv.w - 486, y = 16 (strictly inside [794..1263] x [16..69]).
void paintHudPill(TelemetryCanvas& cv, const nbt::car::NbtTelemetryPacket& p,
                  const TelemetryPeakTracker& peaks, uint8_t phasePreview,
                  bool readyOff, const Palette& pal) {
    const int pw = 470;
    const int ph = 54;
    const int x0 = cv.w - 486;
    const int y0 = 16;
    if (x0 < 0 || y0 + ph > cv.h) return;

    roundRect(cv, x0, y0, x0 + pw, y0 + ph, 4, pal.panelAlpha);
    strokeRect(cv, x0, y0, x0 + pw, y0 + ph, 1, pal.borderBlue);
    fillRect(cv, x0 + 2, y0 + 2, x0 + 5, y0 + ph - 2, pal.mLightBlue);
    fillRect(cv, x0 + 5, y0 + 2, x0 + 8, y0 + ph - 2, pal.mDarkBlue);
    fillRect(cv, x0 + 8, y0 + 2, x0 + 11, y0 + ph - 2, pal.mRed);

    const TelemetryThermalPhase phase = computeThermalPhase(p, readyOff, phasePreview);
    char buf[64];
    if (phase == kTelPhaseCooldown) {
        snprintf(buf, sizeof(buf), "COOL-DOWN %us  |  Mantenha em P", (unsigned)p.turboCooldownSec);
        drawTextAA(cv, kTelFont16, x0 + 22, y0 + 16, buf, pal.oilAmber);
        return;
    }
    if (phase == kTelPhaseReadyOff) {
        drawTextAA(cv, kTelFont16, x0 + 22, y0 + 16, "OK PARA DESLIGAR O MOTOR", pal.oilIdeal);
        return;
    }

    const int cvVal = peaks.dispPowerCv;
    const int nmVal = peaks.dispTorqueNm;
    const char* modeLbl = nbt::car::driveModeLabel(p.driveMode);
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        snprintf(buf, sizeof(buf), "%d cv  |  %d Nm  |  %d*C", cvVal, nmVal, (int)(p.oilTempTenthsC / 10));
    } else {
        snprintf(buf, sizeof(buf), "%d cv  |  %d Nm  |  --*C", cvVal, nmVal);
    }
    drawTextAA(cv, kTelFont22, x0 + 22, y0 + 14, buf, pal.textPrimary);
    drawTextRightAA(cv, kTelFont13, x0 + pw - 16, y0 + 19, modeLbl, pal.mLightBlue);
}

// Cockpit Page 0: PERFORMANCE (matches docs/assets/screen-1-performance.png)
void drawCockpitPerformance(TelemetryCanvas& cv, int x0, int w, int colTop, int colH,
                            const nbt::car::NbtTelemetryPacket& p,
                            const TelemetryPeakTracker& peaks, const Palette& pal) {
    char buf[32];
    const int rpmVal = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;
    const int spdVal = (p.flags & nbt::car::kTelFlagSpeedValid) != 0 ? (int)(p.speedKmhTenths / 10) : 0;
    const int cvVal  = peaks.dispPowerCv;
    const int nmVal  = peaks.dispTorqueNm;

    // Top RPM band (full width)
    const int topY = colTop;
    const int topH = 122;
    roundRect(cv, x0 + 24, topY, x0 + w - 24, topY + topH, 4, pal.card);
    strokeRect(cv, x0 + 24, topY, x0 + w - 24, topY + topH, 1, pal.border);

    snprintf(buf, sizeof(buf), "%d", rpmVal);
    drawTextAA(cv, kTelFont52, x0 + 44, topY + 6, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont16, x0 + 52 + measureTextAA(kTelFont52, buf), topY + 26, "RPM", pal.textMuted);

    const char* gear = (p.flags & nbt::car::kTelFlagGearValid) != 0
        ? nbt::car::gearLabel(p.gearCode, p.driveMode) : "--";
    drawTextCenterAA(cv, kTelFont52, x0 + w / 2, topY + 6, gear,
                     (p.driveMode == nbt::car::kDriveModeSport || p.driveMode == nbt::car::kDriveModeSportPlus)
                         ? pal.mRed : pal.mLightBlue);
    drawTextCenterAA(cv, kTelFont13, x0 + w / 2, topY + 60, "ZF8", pal.textMuted);

    snprintf(buf, sizeof(buf), "%d", spdVal);
    drawTextRightAA(cv, kTelFont52, x0 + w - 102, topY + 6, buf, pal.textPrimary);
    drawTextRightAA(cv, kTelFont16, x0 + w - 44, topY + 26, "km/h", pal.textMuted);
    drawSegmentedBar(cv, x0 + 44, topY + 78, w - 88, 22, 36, 4, 7, rpmVal, peaks.peakRpm, peaks.maxRpm, pal);
    drawTextAA(cv, kTelFont13, x0 + 44, topY + 103, "0", pal.textMuted);
    drawTextRightAA(cv, kTelFont13, x0 + w - 44, topY + 103, "7 x1000", pal.mRed);

    // Lower row: Left = Power + Torque, Right = Boost Radial + Oil/Coolant
    const int botY = topY + topH + 14;
    const int botH = colH - topH - 14;
    const int leftW = (w - 62) * 58 / 100;
    const int rightX = x0 + 38 + leftW;
    const int rightW = (w - 62) - leftW;

    // Power + Torque Card
    roundRect(cv, x0 + 24, botY, x0 + 24 + leftW, botY + botH, 4, pal.card);
    strokeRect(cv, x0 + 24, botY, x0 + 24 + leftW, botY + botH, 1, pal.border);

    drawTextAA(cv, kTelFont13, x0 + 42, botY + 14, "POTENCIA", pal.textMuted);
    snprintf(buf, sizeof(buf), "pk %d cv", peaks.peakPowerCv);
    drawTextRightAA(cv, kTelFont13, x0 + 6 + leftW, botY + 14, buf, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", cvVal);
    drawTextAA(cv, kTelFont34, x0 + 42, botY + 32, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont16, x0 + 48 + measureTextAA(kTelFont34, buf), botY + 46, "cv", pal.textLabel);
    drawSegmentedBar(cv, x0 + 42, botY + 78, leftW - 36, 22, 24, 3, 6, cvVal, peaks.peakPowerCv, peaks.maxPowerCv, pal);

    drawTextAA(cv, kTelFont13, x0 + 42, botY + 128, "TORQUE", pal.textMuted);
    snprintf(buf, sizeof(buf), "pk %d Nm", peaks.peakTorqueNm);
    drawTextRightAA(cv, kTelFont13, x0 + 6 + leftW, botY + 128, buf, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", nmVal);
    drawTextAA(cv, kTelFont34, x0 + 42, botY + 146, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont16, x0 + 48 + measureTextAA(kTelFont34, buf), botY + 160, "Nm", pal.textLabel);
    drawSegmentedBar(cv, x0 + 42, botY + 192, leftW - 36, 22, 24, 3, 6, nmVal, peaks.peakTorqueNm, peaks.maxTorqueNm, pal);

    // Right top: Boost Radial (128 px) | Right bottom: Oil + Coolant
    const int thH = 122;
    const int boH = botH - thH - 12;
    roundRect(cv, rightX, botY, rightX + rightW, botY + boH, 4, pal.card);
    strokeRect(cv, rightX, botY, rightX + rightW, botY + boH, 1, pal.border);
    drawRadialGauge(cv, rightX + 76, botY + boH / 2 + 4, 48, 22,
                    (p.flags & nbt::car::kTelFlagBoostValid) != 0 ? clampInt((p.boostMbar + 600) / 18, 0, 100) : 0,
                    pal.mLightBlue, pal.pureWhite, pal);
    drawTextCenterAA(cv, kTelFont13, rightX + 76, botY + boH / 2 - 14, "BOOST", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagBoostValid) != 0 && p.boostMbar != (int16_t)nbt::car::kTelemetryBoostNone)
        snprintf(buf, sizeof(buf), "%.2f", p.boostMbar / 1000.0);
    else snprintf(buf, sizeof(buf), "--");
    drawTextCenterAA(cv, kTelFont22, rightX + 76, botY + boH / 2 + 2, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont13, rightX + 148, botY + 26, "DME / HSFZ", pal.textMuted);
    drawTextAA(cv, kTelFont16, rightX + 148, botY + 52, "bar rel.", pal.textLabel);

    const int thY = botY + boH + 12;
    roundRect(cv, rightX, thY, rightX + rightW, thY + thH, 4, pal.card);
    strokeRect(cv, rightX, thY, rightX + rightW, thY + thH, 1, pal.border);

    drawTextAA(cv, kTelFont13, rightX + 16, thY + 12, "OLEO N20", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        const int oilC = (int)(p.oilTempTenthsC / 10);
        snprintf(buf, sizeof(buf), "%d*C", oilC);
        drawTextRightAA(cv, kTelFont22, rightX + rightW - 16, thY + 6, buf, oilColor(p, pal));
        drawThermalBar(cv, rightX + 16, thY + 38, rightW - 32, 16, 18, 3, 5, clampInt(oilC - 40, 0, 100), 100, false, pal);
    } else {
        drawTextRightAA(cv, kTelFont22, rightX + rightW - 16, thY + 6, "--*C", pal.textMuted);
        drawThermalBar(cv, rightX + 16, thY + 38, rightW - 32, 16, 18, 3, 5, 0, 100, false, pal);
    }

    drawTextAA(cv, kTelFont13, rightX + 16, thY + 68, "AGUA / ARREFEC.", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        const int coolC = (int)(p.coolantTempTenthsC / 10);
        snprintf(buf, sizeof(buf), "%d*C", coolC);
        drawTextRightAA(cv, kTelFont22, rightX + rightW - 16, thY + 62, buf, coolantColor(p, pal));
        drawThermalBar(cv, rightX + 16, thY + 94, rightW - 32, 16, 18, 3, 5, clampInt(coolC - 40, 0, 90), 90, false, pal);
    } else {
        drawTextRightAA(cv, kTelFont22, rightX + rightW - 16, thY + 62, "--*C", pal.textMuted);
        drawThermalBar(cv, rightX + 16, thY + 94, rightW - 32, 16, 18, 3, 5, 0, 90, false, pal);
    }
}

// Cockpit Page 1: CHASSI & MOTOR (matches docs/assets/screen-2-chassis.png)
void drawCockpitChassis(TelemetryCanvas& cv, int x0, int w, int colTop, int colH,
                        const nbt::car::NbtTelemetryPacket& p, const Palette& pal) {
    char buf[40];
    const int cw = (w - 72) / 3;

    // Col 1: Oil Pressure + Rail HPFP
    const int c1 = x0 + 24;
    roundRect(cv, c1, colTop, c1 + cw, colTop + colH, 4, pal.card);
    strokeRect(cv, c1, colTop, c1 + cw, colTop + colH, 1, pal.border);
    drawTextAA(cv, kTelFont13, c1 + 16, colTop + 14, "PRESSAO DO OLEO", pal.textMuted);
    const bool opOk = (p.flags & nbt::car::kTelFlagOilPressValid) != 0 && p.oilPressureKpa > 0;
    const int opPct = opOk ? clampInt((int)(p.oilPressureKpa / 6), 0, 100) : 0;
    drawRadialGauge(cv, c1 + cw / 2, colTop + 148, 72, 26, opPct, pal.mLightBlue, pal.pureWhite, pal);
    if (opOk) snprintf(buf, sizeof(buf), "%.1f", p.oilPressureKpa / 100.0);
    else snprintf(buf, sizeof(buf), "--");
    drawTextCenterAA(cv, kTelFont34, c1 + cw / 2, colTop + 122, buf, pal.textPrimary);
    drawTextCenterAA(cv, kTelFont13, c1 + cw / 2, colTop + 164, "bar", pal.textMuted);

    drawTextAA(cv, kTelFont13, c1 + 16, colTop + 266, "RAIL HPFP (COMBUST.)", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagRailPressValid) != 0 && p.railPressureBar > 0)
        snprintf(buf, sizeof(buf), "%u bar", (unsigned)p.railPressureBar);
    else snprintf(buf, sizeof(buf), "-- bar");
    drawTextRightAA(cv, kTelFont22, c1 + cw - 16, colTop + 290, buf, pal.textPrimary);
    drawSegmentedBar(cv, c1 + 16, colTop + 324, cw - 32, 18, 20, 3, 5,
                     (p.flags & nbt::car::kTelFlagRailPressValid) != 0 ? (int)p.railPressureBar : 0, 0, 200, pal);

    // Col 2: F30 Chassis + 4 Tires
    const int c2 = c1 + cw + 12;
    roundRect(cv, c2, colTop, c2 + cw, colTop + colH, 4, pal.card);
    strokeRect(cv, c2, colTop, c2 + cw, colTop + colH, 1, pal.border);
    drawTextAA(cv, kTelFont13, c2 + 16, colTop + 14, "CHASSI F30 / PNEUS", pal.textMuted);
    const char* tMode = (p.flags & nbt::car::kTelFlagTpmsRdcValid) != 0 ? "RDC" :
                        ((p.flags & nbt::car::kTelFlagRpaValid) != 0 ? "RPA" : "S/ LEIT.");
    drawTextRightAA(cv, kTelFont13, c2 + cw - 16, colTop + 14, tMode, pal.mLightBlue);

    // Simple sleek car body outline in center
    const int bx = c2 + cw / 2;
    roundRect(cv, bx - 28, colTop + 96, bx + 28, colTop + 286, 16, pal.bgBase);
    strokeRect(cv, bx - 28, colTop + 96, bx + 28, colTop + 286, 2, pal.borderBlue);
    const int wy[2] = { colTop + 114, colTop + 234 };
    const char* wlbl[4] = { "DE", "DD", "TE", "TD" };
    for (int i = 0; i < 4; ++i) {
        const bool isRight = (i == 1 || i == 3);
        const int row = i / 2;
        const int tx = isRight ? (bx + 42) : (c2 + 16);
        const int ty = wy[row];
        const int tw = cw / 2 - 58;
        roundRect(cv, tx, ty, tx + tw, ty + 66, 4, pal.bgBase);
        strokeRect(cv, tx, ty, tx + tw, ty + 66, 1, pal.border);
        drawTextAA(cv, kTelFont13, tx + 8, ty + 6, wlbl[i], pal.textMuted);
        if ((p.flags & nbt::car::kTelFlagTpmsRdcValid) != 0 && p.tireKpa[i] > 0) {
            const int psi10 = (int)nbt::car::kpaToPsiTenths(p.tireKpa[i]);
            snprintf(buf, sizeof(buf), "%d.%d", psi10 / 10, psi10 % 10);
            drawTextAA(cv, kTelFont22, tx + 8, ty + 24, buf, pal.textPrimary);
            drawTextAA(cv, kTelFont13, tx + 8, ty + 48, "psi", pal.oilIdeal);
        } else if ((p.flags & nbt::car::kTelFlagRpaValid) != 0) {
            drawTextAA(cv, kTelFont22, tx + 8, ty + 24, "OK", pal.oilIdeal);
            drawTextAA(cv, kTelFont13, tx + 8, ty + 48, "RPA", pal.oilIdeal);
        } else {
            drawTextAA(cv, kTelFont22, tx + 8, ty + 24, "--", pal.textMuted);
        }
        // Wheel green/muted indicator pill
        const int wx = isRight ? (bx + 30) : (bx - 36);
        fillRect(cv, wx, ty + 14, wx + 6, ty + 52, pal.oilIdeal);
    }
    drawTextCenterAA(cv, kTelFont13, bx, colTop + 324,
                     ((p.flags & nbt::car::kTelFlagRpaValid) != 0 && (p.flags & nbt::car::kTelFlagTpmsRdcValid) == 0)
                         ? "RPA ATIVO (DSC F30)" : "MONITORAMENTO PASSIVO F30",
                     pal.textMuted);

    // Col 3: G-Meter 2D + Fuel + Battery
    const int c3 = c2 + cw + 12;
    roundRect(cv, c3, colTop, c3 + cw, colTop + colH, 4, pal.card);
    strokeRect(cv, c3, colTop, c3 + cw, colTop + colH, 1, pal.border);
    drawTextAA(cv, kTelFont13, c3 + 16, colTop + 14, "G-METER NATIVO BMW", pal.textMuted);
    drawGMeter2D(cv, c3 + 82, colTop + 124, 62, p, pal);
    const bool gfOk = (p.flags & nbt::car::kTelFlagGForceValid) != 0 &&
                      p.gLatMilli != (int16_t)nbt::car::kTelemetryGForceNone &&
                      p.gLonMilli != (int16_t)nbt::car::kTelemetryGForceNone;
    drawTextAA(cv, kTelFont13, c3 + 160, colTop + 82, "LAT", pal.textMuted);
    if (gfOk) snprintf(buf, sizeof(buf), "%+.2f G", p.gLatMilli / 1000.0);
    else snprintf(buf, sizeof(buf), "-- G");
    drawTextRightAA(cv, kTelFont16, c3 + cw - 16, colTop + 98, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont13, c3 + 160, colTop + 132, "LON", pal.textMuted);
    if (gfOk) snprintf(buf, sizeof(buf), "%+.2f G", p.gLonMilli / 1000.0);
    else snprintf(buf, sizeof(buf), "-- G");
    drawTextRightAA(cv, kTelFont16, c3 + cw - 16, colTop + 148, buf, pal.textPrimary);

    drawTextAA(cv, kTelFont13, c3 + 16, colTop + 220, "TANQUE / AUTONOMIA", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagFuelValid) != 0)
        snprintf(buf, sizeof(buf), "%u L / %u km", (unsigned)p.fuelLiters, (unsigned)p.rangeKm);
    else snprintf(buf, sizeof(buf), "-- L / -- km");
    drawTextRightAA(cv, kTelFont16, c3 + cw - 16, colTop + 216, buf, pal.textPrimary);
    drawSegmentedBar(cv, c3 + 16, colTop + 246, cw - 32, 16, 18, 3, 5,
                     (p.flags & nbt::car::kTelFlagFuelValid) != 0 ? (int)p.fuelLiters : 0, 0, 60, pal);

    drawTextAA(cv, kTelFont13, c3 + 16, colTop + 292, "BATERIA AGM / EXT", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagVoltageValid) != 0 && p.batteryMv > 0)
        snprintf(buf, sizeof(buf), "%.1f V", p.batteryMv / 1000.0);
    else snprintf(buf, sizeof(buf), "-- V");
    drawTextAA(cv, kTelFont22, c3 + 16, colTop + 314, buf, pal.oilIdeal);
    if ((p.flags & nbt::car::kTelFlagOutsideValid) != 0 && p.outsideTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        snprintf(buf, sizeof(buf), "EXT %d*C", (int)(p.outsideTempTenthsC / 10));
        drawTextRightAA(cv, kTelFont16, c3 + cw - 16, colTop + 318, buf, pal.textLabel);
    }
}

// Cockpit Page 2: DIAGNOSTICO & SAUDE N20 (matches docs/assets/screen-3-diagnostics.png)
void drawCockpitDiagnostics(TelemetryCanvas& cv, int x0, int w, int colTop, int colH,
                            const nbt::car::NbtTelemetryPacket& p,
                            const TelemetryPeakTracker& peaks, const Palette& pal) {
    char buf[64];
    const int cw = (w - 72) / 3;
    const int score = computeLiveHealthScore(p, peaks);
    const uint32_t sCol = (score >= 85) ? pal.oilIdeal : ((score >= 60) ? pal.oilAmber : pal.oilHot);
    const char* sLbl = (score >= 85) ? "SAUDAVEL" : ((score >= 60) ? "ATENCAO" : "CRITICO");

    // Col 1: Health Score Radial + Subsystems
    const int c1 = x0 + 24;
    roundRect(cv, c1, colTop, c1 + cw, colTop + colH, 4, pal.card);
    strokeRect(cv, c1, colTop, c1 + cw, colTop + colH, 1, pal.border);
    drawTextAA(cv, kTelFont13, c1 + 16, colTop + 14, "SAUDE DO N20", pal.textMuted);
    drawTextRightAA(cv, kTelFont13, c1 + cw - 16, colTop + 14, "PASSIVO", pal.oilIdeal);

    drawRadialGauge(cv, c1 + cw / 2, colTop + 124, 68, 28, score, sCol, pal.pureWhite, pal);
    snprintf(buf, sizeof(buf), "%d", score);
    drawTextCenterAA(cv, kTelFont34, c1 + cw / 2, colTop + 98, buf, sCol);
    drawTextCenterAA(cv, kTelFont13, c1 + cw / 2, colTop + 138, sLbl, sCol);

    const char* subs[4] = { "Termico N20", "Eletrica AGM", "Pneus & Chassi", "DME / Pressao" };
    for (int i = 0; i < 4; ++i) {
        const int ry = colTop + 216 + i * 38;
        roundRect(cv, c1 + 14, ry, c1 + cw - 14, ry + 32, 4, pal.bgBase);
        fillCircle(cv, c1 + 26, ry + 16, 4, sCol);
        drawTextAA(cv, kTelFont13, c1 + 38, ry + 8, subs[i], pal.textLabel);
        if (i == 0 && (p.flags & nbt::car::kTelFlagOilValid) != 0)
            snprintf(buf, sizeof(buf), "%d*C", (int)(p.oilTempTenthsC / 10));
        else if (i == 1 && (p.flags & nbt::car::kTelFlagVoltageValid) != 0)
            snprintf(buf, sizeof(buf), "%.1fV", p.batteryMv / 1000.0);
        else snprintf(buf, sizeof(buf), "OK");
        drawTextRightAA(cv, kTelFont13, c1 + cw - 24, ry + 8, buf, sCol);
    }

    // Col 2: Intelligent Alerts
    const int c2 = c1 + cw + 12;
    roundRect(cv, c2, colTop, c2 + cw, colTop + colH, 4, pal.card);
    strokeRect(cv, c2, colTop, c2 + cw, colTop + colH, 1, pal.border);
    drawTextAA(cv, kTelFont13, c2 + 16, colTop + 14, "ALERTAS INTELIGENTES", pal.textMuted);

    const char* titles[4] = { "Termostatica N20", "Protecao Oleo Frio", "Bateria AGM / IBS", "Logger Local Seguro" };
    const char* details[4] = {
        "Faixa normal: 80-108*C agua",
        "Evitar >3500 RPM abaixo de 75*C",
        "Leitura passiva sem escrita",
        "RAM -> /mnt/share/aa-logs"
    };
    for (int i = 0; i < 4; ++i) {
        const int ay = colTop + 48 + i * 78;
        roundRect(cv, c2 + 14, ay, c2 + cw - 14, ay + 66, 4, pal.bgBase);
        fillRect(cv, c2 + 14, ay, c2 + 18, ay + 66, pal.oilIdeal);
        drawTextAA(cv, kTelFont16, c2 + 28, ay + 12, titles[i], pal.textPrimary);
        drawTextAA(cv, kTelFont13, c2 + 28, ay + 38, details[i], pal.textMuted);
    }

    // Col 3: Session Peaks & Stats
    const int c3 = c2 + cw + 12;
    roundRect(cv, c3, colTop, c3 + cw, colTop + colH, 4, pal.card);
    strokeRect(cv, c3, colTop, c3 + cw, colTop + colH, 1, pal.border);
    drawTextAA(cv, kTelFont13, c3 + 16, colTop + 14, "PICOS DA SESSAO", pal.textMuted);

    const int py1 = colTop + 48;
    roundRect(cv, c3 + 14, py1, c3 + cw / 2 - 4, py1 + 92, 4, pal.bgBase);
    drawTextAA(cv, kTelFont13, c3 + 24, py1 + 10, "PICO OLEO", pal.textMuted);
    if (peaks.hasPeakOil) snprintf(buf, sizeof(buf), "%d*C", peaks.peakOilC);
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont34, c3 + 24, py1 + 36, buf, pal.oilIdeal);

    roundRect(cv, c3 + cw / 2 + 4, py1, c3 + cw - 14, py1 + 92, 4, pal.bgBase);
    drawTextAA(cv, kTelFont13, c3 + cw / 2 + 14, py1 + 10, "PICO AGUA", pal.textMuted);
    if (peaks.hasPeakCoolant) snprintf(buf, sizeof(buf), "%d*C", peaks.peakCoolantC);
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont34, c3 + cw / 2 + 14, py1 + 36, buf, pal.oilIdeal);

    const int py2 = py1 + 106;
    roundRect(cv, c3 + 14, py2, c3 + cw - 14, py2 + 92, 4, pal.bgBase);
    drawTextAA(cv, kTelFont13, c3 + 24, py2 + 10, "PICO POTENCIA / TORQUE", pal.textMuted);
    snprintf(buf, sizeof(buf), "%d cv  /  %d Nm", peaks.peakPowerCv, peaks.peakTorqueNm);
    drawTextAA(cv, kTelFont22, c3 + 24, py2 + 40, buf, pal.textPrimary);

    const int py3 = py2 + 106;
    roundRect(cv, c3 + 14, py3, c3 + cw - 14, py3 + 92, 4, pal.bgBase);
    drawTextAA(cv, kTelFont13, c3 + 24, py3 + 10, "PICO RPM", pal.textMuted);
    snprintf(buf, sizeof(buf), "%d RPM", peaks.peakRpm);
    drawTextAA(cv, kTelFont22, c3 + 24, py3 + 40, buf, pal.mLightBlue);
}

// Mode 4: 100% opaque Full-Screen M Performance Cockpit (1280x480 native, or 1208x480 leaving left 72px AA rail clear).
void paintFullCockpit(TelemetryCanvas& cv, const nbt::car::NbtTelemetryPacket& p,
                      const TelemetryPeakTracker& peaks, bool aaActive,
                      uint8_t page, uint8_t phasePreview, bool readyOff, const Palette& pal) {
    const int x0 = aaActive ? 72 : 0;
    const int w = cv.w - x0;
    if (w <= 0) return;

    // 100% opaque base fills entire cockpit (zero bleed-through of Waze/Spotify/iDrive!)
    fillRect(cv, x0, 0, cv.w, cv.h, pal.panel);
    if (aaActive) fillRect(cv, x0, 0, x0 + 1, cv.h, pal.border);
    drawTopStripe(cv, x0, cv.w, 0, 8, pal);

    // Header row
    drawMLogoStripes(cv, x0 + 24, 22, 9, 28, 4, 7, pal);
    drawTextAA(cv, kTelFont22, x0 + 70, 20, "M TELEMETRY", pal.textPrimary);
    drawDriveModeBar(cv, x0 + 260, 18, 250, 36, p.driveMode, pal);

    // Page tabs on the right
    const char* tabLabels[3] = { "1 PERF", "2 CHASSI", "3 DIAG" };
    const int tabW = 92;
    const int tabGap = 8;
    int tx = cv.w - 24 - (3 * tabW + 2 * tabGap);
    for (int i = 0; i < 3; ++i) {
        const bool active = ((int)page == i);
        roundRect(cv, tx, 20, tx + tabW, 52, 4, active ? pal.bgBase : pal.card);
        strokeRect(cv, tx, 20, tx + tabW, 52, 1, active ? pal.mLightBlue : pal.border);
        drawTextCenterAA(cv, kTelFont13, tx + tabW / 2, 28, tabLabels[i], active ? pal.textPrimary : pal.textMuted);
        tx += tabW + tabGap;
    }

    const int colTop = 68;
    const int colH = cv.h - colTop - 16;
    const TelemetryThermalPhase phase = computeThermalPhase(p, readyOff, phasePreview);

    if (page == 0 && (phase == kTelPhaseCooldown || phase == kTelPhaseReadyOff)) {
        drawCooldownView(cv, x0, w, colTop, colH, p, phase == kTelPhaseReadyOff, pal);
    } else if (page == 0 && phase == kTelPhaseWarmup) {
        drawWarmupView(cv, x0, w, colTop, colH, p, pal);
    } else if (page == 1) {
        drawCockpitChassis(cv, x0, w, colTop, colH, p, pal);
    } else if (page == 2) {
        drawCockpitDiagnostics(cv, x0, w, colTop, colH, p, peaks, pal);
    } else {
        drawCockpitPerformance(cv, x0, w, colTop, colH, p, peaks, pal);
    }
}

} // namespace

void telemetryClear(TelemetryCanvas& cv) {
    if (!cv.px || cv.w <= 0 || cv.h <= 0 || cv.stride < cv.w) return;
    for (int y = 0; y < cv.h; ++y) {
        memset(cv.px + (size_t)y * cv.stride, 0, (size_t)cv.w * 4u);
    }
}

void telemetryPaint(TelemetryCanvas& cv,
                    const nbt::car::NbtTelemetryPacket& pkt,
                    const TelemetryPeakTracker& peaks,
                    uint8_t mode,
                    bool aaActive,
                    uint8_t page,
                    uint8_t phasePreview,
                    bool readyOff) {
    telemetryClear(cv);
    if (!cv.px || cv.w <= 0 || cv.h <= 0 || cv.stride < cv.w) return;
    if (mode == (uint8_t)nbt::car::kTelemetryOff ||
        mode == (uint8_t)nbt::car::kTelemetryCoolwalkCard) {
        return;
    }
    const bool night = (pkt.flags & nbt::car::kTelFlagNightMode) != 0;
    const Palette pal = makePalette(night);
    switch (mode) {
        case nbt::car::kTelemetrySplitScreen:
            paintSplitScreen(cv, pkt, peaks, pal);
            break;
        case nbt::car::kTelemetryIdriveSplit:
            paintIdriveSplit(cv, pkt, peaks, phasePreview, readyOff, pal);
            break;
        case nbt::car::kTelemetryHudPill:
            paintHudPill(cv, pkt, peaks, phasePreview, readyOff, pal);
            break;
        case nbt::car::kTelemetryFullCockpit:
            paintFullCockpit(cv, pkt, peaks, aaActive, page, phasePreview, readyOff, pal);
            break;
        default:
            break;
    }
}

} // namespace nbt
