// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#include "telemetry_canvas.hpp"
#include "telemetry_font_aa.hpp"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace nbt {

namespace {

// Browser-faithful palette matching docs/index.html (screen-1..4.png).
// 100% opaque backgrounds on Full Cockpit, AA Split, and iDrive Split (ZERO bleed-through).
// Translucent panelAlpha (0xE8) is used ONLY on the floating HUD Pill.
struct Palette {
    uint32_t bgBase;      // #0B0D10
    uint32_t carbonAlt;   // #11151B (subtle 4x4 diagonal carbon weave)
    uint32_t panel;       // #0B0D10
    uint32_t card;        // #12161B
    uint32_t inner;       // #0B0D10
    uint32_t panelAlpha;  // #12161B alpha 0xE8 (HUD Pill only)
    uint32_t border;      // #1E252E
    uint32_t borderCar;   // #334155
    uint32_t borderBlue;  // #008AC9
    uint32_t borderSoft;  // #355A8A
    uint32_t textPrimary; // #E6EDF3
    uint32_t textLabel;   // #D3E4F2
    uint32_t textMuted;   // #8B98A5
    uint32_t mLightBlue;  // #008AC9
    uint32_t mCyanSoft;   // #38BDF8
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
    uint32_t glass;       // #182230
    uint32_t drlCyan;     // #7CC8F8
    uint32_t shiftGlow;   // #3C0C12 (subtle crimson wash inside RPM zone at shift point)
};

Palette makePalette(bool night) {
    Palette p;
    p.bgBase      = telDimColor(telRgba(0x0B, 0x0D, 0x10, 0xFF), night);
    p.carbonAlt   = telDimColor(telRgba(0x12, 0x16, 0x1D, 0xFF), night);
    p.panel       = telDimColor(telRgba(0x0B, 0x0D, 0x10, 0xFF), night);
    p.card        = telDimColor(telRgba(0x12, 0x16, 0x1B, 0xFF), night);
    p.inner       = telDimColor(telRgba(0x0B, 0x0D, 0x10, 0xFF), night);
    p.panelAlpha  = telDimColor(telRgba(0x12, 0x16, 0x1B, 0xE8), night);
    p.border      = telDimColor(telRgba(0x1E, 0x25, 0x2E, 0xFF), night);
    p.borderCar   = telDimColor(telRgba(0x33, 0x41, 0x55, 0xFF), night);
    p.borderBlue  = telDimColor(telRgba(0x00, 0x8A, 0xC9, 0xFF), night);
    p.borderSoft  = telDimColor(telRgba(0x35, 0x5A, 0x8A, 0xFF), night);
    p.textPrimary = telDimColor(telRgba(0xE6, 0xED, 0xF3, 0xFF), night);
    p.textLabel   = telDimColor(telRgba(0xD3, 0xE4, 0xF2, 0xFF), night);
    p.textMuted   = telDimColor(telRgba(0x8B, 0x98, 0xA5, 0xFF), night);
    p.mLightBlue  = telDimColor(telRgba(0x00, 0x8A, 0xC9, 0xFF), night);
    p.mCyanSoft   = telDimColor(telRgba(0x38, 0xBD, 0xF8, 0xFF), night);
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
    p.glass       = telDimColor(telRgba(0x18, 0x22, 0x30, 0xFF), night);
    p.drlCyan     = telDimColor(telRgba(0x7C, 0xC8, 0xF8, 0xFF), night);
    p.shiftGlow   = telDimColor(telRgba(0x3C, 0x0C, 0x12, 0xFF), night);
    return p;
}

inline int clampInt(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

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

// Subtle 4x4 diagonal carbon weave matching .carbon-bg in docs/index.html.
void fillCarbonBg(TelemetryCanvas& cv, int x0, int y0, int x1, int y1, const Palette& pal) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > cv.w) x1 = cv.w;
    if (y1 > cv.h) y1 = cv.h;
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = cv.px + (size_t)y * cv.stride;
        const int yTile = (y >> 2) & 1;
        for (int x = x0; x < x1; ++x) {
            row[x] = (((x >> 2) + yTile) & 1) ? pal.carbonAlt : pal.bgBase;
        }
    }
}

void roundRect(TelemetryCanvas& cv, int x0, int y0, int x1, int y1, int r, uint32_t c) {
    if (r < 1) {
        fillRect(cv, x0, y0, x1, y1, c);
        return;
    }
    const int w = x1 - x0;
    const int h = y1 - y0;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    fillRect(cv, x0 + r, y0, x1 - r, y1, c);
    fillRect(cv, x0, y0 + r, x0 + r, y1 - r, c);
    fillRect(cv, x1 - r, y0 + r, x1, y1 - r, c);
    const int r2 = r * r;
    for (int dy = 0; dy < r; ++dy) {
        for (int dx = 0; dx < r; ++dx) {
            const int ox = r - dx;
            const int oy = r - dy;
            if (ox * ox + oy * oy > r2) continue;
            putPixel(cv, x0 + dx, y0 + dy, c);
            putPixel(cv, x1 - 1 - dx, y0 + dy, c);
            putPixel(cv, x0 + dx, y1 - 1 - dy, c);
            putPixel(cv, x1 - 1 - dx, y1 - 1 - dy, c);
        }
    }
}

void roundRectBorder(TelemetryCanvas& cv, int x0, int y0, int x1, int y1, int r, int thick,
                     uint32_t borderCol, uint32_t fillCol) {
    if (thick < 1) thick = 1;
    roundRect(cv, x0, y0, x1, y1, r, borderCol);
    const int ir = (r - thick > 0) ? (r - thick) : 0;
    roundRect(cv, x0 + thick, y0 + thick, x1 - thick, y1 - thick, ir, fillCol);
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

void strokeCircle(TelemetryCanvas& cv, int cx, int cy, int r, uint32_t c, bool dashed = false) {
    const int rOuter2 = r * r;
    const int rInner2 = (r - 1) * (r - 1);
    for (int dy = -r; dy <= r; ++dy) {
        const int py = cy + dy;
        if (py < 0 || py >= cv.h) continue;
        for (int dx = -r; dx <= r; ++dx) {
            const int d2 = dx * dx + dy * dy;
            if (d2 <= rOuter2 && d2 >= rInner2) {
                if (dashed && (((dx + dy) & 7) >= 4)) continue;
                putPixel(cv, cx + dx, py, c);
            }
        }
    }
}

void fillLine(TelemetryCanvas& cv, int x0, int y0, int x1, int y1, int thick, uint32_t c) {
    const int dx = x1 - x0;
    const int dy = y1 - y0;
    const int adx = dx < 0 ? -dx : dx;
    const int ady = dy < 0 ? -dy : dy;
    const int steps = adx > ady ? adx : ady;
    if (steps <= 0) {
        fillCircle(cv, x0, y0, thick / 2, c);
        return;
    }
    for (int i = 0; i <= steps; ++i) {
        const int px = x0 + (dx * i) / steps;
        const int py = y0 + (dy * i) / steps;
        if (thick <= 1) putPixel(cv, px, py, c);
        else fillCircle(cv, px, py, thick / 2, c);
    }
}

// --- Anti-aliased 8-bit Segoe UI / Arial Black Font Rendering ---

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

void formatRpm(int rpm, char* out, size_t cap) {
    if (rpm >= 1000) snprintf(out, cap, "%d.%03d", rpm / 1000, rpm % 1000);
    else snprintf(out, cap, "%d", rpm);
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

// Browser-faithful badge pill (e.g. "F30 · N20 STG 1", "DME / HSFZ", "RPA DSC").
void drawTagPill(TelemetryCanvas& cv, int x, int y, const char* text,
                 uint32_t borderCol, uint32_t textCol, const Palette& pal, bool rightAligned = false) {
    const int tw = measureTextAA(kTelFont12, text);
    const int pw = tw + 16;
    const int ph = 22;
    const int px = rightAligned ? (x - pw) : x;
    roundRectBorder(cv, px, y, px + pw, y + ph, 4, 1, borderCol, pal.inner);
    drawTextCenterAA(cv, kTelFont12, px + pw / 2, y + (ph - (int)kTelFont12.lineH) / 2, text, textCol);
}

// Slanted M Tricolore segmented bar (Ice White -> M Light Blue -> M Dark Blue -> M Red + white active tip).
void drawSegmentedBar(TelemetryCanvas& cv, int x0, int y0, int totalW, int barH,
                      int segCount, int gap, int skew,
                      int val, int peakVal, int maxVal,
                      const Palette& pal, bool blueOnly = false) {
    if (segCount < 2 || maxVal <= 0) return;
    const int avail = totalW - skew - gap * (segCount - 1);
    const int segW = avail / segCount;
    if (segW < 2) return;

    int activeIdx = (val > 0) ? ((val * segCount) / maxVal - 1) : -1;
    if (val > 0 && activeIdx < 0) activeIdx = 0;
    if (activeIdx >= segCount) activeIdx = segCount - 1;

    int peakIdx = (peakVal > 0) ? ((peakVal * segCount) / maxVal - 1) : -1;
    if (peakIdx >= segCount) peakIdx = segCount - 1;

    const int redIdx = (segCount * 82) / 100;
    for (int i = 0; i < segCount; ++i) {
        const int sx = x0 + i * (segW + gap);
        const int pct = (i * 100) / (segCount - 1);
        uint32_t col;
        if (i == activeIdx && val > 0) {
            col = pal.pureWhite;
        } else if (i < activeIdx && val > 0) {
            if (blueOnly) {
                col = (pct < 20) ? pal.iceWhite : pal.mLightBlue;
            } else {
                if (pct < 26) col = pal.iceWhite;
                else if (pct < 54) col = pal.mLightBlue;
                else if (pct < 78) col = pal.mMidBlue;
                else col = pal.mRed;
            }
        } else if (i == peakIdx && peakIdx > activeIdx) {
            col = pal.pureWhite;
        } else if (!blueOnly && i >= redIdx) {
            col = pal.segRedOff;
        } else {
            col = pal.segOff;
        }
        slantedQuad(cv, sx, y0, segW, barH, skew, col);
    }
}

void drawGreenBar(TelemetryCanvas& cv, int x0, int y0, int totalW, int barH,
                  int segCount, int gap, int skew,
                  int val, int maxVal, bool withRedTail,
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
            if (withRedTail && pct >= 88) col = pal.oilHot;
            else if (withRedTail && pct >= 76) col = pal.oilAmber;
            else col = pal.oilIdeal;
        } else if (withRedTail && i >= redIdx) col = pal.segRedOff;
        else col = pal.segOff;
        slantedQuad(cv, sx, y0, segW, barH, skew, col);
    }
}

enum RadialMode {
    kRadialMGrad = 0,
    kRadialGreen = 1,
    kRadialRail  = 2
};

