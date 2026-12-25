/* QuickDraw text: bitmap fonts ('FOND' families of 'NFNT'/'FONT' strikes)
 * drawn into 8-bit surfaces, with QuickDraw's pen-based state.
 *
 * Strings are Mac Roman bytes. Bold is drawn as QuickDraw does it, by
 * smearing each glyph one pixel to the right; underline draws a line one
 * pixel below the baseline. A size the family lacks uses its nearest strike;
 * a missing family falls back to New York, which Apeiron ships.
 */
#ifndef TEXT_H
#define TEXT_H
#include "blit.h"

#include <stdint.h>

enum { FONT_CHICAGO = 0, FONT_NEW_YORK = 2, FONT_GENEVA = 3 };
enum { FACE_PLAIN = 0, FACE_BOLD = 1, FACE_ITALIC = 2, FACE_UNDERLINE = 4, FACE_CONDENSE = 0x20, FACE_EXTEND = 0x40 };

void text_font(int family);
void text_size(int size);
void text_face(int face);
void text_color(uint8_t index);
/* MoveTo / Move: the pen is the baseline origin of the next character. */
void text_move_to(int x, int y);
void text_move(int dx, int dy);
void text_pen(int *x, int *y);
/* DrawString / DrawText: draws at the pen and advances it. */
void text_draw(Surface dst, const uint8_t *s, int len);
void text_draw_c(Surface dst, const char *s);
/* StringWidth / TextWidth. */
int text_width(const uint8_t *s, int len);
int text_width_c(const char *s);
/* Metrics of the current font. */
int text_ascent(void);
int text_descent(void);
int text_leading(void);
/* Whether the family was found in the open resource files. */
int text_have_family(int family);

#endif
