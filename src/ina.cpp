// ============================================================
//  INA219 PRESENCE & CONNECTION HELPERS
// ============================================================
#include <Arduino.h>
#include <Wire.h>

#include "globals.h"
#include "ina.h"

// consecutive low readings before downgrade (auto-range internal)
static uint8_t gAutoDownCount = 0;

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
