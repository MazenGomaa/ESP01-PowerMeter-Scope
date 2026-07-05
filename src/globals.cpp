// ============================================================
//  SHARED OBJECTS & GLOBAL STATE — definitions
// ============================================================
#include <Wire.h>

#include "globals.h"

// ── Hardware objects ─────────────────────────────────────────
// clkDuring/clkAfter both 400 kHz: the library otherwise resets the bus
// to 100 kHz after every display transfer, slowing all INA219 reads.
Adafruit_SSD1306 display(OLED_W, OLED_H, &Wire, -1, 400000UL, 400000UL);
Adafruit_INA219  ina219;

// ── Mode / range selection ───────────────────────────────────
DisplayMode  gMode          = MODE_DATA;
InaRange     gInaRange      = INA_32V_2A;   // selected mode (may be INA_AUTO)
InaRange     gEffectiveRange = INA_32V_2A;  // actual hardware range currently applied
ScopeCfg     gScopeCfg      = SC_20MS_AUTO;
ScopeSignal  gScopeSignal   = SCOPE_CURRENT;

// ── Live measurements ────────────────────────────────────────
float   gVoltage_V  = 0.0f;
float   gCurrent_mA = 0.0f;
float   gPower_mW   = 0.0f;
double  gEnergy_mWh = 0.0;
unsigned long gLastEnergyMs = 0;

// ── INA219 connection state ──────────────────────────────────
bool          gInaOk          = false;      // true only when INA219 is responding
unsigned long gLastReconnectMs= 0;          // millis() of last reconnect attempt
bool          gInaSettling    = false;
unsigned long gInaSettleStart = 0;

// ── Oscilloscope buffer ──────────────────────────────────────
float   gScopeBuf[OLED_W];
uint8_t gScopeHead  = 0;
float   gScopePeak  = AUTOSCALE_FLOOR_I_MA;

// ── Display flash / timing ───────────────────────────────────
bool          gFlashState = false;
unsigned long gFlashMs    = 0;
unsigned long gLastSampleMs = 0;
unsigned long gLastDrawMs   = 0;
unsigned long gLastEepromMs = 0;

// ── Buttons ──────────────────────────────────────────────────
Btn gBtnMode = {PIN_BTN_MODE, false, 0, false, false, false, 0, false};
Btn gBtnSet  = {PIN_BTN_SET,  false, 0, false, false, false, 0, false};