// 270-degree segmented radial gauge matching SVG gauges in docs/index.html.
void drawRadialGaugeEx(TelemetryCanvas& cv, int cx, int cy, int radius, int segs,
                       int fracPct, RadialMode mode, int thick, int segLen,
                       const Palette& pal) {
    if (segs < 4) return;
    const int clamped = clampInt(fracPct, 0, 100);
    const int active = (clamped * segs + 50) / 100;
    const double pi = 3.14159265358979;
    const int rIn = radius - segLen + 2;
    const int rOut = radius + 2;
    for (int i = 0; i < segs; ++i) {
        const double deg = 135.0 + (270.0 * i) / (double)(segs - 1);
        const double rad = deg * pi / 180.0;
        const int x0 = cx + (int)(cos(rad) * rIn);
        const int y0 = cy + (int)(sin(rad) * rIn);
        const int x1 = cx + (int)(cos(rad) * rOut);
        const int y1 = cy + (int)(sin(rad) * rOut);
        const int pct = (i * 100) / (segs - 1);
        uint32_t col = pal.segOff;
        if (i == active - 1 && active > 0) {
            col = pal.pureWhite;
        } else if (i < active) {
            if (mode == kRadialGreen) {
                col = pal.oilIdeal;
            } else if (mode == kRadialRail) {
                col = (pct < 18) ? pal.oilHot : ((pct < 55) ? pal.mLightBlue : pal.mMidBlue);
            } else {
                // M gradient for Boost (matching screen-1-performance.png)
                if (pct < 16) col = pal.segOff;
                else if (pct < 34) col = pal.iceWhite;
                else if (pct < 60) col = pal.mLightBlue;
                else if (pct < 82) col = pal.mMidBlue;
                else col = pal.mRed;
            }
        } else if (mode == kRadialMGrad && pct >= 84) {
            col = pal.segRedOff;
        } else if (mode == kRadialRail && pct < 15) {
            col = pal.segRedOff;
        }
        fillLine(cv, x0, y0, x1, y1, thick, col);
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
    if (c <= 108) return pal.oilIdeal;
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
        borderCol = pal.borderSoft; bladeCol = pal.mBlueSoft;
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

    roundRectBorder(cv, x, y, x + w, y + h, 6, 1, borderCol, pal.inner);
    if (tripleBlade) {
        fillRect(cv, x + 2, y + 3, x + 5, y + h - 3, pal.mLightBlue);
        fillRect(cv, x + 5, y + 3, x + 8, y + h - 3, pal.mDarkBlue);
        fillRect(cv, x + 8, y + 3, x + 11, y + h - 3, pal.mRed);
    } else {
        fillRect(cv, x + 2, y + 3, x + 8, y + h - 3, bladeCol);
    }

    drawTextAA(cv, kTelFont13, x + 16, y + (h - (int)kTelFont13.lineH) / 2, name, pal.textPrimary);
    if (w >= 210) {
        const int sxSub = x + 24 + measureTextAA(kTelFont13, name);
        drawTextAA(cv, kTelFont12, sxSub, y + (h - (int)kTelFont12.lineH) / 2, sub, pal.textMuted);
    }

    const int segH = 16;
    const int segW = 6;
    const int segGap = 3;
    const int segSkew = 4;
    const int segTop = y + (h - segH) / 2;
    const int sx = x + w - 10 - (3 * segW + 2 * segGap + segSkew);
    slantedQuad(cv, sx, segTop, segW, segH, segSkew, seg0);
    slantedQuad(cv, sx + segW + segGap, segTop, segW, segH, segSkew, seg1);
    slantedQuad(cv, sx + 2 * (segW + segGap), segTop, segW, segH, segSkew, seg2);
}

void drawGMeter2D(TelemetryCanvas& cv, int cx, int cy, int radius,
                  const nbt::car::NbtTelemetryPacket& p, const Palette& pal) {
    fillCircle(cv, cx, cy, radius, pal.inner);
    strokeCircle(cv, cx, cy, radius, pal.border);
    strokeCircle(cv, cx, cy, (radius * 46) / 56, pal.border);
    strokeCircle(cv, cx, cy, (radius * 29) / 56, pal.segOff, true);
    strokeCircle(cv, cx, cy, (radius * 14) / 56, pal.segOff);
    fillRect(cv, cx - radius + 6, cy, cx + radius - 6, cy + 1, pal.border);
    fillRect(cv, cx, cy - radius + 6, cx + 1, cy + radius - 6, pal.border);

    int gLat = 0, gLon = 0;
    const bool valid = (p.flags & nbt::car::kTelFlagGForceValid) != 0 &&
                       p.gLatMilli != (int16_t)nbt::car::kTelemetryGForceNone &&
                       p.gLonMilli != (int16_t)nbt::car::kTelemetryGForceNone;
    if (valid) {
        gLat = clampInt((int)p.gLatMilli, -1000, 1000);
        gLon = clampInt((int)p.gLonMilli, -1000, 1000);
    }
    const int dx = (gLat * (radius - 10)) / 1000;
    const int dy = (-gLon * (radius - 10)) / 1000;
    fillCircle(cv, cx + dx, cy + dy, 8, pal.pureWhite);
    fillCircle(cv, cx + dx, cy + dy, 6, valid ? pal.mRed : pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, cx, cy + radius - 17, "1.0 G", pal.textMuted);
}

// Contoured BMW F30 top-view silhouette matching screen-2-chassis.png SVG.
void drawF30CarTopView(TelemetryCanvas& cv, int cx, int topY, int carH, const Palette& pal) {
    const int halfMax = 38;
    const int wheelW = 16;
    const int wheelH = 48;

    // 4 thick bright-green rounded tires (front & rear axles)
    const int wyFront = topY + (carH * 38) / 240;
    const int wyRear  = topY + (carH * 162) / 240;
    roundRect(cv, cx - halfMax - 12, wyFront, cx - halfMax - 12 + wheelW, wyFront + wheelH, 4, pal.oilIdeal);
    roundRect(cv, cx + halfMax + 12 - wheelW, wyFront, cx + halfMax + 12, wyFront + wheelH, 4, pal.oilIdeal);
    roundRect(cv, cx - halfMax - 12, wyRear,  cx - halfMax - 12 + wheelW, wyRear + wheelH,  4, pal.oilIdeal);
    roundRect(cv, cx + halfMax + 12 - wheelW, wyRear,  cx + halfMax + 12, wyRear + wheelH,  4, pal.oilIdeal);

    // Tapered body outline row-by-row for smooth BMW F30 silhouette
    for (int i = 0; i < carH; ++i) {
        const double t = (double)i / (double)(carH - 1); // 0=nose, 1=tail
        double hw;
        if (t < 0.14) {
            const double u = t / 0.14;
            hw = 16.0 + 21.0 * sin(u * 1.5708);
        } else if (t < 0.84) {
            hw = 37.0 + 2.0 * sin((t - 0.14) * 3.14159 / 0.70);
        } else {
            const double u = (1.0 - t) / 0.16;
            hw = 18.0 + 19.0 * sin(u * 1.5708);
        }
        const int ihw = (int)(hw + 0.5);
        const int y = topY + i;
        if (i < 3 || i >= carH - 3) {
            fillRect(cv, cx - ihw, y, cx + ihw + 1, y + 1, pal.borderCar);
        } else {
            fillRect(cv, cx - ihw, y, cx + ihw + 1, y + 1, pal.inner);
            fillRect(cv, cx - ihw, y, cx - ihw + 2, y + 1, pal.borderCar);
            fillRect(cv, cx + ihw - 1, y, cx + ihw + 1, y + 1, pal.borderCar);
        }
    }

    // Windshield (blue-rimmed cabin glass)
    const int wsY0 = topY + (carH * 72) / 240;
    const int wsY1 = topY + (carH * 104) / 240;
    roundRectBorder(cv, cx - 28, wsY0, cx + 28, wsY1, 6, 1, pal.mLightBlue, pal.glass);

    // Roof panel
    const int rfY0 = wsY1 + 2;
    const int rfY1 = topY + (carH * 162) / 240;
    roundRectBorder(cv, cx - 26, rfY0, cx + 26, rfY1, 6, 1, pal.border, pal.card);

    // Rear glass
    const int rgY0 = rfY1 + 2;
    const int rgY1 = topY + (carH * 190) / 240;
    roundRectBorder(cv, cx - 24, rgY0, cx + 24, rgY1, 5, 1, pal.borderCar, pal.glass);

    // Cyan Angel-Eye headlights (front) & Red LED tail lights (rear)
    fillLine(cv, cx - 26, topY + 14, cx - 12, topY + 9,  3, pal.drlCyan);
    fillLine(cv, cx + 26, topY + 14, cx + 12, topY + 9,  3, pal.drlCyan);
    fillLine(cv, cx - 25, topY + carH - 10, cx - 11, topY + carH - 8, 3, pal.mRed);
    fillLine(cv, cx + 25, topY + carH - 10, cx + 11, topY + carH - 8, 3, pal.mRed);
}

// Compute deterministic N20 health score (0..100) from live packet, DME extras, and session peaks.
int computeLiveHealthScore(const nbt::car::NbtTelemetryPacket& p,
                           const TelemetryPeakTracker& peaks,
                           const nbt::car::TelemetryExtras* ex) {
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
    if ((p.flags & nbt::car::kTelFlagVoltageValid) != 0 && p.batteryMv > 0u && p.batteryMv < 11800u &&
        (p.flags & nbt::car::kTelFlagRpmValid) != 0 && p.rpm >= 400u) {
        score -= 12;
    }
    if (ex) {
        if (ex->hasDtc && (ex->dtcCount > 0u || ex->milOn)) score -= (ex->milOn ? 25 : 15);
        if (ex->hasLambda && (p.flags & nbt::car::kTelFlagBoostValid) != 0 &&
            p.boostMbar >= 500 && ex->lambdaMilli > 1050u) {
            score -= 20;
        }
        if (ex->hasCylMisfire) {
            uint32_t totalMf = 0u;
            for (int i = 0; i < 4; ++i) totalMf += ex->cylMisfire[i];
            if (totalMf >= 5u) score -= 25;
            else if (totalMf > 0u) score -= 18;
        }
        if (ex->hasCylKnock) {
            int worstKnock = 0;
            for (int i = 0; i < 4; ++i) {
                if ((int)ex->cylKnockTenthsDeg[i] < worstKnock) worstKnock = (int)ex->cylKnockTenthsDeg[i];
            }
            if (worstKnock <= -45) score -= 15;
            else if (worstKnock <= -30) score -= 8;
        }
    }
    if (peaks.hasPeakOil && peaks.peakOilC >= 128) score -= 6;
    if (peaks.hasPeakCoolant && peaks.peakCoolantC >= 118) score -= 6;
    if (score < 0) score = 0;
    if (score > 100) score = 100;
    return score;
}

// Floating rounded toast notification pill at top-center.
void paintToastBanner(TelemetryCanvas& cv, const char* text, uint8_t severity, const Palette& pal) {
    if (!text || !text[0]) return;
    const int pw = 460;
    const int ph = 48;
    const int x0 = (cv.w - pw) / 2;
    const int y0 = 18;
    uint32_t borderCol = pal.mLightBlue;
    if (severity == 1) borderCol = pal.oilIdeal;
    else if (severity == 2) borderCol = pal.oilAmber;
    else if (severity >= 3) borderCol = pal.oilHot;

    roundRectBorder(cv, x0, y0, x0 + pw, y0 + ph, 14, 2, borderCol, pal.bgBase);
    fillRect(cv, x0 + 10, y0 + 11, x0 + 13, y0 + ph - 11, pal.mLightBlue);
    fillRect(cv, x0 + 13, y0 + 11, x0 + 16, y0 + ph - 11, pal.mDarkBlue);
    fillRect(cv, x0 + 16, y0 + 11, x0 + 19, y0 + ph - 11, pal.mRed);
    drawTextCenterAA(cv, kTelFont16, x0 + pw / 2 + 8, y0 + (ph - (int)kTelFont16.lineH) / 2,
                     text, pal.textPrimary);
}

void drawCooldownView(TelemetryCanvas& cv, int x0, int w, int colTop, int colH,
                      const nbt::car::NbtTelemetryPacket& p, bool isReady, const Palette& pal) {
    roundRectBorder(cv, x0 + 16, colTop, x0 + w - 16, colTop + colH, 10, 1,
                    isReady ? pal.oilIdeal : pal.oilAmber, pal.card);

    const int cx = x0 + 16 + (w - 32) / 4;
    const int cy = colTop + colH / 2 + 4;
    const RadialMode rm = isReady ? kRadialGreen : kRadialMGrad;
    const int pct = isReady ? 100 : clampInt((int)(((60 - (int)p.turboCooldownSec) * 100) / 60), 5, 100);
    drawRadialGaugeEx(cv, cx, cy, 88, 28, pct, rm, 6, 15, pal);

    char buf[32];
    if (isReady) {
        drawTextCenterAA(cv, kTelFont38, cx, cy - 26, "OK", pal.oilIdeal);
        drawTextCenterAA(cv, kTelFont13, cx, cy + 20, "LIBERADO", pal.oilIdeal);
    } else {
        snprintf(buf, sizeof(buf), "%uS", (unsigned)p.turboCooldownSec);
        drawTextCenterAA(cv, kTelFont58, cx, cy - 36, buf, pal.textPrimary);
        drawTextCenterAA(cv, kTelFont13, cx, cy + 30, "AGUARDAR EM P", pal.oilAmber);
    }

    const int rx = x0 + w / 2 + 8;
    const int rw = w / 2 - 42;
    drawTextAA(cv, kTelFont20, rx, colTop + 34,
               isReady ? "OK PARA DESLIGAR O MOTOR" : "COOL-DOWN DA TURBINA TD04L",
               isReady ? pal.oilIdeal : pal.textPrimary);
    drawTextAA(cv, kTelFont16, rx, colTop + 72,
               isReady ? "Turbina estabilizada. Pode desligar com seguranca."
                       : "Mantenha em marcha lenta (P) para resfriar o eixo.",
               pal.textLabel);

    const int cyCard = colTop + 122;
    const int cw = (rw - 24) / 3;
    roundRectBorder(cv, rx, cyCard, rx + cw, cyCard + 96, 8, 1, pal.border, pal.inner);
    drawTextAA(cv, kTelFont12, rx + 14, cyCard + 12, "OLEO N20", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone)
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.oilTempTenthsC / 10));
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont26, rx + 14, cyCard + 42, buf, oilColor(p, pal));

    const int c2 = rx + cw + 12;
    roundRectBorder(cv, c2, cyCard, c2 + cw, cyCard + 96, 8, 1, pal.border, pal.inner);
    drawTextAA(cv, kTelFont12, c2 + 14, cyCard + 12, "AGUA N20", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone)
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.coolantTempTenthsC / 10));
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont26, c2 + 14, cyCard + 42, buf, coolantColor(p, pal));

    const int c3 = c2 + cw + 12;
    roundRectBorder(cv, c3, cyCard, c3 + cw, cyCard + 96, 8, 1, pal.border, pal.inner);
    drawTextAA(cv, kTelFont12, c3 + 14, cyCard + 12, "MARCHA LENTA", pal.textMuted);
    snprintf(buf, sizeof(buf), "%u", (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (unsigned)p.rpm : 0u);
    drawTextAA(cv, kTelFont26, c3 + 14, cyCard + 42, buf, pal.textPrimary);

    drawTextAA(cv, kTelFont13, rx, colTop + colH - 36, "Gire o knob ou engate D/R para voltar imediatamente.", pal.textMuted);
}

