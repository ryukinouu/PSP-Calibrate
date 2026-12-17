/*
 * How the calibration app asks the plugin how it is, without any library of its own: through
 * the stick readings themselves.
 *
 * The app puts "RCAL" in the four reserved bytes of the first reading it passes to
 * sceCtrlPeekBufferPositive. A plugin that has its hooks in sees the mark before the firmware
 * fills the reading in, leaves that reading uncorrected (the app wants the stick as it is),
 * and afterwards writes its answer into the same four bytes: 'r', 'c', its version and its
 * state. Without the plugin the firmware leaves the bytes as zeros, so the app knows it is not
 * running. Games never put the mark there, so for them nothing changes.
 */
#ifndef CAL_LINK_H
#define CAL_LINK_H

/* One reading as the firmware fills it in (the PSPSDK's SceCtrlData, 16 bytes). */
typedef struct {
    unsigned int time;
    unsigned int buttons;
    unsigned char x, y;
    unsigned char rx, ry;       /* a second stick, where there is one (PS Vita, PSP Go + DS3) */
    unsigned char reserved[4];  /* the link */
} cal_pad;

#define CAL_ASK_0 'R'
#define CAL_ASK_1 'C'
#define CAL_ASK_2 'A'
#define CAL_ASK_3 'L'
#define CAL_ANSWER_0 'r'
#define CAL_ANSWER_1 'c'

/* The plugin's version in the answer: major in the high four bits, minor in the low. */
#define CAL_PLUGIN_VERSION 0x02

/* The plugin's state in the answer. */
#define CAL_ST_ACTIVE      0x01   /* it is correcting the stick */
#define CAL_ST_RECENTERED  0x02   /* the rest point was measured again in this session */
#define CAL_ST_COMBO       0x04   /* the re-centre combination is on */
#define CAL_ST_ANALOG      0x08   /* the program running asked for the stick */
#define CAL_ST_SETTINGS(s) (((s) >> 4) & 3)   /* CAL_OK, CAL_MISSING or CAL_BAD */

#endif
