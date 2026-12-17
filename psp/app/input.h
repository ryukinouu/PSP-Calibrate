/*
 * The stick and buttons, once a frame: from the PSP, or from a script when the app's folder
 * holds autotest.txt (for tests in PPSSPP, which has no stick to turn). Reading the PSP also
 * asks the plugin how it is (see ../common/cal_link.h).
 */
#ifndef CAL_INPUT_H
#define CAL_INPUT_H

typedef struct {
    int x, y;                   /* the stick as it is, 0..255 */
    unsigned int time;          /* when it was read (a new value each reading) */
    unsigned int buttons;       /* held */
    unsigned int pressed;       /* pressed this frame (the D-pad repeats while held) */
    int plugin;                 /* the plugin answered */
    int plugin_version, plugin_state;
} input_state;

/* app_dir is the folder of EBOOT.PBP, where autotest.txt would be. */
void input_init(const char *app_dir);
int input_scripted(void);
void input_poll(input_state *in);
/* After a frame is shown: the name of the picture the script asks for, or NULL. */
const char *input_shot(void);
int input_quit(void);

#endif
