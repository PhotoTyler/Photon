#pragma once

#include <furi.h>

#include "desktop_settings.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RECORD_DESKTOP "desktop"

typedef struct Desktop Desktop;

typedef struct {
    bool locked;
} DesktopStatus;

bool desktop_api_is_locked(Desktop* instance);

void desktop_api_unlock(Desktop* instance);

/** Lock the keypad (no PIN). If an app is open, the lock happens as soon as it closes.
 * Photon: used by Friendly Mode, so leaving it lands on the lock screen. */
void desktop_api_lock(Desktop* instance);

FuriPubSub* desktop_api_get_status_pubsub(Desktop* instance);

void desktop_api_get_settings(Desktop* instance, DesktopSettings* settings);

void desktop_api_set_settings(Desktop* instance, const DesktopSettings* settings);

#ifdef __cplusplus
}
#endif
