// ============================================================
//  INA219 PRESENCE, CONNECTION, RANGING & READOUT
// ============================================================
#pragma once

#include "types.h"

bool        inaPresent();
void        inaConnect();
void        applyHardwareRange(InaRange r);
void        setInaRange(InaRange r);
void        autoRangeUpdate();
void        readINA();
void        getOvrLimits(float &maxV, float &maxI);
const char* effectiveRangeName(InaRange r);
const char* inaRangeName();
