// ============================================================
//  EEPROM PERSISTENCE — energy total & user settings
// ============================================================
#pragma once

#include "config.h"

#if ENABLE_ENERGY_LOGGING
void eepromSave();
void eepromLoad();
#endif
void settingsSave();
void settingsLoad();
