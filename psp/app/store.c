/*
 * The settings file; see store.h.
 */
#include <pspkernel.h>
#include <psprtc.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "store.h"

/* The plugin's folder and file as they are called, and as they were called while this was
   PSP-Recalibrate (versions before 0.3.0). */
#define FOLDER "calibrate"
#define PLUGIN "calibrate.prx"
#define OLD_FOLDER "recalibrate"
#define OLD_PLUGIN "recalibrate.prx"

static char g_root[192] = "ms0:";   /* where SEPLUGINS is */
static char g_dir[224];             /* the plugin's folder */
static char g_path[240];
static const char *g_plugin = PLUGIN;
static int g_earlier;               /* the plugin is there under its earlier name only */
static int g_scripted;

static int exists(const char *path)
{
    SceIoStat st;

    return sceIoGetstat(path, &st) >= 0;
}

void store_init(const char *argv0, const char *app_dir, int scripted)
{
    g_scripted = scripted;
    /* The device the app is on: ms0: on a memory stick, ef0: on a PSP Go's own storage. A test
       run has a SEPLUGINS folder of its own, in the app's folder. */
    if (scripted)
        snprintf(g_root, sizeof(g_root), "%s", app_dir);
    else if (argv0 && strlen(argv0) > 4 && argv0[3] == ':' && (strncmp(argv0, "ef0", 3) == 0 || strncmp(argv0, "ms0", 3) == 0))
        snprintf(g_root, sizeof(g_root), "%.4s", argv0);
    snprintf(g_dir, sizeof(g_dir), "%s/SEPLUGINS/" FOLDER, g_root);
    /* A stick that has the plugin under its earlier name and not under this one is used as it
       is: the settings are read and written where that plugin reads them. The PC program
       moves the plugin and its settings over when it updates them. */
    {
        char path[256];

        snprintf(path, sizeof(path), "%s/" PLUGIN, g_dir);
        if (!exists(path)) {
            snprintf(path, sizeof(path), "%s/SEPLUGINS/" OLD_FOLDER "/" OLD_PLUGIN, g_root);
            if (exists(path)) {
                snprintf(g_dir, sizeof(g_dir), "%s/SEPLUGINS/" OLD_FOLDER, g_root);
                g_plugin = OLD_PLUGIN;
                g_earlier = 1;
            }
        }
    }
    snprintf(g_path, sizeof(g_path), "%s/settings.txt", g_dir);
}

const char *store_path(void)
{
    return g_path;
}

static int read_file(const char *path, char *buf, int size)
{
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    int n;

    if (fd < 0)
        return -1;
    n = sceIoRead(fd, buf, size);
    sceIoClose(fd);
    return n;
}

int store_load(cal_settings *s)
{
    static char text[2048];
    int n = read_file(g_path, text, sizeof(text));

    if (n < 0 && !g_earlier) {
        /* A calibration made under the earlier name, which the plugin falls back to as well.
           Saving writes it into the plugin's own folder. */
        char old[256];

        snprintf(old, sizeof(old), "%s/SEPLUGINS/" OLD_FOLDER "/settings.txt", g_root);
        n = read_file(old, text, sizeof(text));
    }
    if (n < 0)
        return CAL_MISSING;
    /* As the plugin reads it: anything as big as the buffer is not a settings file. */
    if (n == 0 || n >= (int)sizeof(text))
        return CAL_BAD;
    return cal_parse(text, n, s, NULL);
}

static int write_file(const char *path, const char *text, int len)
{
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    int n;

    if (fd < 0)
        return -1;
    n = sceIoWrite(fd, text, len);
    sceIoClose(fd);
    return n == len ? 0 : -1;
}

int store_save(cal_settings *s)
{
    static char text[2048];
    char next[256], backup[256];
    ScePspDateTime now;
    int len;
    SceIoStat st;

    if (g_scripted) {
        strcpy(s->date, "2026-01-01 12:00");
    } else if (sceRtcGetCurrentClockLocalTime(&now) >= 0) {
        snprintf(s->date, sizeof(s->date), "%04d-%02d-%02d %02d:%02d", now.year % 10000, now.month % 100,
                 now.day % 100, now.hour % 100, now.minute % 100);
    } else {
        s->date[0] = 0;
    }
    len = cal_format(s, text, sizeof(text));
    if (len < 0)
        return -1;
    {
        char seplugins[224];
        snprintf(seplugins, sizeof(seplugins), "%s/SEPLUGINS", g_root);
        sceIoMkdir(seplugins, 0777);
        sceIoMkdir(g_dir, 0777);
    }
    /* Written beside the old file first, so a full stick or a flat battery cannot leave half a
       settings file (the plugin would refuse it, but the old one would be gone). */
    snprintf(next, sizeof(next), "%s/settings.new", g_dir);
    snprintf(backup, sizeof(backup), "%s/settings.bak", g_dir);
    if (write_file(next, text, len) < 0) {
        sceIoRemove(next);
        return -1;
    }
    if (sceIoGetstat(g_path, &st) >= 0) {
        sceIoRemove(backup);
        if (sceIoRename(g_path, backup) < 0)
            sceIoRemove(g_path);
    }
    if (sceIoRename(next, g_path) < 0) {
        /* Some file systems will not rename: write it in place. */
        sceIoRemove(next);
        return write_file(g_path, text, len);
    }
    return 0;
}

static int is_on(const char *word, int n)
{
    static const char *const on[] = {"on", "1", "true", "enabled"};
    unsigned int i;

    for (i = 0; i < sizeof(on) / sizeof(on[0]); i++) {
        int j;
        if ((int)strlen(on[i]) != n)
            continue;
        for (j = 0; j < n; j++)
            if ((word[j] | 0x20) != on[i][j])
                break;
        if (j == n)
            return 1;
    }
    return 0;
}

int store_plugin(void)
{
    static char list[8192];
    char path[256];
    SceIoStat st;
    int n, i, found = PLUGIN_UNLISTED;
    int len = (int)strlen(g_plugin);

    snprintf(path, sizeof(path), "%s/%s", g_dir, g_plugin);
    if (sceIoGetstat(path, &st) < 0)
        return PLUGIN_MISSING;
    snprintf(path, sizeof(path), "%s/SEPLUGINS/PLUGINS.TXT", g_root);
    n = read_file(path, list, sizeof(list) - 1);
    if (n <= 0)
        return PLUGIN_UNLISTED;
    list[n] = 0;
    /* ARK-4's lines: "where, path, switch". Any line naming the plugin's file counts (the name
       as a whole: "recalibrate.prx" does not name "calibrate.prx"). */
    for (i = 0; i < n;) {
        int start = i, end, comma = -1, j;
        while (i < n && list[i] != '\n')
            i++;
        end = i++;
        for (j = start; j < end; j++)
            if (list[j] == ',')
                comma = j;
        for (j = start; j + len <= end; j++)
            if (strncasecmp(list + j, g_plugin, len) == 0 && (j == start || !isalnum((unsigned char)list[j - 1])))
                break;
        if (j + len > end || comma < 0)
            continue;
        j = comma + 1;
        while (j < end && (list[j] == ' ' || list[j] == '\t'))
            j++;
        {
            int k = j;
            while (k < end && list[k] != ' ' && list[k] != '\t' && list[k] != '\r')
                k++;
            if (is_on(list + j, k - j))
                return PLUGIN_LISTED_ON;
        }
        found = PLUGIN_LISTED_OFF;
    }
    return found;
}