void drawWarmupView(TelemetryCanvas& cv, int x0, int w, int colTop, int colH,
                    const nbt::car::NbtTelemetryPacket& p, const Palette& pal) {
    roundRectBorder(cv, x0 + 16, colTop, x0 + w - 16, colTop + colH, 10, 1, pal.oilCold, pal.card);

    const bool oilValid = (p.flags & nbt::car::kTelFlagOilValid) != 0 &&
                          p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone;
    const int oilC = oilValid ? (int)(p.oilTempTenthsC / 10) : 48;
    const int rpmLimit = (oilC < 55) ? 3000 : 3500;
    const int rpmVal = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;
    char buf[64];

    drawTextAA(cv, kTelFont20, x0 + 44, colTop + 26, "AQUECIMENTO DO MOTOR N20", pal.textPrimary);
    snprintf(buf, sizeof(buf), "LIMITE %d RPM", rpmLimit);
    drawTagPill(cv, x0 + w - 44, colTop + 26, buf, pal.oilCold, pal.oilCold, pal, true);

    drawTextAA(cv, kTelFont13, x0 + 44, colTop + 82, "OLEO N20 (LIBERA EM 75*C)", pal.textMuted);
    if (oilValid) snprintf(buf, sizeof(buf), "%d*C", oilC);
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont58, x0 + 44, colTop + 100, buf, pal.oilCold);
    if (oilC < 75) {
        drawSegmentedBar(cv, x0 + 44, colTop + 178, w - 88, 24, 26, 4, 7,
                         clampInt(oilC - 30, 0, 55), 0, 55, pal, true);
    } else {
        drawGreenBar(cv, x0 + 44, colTop + 178, w - 88, 24, 26, 4, 7,
                     clampInt(oilC - 30, 0, 55), 55, false, pal);
    }
    drawTextAA(cv, kTelFont12, x0 + 44, colTop + 210, "30*C", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, x0 + w / 2, colTop + 210, "55*C", pal.textMuted);
    drawTextRightAA(cv, kTelFont12, x0 + w - 44, colTop + 210, "85*C", pal.oilIdeal);

    drawTextAA(cv, kTelFont13, x0 + 44, colTop + 252, "PROTECAO DE GIRO (OLEO FRIO)", pal.textMuted);
    char rbuf[24];
    formatRpm(rpmVal, rbuf, sizeof(rbuf));
    snprintf(buf, sizeof(buf), "%s RPM", rbuf);
    drawTextRightAA(cv, kTelFont16, x0 + w - 44, colTop + 248, buf, rpmVal > rpmLimit ? pal.oilHot : pal.textPrimary);
    drawSegmentedBar(cv, x0 + 44, colTop + 280, w - 88, 20, 26, 4, 6, rpmVal, rpmLimit, 5000, pal);

    drawTextAA(cv, kTelFont13, x0 + 44, colTop + colH - 34,
               "Evite carga alta ate atingir 75*C  |  Gire o knob para pular.", pal.textMuted);
}

// Mode 2: 244 x 480 right sidebar (matching screen-4-coolwalk.png aesthetic + live Cool-down view)
void paintSplitScreen(TelemetryCanvas& cv, const nbt::car::NbtTelemetryPacket& p,
                      const TelemetryPeakTracker& peaks, uint8_t phasePreview,
                      bool readyOff, const Palette& pal) {
    const int pw = 244;
    const int x0 = cv.w - pw;
    if (x0 < 0) return;

    fillCarbonBg(cv, x0, 0, cv.w, cv.h, pal);
    fillRect(cv, x0, 0, x0 + 1, cv.h, pal.border);
    drawTopStripe(cv, x0, cv.w, 0, 6, pal);

    drawMLogoStripes(cv, x0 + 12, 18, 6, 20, 3, 5, pal);
    drawTextAA(cv, kTelFont16, x0 + 42, 16, "M TELEMETRY", pal.textPrimary);
    drawTextRightAA(cv, kTelFont12, cv.w - 12, 40, "F30 ~ N20 STG 1", pal.textMuted);

    drawDriveModeBar(cv, x0 + 12, 58, pw - 24, 34, p.driveMode, pal);

    const TelemetryThermalPhase phase = computeThermalPhase(p, readyOff, phasePreview);
    if (phase == kTelPhaseCooldown || phase == kTelPhaseReadyOff) {
        const bool isReady = (phase == kTelPhaseReadyOff);
        const int cx = x0 + pw / 2;
        const int cy = 246;
        const int pct = isReady ? 100 : clampInt((int)(((60 - (int)p.turboCooldownSec) * 100) / 60), 5, 100);
        drawRadialGaugeEx(cv, cx, cy, 70, 24, pct, isReady ? kRadialGreen : kRadialMGrad, 5, 13, pal);
        char cbuf[32];
        if (isReady) {
            drawTextCenterAA(cv, kTelFont38, cx, cy - 22, "OK", pal.oilIdeal);
            drawTextCenterAA(cv, kTelFont13, cx, cy + 88, "OK PARA DESLIGAR", pal.oilIdeal);
            drawTextCenterAA(cv, kTelFont12, cx, cy + 110, "Turbina estabilizada", pal.textMuted);
        } else {
            snprintf(cbuf, sizeof(cbuf), "%uS", (unsigned)p.turboCooldownSec);
            drawTextCenterAA(cv, kTelFont38, cx, cy - 22, cbuf, pal.textPrimary);
            drawTextCenterAA(cv, kTelFont13, cx, cy + 88, "COOL-DOWN TURBINA", pal.oilAmber);
            drawTextCenterAA(cv, kTelFont12, cx, cy + 110, "Aguarde em P", pal.textMuted);
        }
        return;
    }

    const int cvVal = peaks.dispPowerCv;
    const int nmVal = peaks.dispTorqueNm;
    const int rpmVal = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;
    char buf[32];

    // Power
    drawTextAA(cv, kTelFont12, x0 + 12, 104, "POTENCIA", pal.textMuted);
    snprintf(buf, sizeof(buf), "pk %d cv", peaks.tripPeakPowerCv);
    drawTextRightAA(cv, kTelFont12, cv.w - 12, 104, buf, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", cvVal);
    drawTextAA(cv, kTelFont38, x0 + 12, 118, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont16, x0 + 18 + measureTextAA(kTelFont38, buf), 138, "cv", pal.textLabel);
    drawSegmentedBar(cv, x0 + 12, 170, pw - 24, 18, 18, 3, 5, cvVal, peaks.peakPowerCv, peaks.maxPowerCv, pal);

    // Torque
    drawTextAA(cv, kTelFont12, x0 + 12, 202, "TORQUE", pal.textMuted);
    snprintf(buf, sizeof(buf), "pk %d Nm", peaks.tripPeakTorqueNm);
    drawTextRightAA(cv, kTelFont12, cv.w - 12, 202, buf, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", nmVal);
    drawTextAA(cv, kTelFont38, x0 + 12, 216, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont16, x0 + 18 + measureTextAA(kTelFont38, buf), 236, "Nm", pal.textLabel);
    drawSegmentedBar(cv, x0 + 12, 268, pw - 24, 18, 18, 3, 5, nmVal, peaks.peakTorqueNm, peaks.maxTorqueNm, pal);

    // RPM & gear mini card
    roundRectBorder(cv, x0 + 12, 302, cv.w - 12, 372, 8, 1, pal.border, pal.card);
    formatRpm(rpmVal, buf, sizeof(buf));
    drawTextAA(cv, kTelFont20, x0 + 20, 310, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont12, x0 + 20, 336, "RPM", pal.textMuted);
    if (peaks.hasDispBoost) {
        snprintf(buf, sizeof(buf), "%+.2f bar", peaks.dispBoostMbar / 1000.0);
        drawTextRightAA(cv, kTelFont12, cv.w - 20, 336, buf,
                        peaks.dispBoostMbar >= 1100 ? pal.mRed : pal.mCyanSoft);
    }
    const char* gear = (p.flags & nbt::car::kTelFlagGearValid) != 0
        ? nbt::car::gearLabel(p.gearCode, p.driveMode) : "--";
    drawTextRightAA(cv, kTelFont20, cv.w - 20, 310, gear,
                    (p.driveMode == nbt::car::kDriveModeSport || p.driveMode == nbt::car::kDriveModeSportPlus)
                        ? pal.mRed : pal.mLightBlue);
    drawSegmentedBar(cv, x0 + 20, 354, pw - 40, 10, 18, 2, 3, rpmVal, peaks.peakRpm, peaks.maxRpm, pal);

    // Footer cells: Oil & Coolant
    const int cellY = 386;
    const int cellH = 78;
    const int cellW = (pw - 30) / 2;

    roundRectBorder(cv, x0 + 12, cellY, x0 + 12 + cellW, cellY + cellH, 8, 1, pal.border, pal.card);
    drawTextAA(cv, kTelFont12, x0 + 18, cellY + 8, "OLEO", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone)
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.oilTempTenthsC / 10));
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont20, x0 + 18, cellY + 26, buf, oilColor(p, pal));
    drawTextAA(cv, kTelFont12, x0 + 18, cellY + 54, oilTag(p), oilColor(p, pal));

    const int cx2 = x0 + 18 + cellW;
    roundRectBorder(cv, cx2, cellY, cx2 + cellW, cellY + cellH, 8, 1, pal.border, pal.card);
    drawTextAA(cv, kTelFont12, cx2 + 8, cellY + 8, "AGUA", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone)
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.coolantTempTenthsC / 10));
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont20, cx2 + 8, cellY + 26, buf, coolantColor(p, pal));
    drawTextAA(cv, kTelFont12, cx2 + 8, cellY + 54, "N20", pal.textMuted);
}

