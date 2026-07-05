/*
 * ============================================================
 *  ESP-01  Power Meter  +  Multi-Signal Mini Oscilloscope
 *  Signals: Current (mA), Voltage (V), Power (mW)
 * ============================================================
 *
 *  NOTE — single-file Arduino IDE variant.
 *  ----------------------------------------
 *  This sketch is the Arduino-IDE build of the PlatformIO project
 *  in this folder (src/ + include/). The split sources are the
 *  primary code; this file is kept in sync manually. If you build
 *  with PlatformIO, this file is ignored.
 *
 *  Hardware
 *  --------
 *    MCU     : ESP8266 ESP-01
 *    Sensor  : INA219 power monitor  (I²C addr 0x40)
 *    Display : SSD1306 128×64 OLED   (I²C addr 0x3C)
 *    Buttons : Mode → GPIO1 (TX), Set → GPIO3 (RX), active-low
 *
 *  Wiring (I²C shared bus)
 *  -----------------------
 *    GPIO0 → SDA  (INA219 + OLED)
 *    GPIO2 → SCL  (INA219 + OLED)
 *    3V3   → VCC of both INA219 and OLED
 *    GND   → GND of both
 *    GPIO1 → Mode button (other leg to GND)
 *    GPIO3 → Set  button (other leg to GND)
 *
 *  Oscilloscope Button Map (scope mode)
 *  -------------------------------------
 *    Set SHORT press → cycle signal:   I(mA) → V(V) → P(mW) → …
 *    Set LONG  press → cycle config:   20ms/Auto → 100ms/Auto →
 *                                      20ms/400mA → 20ms/2A → …
 *                                      (fixed-mA configs auto-override
 *                                       to auto-scale for V and P)
 *
 *  Required libraries (Arduino Library Manager)
 *  --------------------------------------------------------
 *    Adafruit SSD1306  2.5.17
 *    Adafruit GFX      1.12.6
 *    Adafruit INA219   1.2.3
 *
 *  Arduino IDE board settings (Generic ESP8266 Module)
 *  ---------------------------------------------------
 *    Flash Mode : DOUT  (most ESP-01 modules cannot boot QIO)
 *    Flash Size : 1MB
 *
 *  ⚠  Do NOT call Serial.begin() — GPIO1/3 are used as button pins.
 *
 * ============================================================
 */

// ============================================================
//  CONFIGURABLE SETTINGS
// ============================================================

// ── Pin assignment per target ────────────────────────────────
// I²C bus (shared by INA219 + OLED) and the two active-low buttons
// (internal pull-ups are used on every target).
#if defined(ESP8266)
// ESP-01: I²C on GPIO0/2, buttons on the UART pins.
// ⚠ GPIO1 (TX) is actively driven HIGH by the boot ROM during reset, so
//   holding the Mode button at power-on shorts a driven output to GND.
//   A ~470 Ω series resistor on each button protects the pins.
// ⚠ Do NOT call Serial.begin() on this target — GPIO1/3 are buttons.
#define PIN_SDA                 0
#define PIN_SCL                 2
#define PIN_BTN_MODE            1           // GPIO1 (TX)
#define PIN_BTN_SET             3           // GPIO3 (RX)
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
// ESP32-C3: plain GPIOs, clear of the strapping pins (2, 8, 9).
#define PIN_SDA                 4
#define PIN_SCL                 5
#define PIN_BTN_MODE            6
#define PIN_BTN_SET             7
#elif defined(ESP32)
// Classic ESP32: standard I²C pins; 32/33 have internal pull-ups and
// are not strapping pins.
#define PIN_SDA                 21
#define PIN_SCL                 22
#define PIN_BTN_MODE            32
#define PIN_BTN_SET             33
#else
#error "Unsupported target - add a pin map here in config.h"
#endif

// OLED
#define OLED_ADDR               0x3C
#define OLED_W                  128
#define OLED_H                  64

// Button timing
#define DEBOUNCE_MS             50UL
#define LONG_PRESS_MS           1000UL

// INA219
#define INA219_ADDR             0x40        // default I²C address
#define INA_SETTLE_MS           15UL
#define INA_RECONNECT_MS        1000UL      // how often to retry when disconnected

