// ============================================================
//  TYPES & ENUMERATIONS
// ============================================================
#pragma once

#include <stdint.h>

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