// Mode 5: 444 x 426 right native iDrive 6 split window (matches screen-4-coolwalk.png!)
void paintIdriveSplit(TelemetryCanvas& cv, const nbt::car::NbtTelemetryPacket& p,
                      const TelemetryPeakTracker& peaks, uint8_t phasePreview,
                      bool readyOff, const Palette& pal) {
    const int pw = 444;
    const int ph = 426;
    const int x0 = cv.w - pw;
    const int y0 = cv.h - ph;
    if (x0 < 0 || y0 < 0) return;

    fillCarbonBg(cv, x0, y0, cv.w, cv.h, pal);
    fillRect(cv, x0, y0, x0 + 1, cv.h, pal.border);
    drawTopStripe(cv, x0, cv.w, y0, 6, pal);

    drawMLogoStripes(cv, x0 + 18, y0 + 16, 8, 22, 4, 6, pal);
    drawTextAA(cv, kTelFont20, x0 + 60, y0 + 13, "M TELEMETRY", pal.textPrimary);
    drawTextRightAA(cv, kTelFont12, cv.w - 18, y0 + 19, "F30 ~ N20 STG 1", pal.textMuted);

    drawDriveModeBar(cv, x0 + 18, y0 + 48, pw - 36, 36, p.driveMode, pal);

    const TelemetryThermalPhase phase = computeThermalPhase(p, readyOff, phasePreview);
    if (phase == kTelPhaseCooldown || phase == kTelPhaseReadyOff) {
        const bool isReady = (phase == kTelPhaseReadyOff);
        const int cx = x0 + pw / 2;
        const int cy = y0 + 236;
        const int pct = isReady ? 100 : clampInt((int)(((60 - (int)p.turboCooldownSec) * 100) / 60), 5, 100);
        drawRadialGaugeEx(cv, cx, cy, 80, 26, pct, isReady ? kRadialGreen : kRadialMGrad, 6, 14, pal);
        char cbuf[32];
        if (isReady) {
            drawTextCenterAA(cv, kTelFont38, cx, cy - 22, "OK", pal.oilIdeal);
            drawTextCenterAA(cv, kTelFont16, cx, cy + 92, "OK PARA DESLIGAR", pal.oilIdeal);
        } else {
            snprintf(cbuf, sizeof(cbuf), "%uS", (unsigned)p.turboCooldownSec);
            drawTextCenterAA(cv, kTelFont38, cx, cy - 22, cbuf, pal.textPrimary);
            drawTextCenterAA(cv, kTelFont16, cx, cy + 92, "COOL-DOWN TURBINA", pal.oilAmber);
        }
        return;
    }

    const int cvVal = peaks.dispPowerCv;
    const int nmVal = peaks.dispTorqueNm;
    const int rpmVal = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;
    char buf[32];

    // Main card box
    roundRectBorder(cv, x0 + 14, y0 + 94, cv.w - 14, y0 + 344, 8, 1, pal.border, pal.card);

    drawTextAA(cv, kTelFont12, x0 + 26, y0 + 104, "POTENCIA", pal.textMuted);
    snprintf(buf, sizeof(buf), "pk %d cv", peaks.tripPeakPowerCv);
    drawTextRightAA(cv, kTelFont12, cv.w - 26, y0 + 104, buf, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", cvVal);
    drawTextAA(cv, kTelFont38, x0 + 26, y0 + 116, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont16, x0 + 32 + measureTextAA(kTelFont38, buf), y0 + 136, "cv", pal.textLabel);
    drawSegmentedBar(cv, x0 + 26, y0 + 168, pw - 52, 18, 22, 3, 6, cvVal, peaks.peakPowerCv, peaks.maxPowerCv, pal);

    drawTextAA(cv, kTelFont12, x0 + 26, y0 + 196, "TORQUE", pal.textMuted);
    snprintf(buf, sizeof(buf), "pk %d Nm", peaks.tripPeakTorqueNm);
    drawTextRightAA(cv, kTelFont12, cv.w - 26, y0 + 196, buf, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", nmVal);
    drawTextAA(cv, kTelFont38, x0 + 26, y0 + 208, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont16, x0 + 32 + measureTextAA(kTelFont38, buf), y0 + 228, "Nm", pal.textLabel);
    drawSegmentedBar(cv, x0 + 26, y0 + 260, pw - 52, 18, 22, 3, 6, nmVal, peaks.peakTorqueNm, peaks.maxTorqueNm, pal);

    // RPM + Boost strip inside card
    formatRpm(rpmVal, buf, sizeof(buf));
    drawTextAA(cv, kTelFont16, x0 + 26, y0 + 288, buf, pal.textPrimary);
    drawTextAA(cv, kTelFont12, x0 + 32 + measureTextAA(kTelFont16, buf), y0 + 292, "RPM", pal.textMuted);
    if (peaks.hasDispBoost) {
        snprintf(buf, sizeof(buf), "%+.2f bar", peaks.dispBoostMbar / 1000.0);
        drawTextCenterAA(cv, kTelFont16, x0 + pw / 2 + 12, y0 + 288, buf,
                         peaks.dispBoostMbar >= 1100 ? pal.mRed : pal.mLightBlue);
    }
    const char* gear = (p.flags & nbt::car::kTelFlagGearValid) != 0
        ? nbt::car::gearLabel(p.gearCode, p.driveMode) : "--";
    drawTextRightAA(cv, kTelFont20, cv.w - 26, y0 + 285, gear,
                    (p.driveMode == nbt::car::kDriveModeSport || p.driveMode == nbt::car::kDriveModeSportPlus)
                        ? pal.mRed : pal.mLightBlue);
    drawSegmentedBar(cv, x0 + 26, y0 + 318, pw - 52, 12, 26, 2, 4, rpmVal, peaks.peakRpm, peaks.maxRpm, pal);

    // Footer: Oil / Coolant / Speed
    const int fy = y0 + 354;
    const int fh = 58;
    const int fw = (pw - 44) / 3;
    roundRectBorder(cv, x0 + 14, fy, x0 + 14 + fw, fy + fh, 8, 1, pal.border, pal.card);
    drawTextAA(cv, kTelFont12, x0 + 24, fy + 7, "OLEO", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone)
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.oilTempTenthsC / 10));
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont20, x0 + 24, fy + 25, buf, oilColor(p, pal));

    const int x2 = x0 + 22 + fw;
    roundRectBorder(cv, x2, fy, x2 + fw, fy + fh, 8, 1, pal.border, pal.card);
    drawTextAA(cv, kTelFont12, x2 + 10, fy + 7, "AGUA", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone)
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.coolantTempTenthsC / 10));
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextAA(cv, kTelFont20, x2 + 10, fy + 25, buf, coolantColor(p, pal));

    const int x3 = x2 + 8 + fw;
    roundRectBorder(cv, x3, fy, x3 + fw, fy + fh, 8, 1, pal.border, pal.card);
    drawTextAA(cv, kTelFont12, x3 + 10, fy + 7, "KM/H", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagSpeedValid) != 0)
        snprintf(buf, sizeof(buf), "%d", (int)(p.speedKmhTenths / 10));
    else snprintf(buf, sizeof(buf), "--");
    drawTextAA(cv, kTelFont20, x3 + 10, fy + 25, buf, pal.textPrimary);
}

// Mode 3: 470 x 54 floating HUD pill strictly inside [794..1263] x [16..69].
void paintHudPill(TelemetryCanvas& cv, const nbt::car::NbtTelemetryPacket& p,
                  const TelemetryPeakTracker& peaks, uint8_t phasePreview,
                  bool readyOff, const Palette& pal) {
    const int pw = 470;
    const int ph = 54;
    const int x0 = cv.w - 486;
    const int y0 = 16;
    if (x0 < 0 || y0 + ph > cv.h) return;

    roundRectBorder(cv, x0, y0, x0 + pw, y0 + ph, 14, 1, pal.borderBlue, pal.panelAlpha);
    fillRect(cv, x0 + 8, y0 + 10, x0 + 11, y0 + ph - 10, pal.mLightBlue);
    fillRect(cv, x0 + 11, y0 + 10, x0 + 14, y0 + ph - 10, pal.mDarkBlue);
    fillRect(cv, x0 + 14, y0 + 10, x0 + 17, y0 + ph - 10, pal.mRed);

    const TelemetryThermalPhase phase = computeThermalPhase(p, readyOff, phasePreview);
    char buf[64];
    if (phase == kTelPhaseCooldown) {
        snprintf(buf, sizeof(buf), "COOL-DOWN %us  |  Mantenha em P", (unsigned)p.turboCooldownSec);
        drawTextAA(cv, kTelFont16, x0 + 26, y0 + 16, buf, pal.oilAmber);
        return;
    }
    if (phase == kTelPhaseReadyOff) {
        drawTextAA(cv, kTelFont16, x0 + 26, y0 + 16, "OK PARA DESLIGAR O MOTOR", pal.oilIdeal);
        return;
    }

    const int cvVal = peaks.dispPowerCv;
    const int nmVal = peaks.dispTorqueNm;
    const char* modeLbl = nbt::car::driveModeLabel(p.driveMode);
    if (peaks.hasDispBoost) {
        if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
            snprintf(buf, sizeof(buf), "%dcv ~ %dNm ~ %+.2fb ~ %d*C", cvVal, nmVal,
                     peaks.dispBoostMbar / 1000.0, (int)(p.oilTempTenthsC / 10));
        } else {
            snprintf(buf, sizeof(buf), "%dcv ~ %dNm ~ %+.2fb ~ --*C", cvVal, nmVal,
                     peaks.dispBoostMbar / 1000.0);
        }
    } else {
        if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
            snprintf(buf, sizeof(buf), "%d cv  ~  %d Nm  ~  %d*C", cvVal, nmVal, (int)(p.oilTempTenthsC / 10));
        } else {
            snprintf(buf, sizeof(buf), "%d cv  ~  %d Nm  ~  --*C", cvVal, nmVal);
        }
    }
    drawTextAA(cv, kTelFont20, x0 + 26, y0 + 13, buf, pal.textPrimary);
    drawTextRightAA(cv, kTelFont12, x0 + pw - 14, y0 + 19, modeLbl, pal.mLightBlue);
}

