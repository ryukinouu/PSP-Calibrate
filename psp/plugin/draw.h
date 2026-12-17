/*
 * The picture the menu draws on, as raven/rsui.h takes it (the same as PSP-Connect's CANVAS).
 */
#ifndef CAL_DRAW_H
#define CAL_DRAW_H

#include <psptypes.h>

typedef struct CANVAS {
    int width;
    int height;
    int lineWidth;
    int pixelFormat;
    int scale;
    u32 *buffer;
} CANVAS;

#endif
