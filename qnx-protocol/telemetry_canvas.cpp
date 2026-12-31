// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#include "telemetry_canvas.hpp"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace nbt {

namespace {

// Palette helper struct (dimmed automatically when kTelFlagNightMode is active).
struct Palette {
    uint32_t bgBase;
    uint32_t panel;
    uint32_t panelAlpha;
    uint32_t border;
    uint32_t borderBlue;
    uint32_t textPrimary;
    uint32_t textLabel;
    uint32_t textMuted;
    uint32_t mLightBlue;
    uint32_t mMidBlue;
    uint32_t mDarkBlue;
    uint32_t mBlueSoft;
    uint32_t mRed;
    uint32_t iceWhite;
    uint32_t pureWhite;
    uint32_t segOff;
    uint32_t segRedOff;
    uint32_t oilCold;
    uint32_t oilIdeal;
    uint32_t oilAmber;
    uint32_t oilHot;
};

Palette makePalette(bool night) {
    Palette p;
    p.bgBase      = telDimColor(telRgba(0x0B, 0x0D, 0x10, 0xF5), night);
    p.panel       = telDimColor(telRgba(0x12, 0x16, 0x1B, 0xF2), night);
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

// Draws a parallelogram leaning right at top by skewPx (-14 deg Motorsport slant).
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

// Draws a solid filled circle.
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

// Draws a thin circle outline (1-2 px).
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

// Compact 5x7 monochrome bitmap font (bit 4 = leftmost pixel).
struct Glyph5x7 {
    char ch;
    uint8_t rows[7];
};

const Glyph5x7 kFont[] = {
    { ' ', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
    { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } },
    { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F } },
    { '3', { 0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E } },
    { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } },
    { '5', { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
    { '6', { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } },
    { '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
    { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } },
    { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
    { 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
    { 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } },
    { 'D', { 0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C } },
    { 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } },
    { 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
    { 'G', { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F } },
    { 'H', { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'I', { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { 'J', { 0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0C } },
    { 'K', { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 } },
    { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
    { 'M', { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 } },
    { 'N', { 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 } },
    { 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { 'P', { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 } },
    { 'Q', { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D } },
    { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
    { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } },
    { 'T', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
    { 'U', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { 'V', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 } },
    { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11 } },
    { 'X', { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 } },
    { 'Y', { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 } },
    { 'Z', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F } },
    { '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C } },
    { '-', { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 } },
    { '+', { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00 } },
    { '/', { 0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10 } },
    { ':', { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 } },
    { '%', { 0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13 } },
    { '*', { 0x06, 0x09, 0x09, 0x06, 0x00, 0x00, 0x00 } }, // degree symbol
    { '|', { 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } }
};

const Glyph5x7* findGlyph(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    const size_t n = sizeof(kFont) / sizeof(kFont[0]);
    for (size_t i = 0; i < n; ++i) {
        if (kFont[i].ch == c) return &kFont[i];
    }
    return &kFont[0];
}

int textWidth(const char* s, int scale) {
    if (!s || !*s || scale < 1) return 0;
    const int len = (int)strlen(s);
    return len * 6 * scale - scale;
}

void drawText(TelemetryCanvas& cv, int x, int y, const char* s, int scale, uint32_t color) {
    if (!s || scale < 1) return;
    int cx = x;
    while (*s) {
        const Glyph5x7* g = findGlyph(*s++);
        for (int row = 0; row < 7; ++row) {
            const uint8_t bits = g->rows[row];
            for (int col = 0; col < 5; ++col) {
                if (bits & (1u << (4 - col))) {
                    fillRect(cv, cx + col * scale, y + row * scale,
                             cx + (col + 1) * scale, y + (row + 1) * scale, color);
                }
            }
        }
        cx += 6 * scale;
    }
}

void drawTextRight(TelemetryCanvas& cv, int rightX, int y, const char* s, int scale, uint32_t color) {
    drawText(cv, rightX - textWidth(s, scale), y, s, scale, color);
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

// Draws slanted M Tricolore segmented bar with Ice White start, pure white active tip, and peak hold marker.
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
    if (c <= 108) return pal.oilIdeal; // N20 mapped thermostat runs 104-108 C in COMFORT/ECO
    if (c <= 116) return pal.oilAmber;
    return pal.oilHot;
}

void drawDriveModeBar(TelemetryCanvas& cv, int x, int y, int w, int h,
                      uint8_t mode, const Palette& pal) {
    uint32_t borderCol = pal.border;
    uint32_t seg0 = pal.border, seg1 = pal.border, seg2 = pal.border;
    const char* name = "--";
    const char* sub = "STANDBY";
    bool tripleBlade = false;
    uint32_t bladeCol = pal.border;

    if (mode == nbt::car::kDriveModeEcoPro) {
        name = "ECO PRO"; sub = "EFF";
        borderCol = pal.mLightBlue; bladeCol = pal.mLightBlue;
        seg0 = pal.mLightBlue;
    } else if (mode == nbt::car::kDriveModeComfort) {
        name = "COMFORT"; sub = "BAL";
        borderCol = pal.borderBlue; bladeCol = pal.mBlueSoft;
        seg0 = pal.mBlueSoft; seg1 = pal.mDarkBlue;
    } else if (mode == nbt::car::kDriveModeSport) {
        name = "SPORT"; sub = "DYN";
        borderCol = pal.mRed; bladeCol = pal.mRed;
        seg0 = pal.mRed; seg1 = pal.mRed; seg2 = pal.mRed;
    } else if (mode == nbt::car::kDriveModeSportPlus || mode == nbt::car::kDriveModeTractionDscOff) {
        name = (mode == nbt::car::kDriveModeTractionDscOff) ? "DSC OFF" : "SPORT+";
        sub = "MDM";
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

    const int nameScale = (h >= 34) ? 2 : 1;
    const int textY = y + (h - 7 * nameScale) / 2;
    drawText(cv, x + 16, textY, name, nameScale, pal.textPrimary);
    if (w >= 260) {
        const int subX = x + 22 + textWidth(name, nameScale);
        drawText(cv, subX, y + (h - 7) / 2 + 1, sub, 1, pal.textMuted);
    }

    const int segH = (h >= 34) ? 18 : 12;
    const int segW = (h >= 34) ? 7 : 5;
    const int segGap = 4;
    const int segSkew = 4;
    const int segTop = y + (h - segH) / 2;
    int sx = x + w - 12 - (3 * segW + 2 * segGap + segSkew);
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
    bool valid = (p.flags & nbt::car::kTelFlagGForceValid) != 0 &&
                 p.gLatMilli != (int16_t)nbt::car::kTelemetryGForceNone &&
                 p.gLonMilli != (int16_t)nbt::car::kTelemetryGForceNone;
    if (valid) {
        gLat = clampInt((int)p.gLatMilli, -1200, 1200);
        gLon = clampInt((int)p.gLonMilli, -1200, 1200);
    }
    const int dx = (gLat * (radius - 8)) / 1200;
    const int dy = (-gLon * (radius - 8)) / 1200;
    fillCircle(cv, cx + dx, cy + dy, 6, valid ? pal.mRed : pal.textMuted);
    drawText(cv, cx - 22, cy + radius + 8, "G-METER", 1, pal.textMuted);
}

void drawCooldownRing(TelemetryCanvas& cv, int cx, int cy, int radius,
                      uint8_t secLeft, const Palette& pal) {
    const int segs = 24;
    const int active = clampInt((int)((secLeft * segs + 59) / 60), 0, segs);
    const double startDeg = 135.0;
    const double spanDeg = 270.0;
    const double pi = 3.14159265358979;
    for (int i = 0; i < segs; ++i) {
        const double deg = startDeg + (spanDeg * i) / (double)(segs - 1);
        const double rad = deg * pi / 180.0;
        const int px = cx + (int)(cos(rad) * radius);
        const int py = cy + (int)(sin(rad) * radius);
        uint32_t col = (i < active) ? pal.oilAmber : pal.segOff;
        fillCircle(cv, px, py, 4, col);
    }
    char buf[16];
    snprintf(buf, sizeof(buf), "%uS", (unsigned)secLeft);
    drawText(cv, cx - textWidth(buf, 3) / 2, cy - 10, buf, 3, pal.textPrimary);
    drawText(cv, cx - textWidth("COOL-DOWN", 1) / 2, cy + 20, "COOL-DOWN", 1, pal.oilAmber);
}

// Mode 2: 244 x 480 right sidebar (left 0..1035 remains 100% transparent).
void paintSplitScreen(TelemetryCanvas& cv, const nbt::car::NbtTelemetryPacket& p,
                      const TelemetryPeakTracker& peaks, const Palette& pal) {
    const int pw = 244;
    const int x0 = cv.w - pw;
    if (x0 < 0) return;
    fillRect(cv, x0, 0, cv.w, cv.h, pal.panel);
    fillRect(cv, x0, 0, x0 + 1, cv.h, pal.border);
    drawTopStripe(cv, x0, cv.w, 0, 6, pal);

    // Header: ///M + TELEMETRY
    drawMLogoStripes(cv, x0 + 14, 18, 6, 22, 3, 6, pal);
    drawText(cv, x0 + 48, 22, "M TELEMETRY", 2, pal.textPrimary);
    drawTextRight(cv, cv.w - 14, 44, "F30 N20", 1, pal.textMuted);

    // Drive mode bar below logo
    drawDriveModeBar(cv, x0 + 12, 60, pw - 24, 34, p.driveMode, pal);

    const int cvVal = (p.flags & nbt::car::kTelFlagPowerValid) != 0 ? (int)nbt::car::kwTenthsToCv(p.powerKwTenths) : 0;
    const int nmVal = (p.flags & nbt::car::kTelFlagTorqueValid) != 0 && p.torqueNmTenths > 0 ? (int)((p.torqueNmTenths + 5) / 10) : 0;
    char buf[32];

    // Power block
    drawText(cv, x0 + 14, 110, "POTENCIA", 1, pal.textMuted);
    snprintf(buf, sizeof(buf), "PK %d", peaks.peakPowerCv);
    drawTextRight(cv, cv.w - 14, 110, buf, 1, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", cvVal);
    drawText(cv, x0 + 14, 128, buf, 4, pal.textPrimary);
    drawText(cv, x0 + 18 + textWidth(buf, 4), 144, "CV", 2, pal.textLabel);
    drawSegmentedBar(cv, x0 + 14, 170, pw - 28, 18, 18, 3, 5, cvVal, peaks.peakPowerCv, peaks.maxPowerCv, pal);

    // Torque block
    drawText(cv, x0 + 14, 206, "TORQUE", 1, pal.textMuted);
    snprintf(buf, sizeof(buf), "PK %d", peaks.peakTorqueNm);
    drawTextRight(cv, cv.w - 14, 206, buf, 1, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", nmVal);
    drawText(cv, x0 + 14, 224, buf, 4, pal.textPrimary);
    drawText(cv, x0 + 18 + textWidth(buf, 4), 240, "NM", 2, pal.textLabel);
    drawSegmentedBar(cv, x0 + 14, 266, pw - 28, 18, 18, 3, 5, nmVal, peaks.peakTorqueNm, peaks.maxTorqueNm, pal);

    // RPM & gear mini strip
    const int rpmVal = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;
    roundRect(cv, x0 + 12, 304, cv.w - 12, 368, 4, pal.bgBase);
    strokeRect(cv, x0 + 12, 304, cv.w - 12, 368, 1, pal.border);
    snprintf(buf, sizeof(buf), "%d", rpmVal);
    drawText(cv, x0 + 22, 314, buf, 2, pal.textPrimary);
    drawText(cv, x0 + 22, 332, "RPM", 1, pal.textMuted);
    const char* gear = (p.flags & nbt::car::kTelFlagGearValid) != 0
        ? nbt::car::gearLabel(p.gearCode, p.driveMode) : "--";
    drawTextRight(cv, cv.w - 22, 314, gear, 3, pal.mLightBlue);
    drawSegmentedBar(cv, x0 + 20, 348, pw - 40, 10, 20, 2, 3, rpmVal, peaks.peakRpm, peaks.maxRpm, pal);

    // Footer cells: Oil & Coolant
    const int cellY = 384;
    const int cellH = 80;
    const int cellW = (pw - 32) / 2;
    roundRect(cv, x0 + 12, cellY, x0 + 12 + cellW, cellY + cellH, 4, pal.bgBase);
    strokeRect(cv, x0 + 12, cellY, x0 + 12 + cellW, cellY + cellH, 1, pal.border);
    drawText(cv, x0 + 20, cellY + 10, "OLEO", 1, pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.oilTempTenthsC / 10));
    } else {
        snprintf(buf, sizeof(buf), "--*C");
    }
    drawText(cv, x0 + 20, cellY + 30, buf, 2, oilColor(p, pal));
    drawText(cv, x0 + 20, cellY + 56, oilTag(p), 1, oilColor(p, pal));

    const int cx2 = x0 + 20 + cellW;
    roundRect(cv, cx2, cellY, cx2 + cellW, cellY + cellH, 4, pal.bgBase);
    strokeRect(cv, cx2, cellY, cx2 + cellW, cellY + cellH, 1, pal.border);
    drawText(cv, cx2 + 8, cellY + 10, "AGUA", 1, pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.coolantTempTenthsC / 10));
    } else {
        snprintf(buf, sizeof(buf), "--*C");
    }
    drawText(cv, cx2 + 8, cellY + 30, buf, 2, coolantColor(p, pal));
    drawText(cv, cx2 + 8, cellY + 56, "N20", 1, pal.textMuted);
}

// Mode 5: 444 x 426 right native iDrive 6 split window (left 0..835 and top 0..53 remain 100% transparent).
void paintIdriveSplit(TelemetryCanvas& cv, const nbt::car::NbtTelemetryPacket& p,
                      const TelemetryPeakTracker& peaks, const Palette& pal) {
    const int pw = 444;
    const int ph = 426;
    const int x0 = cv.w - pw;
    const int y0 = cv.h - ph;
    if (x0 < 0 || y0 < 0) return;

    fillRect(cv, x0, y0, cv.w, cv.h, pal.panel);
    strokeRect(cv, x0, y0, cv.w, cv.h, 1, pal.border);
    drawTopStripe(cv, x0, cv.w, y0, 6, pal);

    drawMLogoStripes(cv, x0 + 18, y0 + 18, 8, 26, 4, 7, pal);
    drawText(cv, x0 + 62, y0 + 22, "M TELEMETRY", 2, pal.textPrimary);
    drawTextRight(cv, cv.w - 18, y0 + 26, "F30 N20", 1, pal.textMuted);

    drawDriveModeBar(cv, x0 + 18, y0 + 56, pw - 36, 38, p.driveMode, pal);

    const TelemetryThermalPhase phase = computeThermalPhase(p);
    if (phase == kTelPhaseCooldown) {
        drawCooldownRing(cv, x0 + pw / 2, y0 + 240, 82, p.turboCooldownSec, pal);
        return;
    }

    const int cvVal = (p.flags & nbt::car::kTelFlagPowerValid) != 0 ? (int)nbt::car::kwTenthsToCv(p.powerKwTenths) : 0;
    const int nmVal = (p.flags & nbt::car::kTelFlagTorqueValid) != 0 && p.torqueNmTenths > 0 ? (int)((p.torqueNmTenths + 5) / 10) : 0;
    const int rpmVal = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;
    char buf[32];

    // Power
    drawText(cv, x0 + 20, y0 + 112, "POTENCIA", 1, pal.textMuted);
    snprintf(buf, sizeof(buf), "PK %d CV", peaks.peakPowerCv);
    drawTextRight(cv, cv.w - 20, y0 + 112, buf, 1, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", cvVal);
    drawText(cv, x0 + 20, y0 + 128, buf, 4, pal.textPrimary);
    drawText(cv, x0 + 28 + textWidth(buf, 4), y0 + 144, "CV", 2, pal.textLabel);
    drawSegmentedBar(cv, x0 + 20, y0 + 170, pw - 40, 20, 24, 3, 6, cvVal, peaks.peakPowerCv, peaks.maxPowerCv, pal);

    // Torque
    drawText(cv, x0 + 20, y0 + 208, "TORQUE", 1, pal.textMuted);
    snprintf(buf, sizeof(buf), "PK %d NM", peaks.peakTorqueNm);
    drawTextRight(cv, cv.w - 20, y0 + 208, buf, 1, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", nmVal);
    drawText(cv, x0 + 20, y0 + 224, buf, 4, pal.textPrimary);
    drawText(cv, x0 + 28 + textWidth(buf, 4), y0 + 240, "NM", 2, pal.textLabel);
    drawSegmentedBar(cv, x0 + 20, y0 + 266, pw - 40, 20, 24, 3, 6, nmVal, peaks.peakTorqueNm, peaks.maxTorqueNm, pal);

    // RPM strip
    snprintf(buf, sizeof(buf), "%d RPM", rpmVal);
    drawText(cv, x0 + 20, y0 + 304, buf, 2, pal.textPrimary);
    const char* gear = (p.flags & nbt::car::kTelFlagGearValid) != 0
        ? nbt::car::gearLabel(p.gearCode, p.driveMode) : "--";
    drawTextRight(cv, cv.w - 20, y0 + 304, gear, 2, pal.mLightBlue);
    drawSegmentedBar(cv, x0 + 20, y0 + 328, pw - 40, 14, 28, 2, 4, rpmVal, peaks.peakRpm, peaks.maxRpm, pal);

    // Footer: Oil / Coolant / Speed
    const int fy = y0 + 356;
    const int fh = 54;
    const int fw = (pw - 52) / 3;
    roundRect(cv, x0 + 18, fy, x0 + 18 + fw, fy + fh, 4, pal.bgBase);
    strokeRect(cv, x0 + 18, fy, x0 + 18 + fw, fy + fh, 1, pal.border);
    drawText(cv, x0 + 26, fy + 8, "OLEO", 1, pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.oilTempTenthsC / 10));
    } else {
        snprintf(buf, sizeof(buf), "--*C");
    }
    drawText(cv, x0 + 26, fy + 26, buf, 2, oilColor(p, pal));

    const int x2 = x0 + 26 + fw;
    roundRect(cv, x2, fy, x2 + fw, fy + fh, 4, pal.bgBase);
    strokeRect(cv, x2, fy, x2 + fw, fy + fh, 1, pal.border);
    drawText(cv, x2 + 8, fy + 8, "AGUA", 1, pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        snprintf(buf, sizeof(buf), "%d*C", (int)(p.coolantTempTenthsC / 10));
    } else {
        snprintf(buf, sizeof(buf), "--*C");
    }
    drawText(cv, x2 + 8, fy + 26, buf, 2, coolantColor(p, pal));

    const int x3 = x2 + 8 + fw;
    roundRect(cv, x3, fy, x3 + fw, fy + fh, 4, pal.bgBase);
    strokeRect(cv, x3, fy, x3 + fw, fy + fh, 1, pal.border);
    drawText(cv, x3 + 8, fy + 8, "KM/H", 1, pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagSpeedValid) != 0) {
        snprintf(buf, sizeof(buf), "%d", (int)(p.speedKmhTenths / 10));
    } else {
        snprintf(buf, sizeof(buf), "--");
    }
    drawText(cv, x3 + 8, fy + 26, buf, 2, pal.textPrimary);
}

// Mode 3: 470 x 54 floating HUD pill at x = cv.w - 486, y = 16 (strictly inside [794..1263] x [16..69]).
void paintHudPill(TelemetryCanvas& cv, const nbt::car::NbtTelemetryPacket& p, const Palette& pal) {
    const int pw = 470;
    const int ph = 54;
    const int x0 = cv.w - 486;
    const int y0 = 16;
    if (x0 < 0 || y0 + ph > cv.h) return;

    roundRect(cv, x0, y0, x0 + pw, y0 + ph, 4, pal.panelAlpha);
    strokeRect(cv, x0, y0, x0 + pw, y0 + ph, 1, pal.borderBlue);
    // Keep M stripes strictly inside the pill rectangle.
    fillRect(cv, x0 + 2, y0 + 2, x0 + 5, y0 + ph - 2, pal.mLightBlue);
    fillRect(cv, x0 + 5, y0 + 2, x0 + 8, y0 + ph - 2, pal.mDarkBlue);
    fillRect(cv, x0 + 8, y0 + 2, x0 + 11, y0 + ph - 2, pal.mRed);

    const int cvVal = (p.flags & nbt::car::kTelFlagPowerValid) != 0 ? (int)nbt::car::kwTenthsToCv(p.powerKwTenths) : 0;
    const int nmVal = (p.flags & nbt::car::kTelFlagTorqueValid) != 0 && p.torqueNmTenths > 0 ? (int)((p.torqueNmTenths + 5) / 10) : 0;
    const char* modeLbl = nbt::car::driveModeLabel(p.driveMode);
    char buf[64];
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        snprintf(buf, sizeof(buf), "%3dCV | %3dNM | %d*C", cvVal, nmVal, (int)(p.oilTempTenthsC / 10));
    } else {
        snprintf(buf, sizeof(buf), "%3dCV | %3dNM | --*C", cvVal, nmVal);
    }
    drawText(cv, x0 + 22, y0 + 20, buf, 2, pal.textPrimary);
    drawTextRight(cv, x0 + pw - 16, y0 + 22, modeLbl, 1, pal.mLightBlue);
}

// Mode 4: Full-screen M Performance Cockpit (1280x480 native, or 1208x480 leaving left 72 px AA rail clear).
void paintFullCockpit(TelemetryCanvas& cv, const nbt::car::NbtTelemetryPacket& p,
                      const TelemetryPeakTracker& peaks, bool aaActive, const Palette& pal) {
    const int x0 = aaActive ? 72 : 0;
    const int w = cv.w - x0;
    if (w <= 0) return;

    fillRect(cv, x0, 0, cv.w, cv.h, pal.panel);
    if (aaActive) fillRect(cv, x0, 0, x0 + 1, cv.h, pal.border);
    drawTopStripe(cv, x0, cv.w, 0, 8, pal);

    // Header row
    drawMLogoStripes(cv, x0 + 28, 22, 10, 32, 4, 8, pal);
    drawText(cv, x0 + 82, 26, "M TELEMETRY", 3, pal.textPrimary);
    drawDriveModeBar(cv, x0 + w / 2 - 140, 20, 280, 40, p.driveMode, pal);
    const char* phaseLbl = "PERFORMANCE";
    uint32_t phaseCol = pal.textMuted;
    const TelemetryThermalPhase phase = computeThermalPhase(p);
    if (phase == kTelPhaseWarmup) { phaseLbl = "WARMUP N20"; phaseCol = pal.oilCold; }
    else if (phase == kTelPhaseCooldown) { phaseLbl = "COOL-DOWN"; phaseCol = pal.oilAmber; }
    drawTextRight(cv, cv.w - 28, 32, phaseLbl, 2, phaseCol);

    char buf[32];
    const int rpmVal = (p.flags & nbt::car::kTelFlagRpmValid) != 0 ? (int)p.rpm : 0;
    const int spdVal = (p.flags & nbt::car::kTelFlagSpeedValid) != 0 ? (int)(p.speedKmhTenths / 10) : 0;
    const int cvVal  = (p.flags & nbt::car::kTelFlagPowerValid) != 0 ? (int)nbt::car::kwTenthsToCv(p.powerKwTenths) : 0;
    const int nmVal  = (p.flags & nbt::car::kTelFlagTorqueValid) != 0 && p.torqueNmTenths > 0 ? (int)((p.torqueNmTenths + 5) / 10) : 0;

    // Top RPM band (36 slanted segments)
    roundRect(cv, x0 + 28, 76, cv.w - 28, 178, 4, pal.bgBase);
    strokeRect(cv, x0 + 28, 76, cv.w - 28, 178, 1, pal.border);
    snprintf(buf, sizeof(buf), "%d", rpmVal);
    drawText(cv, x0 + 48, 92, buf, 5, pal.textPrimary);
    drawText(cv, x0 + 58 + textWidth(buf, 5), 112, "RPM", 2, pal.textLabel);

    const char* gear = (p.flags & nbt::car::kTelFlagGearValid) != 0
        ? nbt::car::gearLabel(p.gearCode, p.driveMode) : "--";
    drawText(cv, x0 + w / 2 - textWidth(gear, 5) / 2, 92, gear, 5, pal.mLightBlue);

    snprintf(buf, sizeof(buf), "%d", spdVal);
    drawTextRight(cv, cv.w - 118, 92, buf, 5, pal.textPrimary);
    drawTextRight(cv, cv.w - 48, 112, "KM/H", 2, pal.textLabel);
    drawSegmentedBar(cv, x0 + 48, 144, w - 96, 22, 36, 4, 7, rpmVal, peaks.peakRpm, peaks.maxRpm, pal);

    // Lower columns: Left (Power + Torque), Center (G-Meter or Cooldown Ring), Right (Thermal N20)
    const int colTop = 198;
    const int colH = 256;
    const int leftW = (w - 92) * 44 / 100;
    const int midW = (w - 92) * 26 / 100;
    const int rightW = (w - 92) - leftW - midW;

    // Left column: Power + Torque
    roundRect(cv, x0 + 28, colTop, x0 + 28 + leftW, colTop + colH, 4, pal.bgBase);
    strokeRect(cv, x0 + 28, colTop, x0 + 28 + leftW, colTop + colH, 1, pal.border);
    drawText(cv, x0 + 46, colTop + 18, "POTENCIA", 1, pal.textMuted);
    snprintf(buf, sizeof(buf), "PK %d CV", peaks.peakPowerCv);
    drawTextRight(cv, x0 + 10 + leftW, colTop + 18, buf, 1, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", cvVal);
    drawText(cv, x0 + 46, colTop + 36, buf, 4, pal.textPrimary);
    drawText(cv, x0 + 54 + textWidth(buf, 4), colTop + 52, "CV", 2, pal.textLabel);
    drawSegmentedBar(cv, x0 + 46, colTop + 80, leftW - 36, 22, 24, 3, 6, cvVal, peaks.peakPowerCv, peaks.maxPowerCv, pal);

    drawText(cv, x0 + 46, colTop + 132, "TORQUE", 1, pal.textMuted);
    snprintf(buf, sizeof(buf), "PK %d NM", peaks.peakTorqueNm);
    drawTextRight(cv, x0 + 10 + leftW, colTop + 132, buf, 1, pal.textMuted);
    snprintf(buf, sizeof(buf), "%d", nmVal);
    drawText(cv, x0 + 46, colTop + 150, buf, 4, pal.textPrimary);
    drawText(cv, x0 + 54 + textWidth(buf, 4), colTop + 166, "NM", 2, pal.textLabel);
    drawSegmentedBar(cv, x0 + 46, colTop + 194, leftW - 36, 22, 24, 3, 6, nmVal, peaks.peakTorqueNm, peaks.maxTorqueNm, pal);

    // Center column: Cooldown Ring or G-Meter 2D
    const int mx = x0 + 46 + leftW;
    roundRect(cv, mx, colTop, mx + midW, colTop + colH, 4, pal.bgBase);
    strokeRect(cv, mx, colTop, mx + midW, colTop + colH, 1, pal.border);
    if (phase == kTelPhaseCooldown) {
        drawCooldownRing(cv, mx + midW / 2, colTop + colH / 2 - 4, 72, p.turboCooldownSec, pal);
    } else {
        drawGMeter2D(cv, mx + midW / 2, colTop + colH / 2 - 12, 74, p, pal);
    }

    // Right column: Thermal N20 (Oil + Coolant + Outside)
    const int rx = mx + 18 + midW;
    roundRect(cv, rx, colTop, rx + rightW, colTop + colH, 4, pal.bgBase);
    strokeRect(cv, rx, colTop, rx + rightW, colTop + colH, 1, pal.border);
    drawText(cv, rx + 18, colTop + 18, "OLEO N20", 1, pal.textMuted);
    drawTextRight(cv, rx + rightW - 18, colTop + 18, oilTag(p), 1, oilColor(p, pal));
    if ((p.flags & nbt::car::kTelFlagOilValid) != 0 && p.oilTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        const int oilC = (int)(p.oilTempTenthsC / 10);
        snprintf(buf, sizeof(buf), "%d*C", oilC);
        drawText(cv, rx + 18, colTop + 38, buf, 4, oilColor(p, pal));
        drawSegmentedBar(cv, rx + 18, colTop + 82, rightW - 36, 18, 18, 3, 5,
                         clampInt(oilC - 40, 0, 100),
                         peaks.hasPeakOil ? clampInt(peaks.peakOilC - 40, 0, 100) : 0, 100, pal);
    } else {
        drawText(cv, rx + 18, colTop + 38, "--*C", 4, pal.textMuted);
        drawSegmentedBar(cv, rx + 18, colTop + 82, rightW - 36, 18, 18, 3, 5, 0, 0, 100, pal);
    }

    drawText(cv, rx + 18, colTop + 132, "AGUA N20", 1, pal.textMuted);
    if ((p.flags & nbt::car::kTelFlagCoolantValid) != 0 && p.coolantTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        const int coolC = (int)(p.coolantTempTenthsC / 10);
        snprintf(buf, sizeof(buf), "%d*C", coolC);
        drawText(cv, rx + 18, colTop + 152, buf, 4, coolantColor(p, pal));
        drawSegmentedBar(cv, rx + 18, colTop + 196, rightW - 36, 18, 18, 3, 5,
                         clampInt(coolC - 40, 0, 90),
                         peaks.hasPeakCoolant ? clampInt(peaks.peakCoolantC - 40, 0, 90) : 0, 90, pal);
    } else {
        drawText(cv, rx + 18, colTop + 152, "--*C", 4, pal.textMuted);
        drawSegmentedBar(cv, rx + 18, colTop + 196, rightW - 36, 18, 18, 3, 5, 0, 0, 90, pal);
    }

    if ((p.flags & nbt::car::kTelFlagOutsideValid) != 0 && p.outsideTempTenthsC != (int16_t)nbt::car::kTelemetryTempNone) {
        snprintf(buf, sizeof(buf), "EXT %d*C", (int)(p.outsideTempTenthsC / 10));
        drawTextRight(cv, rx + rightW - 18, colTop + 230, buf, 1, pal.textMuted);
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
                    bool aaActive) {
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
            paintIdriveSplit(cv, pkt, peaks, pal);
            break;
        case nbt::car::kTelemetryHudPill:
            paintHudPill(cv, pkt, pal);
            break;
        case nbt::car::kTelemetryFullCockpit:
            paintFullCockpit(cv, pkt, peaks, aaActive, pal);
            break;
        default:
            break;
    }
}

} // namespace nbt