// Cockpit Page 0: PERFORMANCE (clean motorsport hero gear + crimson shift glow + dual Boost & Oil Pressure radials)
void drawCockpitPerformance(TelemetryCanvas& cv, int x0, int w, int colTop, int colH,
                            const nbt::car::NbtTelemetryPacket& p,
                            const TelemetryPeakTracker& peaks,
                            const nbt::car::TelemetryExtras* ex,
                            const Palette& pal) {
    (void)ex;
    char buf[64];
    const int pad = 16;
    const int gap = 12;
    const int leftW = (w - 2 * pad - gap) * 54 / 100;
    const int lx = x0 + pad;
    const int rightX = lx + leftW + gap;
    const int rightW = (w - 2 * pad - gap) - leftW;

    const int rpmVal = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;
    const int spdVal = (p.flags & nbt::car::kTelFlagSpeedValid) != 0 ? (int)(p.speedKmhTenths / 10) : 0;
    const int cvVal  = peaks.dispPowerCv;
    const int nmVal  = peaks.dispTorqueNm;

    const bool shiftNow = (rpmVal >= 6200);
    const bool sportMode = (p.driveMode == nbt::car::kDriveModeSport || p.driveMode == nbt::car::kDriveModeSportPlus);

    // LEFT UNIFIED CARD: RPM (with shift-glow wash) + Typographic Hero Gear + Speed / Power / Torque
    roundRectBorder(cv, lx, colTop, lx + leftW, colTop + colH, 8, shiftNow ? 2 : 1,
                    shiftNow ? pal.mRed : pal.border, pal.card);

    // Deep crimson shift-glow wash strictly inside the top RPM zone when rpm >= 6200
    if (shiftNow) {
        roundRect(cv, lx + 2, colTop + 2, lx + leftW - 2, colTop + 146, 6, pal.shiftGlow);
        fillRect(cv, lx + 2, colTop + 12, lx + leftW - 2, colTop + 146, pal.shiftGlow);
    }

    const int innerL = lx + 20;
    const int innerR = lx + leftW - 20;
    const int innerW = innerR - innerL;

    // RPM giant value + RPM unit on left; SHIFT! / RED 6.5k badge right-aligned
    formatRpm(rpmVal, buf, sizeof(buf));
    drawTextAA(cv, kTelFont58, innerL, colTop + 12, buf, pal.textPrimary);
    const int rpmEndX = innerL + measureTextAA(kTelFont58, buf) + 8;
    drawTextAA(cv, kTelFont16, rpmEndX, colTop + 44, "RPM", shiftNow ? pal.pureWhite : pal.textMuted);
    if (shiftNow) {
        const int bw = 86;
        roundRect(cv, innerR - bw, colTop + 26, innerR, colTop + 56, 6, pal.mRed);
        drawTextCenterAA(cv, kTelFont16, innerR - bw / 2, colTop + 30, "SHIFT!", pal.pureWhite);
    } else {
        drawTagPill(cv, innerR, colTop + 30, "RED 6.5k", pal.border, pal.textMuted, pal, true);
    }

    // 28 slanted M Tricolore RPM segments (full width)
    drawSegmentedBar(cv, innerL, colTop + 92, innerW, 24, 28, 3, 7, rpmVal, peaks.peakRpm, peaks.maxRpm, pal);
    for (int i = 0; i <= 6; ++i) {
        snprintf(buf, sizeof(buf), "%d", i);
        const int tx = innerL + ((innerW - 24) * i) / 7;
        drawTextAA(cv, kTelFont12, tx, colTop + 122, buf, shiftNow ? pal.iceWhite : pal.textMuted);
    }
    drawTextRightAA(cv, kTelFont12, innerR, colTop + 122, "7 x1000", pal.mRed);

    // Full-width horizontal divider below RPM section
    fillRect(cv, innerL, colTop + 146, innerR, colTop + 147, shiftNow ? pal.mRed : pal.border);

    // Lower 2-column split: Power & Torque bars (left 63%) | Hero Gear + Speed (right)
    const int barColW = (innerW * 63) / 100;
    const int barColR = innerL + barColW;
    const int divX = barColR + 16;
    const int gsCx = (divX + innerR) / 2;

    // Vertical divider separating bars from Hero Gear + Speed column
    fillRect(cv, divX, colTop + 160, divX + 1, colTop + colH - 16, pal.border);

    // Block 2: POWER (lower-left column)
    const int pY = colTop + 158;
    snprintf(buf, sizeof(buf), "%d", cvVal);
    drawTextAA(cv, kTelFont38, innerL, pY, buf, pal.textPrimary);
    const int pEnd = innerL + measureTextAA(kTelFont38, buf) + 6;
    drawTextAA(cv, kTelFont16, pEnd, pY + 21, "cv", pal.textLabel);
    drawTextAA(cv, kTelFont12, pEnd + 26, pY + 24, "POTENCIA", pal.textMuted);
    snprintf(buf, sizeof(buf), "pk %d cv", peaks.tripPeakPowerCv);
    drawTextRightAA(cv, kTelFont12, barColR, pY + 24, buf, pal.textMuted);
    drawSegmentedBar(cv, innerL, pY + 56, barColW, 22, 16, 3, 6, cvVal, peaks.peakPowerCv, peaks.maxPowerCv, pal);
    drawTextAA(cv, kTelFont12, innerL, pY + 84, "0", pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", peaks.maxPowerCv / 2);
    drawTextCenterAA(cv, kTelFont12, innerL + barColW / 2, pY + 84, buf, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d cv", peaks.maxPowerCv);
    drawTextRightAA(cv, kTelFont12, barColR, pY + 84, buf, pal.textMuted);

    // Divider between Power & Torque (lower-left column only)
    fillRect(cv, innerL, colTop + 272, barColR, colTop + 273, pal.border);

    // Block 3: TORQUE (lower-left column)
    const int tY = colTop + 284;
    snprintf(buf, sizeof(buf), "%d", nmVal);
    drawTextAA(cv, kTelFont38, innerL, tY, buf, pal.textPrimary);
    const int tEnd = innerL + measureTextAA(kTelFont38, buf) + 6;
    drawTextAA(cv, kTelFont16, tEnd, tY + 21, "Nm", pal.textLabel);
    drawTextAA(cv, kTelFont12, tEnd + 34, tY + 24, "TORQUE", pal.textMuted);
    snprintf(buf, sizeof(buf), "pk %d Nm", peaks.tripPeakTorqueNm);
    drawTextRightAA(cv, kTelFont12, barColR, tY + 24, buf, pal.textMuted);
    drawSegmentedBar(cv, innerL, tY + 56, barColW, 22, 16, 3, 6, nmVal, peaks.peakTorqueNm, peaks.maxTorqueNm, pal);
    drawTextAA(cv, kTelFont12, innerL, tY + 84, "0", pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", peaks.maxTorqueNm / 2);
    drawTextCenterAA(cv, kTelFont12, innerL + barColW / 2, tY + 84, buf, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d Nm", peaks.maxTorqueNm);
    drawTextRightAA(cv, kTelFont12, barColR, tY + 84, buf, pal.textMuted);

    // Lower-Right Column: Typographic Hero Gear (top) + Speed (bottom)
    const uint32_t gearAccent = (shiftNow || sportMode) ? pal.mRed : pal.mLightBlue;
    const uint32_t gearCol = shiftNow ? pal.pureWhite : gearAccent;
    drawTextCenterAA(cv, kTelFont12, gsCx, colTop + 162, "MARCHA ~ ZF8", pal.textMuted);
    const char* gear = (p.flags & nbt::car::kTelFlagGearValid) != 0
        ? nbt::car::gearLabel(p.gearCode, p.driveMode) : "--";
    drawTextCenterAA(cv, kTelFont58, gsCx, colTop + 178, gear, gearCol);
    roundRect(cv, gsCx - 32, colTop + 252, gsCx + 32, colTop + 255, 2, gearAccent);

    // Centered divider aligned with Power/Torque divider
    fillRect(cv, gsCx - 64, colTop + 272, gsCx + 64, colTop + 273, pal.border);

    // Speed
    drawTextCenterAA(cv, kTelFont12, gsCx, colTop + 286, "VELOCIDADE", pal.textMuted);
    char spdBuf[16];
    snprintf(spdBuf, sizeof(spdBuf), "%d", spdVal);
    const int sw = measureTextAA(kTelFont38, spdBuf);
    const int uw = measureTextAA(kTelFont16, "km/h");
    const int sx0 = gsCx - (sw + 6 + uw) / 2;
    drawTextAA(cv, kTelFont38, sx0, colTop + 308, spdBuf, pal.textPrimary);
    drawTextAA(cv, kTelFont16, sx0 + sw + 6, colTop + 328, "km/h", pal.textLabel);
    snprintf(buf, sizeof(buf), "pk %d km/h", peaks.tripPeakSpeedKmh);
    drawTextCenterAA(cv, kTelFont12, gsCx, colTop + 368, buf, pal.textMuted);

    // RIGHT TOP CARD: Dual Symmetrical Enlarged Radials — BOOST (left) & PRESSAO OLEO (right)
    const int boH = 250;
    roundRectBorder(cv, rightX, colTop, rightX + rightW, colTop + boH, 8, 1, pal.border, pal.card);
    const int midX = rightX + rightW / 2;
    fillRect(cv, midX, colTop + 16, midX + 1, colTop + boH - 16, pal.border);

    // Left radial: BOOST (-0.2 .. +1.6 bar)
    const bool boostValid = peaks.hasDispBoost ||
                            ((p.flags & nbt::car::kTelFlagBoostValid) != 0 &&
                             p.boostMbar != (int16_t)nbt::car::kTelemetryBoostNone);
    const int boostMb = peaks.hasDispBoost ? peaks.dispBoostMbar : (boostValid ? (int)p.boostMbar : 0);
    const int boostPct = boostValid ? clampInt(((boostMb + 200) * 100) / 1800, 0, 100) : 0;

    const int bcx = rightX + rightW / 4;
    const int bcy = colTop + 133;
    drawRadialGaugeEx(cv, bcx, bcy, 90, 28, boostPct, kRadialMGrad, 6, 16, pal);
    drawTextCenterAA(cv, kTelFont12, bcx, colTop + 11, "0.0", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, bcx - 64, colTop + 217, "-0.2", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, bcx + 64, colTop + 217, "+1.6", pal.mRed);

    drawTextCenterAA(cv, kTelFont12, bcx, bcy - 44, "BOOST", pal.textMuted);
    if (boostValid) snprintf(buf, sizeof(buf), "%+.2f", boostMb / 1000.0);
    else snprintf(buf, sizeof(buf), "--");
    drawTextCenterAA(cv, kTelFont38, bcx, bcy - 26, buf, pal.textPrimary);
    drawTextCenterAA(cv, kTelFont13, bcx, bcy + 26, "bar", pal.textLabel);

    // Right radial: OIL PRESSURE (0 .. 6.0 bar; shows "--" honestly when invalid)
    const bool oilPressValid = ((p.flags & nbt::car::kTelFlagOilPressValid) != 0 && p.oilPressureKpa > 0u);
    const int oilPressPct = oilPressValid ? clampInt(((int)p.oilPressureKpa * 100) / 600, 0, 100) : 0;
    const int ocx = rightX + (rightW * 3) / 4;
    const int ocy = colTop + 133;
    drawRadialGaugeEx(cv, ocx, ocy, 90, 28, oilPressPct, kRadialRail, 6, 16, pal);
    drawTextCenterAA(cv, kTelFont12, ocx, colTop + 11, "3.0", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, ocx - 64, colTop + 217, "0", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, ocx + 64, colTop + 217, "6.0", pal.mRed);

    drawTextCenterAA(cv, kTelFont12, ocx, ocy - 44, "OLEO", pal.textMuted);
    if (oilPressValid) snprintf(buf, sizeof(buf), "%.1f", p.oilPressureKpa / 100.0);
    else snprintf(buf, sizeof(buf), "--");
    drawTextCenterAA(cv, kTelFont38, ocx, ocy - 26, buf, oilPressValid ? pal.textPrimary : pal.textMuted);
    drawTextCenterAA(cv, kTelFont13, ocx, ocy + 26, "bar", pal.textLabel);

    // RIGHT BOTTOM CARD: Compacted OLEO N20 & AGUA / ARREFEC. (140 px, 70 px per row)
    const int thY = colTop + boH + gap;
    const int thH = colH - boH - gap;
    roundRectBorder(cv, rightX, thY, rightX + rightW, thY + thH, 8, 1, pal.border, pal.card);

    const int thL = rightX + 16;
    const int thR = rightX + rightW - 16;
    const int thW = thR - thL;

    // Oil row
    drawTextAA(cv, kTelFont13, thL, thY + 10, "OLEO N20", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        const int oilC = (int)(p.oilTempTenthsC / 10);
        snprintf(buf, sizeof(buf), "%d*C", oilC);
        drawTextRightAA(cv, kTelFont20, thR, thY + 4, buf, oilColor(p, pal));
        drawGreenBar(cv, thL, thY + 35, thW, 11, 20, 3, 5, clampInt(oilC - 50, 0, 80), 80, true, pal);
    } else {
        drawTextRightAA(cv, kTelFont20, thR, thY + 4, "--*C", pal.textMuted);
        drawGreenBar(cv, thL, thY + 35, thW, 11, 20, 3, 5, 0, 80, true, pal);
    }
    drawTextAA(cv, kTelFont12, thL, thY + 50, "50*", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, thL + thW / 2, thY + 50, "95*", pal.textMuted);
    drawTextRightAA(cv, kTelFont12, thR, thY + 50, "130*C", pal.mRed);

    fillRect(cv, thL, thY + 69, thR, thY + 70, pal.border);

    // Coolant row
    const int cwY = thY + 70;
    drawTextAA(cv, kTelFont13, thL, cwY + 10, "AGUA / ARREFEC.", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        const int coolC = (int)(p.coolantTempTenthsC / 10);
        snprintf(buf, sizeof(buf), "%d*C", coolC);
        drawTextRightAA(cv, kTelFont20, thR, cwY + 4, buf, coolantColor(p, pal));
        drawGreenBar(cv, thL, cwY + 35, thW, 11, 20, 3, 5, clampInt(coolC - 50, 0, 70), 70, true, pal);
    } else {
        drawTextRightAA(cv, kTelFont20, thR, cwY + 4, "--*C", pal.textMuted);
        drawGreenBar(cv, thL, cwY + 35, thW, 11, 20, 3, 5, 0, 70, true, pal);
    }
    drawTextAA(cv, kTelFont12, thL, cwY + 50, "50*", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, thL + thW / 2, cwY + 50, "90*", pal.textMuted);
    drawTextRightAA(cv, kTelFont12, thR, cwY + 50, "120*C", pal.mRed);
}

// Cockpit Page 1: CHASSI & MOTOR (faithful reproduction of docs/assets/screen-2-chassis.png)
void drawCockpitChassis(TelemetryCanvas& cv, int x0, int w, int colTop, int colH,
                        const nbt::car::NbtTelemetryPacket& p,
                        const nbt::car::TelemetryExtras* ex,
                        const Palette& pal) {
    char buf[48];
    const int pad = 16;
    const int gap = 12;
    const int cw = (w - 2 * pad - 2 * gap) / 3;

    // COL 1: INJECAO & IGNICAO (enlarged Rail HPFP radial + Etanol/Lambda/MAF + 4-cyl Knock/Misfire monitor)
    const int c1 = x0 + pad;
    roundRectBorder(cv, c1, colTop, c1 + cw, colTop + colH, 8, 1, pal.border, pal.card);
    drawTextAA(cv, kTelFont13, c1 + 16, colTop + 14, "INJECAO & IGNICAO", pal.textLabel);
    drawTagPill(cv, c1 + cw - 14, colTop + 11, "DME / HSFZ", pal.border, pal.textMuted, pal, true);

    const bool railOk = (p.flags & nbt::car::kTelFlagRailPressValid) != 0 && p.railPressureBar > 0;
    const int railPct = railOk ? clampInt((int)(p.railPressureBar / 2), 0, 100) : 0;
    const int rcx = c1 + 104;
    const int rcy = colTop + 148;
    drawRadialGaugeEx(cv, rcx, rcy, 78, 26, railPct, kRadialRail, 6, 15, pal);
    drawTextCenterAA(cv, kTelFont12, rcx, colTop + 44, "100", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, rcx - 56, colTop + 220, "0", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, rcx + 56, colTop + 220, "200", pal.mRed);
    drawTextCenterAA(cv, kTelFont12, rcx, rcy - 40, "RAIL", pal.textMuted);
    if (railOk) snprintf(buf, sizeof(buf), "%u", (unsigned)p.railPressureBar);
    else snprintf(buf, sizeof(buf), "--");
    drawTextCenterAA(cv, kTelFont38, rcx, rcy - 24, buf, pal.textPrimary);
    drawTextCenterAA(cv, kTelFont13, rcx, rcy + 24, "bar", pal.textLabel);

    // Right stack of top half: Etanol %, Lambda, MAF & Ignition timing
    const int rx0 = c1 + 204;
    const int erx = c1 + cw - 16;
    drawTextRightAA(cv, kTelFont12, erx, colTop + 52, "ETANOL", pal.textMuted);
    if (ex && ex->hasEthanol) snprintf(buf, sizeof(buf), "%u%%", (unsigned)ex->ethanolPct);
    else snprintf(buf, sizeof(buf), "--%%");
    drawTextRightAA(cv, kTelFont26, erx, colTop + 68, buf, pal.oilIdeal);

    fillRect(cv, rx0, colTop + 111, erx, colTop + 112, pal.border);

    drawTextRightAA(cv, kTelFont12, erx, colTop + 118, "LAMBDA", pal.textMuted);
    uint32_t lamCol = pal.textPrimary;
    if (ex && ex->hasLambda) {
        snprintf(buf, sizeof(buf), "%u.%02u",
                 (unsigned)(ex->lambdaMilli / 1000u), (unsigned)((ex->lambdaMilli % 1000u) / 10u));
        if ((p.flags & nbt::car::kTelFlagBoostValid) != 0 && p.boostMbar >= 500 && ex->lambdaMilli > 1050u)
            lamCol = pal.oilHot;
    } else snprintf(buf, sizeof(buf), "--");
    drawTextRightAA(cv, kTelFont26, erx, colTop + 134, buf, lamCol);

    fillRect(cv, rx0, colTop + 177, erx, colTop + 178, pal.border);

    drawTextRightAA(cv, kTelFont12, erx, colTop + 184, "MAF ~ IGN.", pal.textMuted);
    if (ex && ex->hasMaf) snprintf(buf, sizeof(buf), "%u.%u g/s",
                                   (unsigned)(ex->mafTenthsGs / 10u), (unsigned)(ex->mafTenthsGs % 10u));
    else snprintf(buf, sizeof(buf), "-- g/s");
    drawTextRightAA(cv, kTelFont16, erx, colTop + 200, buf, pal.textPrimary);
    if (ex && ex->hasTiming) snprintf(buf, sizeof(buf), "%+.1f*", ex->timingHalfDeg / 2.0);
    else snprintf(buf, sizeof(buf), "--*");
    drawTextRightAA(cv, kTelFont16, erx, colTop + 220, buf, pal.mCyanSoft);

    // Bottom half: 4-Cylinder Knock Correction & Misfire Monitor (replaces duplicated Rail bar)
    fillRect(cv, c1 + 16, colTop + 248, c1 + cw - 16, colTop + 249, pal.border);
    const bool hasKnock = (ex && ex->hasCylKnock);
    const bool hasMf = (ex && ex->hasCylMisfire);
    bool cylWarn = false;
    for (int i = 0; i < 4; ++i) {
        if (hasMf && ex->cylMisfire[i] > 0u) cylWarn = true;
        if (hasKnock && ex->cylKnockTenthsDeg[i] <= -30) cylWarn = true;
    }
    drawTextAA(cv, kTelFont12, c1 + 16, colTop + 258, "CILINDROS N20 ~ KNOCK / MF", pal.textMuted);
    if (hasKnock || hasMf) {
        drawTextRightAA(cv, kTelFont12, c1 + cw - 16, colTop + 258,
                        cylWarn ? "VER." : "OK", cylWarn ? pal.oilHot : pal.oilIdeal);
    } else {
        drawTextRightAA(cv, kTelFont12, c1 + cw - 16, colTop + 258, "AGUARD.", pal.textMuted);
    }

    const int tileGap = 8;
    const int tileW = (cw - 32 - 3 * tileGap) / 4;
    const int tileY = colTop + 282;
    const int tileH = 104;
    for (int i = 0; i < 4; ++i) {
        const int tx = c1 + 16 + i * (tileW + tileGap);
        const int tcx = tx + tileW / 2;
        const bool mfBad = (hasMf && ex->cylMisfire[i] > 0u);
        const int kv = hasKnock ? (int)ex->cylKnockTenthsDeg[i] : 0;
        const bool kRed = (hasKnock && kv <= -45);
        const bool kAmber = (hasKnock && kv <= -30 && kv > -45);

        uint32_t borderCol = pal.border;
        uint32_t accentCol = (hasKnock || hasMf) ? pal.oilIdeal : pal.segOff;
        if (mfBad || kRed) {
            borderCol = pal.oilHot;
            accentCol = pal.oilHot;
        } else if (kAmber) {
            borderCol = pal.oilAmber;
            accentCol = pal.oilAmber;
        }
        roundRectBorder(cv, tx, tileY, tx + tileW, tileY + tileH, 6, 1, borderCol, pal.inner);
        fillRect(cv, tx + 6, tileY + 4, tx + tileW - 6, tileY + 7, accentCol);

        snprintf(buf, sizeof(buf), "C%d", i + 1);
        drawTextCenterAA(cv, kTelFont12, tcx, tileY + 13, buf, pal.textMuted);

        uint32_t kCol = pal.textMuted;
        if (hasKnock) {
            if (kv == 0) snprintf(buf, sizeof(buf), "0.0*");
            else if (kv < 0) snprintf(buf, sizeof(buf), "-%d.%d*", (-kv) / 10, (-kv) % 10);
            else snprintf(buf, sizeof(buf), "+%d.%d*", kv / 10, kv % 10);
            if (kv <= -45) kCol = pal.oilHot;
            else if (kv <= -30) kCol = pal.oilAmber;
            else if (kv <= -15) kCol = pal.textPrimary;
            else kCol = pal.oilIdeal;
        } else {
            snprintf(buf, sizeof(buf), "--");
        }
        drawTextCenterAA(cv, kTelFont20, tcx, tileY + 32, buf, kCol);

        fillRect(cv, tx + 8, tileY + 67, tx + tileW - 8, tileY + 68, pal.border);

        uint32_t mCol = pal.textMuted;
        if (hasMf) {
            snprintf(buf, sizeof(buf), "%u mf", (unsigned)ex->cylMisfire[i]);
            mCol = (ex->cylMisfire[i] > 0u) ? pal.oilHot : pal.oilIdeal;
        } else {
            snprintf(buf, sizeof(buf), "-- mf");
        }
        drawTextCenterAA(cv, kTelFont13, tcx, tileY + 75, buf, mCol);
    }

    // COL 2: CHASSI F30 ~ PNEUS (faithful contoured silhouette + wide green tires!)
    const int c2 = c1 + cw + gap;
    roundRectBorder(cv, c2, colTop, c2 + cw, colTop + colH, 8, 1, pal.border, pal.card);
    drawTextAA(cv, kTelFont13, c2 + 16, colTop + 14, "CHASSI F30 ~ PNEUS", pal.textLabel);
    const bool hasRdc = (p.flags & nbt::car::kTelFlagTpmsRdcValid) != 0;
    const bool hasRpa = (p.flags & nbt::car::kTelFlagRpaValid) != 0;
    drawTagPill(cv, c2 + cw - 14, colTop + 11,
                hasRdc ? "RDC S2VB" : (hasRpa ? "RPA DSC" : "S/ LEIT."),
                pal.borderBlue, pal.mCyanSoft, pal, true);

    const int bx = c2 + cw / 2;
    drawF30CarTopView(cv, bx, colTop + 68, 240, pal);

    const int wy[2] = { colTop + 106, colTop + 216 };
    const char* wlbl[4] = { "DE", "DD", "TE", "TD" };
    for (int i = 0; i < 4; ++i) {
        const bool isRight = (i == 1 || i == 3);
        const int row = i / 2;
        const int tw = cw / 2 - 66;
        const int tx = isRight ? (bx + 54) : (bx - 54 - tw);
        const int ty = wy[row];
        roundRectBorder(cv, tx, ty, tx + tw, ty + 72, 6, 1, pal.border, pal.inner);
        if (isRight) drawTextAA(cv, kTelFont12, tx + 10, ty + 8, wlbl[i], pal.textMuted);
        else drawTextRightAA(cv, kTelFont12, tx + tw - 10, ty + 8, wlbl[i], pal.textMuted);

        if (hasRdc && p.tireKpa[i] > 0) {
            const int psi10 = (int)nbt::car::kpaToPsiTenths(p.tireKpa[i]);
            snprintf(buf, sizeof(buf), "%d.%d", psi10 / 10, psi10 % 10);
            if (isRight) {
                drawTextAA(cv, kTelFont20, tx + 10, ty + 24, buf, pal.textPrimary);
                snprintf(buf, sizeof(buf), "psi ~ %d*C", (int)p.tireTempC[i]);
                drawTextAA(cv, kTelFont12, tx + 10, ty + 50, buf, pal.oilIdeal);
            } else {
                drawTextRightAA(cv, kTelFont20, tx + tw - 10, ty + 24, buf, pal.textPrimary);
                snprintf(buf, sizeof(buf), "psi ~ %d*C", (int)p.tireTempC[i]);
                drawTextRightAA(cv, kTelFont12, tx + tw - 10, ty + 50, buf, pal.oilIdeal);
            }
        } else if (hasRpa) {
            if (isRight) {
                drawTextAA(cv, kTelFont20, tx + 10, ty + 24, "OK", pal.oilIdeal);
                drawTextAA(cv, kTelFont12, tx + 10, ty + 50, "RPA DSC", pal.oilIdeal);
            } else {
                drawTextRightAA(cv, kTelFont20, tx + tw - 10, ty + 24, "OK", pal.oilIdeal);
                drawTextRightAA(cv, kTelFont12, tx + tw - 10, ty + 50, "RPA DSC", pal.oilIdeal);
            }
        } else {
            if (isRight) drawTextAA(cv, kTelFont20, tx + 10, ty + 24, "--", pal.textMuted);
            else drawTextRightAA(cv, kTelFont20, tx + tw - 10, ty + 24, "--", pal.textMuted);
        }
    }

    // Bottom Status bar (matches screen-2-chassis.png!)
    roundRectBorder(cv, c2 + 14, colTop + colH - 46, c2 + cw - 14, colTop + colH - 12, 6, 1, pal.border, pal.inner);
    drawTextAA(cv, kTelFont12, c2 + 24, colTop + colH - 37, "Status", pal.textMuted);
    drawTextRightAA(cv, kTelFont12, c2 + cw - 24, colTop + colH - 37,
                    hasRdc ? "4 Rodas OK ~ Pressao e Temp." :
                             (hasRpa ? "4 Rodas OK ~ RPA Indireto" : "Aguardando leitura"),
                    (hasRdc || hasRpa) ? pal.oilIdeal : pal.textMuted);

    // COL 3: G-METER 2D + TANQUE/AUTONOMIA + BATERIA AGM/IBS
    const int c3 = c2 + cw + gap;
    roundRectBorder(cv, c3, colTop, c3 + cw, colTop + colH, 8, 1, pal.border, pal.card);

    drawGMeter2D(cv, c3 + 74, colTop + 76, 56, p, pal);
    const bool gfOk = (p.flags & nbt::car::kTelFlagGForceValid) != 0 &&
                      p.gLatMilli != (int16_t)nbt::car::kTelemetryGForceNone &&
                      p.gLonMilli != (int16_t)nbt::car::kTelemetryGForceNone;
    const int gx0 = c3 + 142;
    const int gx1 = c3 + cw - 14;
    drawTextAA(cv, kTelFont13, gx0, colTop + 20, "G-METER", pal.textLabel);
    drawTextRightAA(cv, kTelFont12, gx1, colTop + 21, "BMW IMU", pal.mCyanSoft);

    roundRectBorder(cv, gx0, colTop + 48, gx1, colTop + 82, 6, 1, pal.border, pal.inner);
    drawTextAA(cv, kTelFont12, gx0 + 10, colTop + 57, "LAT", pal.textMuted);
    if (gfOk) snprintf(buf, sizeof(buf), "%+.2f G", p.gLatMilli / 1000.0);
    else snprintf(buf, sizeof(buf), "-- G");
    drawTextRightAA(cv, kTelFont13, gx1 - 10, colTop + 56, buf, pal.textPrimary);

    roundRectBorder(cv, gx0, colTop + 92, gx1, colTop + 126, 6, 1, pal.border, pal.inner);
    drawTextAA(cv, kTelFont12, gx0 + 10, colTop + 101, "LON", pal.textMuted);
    if (gfOk) snprintf(buf, sizeof(buf), "%+.2f G", p.gLonMilli / 1000.0);
    else snprintf(buf, sizeof(buf), "-- G");
    drawTextRightAA(cv, kTelFont13, gx1 - 10, colTop + 100, buf, pal.textPrimary);

    fillRect(cv, c3 + 16, colTop + 148, c3 + cw - 16, colTop + 149, pal.border);

    // Fuel / Range
    drawTextAA(cv, kTelFont12, c3 + 16, colTop + 168, "TANQUE ~ AUTONOMIA", pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagFuelValid) != 0)
        snprintf(buf, sizeof(buf), "%u L ~ %u km", (unsigned)p.fuelLiters, (unsigned)p.rangeKm);
    else snprintf(buf, sizeof(buf), "-- L ~ -- km");
    drawTextRightAA(cv, kTelFont20, c3 + cw - 16, colTop + 160, buf, pal.textPrimary);
    drawSegmentedBar(cv, c3 + 16, colTop + 198, cw - 32, 16, 20, 3, 5,
                     (p.flags & nbt::car::kTelFlagFuelValid) != 0 ? (int)p.fuelLiters : 0, 0, 60, pal, true);
    if (ex && ex->hasEthanol) snprintf(buf, sizeof(buf), "Etanol: %u%%", (unsigned)ex->ethanolPct);
    else snprintf(buf, sizeof(buf), "Flex Auto");
    drawTextAA(cv, kTelFont12, c3 + 16, colTop + 220, buf, pal.textMuted);
    drawTextRightAA(cv, kTelFont12, c3 + cw - 16, colTop + 220, "Cap. 60 L", pal.textMuted);

    fillRect(cv, c3 + 16, colTop + 258, c3 + cw - 16, colTop + 259, pal.border);

    // Battery AGM / Outside Temp
    drawTextAA(cv, kTelFont12, c3 + 16, colTop + 282, "BATERIA AGM ~ IBS", pal.textMuted);
    const bool battLow = ((p.flags & nbt::car::kTelFlagVoltageValid) != 0 && p.batteryMv > 0 && p.batteryMv < 11800u);
    if ((p.flags & nbt::car::kTelFlagVoltageValid) != 0 && p.batteryMv > 0)
        snprintf(buf, sizeof(buf), "%.1f V", p.batteryMv / 1000.0);
    else snprintf(buf, sizeof(buf), "-- V");
    int extRight = c3 + cw - 16;
    if ((p.flags & nbt::car::kTelFlagOutsideValid) != 0 && p.outsideTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        char ebuf[24];
        snprintf(ebuf, sizeof(ebuf), "~ EXT %d*C", (int)(p.outsideTempTenthsC / 10));
        drawTextRightAA(cv, kTelFont12, extRight, colTop + 282, ebuf, pal.textMuted);
        extRight -= measureTextAA(kTelFont12, ebuf) + 6;
    }
    drawTextRightAA(cv, kTelFont20, extRight, colTop + 274, buf, battLow ? pal.oilAmber : pal.oilIdeal);
    const int battPct = (p.flags & nbt::car::kTelFlagVoltageValid) != 0 && p.batteryMv > 0
        ? clampInt(((int)p.batteryMv - 11500) * 100 / 3500, 0, 100) : 0;
    drawGreenBar(cv, c3 + 16, colTop + 312, cw - 32, 16, 20, 3, 5, battPct, 100, false, pal);
    drawTextAA(cv, kTelFont12, c3 + 16, colTop + 334, "11.5V", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, c3 + cw / 2, colTop + 334, "13.2V", pal.textMuted);
    drawTextRightAA(cv, kTelFont12, c3 + cw - 16, colTop + 334, "15.0V", pal.textMuted);
}

// Cockpit Page 2: DIAGNOSTICO & PICOS DA VIAGEM (faithful to docs/assets/screen-3-diagnostics.png)
void drawCockpitDiagnostics(TelemetryCanvas& cv, int x0, int w, int colTop, int colH,
                            const nbt::car::NbtTelemetryPacket& p,
                            const TelemetryPeakTracker& peaks,
                            const nbt::car::TelemetryExtras* ex,
                            const Palette& pal) {
    char buf[64];
    const int pad = 16;
    const int gap = 12;
    const int cw = (w - 2 * pad - 2 * gap) / 3;
    const int score = computeLiveHealthScore(p, peaks, ex);
    const uint32_t sCol = (score >= 85) ? pal.oilIdeal : ((score >= 60) ? pal.oilAmber : pal.oilHot);
    const char* sLbl = (score >= 85) ? "SAUDAVEL" : ((score >= 60) ? "ATENCAO" : "CRITICO");

    // COL 1: SAUDE DO N20
    const int c1 = x0 + pad;
    roundRectBorder(cv, c1, colTop, c1 + cw, colTop + colH, 8, 1, pal.border, pal.card);
    drawTextAA(cv, kTelFont13, c1 + 16, colTop + 14, "SAUDE DO N20", pal.textLabel);
    drawTagPill(cv, c1 + cw - 14, colTop + 11, "PASSIVO ~ LOCAL", sCol, sCol, pal, true);

    const int hcx = c1 + cw / 2;
    const int hcy = colTop + 128;
    drawRadialGaugeEx(cv, hcx, hcy, 62, 28, score,
                      score >= 85 ? kRadialGreen : kRadialMGrad, 5, 12, pal);
    drawTextCenterAA(cv, kTelFont12, hcx, hcy - 86, "50", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, hcx - 48, hcy + 58, "0", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, hcx + 48, hcy + 58, "100", sCol);
    snprintf(buf, sizeof(buf), "%d", score);
    drawTextCenterAA(cv, kTelFont26, hcx, hcy - 26, buf, sCol);
    drawTextCenterAA(cv, kTelFont12, hcx, hcy + 10, "/ 100", pal.textMuted);
    drawTextCenterAA(cv, kTelFont12, hcx, hcy + 26, sLbl, sCol);

    const char* subs[4] = { "Termico N20", "Mistura Lambda", "Eletrica AGM", "Codigos DTC" };
    for (int i = 0; i < 4; ++i) {
        const int ry = colTop + 216 + i * 42;
        uint32_t rc = pal.oilIdeal;
        if (i == 0) {
            if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
                snprintf(buf, sizeof(buf), "%s ~ %d*C", oilTag(p), (int)(p.oilTempTenthsC / 10));
                rc = oilColor(p, pal);
            } else { snprintf(buf, sizeof(buf), "--"); rc = pal.textMuted; }
        } else if (i == 1) {
            if (ex && ex->hasLambda) {
                const bool lean = ((p.flags & nbt::car::kTelFlagBoostValid) != 0 && p.boostMbar >= 500 && ex->lambdaMilli > 1050u);
                snprintf(buf, sizeof(buf), "%s ~ %u.%02u", lean ? "POBRE" : "OK",
                         (unsigned)(ex->lambdaMilli / 1000u), (unsigned)((ex->lambdaMilli % 1000u) / 10u));
                rc = lean ? pal.oilHot : pal.oilIdeal;
            } else { snprintf(buf, sizeof(buf), "--"); rc = pal.textMuted; }
        } else if (i == 2) {
            if ((p.flags & nbt::car::kTelFlagVoltageValid) != 0 && p.batteryMv > 0) {
                const bool low = p.batteryMv < 11800u;
                snprintf(buf, sizeof(buf), "%s ~ %.1fV", low ? "BAIXA" : "OK", p.batteryMv / 1000.0);
                rc = low ? pal.oilAmber : pal.oilIdeal;
            } else { snprintf(buf, sizeof(buf), "--"); rc = pal.textMuted; }
        } else {
            if (ex && ex->hasDtc) {
                const bool bad = (ex->dtcCount > 0u || ex->milOn);
                snprintf(buf, sizeof(buf), "%s ~ %u DTC", bad ? "VER." : "OK", (unsigned)ex->dtcCount);
                rc = bad ? pal.oilHot : pal.oilIdeal;
            } else { snprintf(buf, sizeof(buf), "--"); rc = pal.textMuted; }
        }
        roundRectBorder(cv, c1 + 14, ry, c1 + cw - 14, ry + 34, 6, 1, pal.border, pal.inner);
        fillCircle(cv, c1 + 26, ry + 17, 4, rc);
        drawTextAA(cv, kTelFont13, c1 + 38, ry + 8, subs[i], pal.textLabel);
        drawTextRightAA(cv, kTelFont12, c1 + cw - 24, ry + 9, buf, rc);
    }

    // COL 2: ALERTAS INTELIGENTES
    const int c2 = c1 + cw + gap;
    roundRectBorder(cv, c2, colTop, c2 + cw, colTop + colH, 8, 1, pal.border, pal.card);
    drawTextAA(cv, kTelFont13, c2 + 16, colTop + 14, "ALERTAS INTELIGENTES", pal.textLabel);

    int alertCount = 0;
    const char* titles[4] = { "Termostatica N20", "Protecao Oleo Frio", "Bateria AGM / Mistura", "DME / Cilindros N20" };
    char d0[56], d1[56], d2[56], d3[56];
    uint32_t ac[4] = { pal.oilIdeal, pal.oilIdeal, pal.oilIdeal, pal.oilIdeal };

    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        const int cc = p.coolantTempTenthsC / 10;
        if (cc >= 114) { snprintf(d0, sizeof(d0), "Agua alta: %d*C - reduzir carga!", cc); ac[0] = pal.oilHot; ++alertCount; }
        else snprintf(d0, sizeof(d0), "Faixa normal N20 (%d*C agua)", cc);
    } else snprintf(d0, sizeof(d0), "Faixa normal: 80-108*C agua");

    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        const int oc = p.oilTempTenthsC / 10;
        if (oc < 75) { snprintf(d1, sizeof(d1), "Oleo frio (%d*C): evite >3.500 RPM", oc); ac[1] = pal.oilCold; ++alertCount; }
        else if (oc >= 122) { snprintf(d1, sizeof(d1), "Oleo quente (%d*C): alivie carga!", oc); ac[1] = pal.oilHot; ++alertCount; }
        else snprintf(d1, sizeof(d1), "Oleo ideal (%d*C) ~ liberado", oc);
    } else snprintf(d1, sizeof(d1), "Evite >3.500 RPM abaixo de 75*C");

    if (ex && ex->hasLambda && (p.flags & nbt::car::kTelFlagBoostValid) != 0 &&
        p.boostMbar >= 500 && ex->lambdaMilli > 1050u) {
        snprintf(d2, sizeof(d2), "POBRE sob boost: L %u.%02u!",
                 (unsigned)(ex->lambdaMilli / 1000u), (unsigned)((ex->lambdaMilli % 1000u) / 10u));
        ac[2] = pal.oilHot; ++alertCount;
    } else if ((p.flags & nbt::car::kTelFlagVoltageValid) != 0 && p.batteryMv > 0 && p.batteryMv < 11800u) {
        snprintf(d2, sizeof(d2), "Bateria baixa: %.1fV em marcha", p.batteryMv / 1000.0);
        ac[2] = pal.oilAmber; ++alertCount;
    } else if (ex && ex->hasEthanol) {
        snprintf(d2, sizeof(d2), "Mistura ok ~ Etanol %u%%", (unsigned)ex->ethanolPct);
    } else {
        snprintf(d2, sizeof(d2), "Leitura passiva sem escrita");
    }

    if (ex && ex->hasDtc && (ex->dtcCount > 0u || ex->milOn)) {
        snprintf(d3, sizeof(d3), "%u falha(s) ativa(s)%s", (unsigned)ex->dtcCount, ex->milOn ? " [MIL]" : "");
        ac[3] = pal.oilHot; ++alertCount;
    } else {
        int mfCyl = -1;
        uint16_t mfMax = 0u;
        int kCyl = -1;
        int kWorst = 0;
        if (ex && ex->hasCylMisfire) {
            for (int ci = 0; ci < 4; ++ci) {
                if (ex->cylMisfire[ci] > mfMax) { mfMax = ex->cylMisfire[ci]; mfCyl = ci; }
            }
        }
        if (ex && ex->hasCylKnock) {
            for (int ci = 0; ci < 4; ++ci) {
                if ((int)ex->cylKnockTenthsDeg[ci] < kWorst) { kWorst = (int)ex->cylKnockTenthsDeg[ci]; kCyl = ci; }
            }
        }
        if (mfCyl >= 0) {
            snprintf(d3, sizeof(d3), "Misfire Cil %d (%ux) ~ conferir!", mfCyl + 1, (unsigned)mfMax);
            ac[3] = pal.oilHot; ++alertCount;
        } else if (kCyl >= 0 && kWorst <= -30) {
            const int abs10 = -kWorst;
            snprintf(d3, sizeof(d3), "Correcao Cil %d (-%d.%d*) ~ conferir!", kCyl + 1, abs10 / 10, abs10 % 10);
            ac[3] = (kWorst <= -45) ? pal.oilHot : pal.oilAmber; ++alertCount;
        } else if (ex && ex->hasDtc && (ex->hasCylKnock || ex->hasCylMisfire)) {
            snprintf(d3, sizeof(d3), "0 falhas ~ 4 cilindros OK");
        } else if (ex && ex->hasDtc) {
            snprintf(d3, sizeof(d3), "0 falhas na leitura local passiva");
        } else {
            snprintf(d3, sizeof(d3), "Aguardando DME HSFZ 0x12");
        }
    }

    snprintf(buf, sizeof(buf), "%d ALERTA%s", alertCount, alertCount == 1 ? "" : "S");
    drawTagPill(cv, c2 + cw - 14, colTop + 11, buf,
                alertCount > 0 ? pal.oilHot : pal.oilIdeal,
                alertCount > 0 ? pal.oilHot : pal.oilIdeal, pal, true);

    const char* details[4] = { d0, d1, d2, d3 };
    for (int i = 0; i < 4; ++i) {
        const int ay = colTop + 48 + i * 84;
        roundRectBorder(cv, c2 + 14, ay, c2 + cw - 14, ay + 72, 6, 1, pal.border, pal.inner);
        fillRect(cv, c2 + 15, ay + 6, c2 + 19, ay + 66, ac[i]);
        drawTextAA(cv, kTelFont16, c2 + 30, ay + 12, titles[i], pal.textPrimary);
        drawTextAA(cv, kTelFont12, c2 + 30, ay + 42, details[i], pal.textMuted);
    }

    // COL 3: PICOS DA VIAGEM (matches Col 3 density in screen-3-diagnostics.png!)
    const int c3 = c2 + cw + gap;
    roundRectBorder(cv, c3, colTop, c3 + cw, colTop + colH, 8, 1, pal.border, pal.card);
    drawTextAA(cv, kTelFont13, c3 + 16, colTop + 14, "PICOS DA VIAGEM", pal.textLabel);
    drawTextRightAA(cv, kTelFont12, c3 + cw - 16, colTop + 15, "SESSAO ATUAL", pal.mCyanSoft);

    const int gw = (cw - 38) / 2;
    const int gh = 86;
    const char* plbl[4] = { "PICO POTENCIA", "PICO TORQUE", "PICO BOOST", "PICO VELOCID." };
    char pval[4][24];
    const char* punit[4] = { "cv", "Nm", "bar", "km/h" };
    uint32_t pcol[4] = { pal.textPrimary, pal.textPrimary, pal.mCyanSoft, pal.textPrimary };

    snprintf(pval[0], sizeof(pval[0]), "%d", peaks.tripPeakPowerCv);
    snprintf(pval[1], sizeof(pval[1]), "%d", peaks.tripPeakTorqueNm);
    if (peaks.hasTripPeakBoost) {
        snprintf(pval[2], sizeof(pval[2]), "%+.2f", peaks.tripPeakBoostMbar / 1000.0);
        if (peaks.tripPeakBoostMbar >= 1100) pcol[2] = pal.mRed;
    } else snprintf(pval[2], sizeof(pval[2]), "--");
    snprintf(pval[3], sizeof(pval[3]), "%d", peaks.tripPeakSpeedKmh);

    for (int i = 0; i < 4; ++i) {
        const int col = i % 2;
        const int row = i / 2;
        const int px = c3 + 14 + col * (gw + 10);
        const int py = colTop + 48 + row * (gh + 10);
        roundRectBorder(cv, px, py, px + gw, py + gh, 6, 1, pal.border, pal.inner);
        drawTextAA(cv, kTelFont12, px + 12, py + 10, plbl[i], pal.textMuted);
        drawTextAA(cv, kTelFont26, px + 12, py + 32, pval[i], pcol[i]);
        drawTextAA(cv, kTelFont13, px + 16 + measureTextAA(kTelFont26, pval[i]), py + 43, punit[i], pal.textMuted);
    }

    // Thermal peak row (Oil & Coolant)
    const int ty = colTop + 240;
    roundRectBorder(cv, c3 + 14, ty, c3 + 14 + gw, ty + 54, 6, 1, pal.border, pal.inner);
    drawTextAA(cv, kTelFont12, c3 + 24, ty + 18, "PICO OLEO", pal.textMuted);
    if (peaks.hasPeakOil) snprintf(buf, sizeof(buf), "%d*C", peaks.peakOilC);
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextRightAA(cv, kTelFont20, c3 + 14 + gw - 10, ty + 14, buf, pal.oilIdeal);

    const int px2 = c3 + 24 + gw;
    roundRectBorder(cv, px2, ty, px2 + gw, ty + 54, 6, 1, pal.border, pal.inner);
    drawTextAA(cv, kTelFont12, px2 + 10, ty + 18, "PICO AGUA", pal.textMuted);
    if (peaks.hasPeakCoolant) snprintf(buf, sizeof(buf), "%d*C", peaks.peakCoolantC);
    else snprintf(buf, sizeof(buf), "--*C");
    drawTextRightAA(cv, kTelFont20, px2 + gw - 10, ty + 14, buf, pal.oilIdeal);

    // Bottom session summary box (matching screen-3-diagnostics.png!)
    const int sy = colTop + 306;
    roundRectBorder(cv, c3 + 14, sy, c3 + cw - 14, colTop + colH - 14, 6, 1, pal.border, pal.inner);
    drawTextAA(cv, kTelFont12, c3 + 26, sy + 14, "Pico RPM", pal.textMuted);
    formatRpm(peaks.tripPeakRpm, buf, sizeof(buf));
    drawTextRightAA(cv, kTelFont13, c3 + cw / 2 - 8, sy + 13, buf, pal.mCyanSoft);

    drawTextAA(cv, kTelFont12, c3 + cw / 2 + 8, sy + 14, "Etanol", pal.textMuted);
    if (ex && ex->hasEthanol) snprintf(buf, sizeof(buf), "%u%%", (unsigned)ex->ethanolPct);
    else snprintf(buf, sizeof(buf), "--");
    drawTextRightAA(cv, kTelFont13, c3 + cw - 24, sy + 13, buf, pal.oilIdeal);

    drawTextAA(cv, kTelFont12, c3 + 26, sy + 44, "Lambda", pal.textMuted);
    if (ex && ex->hasLambda) snprintf(buf, sizeof(buf), "%u.%02u",
                                      (unsigned)(ex->lambdaMilli / 1000u),
                                      (unsigned)((ex->lambdaMilli % 1000u) / 10u));
    else snprintf(buf, sizeof(buf), "--");
    drawTextRightAA(cv, kTelFont13, c3 + cw / 2 - 8, sy + 43, buf, pal.textPrimary);

    drawTextAA(cv, kTelFont12, c3 + cw / 2 + 8, sy + 44, "DTCs", pal.textMuted);
    if (ex && ex->hasDtc) snprintf(buf, sizeof(buf), "%u", (unsigned)ex->dtcCount);
    else snprintf(buf, sizeof(buf), "--");
    drawTextRightAA(cv, kTelFont13, c3 + cw - 24, sy + 43, buf,
                    (ex && ex->hasDtc && ex->dtcCount > 0) ? pal.oilHot : pal.oilIdeal);
}

