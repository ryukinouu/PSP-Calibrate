/*
 * The settings file on the memory stick, and what the app can see of the plugin's
 * installation. The file is SEPLUGINS/calibrate/settings.txt on the device the app was
 * started from (ms0:, or ef0: on a PSP Go); on a stick that has the plugin under its earlier
 * name only, SEPLUGINS/recalibrate/settings.txt. A scripted test run has a SEPLUGINS folder of
 * its own inside the app's folder, so a test never touches the real one.
 */
#ifndef CAL_STORE_H
#define CAL_STORE_H

#include "../common/cal_core.h"

/* How the plugin is installed, as far as the files show it. */
enum { PLUGIN_MISSING, PLUGIN_UNLISTED, PLUGIN_LISTED_OFF, PLUGIN_LISTED_ON };

/* argv0 is the app's EBOOT.PBP; app_dir its folder. */
void store_init(const char *argv0, const char *app_dir, int scripted);
/* Reads the settings: CAL_OK (into *s), CAL_MISSING or CAL_BAD. */
int store_load(cal_settings *s);
/* Writes the settings (dated now), keeping the file it replaces as settings.bak. 0, or < 0. */
int store_save(cal_settings *s);
int store_plugin(void);
const char *store_path(void);

#endif
