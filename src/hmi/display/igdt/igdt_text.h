// File name is ours; stock name unknown.
//
// IGDT FreeType text: the 48 font styles of 0x003cb25c (VWThesis MQB Light /
// Regular for Latin and Cyrillic, FZHT_GB18030 as the CJK fallback of style
// n in slot n + 24), loaded lazily as 0x0031d2a4 does; line layout and
// truncation (0x00329ea0); rasterization of a whole line into one A8 texture
// with FT_LOAD_RENDER | FT_LOAD_FORCE_AUTOHINT glyphs and the per-style
// baseline tweaks of 0x003278e0. The GL half of the draw is
// IgdtDrawTextCoverage (igdt_gl.h).
#ifndef RCD330_HMI_DISPLAY_IGDT_IGDT_TEXT_H
#define RCD330_HMI_DISPLAY_IGDT_IGDT_TEXT_H

#include "display/igdt/igdt_tables.h"
#include "display/igdt/igdt_textbuf.h"

// Initializes FreeType; font files are font_root + "/" + the style's
// "gresfiles/....ttf" path (on the device font_root is "/opt"; NULL or ""
// opens the relative path as stock does). Faces load on first use. False
// (logged) when FreeType cannot be initialized. DEVIATION: stock calls
// FT_Init_FreeType lazily from 0x0031d2a4.
bool IgdtTextInit(const char* font_root);

// Releases every face and the FreeType library. DEVIATION: stock never does.
void IgdtTextTerm();

// 0x003278e0: draws the NUL-terminated text of txt element e (font, align,
// width from e's text_layout) at the current draw state, whose origin is the
// element's anchor (the scene walk sets it). Like stock it moves the state
// origin and pivot to place the line. Draws nothing when the state is
// transparent or clipped out, FreeType is not initialized, the style's face
// cannot be loaded, or the text lays out to width 0.
void IgdtDrawText(const IgdtElement& e, const IgdtWchar* text);

// In / out block of the IGDT text fit (0x00322238), stock layout.
struct IgdtTextFit {
    const IgdtWchar* text;  // +0x00 in
    uint16_t width;         // +0x04 out: laid-out width in pixels
    uint8_t count;          // +0x06 out: wchars that fit the layout width
    uint8_t font;           // +0x07 in: bits 0-6 style (above 47: the layout's
                            //   own); out: bit 7 set when the text was cut
    uint8_t arg8;           // +0x08 in: stock copies it into the line layout
                            //   (+0x12), which ours does not model
};

// The text layout block of 0x003220dc as the fit, the measure and the
// glow text box (0x00322238 / 0x00322304 / 0x001cb6f4) read it: the box width is text_layouts[id].width plus the
// per-id width delta (0x00c55af0, IgdtSetTextWidthDelta), which the caller
// passes from the runtime.

// 0x00322238: lays fit->text out in text id `id`'s layout width (line
// layout 0x00329ea0 without an output buffer and without "...") and returns how
// many wchars fit and their width. IGDT_ERR_PARAM for an id of 0xe3f or
// more, an id without a layout, or a NULL fit. Needs IgdtTextInit; with no
// font loaded nothing fits (count 0).
int IgdtFitText(const IgdtSkinTables& t, unsigned id, int16_t width_delta, IgdtTextFit* fit);

// 0x00322304 IGDT_MeasureText: the same layout with "..." allowed (when the
// layout's truncation bits 6-7 have bit 1) and an output buffer: on return
// m->text points at the laid-out line (at most 0x140 wchars + 0, with the
// "..." when cut) in a static buffer that the next call overwrites (stock
// 0x00e512ac), m->width / m->count are its width and length and m->font bit
// 7 says whether it was cut. Same errors as IgdtFitText.
int IgdtMeasureText(const IgdtSkinTables& t, unsigned id, int16_t width_delta, IgdtTextFit* m);

// Glyph metrics of 0x003224b0, in its output byte order (signed bytes).
struct IgdtGlyphInfo {
    int8_t bearing_x;   // [0] horiBearingX
    int8_t top;         // [1] line_h * descender / (ascender - descender) + line_h - horiBearingY
    uint8_t w;          // [2] glyph width
    uint8_t h;          // [3] glyph height
    uint8_t advance;    // [4] horiAdvance
    uint8_t line_h;     // [5] the style's line height
};

// 0x003224b0: metrics of character c in style font (FT_LOAD_FORCE_AUTOHINT,
// not rendered) from the style's face, else its CJK fallback (font + 24).
// IGDT_ERR_RANGE (0x10ff) for a style >= 48, a NULL out, an unloaded face or
// a character neither face has... except that, as stock, a character missing
// from a loaded fallback still reports glyph 0's metrics. DEVIATION: stock
// reads past its face table for the fallback of a style >= 24; ours has no
// fallback there.
int IgdtGlyphMetrics(IgdtWchar c, unsigned font, IgdtGlyphInfo* out);

// Line height (texture height) of style font (0x003cb25c +0xd); 0 for a
// style >= 48. Name is ours.
unsigned IgdtStyleLineHeight(unsigned font);

#endif
