/*
 * The in-game menu: Raven Suite's menu on the PS (HOME) key (menu.c).
 */
#ifndef CAL_MENU_H
#define CAL_MENU_H

#include "../common/cal_link.h"

/* The menu is open: the game reads no buttons and a stick at rest (main.c). */
extern volatile int menu_open;

/* Starts the menu, with the firmware's own sceCtrlPeekBufferPositive to read the buttons. Puts
   in its hooks only if everything it needs is there; 0 if it did, below 0 if not (the game
   then has the PSP's own HOME menu, as without the plugin). */
int menu_start(int (*peek)(cal_pad *pad, int count));

/* What the plugin does in this game, for the menus (PSP-Connect's too): 1 it corrects the stick,
   0 it does not. Exported as RavenSuite 0x00000001 (exports.exp). */
int raven_calibrate_state(void);

#endif