// Auto-range tuning
// DOWN_COUNT : consecutive low readings required before narrowing range.
//              2 = ~40 ms response (snappy). Raise to reduce oscillation risk.
// DOWN_THRESH : fraction of next-range max below which downgrade is considered.
//              0.40 = signal must be < 40% of next range's ceiling to downgrade.
// UP_THRESH   : fraction of current-range max above which upgrade fires instantly.
//              0.80 = upgrade at 80% of ceiling (leaves 20% headroom).
#define AUTORANGE_DOWN_COUNT    2
#define AUTORANGE_DOWN_THRESH   0.40f
#define AUTORANGE_UP_THRESH     0.80f

// Display
#define FLASH_INTERVAL_MS       280UL
#define DRAW_INTERVAL_MS        33UL        // ~30 fps
#define SCOPE_HDR_H             11          // header bar height (px)

// Energy / EEPROM — two independent blocks in flash
//   Block A (energy) : bytes 0–8   (8-byte double + 1-byte magic)
//   Block B (settings): bytes 9–13 (4 settings bytes + 1-byte magic)
#define EEPROM_ENERGY_ADDR          0
#define EEPROM_MAGIC_ADDR           8
#define EEPROM_MAGIC_VAL            0xBE
#define EEPROM_SETTINGS_ADDR        9       // gMode, gInaRange, gScopeCfg, gScopeSignal
#define EEPROM_SETTINGS_MAGIC_ADDR  13
#define EEPROM_SETTINGS_MAGIC_VAL   0xA7
#define EEPROM_TOTAL_SIZE           14      // total bytes to allocate
#define EEPROM_SAVE_INTERVAL_MS     3600000UL

// Set to 0 to strip EEPROM energy logging
#define ENABLE_ENERGY_LOGGING   1

// Overrange limits per INA219 range
#define OVR_V_32V_2A            32.0f
#define OVR_I_32V_2A            2000.0f
#define OVR_V_32V_1A            32.0f
#define OVR_I_32V_1A            1000.0f
#define OVR_V_16V_400MA         16.0f
#define OVR_I_16V_400MA         400.0f

// Plausibility guard for raw INA219 readings
#define INA_MIN_V               -0.5f
#define INA_MAX_V               40.0f
#define INA_MIN_I               -3200.0f
#define INA_MAX_I                3200.0f

// Auto-scale floor per signal (prevents scale collapsing on a quiet signal)
#define AUTOSCALE_FLOOR_I_MA    10.0f
#define AUTOSCALE_FLOOR_V_V     0.5f
#define AUTOSCALE_FLOOR_P_MW    10.0f

// ============================================================
//  INCLUDES
// ============================================================
#include <Wire.h>
#ifdef ESP8266
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_INA219.h>
#include <EEPROM.h>

// ============================================================
//  OBJECTS
// ============================================================
// clkDuring/clkAfter both 400 kHz: the library otherwise resets the bus
// to 100 kHz after every display transfer, slowing all INA219 reads.
Adafruit_SSD1306 display(OLED_W, OLED_H, &Wire, -1, 400000UL, 400000UL);
Adafruit_INA219  ina219;

// ============================================================
//  TYPES & ENUMERATIONS
// ============================================================

enum DisplayMode : uint8_t { MODE_DATA, MODE_SCOPE };

enum InaRange : uint8_t {
    INA_32V_2A    = 0,
    INA_32V_1A    = 1,
    INA_16V_400MA = 2,
    INA_AUTO      = 3,  // auto-range: firmware selects best range per reading
    INA_RANGE_CNT = 4
};

// Oscilloscope timebase / amplitude configs
enum ScopeCfg : uint8_t {
    SC_20MS_AUTO  = 0,  // 20 ms/sample, auto-scale
    SC_100MS_AUTO = 1,  // 100 ms/sample, auto-scale
    SC_20MS_F400  = 2,  // 20 ms/sample, fixed ±400 mA  (current only)
    SC_20MS_F2000 = 3,  // 20 ms/sample, fixed ±2000 mA (current only)
    SC_CFG_CNT    = 4
};

// Oscilloscope signal source — all signals use bottom-anchored UNSIGNED
// display (zero at the baseline, peak at the top). The meter is wired
// inline with a power source, so negative values cannot occur in practice,
// and unsigned display uses the full graph height.
enum ScopeSignal : uint8_t {
    SCOPE_CURRENT = 0,  // mA
    SCOPE_VOLTAGE = 1,  // V
    SCOPE_POWER   = 2,  // mW
    SCOPE_SIG_CNT = 3
};

struct Btn {
    const uint8_t pin;
    bool          rawLast;
    unsigned long rawChangeMs;
    bool          stable;
    bool          pressed;      // ONE-SHOT short press
    bool          longPressed;  // ONE-SHOT long press
    unsigned long holdStartMs;
    bool          longFired;
};

