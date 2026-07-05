// ============================================================
//  SHARED OBJECTS & GLOBAL STATE
//  Definitions live in src/globals.cpp
// ============================================================
#pragma once

#include <Adafruit_SSD1306.h>
#include <Adafruit_INA219.h>

#include "config.h"
#include "types.h"

// ── Hardware objects ─────────────────────────────────────────
extern Adafruit_SSD1306 display;
extern Adafruit_INA219  ina219;

// ── Mode / range selection ───────────────────────────────────
extern DisplayMode  gMode;
extern InaRange     gInaRange;        // selected mode (may be INA_AUTO)
extern InaRange     gEffectiveRange;  // actual hardware range currently applied
extern ScopeCfg     gScopeCfg;
extern ScopeSignal  gScopeSignal;

// ── Live measurements ────────────────────────────────────────
extern float   gVoltage_V;
extern float   gCurrent_mA;
extern float   gPower_mW;
extern double  gEnergy_mWh;
extern unsigned long gLastEnergyMs;

// ── INA219 connection state ──────────────────────────────────
extern bool          gInaOk;           // true only when INA219 is responding
extern unsigned long gLastReconnectMs; // millis() of last reconnect attempt
extern bool          gInaSettling;
extern unsigned long gInaSettleStart;

// ── Oscilloscope buffer ──────────────────────────────────────
extern float   gScopeBuf[OLED_W];
extern uint8_t gScopeHead;
extern float   gScopePeak;

// ── Display flash / timing ───────────────────────────────────
extern bool          gFlashState;
extern unsigned long gFlashMs;
extern unsigned long gLastSampleMs;
extern unsigned long gLastDrawMs;
extern unsigned long gLastEepromMs;

// ── Buttons ──────────────────────────────────────────────────
extern Btn gBtnMode;
extern Btn gBtnSet;
