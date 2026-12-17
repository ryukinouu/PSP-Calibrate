/*
 * Drawing: the app draws everything itself into the PSP's 32-bit screen. What stays the same
 * from one frame to the next (cards, labels, the stick's gate) is drawn once into a background
 * picture; each frame starts from a copy of it and adds what moves (the dots, the numbers).
 */
#ifndef CAL_GFX_H
#define CAL_GFX_H

#include "font.h"

#define SCR_W 480
#define SCR_H 272
#define BUF_W 512

/* A colour as the PSP stores it: 0xAABBGGRR. */
typedef unsigned int color;
#define RGB(hex) (0xFF000000u | (((hex) & 0xFF) << 16) | ((hex) & 0xFF00) | (((hex) >> 16) & 0xFF))

/* Raven Suite's colours (the theme of the hub and the PC apps) and this app's accent. */
#define C_INK0   RGB(0x07080c)
#define C_INK1   RGB(0x0b0d13)
#define C_INK2   RGB(0x10131b)
#define C_INK3   RGB(0x161a24)
#define C_INK4   RGB(0x1e2330)
#define C_TEXT   RGB(0xeef0f6)
#define C_TEXT2  RGB(0xadb3c4)
#define C_TEXT3  RGB(0x7d8498)
#define C_ACCENT RGB(0xfbbf24)
#define C_OK     RGB(0x3ddc97)
#define C_WARN   RGB(0xf5b942)
#define C_DANGER RGB(0xf4777a)
#define C_WHITE  RGB(0xffffff)

void gfx_init(void);

/* Draw into the background picture (1) or the frame being made (0). */
void gfx_to_background(int on);
/* Starts a frame: a copy of the background. */
void gfx_begin(void);
/* Shows the frame at the next vertical blank, and waits for it. */
void gfx_end(void);
/* Writes the frame last shown as a 24-bit BMP. 0 on success. */
int gfx_save_bmp(const char *path);

void gfx_clear(color c);
void gfx_rect(int x, int y, int w, int h, color c, int alpha);
void gfx_round_rect(float x, float y, float w, float h, float r, color c, int alpha);
/* A card: a rounded surface with a hairline border. */
void gfx_card(int x, int y, int w, int h);
void gfx_circle(float cx, float cy, float r, color c, int alpha);
void gfx_ring(float cx, float cy, float r, float width, color c, int alpha);
void gfx_line(float x0, float y0, float x1, float y1, float width, color c, int alpha);
/* An arc of a ring, from angle a0 to a1 (radians, clockwise from the right). */
void gfx_arc(float cx, float cy, float r, float width, float a0, float a1, color c, int alpha);
void gfx_triangle_mark(float cx, float cy, float size, int pointing, color c);

/* Text with its baseline at y. Returns the width. Bytes 1 to 4 draw the PSP's button symbols
   (T_CROSS ... in font.h). */
int gfx_text(const font_face *f, int x, int y, const char *s, color c);
int gfx_text_width(const font_face *f, const char *s);
/* Text right-aligned to x, or centred on it. */
int gfx_text_right(const font_face *f, int x, int y, const char *s, color c);
int gfx_text_center(const font_face *f, int x, int y, const char *s, color c);
/* Text broken into lines no wider than w, line_h apart. Returns the number of lines. */
int gfx_text_wrap(const font_face *f, int x, int y, int w, int line_h, const char *s, color c);

/* Blends pixel (x, y) towards c by alpha (0..256). */
void gfx_blend(int x, int y, color c, int alpha);

#endif