// ============================================================
//  GLOBAL STATE
// ============================================================

DisplayMode  gMode          = MODE_DATA;
InaRange     gInaRange      = INA_32V_2A;   // selected mode (may be INA_AUTO)
InaRange     gEffectiveRange = INA_32V_2A;  // actual hardware range currently applied
uint8_t      gAutoDownCount  = 0;           // consecutive low readings before downgrade
ScopeCfg     gScopeCfg      = SC_20MS_AUTO;
ScopeSignal  gScopeSignal   = SCOPE_CURRENT;

float   gVoltage_V  = 0.0f;
float   gCurrent_mA = 0.0f;
float   gPower_mW   = 0.0f;
double  gEnergy_mWh = 0.0;

unsigned long gLastEnergyMs   = 0;
bool          gInaOk          = false;      // true only when INA219 is responding
unsigned long gLastReconnectMs= 0;          // millis() of last reconnect attempt
bool          gInaSettling    = false;
unsigned long gInaSettleStart = 0;

float   gScopeBuf[OLED_W];
uint8_t gScopeHead  = 0;
float   gScopePeak  = AUTOSCALE_FLOOR_I_MA;

bool          gFlashState = false;
unsigned long gFlashMs    = 0;

unsigned long gLastSampleMs = 0;
unsigned long gLastDrawMs   = 0;
unsigned long gLastEepromMs = 0;

Btn gBtnMode = {PIN_BTN_MODE, false, 0, false, false, false, 0, false};
Btn gBtnSet  = {PIN_BTN_SET,  false, 0, false, false, false, 0, false};

// ============================================================
//  FORWARD DECLARATIONS
// ============================================================
bool        inaPresent();
void        inaConnect();
void        applyHardwareRange(InaRange r);
void        setInaRange(InaRange r);
void        autoRangeUpdate();
void        readINA();
void        getOvrLimits(float &maxV, float &maxI);
const char* effectiveRangeName(InaRange r);
const char* inaRangeName();
const char* scopeCfgName();
const char* scopeCfgDisplayName();    // effective name (overrides fixed-mA for V/P)
const char* scopeSignalLabel();       // "I", "V", "P"
float       autoScaleFloor();         // per current signal

void updateBtn(Btn &b);
void handleBtns();
void pushSample();
void drawDataMode();
void drawScopeMode();
void drawErrorScreen();
void flashInvertDisplay();

#if ENABLE_ENERGY_LOGGING
  void eepromSave();
  void eepromLoad();
#endif
void settingsSave();
void settingsLoad();

// ============================================================
//  SETUP
// ============================================================
void setup() {
    WiFi.mode(WIFI_OFF);
#ifdef ESP8266
    WiFi.forceSleepBegin();   // ESP8266-only API; WIFI_OFF suffices on ESP32
#endif
    delay(1);

    Wire.begin(PIN_SDA, PIN_SCL);
    Wire.setClock(400000);

    pinMode(PIN_BTN_MODE, INPUT_PULLUP);
    pinMode(PIN_BTN_SET,  INPUT_PULLUP);

    // Retry a few times — a failed OLED init would otherwise be silent
    // (no serial available; GPIO1/3 are button pins). If it still fails
    // we continue anyway: drawing to an absent display is harmless.
    bool oledOk = false;
    for (uint8_t i = 0; i < 3 && !oledOk; i++) {
        oledOk = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
        if (!oledOk) delay(100);
    }
    display.setTextColor(SSD1306_WHITE);
    display.cp437(true);

    display.clearDisplay();
    display.setTextSize(1);
    display.setCursor(10, 10); display.print(F("  Power Meter v2.0"));
    display.setCursor(10, 22); display.print(F("  + Multi-Ch Scope"));
    display.setCursor(4,  36); display.print(F("Set:sig  Lng:cfg"));
    display.setCursor(4,  48); display.print(F("Mde:sw Lng:rst"));
    display.display();

    memset(gScopeBuf, 0, sizeof(gScopeBuf));

    EEPROM.begin(EEPROM_TOTAL_SIZE);
    settingsLoad();   // restore gMode, gInaRange, gScopeCfg, gScopeSignal
#if ENABLE_ENERGY_LOGGING
    eepromLoad();
    gLastEepromMs = millis();
#endif

    // Connect AFTER settingsLoad() so the restored range is actually
    // written to the INA219 calibration registers (not just the variable).
    inaConnect();   // attempt first connection; gInaOk set inside

    gScopePeak = autoScaleFloor();   // floor for the restored scope signal

    delay(1200);

    unsigned long now = millis();
    gLastSampleMs = gLastDrawMs = gFlashMs = now;
}

