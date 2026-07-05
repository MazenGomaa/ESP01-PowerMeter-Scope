// ============================================================
//  DATA-MODE & ERROR-SCREEN DRAWING
// ============================================================
#include <Arduino.h>

#include "globals.h"
#include "ina.h"
#include "ui.h"

// ============================================================
//  ERROR SCREEN — shown whenever gInaOk == false
//
//  ┌──────────────────────────────┐
//  │                              │
//  │    !! SENSOR ERROR !!        │
//  │                              │
//  │   INA219 not detected        │
//  │   Check wiring / power       │
//  │                              │
//  │   Retrying...       0x40     │
//  └──────────────────────────────┘
//
//  The address reminder helps the user verify pull-ups and
//  the correct A0/A1 jumper state at a glance.
// ============================================================

void drawErrorScreen() {
    // Flashing border — uses the existing gFlashState toggle
    if (gFlashState) {
        display.drawRect(0, 0, OLED_W, OLED_H, SSD1306_WHITE);
    }

    display.setTextSize(1);

    // Main error title (centred, inverted block for emphasis)
    display.fillRect(0, 10, OLED_W, 12, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setCursor(14, 12);
    display.print(F("!! SENSOR ERROR !!"));
    display.setTextColor(SSD1306_WHITE);

    // Explanation lines
    display.setCursor(10, 28);
    display.print(F("INA219 not detected"));
    display.setCursor(10, 38);
    display.print(F("Check wiring/power"));

    // Retry indicator + I²C address reminder
    display.setCursor(4, 52);
    display.print(F("Retrying..."));
    display.setCursor(86, 52);
    display.print(F("@ 0x"));
    display.print(INA219_ADDR, HEX);
}

// ============================================================
//  DATA MODE DRAW
//
//  ┌──────────────────────────────┐
//  │ Range: 32V/2A                │ y=0, size 1
//  ├──────────────────────────────┤ y=9
//  │ 3.300 V                      │ y=12, size 2  (or OVR flash)
//  │ 450.0 mA                     │ y=30, size 2  (or OVR flash)
//  ├──────────────────────────────┤ y=50
//  │ 1485.0 mW       0.41 mWh     │ y=53, size 1
//  └──────────────────────────────┘
// ============================================================

void drawDataMode() {
    float maxV, maxI;
    getOvrLimits(maxV, maxI);
    bool ovV = (gVoltage_V         > maxV);
    bool ovI = (fabsf(gCurrent_mA) > maxI);

    display.setTextSize(1);
    display.setCursor(0, 0);
    // In AUTO mode show "Auto:" prefix + the effective hardware range so the
    // user can see which range was selected. In manual modes show "Range:".
    if (gInaRange == INA_AUTO) {
        display.print(F("Auto: "));
    } else {
        display.print(F("Range: "));
    }
    display.print(inaRangeName());
    display.drawFastHLine(0, 9, OLED_W, SSD1306_WHITE);

    // Voltage row
    if (ovV) {
        if (gFlashState) {
            display.setTextSize(1);
            display.setCursor(2, 14);
            display.print(F("!! OVERVOLTAGE !!"));
        }
    } else {
        display.setTextSize(2);
        display.setCursor(0, 12);
        display.print(gVoltage_V, 3);
        display.setTextSize(1);
        display.print(F(" V"));
    }

    // Current row
    if (ovI) {
        if (gFlashState) {
            display.setTextSize(1);
            display.setCursor(2, 32);
            display.print(F("!! OVERCURRENT !!"));
        }
    } else {
        display.setTextSize(2);
        display.setCursor(0, 30);
        display.print(gCurrent_mA, 1);
        display.setTextSize(1);
        display.print(F(" mA"));
    }

    display.drawFastHLine(0, 50, OLED_W, SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 53);
    display.print(gPower_mW, 1);
    display.print(F(" mW"));
    display.setCursor(68, 53);
    display.print(gEnergy_mWh, 2);
    display.print(F(" mWh"));
}

// ============================================================
//  ENERGY RESET — VISUAL CONFIRMATION
// ============================================================

void flashInvertDisplay() {
    for (uint8_t i = 0; i < 4; i++) {
        display.invertDisplay(!(i & 1));
        unsigned long t = millis();
        while (millis() - t < 100) yield();
    }
    display.invertDisplay(false);
}
