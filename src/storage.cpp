// ============================================================
//  EEPROM PERSISTENCE
//  EEPROM.h is included unconditionally: the settings block is
//  always active, independent of ENABLE_ENERGY_LOGGING.
// ============================================================
#include <string.h>

#include <EEPROM.h>

#include "globals.h"
#include "storage.h"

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
