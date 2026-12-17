/* The app's letters, baked at the sizes it uses by tools/bake_font.py (font_data.c). */
#ifndef CAL_FONT_H
#define CAL_FONT_H

typedef struct {
    unsigned int offset;        /* of its picture in the face's bits */
    unsigned char w, h;         /* the picture's size */
    signed char left, top;      /* its top left corner, from the pen on the baseline */
    unsigned short advance;     /* how far the pen moves on, in 1/8 pixel */
} font_glyph;

typedef struct {
    int ascent, descent;
    int first, count;           /* the glyphs are for bytes first .. first + count - 1 */
    const font_glyph *glyphs;
    const unsigned char *bits;
} font_face;

extern const font_face font_s, font_m, font_mb, font_l, font_xl;

/* Bytes in the app's strings that stand for letters beyond ASCII. */
#define T_ELLIPSIS "\x7f"
#define T_MIDDOT   "\x80"
#define T_DASH     "\x81"
#define T_TIMES    "\x82"
#define T_DEGREE   "\x83"

/* And for the PSP's buttons, drawn as shapes. */
#define T_CROSS    "\x01"
#define T_CIRCLE   "\x02"
#define T_TRIANGLE "\x03"
#define T_SQUARE   "\x04"

#endif
