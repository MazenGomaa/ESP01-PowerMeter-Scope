// ============================================================
//  BUTTON STATE MACHINE & ACTIONS
// ============================================================
#include <Arduino.h>
#include <string.h>

#include "globals.h"
#include "buttons.h"
#include "ina.h"
#include "scope.h"
#include "storage.h"
#include "ui.h"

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
