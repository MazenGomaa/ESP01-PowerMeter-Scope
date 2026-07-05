// ============================================================
//  SCOPE HELPERS, BUFFER & OSCILLOSCOPE MODE DRAW
// ============================================================
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "globals.h"
#include "scope.h"

float autoScaleFloor() {
    switch (gScopeSignal) {
        case SCOPE_VOLTAGE: return AUTOSCALE_FLOOR_V_V;
        case SCOPE_POWER:   return AUTOSCALE_FLOOR_P_MW;
        default:            return AUTOSCALE_FLOOR_I_MA;
    }
}

const char* scopeSignalLabel() {
    switch (gScopeSignal) {
        case SCOPE_VOLTAGE: return "V";
        case SCOPE_POWER:   return "P";
        default:            return "I";
    }
}

const char* scopeCfgName() {
    switch (gScopeCfg) {
        case SC_20MS_AUTO:  return "20ms/Auto";
        case SC_100MS_AUTO: return "100ms/Auto";
        case SC_20MS_F400:  return "20ms/400mA";
        case SC_20MS_F2000: return "20ms/2A";
        default:            return "???";
    }
}

// When the fixed-mA configs are active but a non-current signal is selected,
// show "Auto" in the header so the user isn't confused by a stale fixed label.
const char* scopeCfgDisplayName() {
    if (gScopeSignal != SCOPE_CURRENT) {
        return (gScopeCfg == SC_100MS_AUTO) ? "100ms/Auto" : "20ms/Auto";
    }
    return scopeCfgName();
}

// ============================================================
//  OSCILLOSCOPE BUFFER
// ============================================================

void pushSample() {
    float val;
    switch (gScopeSignal) {
        case SCOPE_VOLTAGE: val = gVoltage_V;  break;
        case SCOPE_POWER:   val = gPower_mW;   break;
        default:            val = gCurrent_mA; break;
    }
    gScopeBuf[gScopeHead] = val;
    gScopeHead = (gScopeHead + 1) % OLED_W;
}

// ============================================================
//  OSCILLOSCOPE MODE DRAW
//
//  All signals are unsigned / bottom-anchored:
//    zero  → solid baseline at GR_BOT
//    max   → top of graph area
//
//  Scale label is drawn LAST with a black fill-rect so the
//  waveform can never overwrite the text.
// ============================================================

void drawScopeMode() {
    const int GR_TOP = SCOPE_HDR_H + 1;
    const int GR_H   = OLED_H - GR_TOP;
    const int GR_BOT = GR_TOP + GR_H - 1;

    // ── Amplitude scale ───────────────────────────────────────
    float ampMax     = 0.0f;
    bool  fixedScale = false;

    if (gScopeSignal == SCOPE_CURRENT) {
        switch (gScopeCfg) {
            case SC_20MS_F400:  ampMax = 400.0f;  fixedScale = true; break;
            case SC_20MS_F2000: ampMax = 2000.0f; fixedScale = true; break;
            default: break;
        }
    }

    if (!fixedScale) {
        const float flr = autoScaleFloor();
        float peakNow = flr;
        for (uint8_t i = 0; i < OLED_W; i++) {
            if (gScopeBuf[i] > peakNow) peakNow = gScopeBuf[i];
        }
        gScopePeak = max(gScopePeak * 0.95f, peakNow * 1.2f);
        if (gScopePeak < flr) gScopePeak = flr;
        ampMax = gScopePeak;
    }
    if (ampMax < 0.001f) ampMax = 0.001f;

    // ── Header bar ────────────────────────────────────────────
    display.fillRect(0, 0, OLED_W, SCOPE_HDR_H, SSD1306_BLACK);
    display.setTextSize(1);
    display.setCursor(0, 2);

    display.print(scopeSignalLabel());
    display.print(':');
    switch (gScopeSignal) {
        case SCOPE_CURRENT:
            display.print((uint16_t)fabsf(gCurrent_mA));
            display.print(F("mA"));
            break;
        case SCOPE_VOLTAGE:
            display.print(gVoltage_V, 2);
            display.print(F("V"));
            break;
        case SCOPE_POWER:
            // fabsf + uint32_t: max possible is 32 V x 3200 mA = 102400 mW,
            // which overflows uint16_t, and a negative float -> unsigned
            // cast is undefined behavior.
            display.print((uint32_t)fabsf(gPower_mW));
            display.print(F("mW"));
            break;
        default:
            break;
    }

    const char* cfgStr = scopeCfgDisplayName();
    uint8_t     cfgLen = (uint8_t)strlen(cfgStr);
    display.setCursor(OLED_W - cfgLen * 6, 2);
    display.print(cfgStr);

    display.drawFastHLine(0, SCOPE_HDR_H, OLED_W, SSD1306_WHITE);

    // ── Background grid ───────────────────────────────────────
    for (int gx = 32; gx < OLED_W; gx += 32) {
        for (int gy = GR_TOP; gy < OLED_H; gy += 2)
            display.drawPixel(gx, gy, SSD1306_WHITE);
    }
    {
        int y25 = GR_TOP + GR_H / 4;
        int y50 = GR_TOP + GR_H / 2;
        int y75 = GR_TOP + 3 * GR_H / 4;
        for (int gx = 0; gx < OLED_W; gx += 4) {
            display.drawPixel(gx, y25, SSD1306_WHITE);
            display.drawPixel(gx, y50, SSD1306_WHITE);
            display.drawPixel(gx, y75, SSD1306_WHITE);
        }
    }

    // ── Solid baseline at bottom ──────────────────────────────
    display.drawFastHLine(0, GR_BOT, OLED_W, SSD1306_WHITE);

    // ── Waveform — bottom-anchored unsigned ───────────────────
    int prevY = -1;
    for (int x = 0; x < OLED_W; x++) {
        uint8_t idx   = (gScopeHead + (uint8_t)x) % OLED_W;
        float   ratio = constrain(gScopeBuf[idx] / ampMax, 0.0f, 1.0f);
        int     py    = GR_BOT - (int)(ratio * (float)(GR_H - 2));
        py = constrain(py, GR_TOP, GR_BOT - 1);

        if (prevY >= 0)
            display.drawLine(x - 1, prevY, x, py, SSD1306_WHITE);
        else
            display.drawPixel(x, py, SSD1306_WHITE);
        prevY = py;
    }

    // ── Scale label — drawn LAST with black background ────────
    // Placed after the waveform loop so it always renders on top.
    char scaleStr[10];
    switch (gScopeSignal) {
        case SCOPE_CURRENT:
            if (ampMax >= 1000.0f)
                snprintf(scaleStr, sizeof(scaleStr), "%.1fA",  ampMax / 1000.0f);
            else
                snprintf(scaleStr, sizeof(scaleStr), "%dmA",   (int)ampMax);
            break;
        case SCOPE_VOLTAGE:
            snprintf(scaleStr, sizeof(scaleStr), "%.1fV", ampMax);
            break;
        case SCOPE_POWER:
            if (ampMax >= 1000.0f)
                snprintf(scaleStr, sizeof(scaleStr), "%.1fW",  ampMax / 1000.0f);
            else
                snprintf(scaleStr, sizeof(scaleStr), "%dmW",   (int)ampMax);
            break;
        default:
            scaleStr[0] = '\0';
            break;
    }
    uint8_t slen = (uint8_t)strlen(scaleStr);
    int     lx   = OLED_W - slen * 6;
    int     ly   = GR_TOP + 2;
    display.fillRect(lx, ly, slen * 6, 8, SSD1306_BLACK);
    display.setCursor(lx, ly);
    display.print(scaleStr);
}