// ============================================================
//  MAIN LOOP
// ============================================================
void loop() {
    unsigned long now = millis();

    updateBtn(gBtnMode);
    updateBtn(gBtnSet);
    handleBtns();

    // ── INA219 reconnect (non-blocking, retried every INA_RECONNECT_MS) ──
    if (!gInaOk && (now - gLastReconnectMs >= INA_RECONNECT_MS)) {
        gLastReconnectMs = now;
        inaConnect();
    }

    uint16_t samplePeriod =
        (gMode == MODE_SCOPE && gScopeCfg == SC_100MS_AUTO) ? 100 : 20;

    if (gInaSettling && (now - gInaSettleStart >= INA_SETTLE_MS)) {
        gInaSettling = false;
    }

    if (gInaOk && !gInaSettling && (now - gLastSampleMs >= samplePeriod)) {
        gLastSampleMs = now;
        readINA();
        pushSample();
    }

    if (now - gFlashMs >= FLASH_INTERVAL_MS) {
        gFlashMs    = now;
        gFlashState = !gFlashState;
    }

    if (now - gLastDrawMs >= DRAW_INTERVAL_MS) {
        gLastDrawMs = now;
        display.clearDisplay();
        if      (!gInaOk)            drawErrorScreen();
        else if (gMode == MODE_DATA) drawDataMode();
        else                         drawScopeMode();
        display.display();
    }

#if ENABLE_ENERGY_LOGGING
    if (now - gLastEepromMs >= EEPROM_SAVE_INTERVAL_MS) {
        gLastEepromMs = now;
        eepromSave();
    }
#endif
}

// ============================================================
//  INA219 PRESENCE & CONNECTION HELPERS
// ============================================================

bool inaPresent() {
    Wire.beginTransmission(INA219_ADDR);
    return (Wire.endTransmission() == 0);
}

void inaConnect() {
    if (!inaPresent() || !ina219.begin()) {
        gInaOk        = false;
        gInaSettling  = false;
        gVoltage_V    = 0.0f;
        gCurrent_mA   = 0.0f;
        gPower_mW     = 0.0f;
        gLastEnergyMs = 0;
        return;
    }
    setInaRange(gInaRange);   // arms settle timer; handles INA_AUTO
    gInaOk = true;
}

// Write calibration registers for a concrete (non-AUTO) range.
// Updates gEffectiveRange and arms the settle timer.
void applyHardwareRange(InaRange r) {
    gEffectiveRange = r;
    switch (r) {
        case INA_32V_2A:    ina219.setCalibration_32V_2A();    break;
        case INA_32V_1A:    ina219.setCalibration_32V_1A();    break;
        case INA_16V_400MA: ina219.setCalibration_16V_400mA(); break;
        default: break;
    }
    gInaSettleStart = millis();
    gInaSettling    = true;
}

void setInaRange(InaRange r) {
    gInaRange      = r;
    gAutoDownCount = 0;          // clear pending downgrade on any manual change
    if (r == INA_AUTO) {
        // Start at widest range; autoRangeUpdate() narrows down after readings.
        applyHardwareRange(INA_32V_2A);
    } else {
        applyHardwareRange(r);
    }
}

