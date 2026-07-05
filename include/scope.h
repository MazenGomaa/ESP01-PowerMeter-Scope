// ============================================================
//  OSCILLOSCOPE HELPERS, BUFFER & DRAW
// ============================================================
#pragma once

const char* scopeCfgName();
const char* scopeCfgDisplayName();    // effective name (overrides fixed-mA for V/P)
const char* scopeSignalLabel();       // "I", "V", "P"
float       autoScaleFloor();         // per current signal
void        pushSample();
void        drawScopeMode();