// Mode 4: 100% opaque Full-Screen M Performance Cockpit (1280x480 native, or 1152x480 leaving left 128px AA dock clear).
void paintFullCockpit(TelemetryCanvas& cv, const nbt::car::NbtTelemetryPacket& p,
                      const TelemetryPeakTracker& peaks, bool aaActive,
                      uint8_t page, uint8_t phasePreview, bool readyOff,
                      const nbt::car::TelemetryExtras* ex,
                      const Palette& pal) {
    const int x0 = aaActive ? 128 : 0;
    const int w = cv.w - x0;
    if (w <= 0) return;

    // 100% opaque carbon-weave base (zero bleed-through of Waze/Spotify/iDrive!)
    fillCarbonBg(cv, x0, 0, cv.w, cv.h, pal);
    if (aaActive) fillRect(cv, x0, 0, x0 + 1, cv.h, pal.border);
    drawTopStripe(cv, x0, cv.w, 0, 6, pal);

    // Header row (y = 6..58)
    drawMLogoStripes(cv, x0 + 18, 18, 7, 24, 3, 6, pal);
    drawTextAA(cv, kTelFont20, x0 + 54, 17, "M TELEMETRY", pal.textPrimary);

    const int badgeX = x0 + 218;
    if (w >= 1120) {
        drawTagPill(cv, badgeX, 19, "F30 ~ N20 STG 1", pal.border, pal.textLabel, pal, false);
        drawDriveModeBar(cv, badgeX + 132, 13, 214, 34, p.driveMode, pal);
    } else {
        drawDriveModeBar(cv, badgeX, 13, 214, 34, p.driveMode, pal);
    }

    // 3 right-aligned rounded page tabs (matches main.cpp touch coordinates!)
    const char* tabLabels[3] = { "1 ~ PERF", "2 ~ CHASSI", "3 ~ DIAG" };
    const int tabW = 96;
    const int tabGap = 8;
    int tx = cv.w - 20 - (3 * tabW + 2 * tabGap);
    for (int i = 0; i < 3; ++i) {
        const bool active = ((int)page == i);
        roundRectBorder(cv, tx, 15, tx + tabW, 47, 6, 1,
                        active ? pal.borderBlue : pal.border,
                        active ? pal.inner : pal.card);
        drawTextCenterAA(cv, kTelFont13, tx + tabW / 2, 22, tabLabels[i],
                         active ? pal.textPrimary : pal.textMuted);
        tx += tabW + tabGap;
    }

    const int colTop = 64;
    const int colH = cv.h - colTop - 14;
    const TelemetryThermalPhase phase = computeThermalPhase(p, readyOff, phasePreview);

    if (page == 0 && (phase == kTelPhaseCooldown || phase == kTelPhaseReadyOff)) {
        drawCooldownView(cv, x0, w, colTop, colH, p, phase == kTelPhaseReadyOff, pal);
    } else if (page == 0 && phase == kTelPhaseWarmup) {
        drawWarmupView(cv, x0, w, colTop, colH, p, pal);
    } else if (page == 1) {
        drawCockpitChassis(cv, x0, w, colTop, colH, p, ex, pal);
    } else if (page == 2) {
        drawCockpitDiagnostics(cv, x0, w, colTop, colH, p, peaks, ex, pal);
    } else {
        drawCockpitPerformance(cv, x0, w, colTop, colH, p, peaks, ex, pal);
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
                    bool readyOff,
                    const nbt::car::TelemetryExtras* extras,
                    const char* toastText,
                    uint8_t toastSeverity) {
    telemetryClear(cv);
    if (!cv.px || cv.w <= 0 || cv.h <= 0 || cv.stride < cv.w) return;
    const bool night = (pkt.flags & nbt::car::kTelFlagNightMode) != 0;
    const Palette pal = makePalette(night);
    const bool hasToast = (toastText != NULL && toastText[0] != 0);

    if (mode != (uint8_t)nbt::car::kTelemetryOff &&
        mode != (uint8_t)nbt::car::kTelemetryCoolwalkCard) {
        switch (mode) {
            case nbt::car::kTelemetrySplitScreen:
                paintSplitScreen(cv, pkt, peaks, phasePreview, readyOff, pal);
                break;
            case nbt::car::kTelemetryIdriveSplit:
                paintIdriveSplit(cv, pkt, peaks, phasePreview, readyOff, pal);
                break;
            case nbt::car::kTelemetryHudPill:
                paintHudPill(cv, pkt, peaks, phasePreview, readyOff, pal);
                break;
            case nbt::car::kTelemetryFullCockpit:
                paintFullCockpit(cv, pkt, peaks, aaActive, page, phasePreview, readyOff, extras, pal);
                break;
            default:
                break;
        }
    }
    if (hasToast) {
        paintToastBanner(cv, toastText, toastSeverity, pal);
    }
}

} // namespace nbt