// ── Auto-range logic ─────────────────────────────────────────
// Called after every valid readINA(). Uses asymmetric hysteresis:
//   Upgrade (wider range) : immediate on 80 % threshold — prevents overrange.
//   Downgrade (narrower)  : only after AUTORANGE_DOWN_COUNT consecutive low
//                           readings — prevents oscillation when the signal
//                           is near a boundary.
//
// Voltage guard: the 16V/400mA range is only entered when V < 14 V
// (2 V headroom below the hardware limit).
void autoRangeUpdate() {
    if (gInaRange != INA_AUTO) { gAutoDownCount = 0; return; }

    float absI = fabsf(gCurrent_mA);

    // ── Upgrade: switch to wider range immediately on AUTORANGE_UP_THRESH ──
    if (gEffectiveRange == INA_16V_400MA) {
        if (absI > OVR_I_16V_400MA * AUTORANGE_UP_THRESH ||
            gVoltage_V > OVR_V_16V_400MA * 0.875f) {
            gAutoDownCount = 0;
            applyHardwareRange(INA_32V_1A);
            return;
        }
    } else if (gEffectiveRange == INA_32V_1A) {
        if (absI > OVR_I_32V_1A * AUTORANGE_UP_THRESH) {
            gAutoDownCount = 0;
            applyHardwareRange(INA_32V_2A);
            return;
        }
    }

    // ── Downgrade: accumulate AUTORANGE_DOWN_COUNT low readings ──────────
    InaRange nextDown = gEffectiveRange;
    float    nextMaxI = 0.0f;
    bool     voltOk   = true;

    if (gEffectiveRange == INA_32V_2A) {
        nextDown = INA_32V_1A;
        nextMaxI = OVR_I_32V_1A;
    } else if (gEffectiveRange == INA_32V_1A) {
        nextDown = INA_16V_400MA;
        nextMaxI = OVR_I_16V_400MA;
        voltOk   = (gVoltage_V < 14.0f);
    }

    if (nextDown != gEffectiveRange && voltOk &&
        absI < nextMaxI * AUTORANGE_DOWN_THRESH) {
        if (++gAutoDownCount >= AUTORANGE_DOWN_COUNT) {
            gAutoDownCount = 0;
            applyHardwareRange(nextDown);
        }
    } else {
        gAutoDownCount = 0;
    }
}

static uint8_t sProbeCounter = 0;

void readINA() {
    if (++sProbeCounter >= 5) {
        sProbeCounter = 0;
        if (!inaPresent()) {
            gInaOk        = false;
            gVoltage_V    = 0.0f;
            gCurrent_mA   = 0.0f;
            gPower_mW     = 0.0f;
            gLastEnergyMs = 0;
            return;
        }
    }

    float v = ina219.getBusVoltage_V();
    float i = ina219.getCurrent_mA();

    if (v < INA_MIN_V || v > INA_MAX_V || i < INA_MIN_I || i > INA_MAX_I) {
        gInaOk        = false;
        gLastEnergyMs = 0;
        return;
    }

    gVoltage_V  = v;
    gCurrent_mA = i;
    gPower_mW   = v * i;

    unsigned long now = millis();
    if (gLastEnergyMs != 0) {
        double dt_hours = (double)(now - gLastEnergyMs) / 3600000.0;
        gEnergy_mWh += (double)gPower_mW * dt_hours;
    }
    gLastEnergyMs = now;

    // Run auto-range check on every valid sample.
    autoRangeUpdate();
}

void getOvrLimits(float &maxV, float &maxI) {
    // Always use the effective (hardware) range — in AUTO mode gInaRange
    // is INA_AUTO which has no limits of its own.
    switch (gEffectiveRange) {
        default:
        case INA_32V_2A:    maxV = OVR_V_32V_2A;    maxI = OVR_I_32V_2A;    break;
        case INA_32V_1A:    maxV = OVR_V_32V_1A;    maxI = OVR_I_32V_1A;    break;
        case INA_16V_400MA: maxV = OVR_V_16V_400MA; maxI = OVR_I_16V_400MA; break;
    }
}

// Returns the name string for a concrete range value.
const char* effectiveRangeName(InaRange r) {
    switch (r) {
        case INA_32V_2A:    return "32V/2A";
        case INA_32V_1A:    return "32V/1A";
        case INA_16V_400MA: return "16V/400mA";
        default:            return "???";
    }
}

// Returns the display name for the current range selection.
// In AUTO mode, returns the effective hardware range (the one actually in use).
const char* inaRangeName() {
    return effectiveRangeName(gEffectiveRange);
}

// ============================================================
//  SCOPE HELPERS
// ============================================================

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
//  BUTTON STATE MACHINE
// ============================================================

void updateBtn(Btn &b) {
    bool rawPressed = (digitalRead(b.pin) == LOW);
    unsigned long now = millis();

    b.pressed     = false;
    b.longPressed = false;

    if (rawPressed != b.rawLast) {
        b.rawLast     = rawPressed;
        b.rawChangeMs = now;
    }
    if ((now - b.rawChangeMs) < DEBOUNCE_MS) return;

    if (rawPressed && !b.stable) {
        b.stable      = true;
        b.holdStartMs = now;
        b.longFired   = false;
    } else if (!rawPressed && b.stable) {
        b.stable = false;
        if (!b.longFired) b.pressed = true;
    }

    if (b.stable && !b.longFired && (now - b.holdStartMs) >= LONG_PRESS_MS) {
        b.longPressed = true;
        b.longFired   = true;
    }
}

// ============================================================
//  BUTTON ACTIONS
// ============================================================

