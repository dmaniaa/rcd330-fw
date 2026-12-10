// File name is ours; stock name unknown.
//
// Portable maths of the pressed-text glow (no Qt, no IGDT calls,
// host-testable): stock lays a three-image glow (left cap, stretched
// centre, right cap) around a text with 0x001cbb70 / 0x001cb82c, from the
// text box 0x001cb6f4 measures. The IGDT side (measure, glyph metrics,
// set_x / set_y / set_scale) is in igdt_wrapper.cpp.
#ifndef RCD330_HMI_DISPLAY_IGDT_EXTEND_TEXT_GLOW_H
#define RCD330_HMI_DISPLAY_IGDT_EXTEND_TEXT_GLOW_H

#include <stdint.h>

// One row of the per-font-style glow table at 0x0096a2d4 (24 bytes).
struct GlowStyle {
    int32_t left_w;     // +0x00 left cap width (the centre starts here)
    int32_t centre_w;   // +0x04 centre image width (its scale divisor)
    int32_t right_w;    // +0x08 right cap width
    int32_t raise;      // +0x0c the glow sits this far above the text
    int32_t inset;      // +0x10 the caps overlap the text by this much
    int32_t unused;     // +0x14 not read by the glow layout
};

// Row of style font (0..47; styles 24..47 are all zero in stock). NULL for
// a style >= 48 (stock would read past the table).
const GlowStyle* GlowStyleFor(unsigned font);

// The text box x of 0x001cb6f4: x plus the layout's slack (layout_w -
// text_w, 0 when the text is wider) for right alignment (align & 3 == 1),
// half of it for centred (2), then the first glyph's left bearing.
// STOCK-QUIRK: without glyph metrics (have_bearing false) the result is 0,
// the caller's initial value, not x.
float GlowTextX(uint16_t layout_w, uint8_t align, uint16_t text_w, int16_t x, bool have_bearing, int8_t bearing);

// Placement of the three glow images (0x001cbb70): shown false (all three
// scaled to 0) for a zero text width.
struct GlowPlace {
    bool shown;
    int16_t left_x, centre_x, right_x;   // set_x of glow_l / glow_c / glow_r
    int16_t y;                           // set_y of all three
    float centre_scale;                  // glow_c x scale (glow_l / glow_r: 1)
};

// For text at (text_x, text_y) text_w wide in style font: a text up to
// left_w + right_w - 2 * inset wide gets the caps centred on it and no
// centre; a wider one gets the caps inset and the centre stretched over the
// rest. A style without a row places nothing.
GlowPlace GlowLayout(unsigned font, float text_x, float text_y, float text_w);

#endif
