// File name is ours; stock name unknown.
#include "display/igdt/extend/text_glow.h"

namespace {

// 0x0096a2d4 kGlowStyles: one row per font style. Styles 24..47 (the CJK
// fallback slots, never an item's own style) are zero.
const GlowStyle kGlowStyles[48] = {
    {34, 6, 34, 10, 24, 78}, {34, 6, 34, 10, 24, 78}, {34, 6, 34, 9, 24, 85},  {34, 6, 34, 16, 24, 88},
    {34, 6, 34, 10, 24, 78}, {34, 6, 34, 12, 24, 78}, {34, 6, 34, 10, 24, 85}, {34, 6, 34, 15, 24, 78},
    {34, 6, 34, 12, 24, 78}, {34, 6, 34, 10, 24, 78}, {34, 6, 34, 10, 24, 78}, {34, 6, 34, 10, 24, 78},
    {34, 6, 34, 10, 24, 78}, {34, 6, 34, 10, 24, 78}, {34, 6, 34, 9, 24, 85},  {34, 6, 34, 10, 24, 85},
    {34, 6, 34, 10, 24, 85}, {34, 6, 34, 10, 24, 85}, {34, 6, 34, 15, 24, 85}, {34, 6, 34, 10, 24, 85},
    {34, 6, 34, 10, 24, 85}, {34, 6, 34, 10, 24, 85}, {34, 6, 34, 10, 24, 85}, {34, 6, 34, 10, 24, 0},
};

} // namespace

const GlowStyle* GlowStyleFor(unsigned font) {
    return font < sizeof(kGlowStyles) / sizeof(kGlowStyles[0]) ? &kGlowStyles[font] : 0;
}

// The x half of 0x001cb6f4 (its IGDT half is in igdt_wrapper.cpp).
// 0x001cb6f4 GlowTextX
float GlowTextX(uint16_t layout_w, uint8_t align, uint16_t text_w, int16_t x, bool have_bearing, int8_t bearing) {
    if (!have_bearing) return 0.0f;
    unsigned slack = text_w <= layout_w ? (unsigned)(uint16_t)(layout_w - text_w) : 0u;
    float fx;
    switch (align & 3) {
    case 2:
        slack >>= 1;
        // fall through
    case 1:
        fx = (float)(int)(slack + x);
        break;
    default:
        fx = (float)x;
        break;
    }
    return (float)bearing + fx;
}

// The float maths of 0x001cbb70 (and its wchar twin 0x001cb82c), in stock's
// operation order; positions are truncated toward zero, then to int16.
// 0x001cbb70 GlowLayout
GlowPlace GlowLayout(unsigned font, float text_x, float text_y, float text_w) {
    GlowPlace g;
    g.shown = false;
    g.left_x = g.centre_x = g.right_x = g.y = 0;
    g.centre_scale = 0.0f;
    const GlowStyle* st = GlowStyleFor(font);
    if (!st || text_w == 0.0f) return g;
    const float y = text_y - (float)st->raise;
    const float left_w = (float)st->left_w;
    const float caps = left_w + (float)st->right_w;
    const float insets = (float)(st->inset << 1);
    float left;
    float stretch;
    if (text_w <= caps - insets) {
        left = text_x - ((caps - text_w) + (float)((int)text_w % 2)) * 0.5f;
        stretch = 0.0f;
    } else {
        left = text_x - (float)st->inset;
        stretch = text_w + insets - caps;
        if (stretch < 0.0f) stretch = 0.0f;
    }
    const float centre = left + left_w;
    g.shown = true;
    g.left_x = (int16_t)(int)left;
    g.centre_x = (int16_t)(int)centre;
    g.right_x = (int16_t)(int)(centre + stretch);
    g.y = (int16_t)(int)y;
    g.centre_scale = stretch / (float)st->centre_w;
    return g;
}