void handleBtns() {
    // ── MODE button ───────────────────────────────────────────
    if (gBtnMode.pressed) {
        gMode = (gMode == MODE_DATA) ? MODE_SCOPE : MODE_DATA;
        gScopePeak = autoScaleFloor();
        settingsSave();
    }

    if (gBtnMode.longPressed) {
        gEnergy_mWh   = 0.0;
        gLastEnergyMs = 0;
        flashInvertDisplay();
    }

    // ── SET button ────────────────────────────────────────────
    if (gBtnSet.pressed) {
        if (gMode == MODE_DATA) {
            if (gInaOk) {
                setInaRange((InaRange)(((int)gInaRange + 1) % INA_RANGE_CNT));
                settingsSave();
            }
        } else {
            gScopeSignal = (ScopeSignal)(((int)gScopeSignal + 1) % SCOPE_SIG_CNT);
            memset(gScopeBuf, 0, sizeof(gScopeBuf));
            gScopePeak = autoScaleFloor();
            settingsSave();
        }
    }

    if (gBtnSet.longPressed) {
        if (gMode == MODE_SCOPE) {
            gScopeCfg  = (ScopeCfg)(((int)gScopeCfg + 1) % SC_CFG_CNT);
            gScopePeak = autoScaleFloor();
            settingsSave();
        }
    }
}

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

// ============================================================
//  EEPROM ENERGY PERSISTENCE
// ============================================================

#if ENABLE_ENERGY_LOGGING

void eepromSave() {
    uint8_t buf[sizeof(double)];
    memcpy(buf, &gEnergy_mWh, sizeof(double));
    for (uint8_t i = 0; i < sizeof(double); i++)
        EEPROM.write(EEPROM_ENERGY_ADDR + i, buf[i]);
    EEPROM.write(EEPROM_MAGIC_ADDR, EEPROM_MAGIC_VAL);
    EEPROM.commit();
}

void eepromLoad() {
    if (EEPROM.read(EEPROM_MAGIC_ADDR) != EEPROM_MAGIC_VAL) {
        gEnergy_mWh = 0.0;
        return;
    }
    uint8_t buf[sizeof(double)];
    for (uint8_t i = 0; i < sizeof(double); i++)
        buf[i] = EEPROM.read(EEPROM_ENERGY_ADDR + i);
    memcpy(&gEnergy_mWh, buf, sizeof(double));
}

#endif  // ENABLE_ENERGY_LOGGING

// ============================================================
//  SETTINGS PERSISTENCE  (always active, independent of energy logging)
//
//  Saves and restores: gMode, gInaRange, gScopeCfg, gScopeSignal
//  Written immediately on every button press — settings are small
//  (4 bytes) and only change at human button-press rates, so flash
//  wear is negligible.
// ============================================================

void settingsSave() {
    EEPROM.write(EEPROM_SETTINGS_ADDR + 0, (uint8_t)gMode);
    EEPROM.write(EEPROM_SETTINGS_ADDR + 1, (uint8_t)gInaRange);
    EEPROM.write(EEPROM_SETTINGS_ADDR + 2, (uint8_t)gScopeCfg);
    EEPROM.write(EEPROM_SETTINGS_ADDR + 3, (uint8_t)gScopeSignal);
    EEPROM.write(EEPROM_SETTINGS_MAGIC_ADDR, EEPROM_SETTINGS_MAGIC_VAL);
    EEPROM.commit();
}

void settingsLoad() {
    if (EEPROM.read(EEPROM_SETTINGS_MAGIC_ADDR) != EEPROM_SETTINGS_MAGIC_VAL) {
        // First boot or settings block erased — keep compiled defaults.
        return;
    }
    uint8_t m  = EEPROM.read(EEPROM_SETTINGS_ADDR + 0);
    uint8_t ir = EEPROM.read(EEPROM_SETTINGS_ADDR + 1);
    uint8_t sc = EEPROM.read(EEPROM_SETTINGS_ADDR + 2);
    uint8_t ss = EEPROM.read(EEPROM_SETTINGS_ADDR + 3);

    // Bounds-check each field before applying — corrupt flash could
    // hold out-of-range values that would break enum comparisons.
    if (m  < 2)             gMode        = (DisplayMode)m;
    if (ir < INA_RANGE_CNT) gInaRange    = (InaRange)ir;
    if (sc < SC_CFG_CNT)    gScopeCfg    = (ScopeCfg)sc;
    if (ss < SCOPE_SIG_CNT) gScopeSignal = (ScopeSignal)ss;
}
