// Stock source: display/controls/controlparts/igdttextitem.cpp
#include "display/controls/controlparts/igdttextitem.h"

#include "display/igdt/extend/igdt_wrapper.h"
#include "display/igdt/igdt_textbuf.h"   // IGDT_OK

namespace STDPlusLogicalControlLibrary {

namespace {

// ShowGlow(false) parks the glow images at this x.
const int16_t kGlowHiddenX = -2000;

} // namespace

// 0x002d02ac IgdtTextItem::IgdtTextItem
IgdtTextItem::IgdtTextItem(unsigned text_id)
    : ItemBase(0, 0, 0, 0, 0, 0),
      m_unused70(0),
      m_text_id(text_id),
      m_font(0),
      m_color_tag(0),
      m_str_id(0),
      m_color(0xffffffffu) {
    for (int i = 0; i < 3; ++i) {
        m_glow[i] = 0;
        m_glow_x[i] = 0;
        m_glow_saved[i] = false;
    }
    ShowGlow(false);
}

// 0x002d0348 IgdtTextItem::IgdtTextItem
IgdtTextItem::IgdtTextItem(int32_t x, int32_t y, int32_t w, int32_t h, unsigned text_id, uint8_t font,
                           uint32_t glow_l, uint32_t glow_c, uint32_t glow_r, uint32_t color_tag, uint32_t move_id)
    : ItemBase(x, y, w, h, 0, 0),
      m_unused70(0),
      m_text_id(text_id),
      m_font(font),
      m_color_tag(color_tag),
      m_str_id(0),
      m_color(0xffffffffu) {
    m_glow[0] = glow_l;
    m_glow[1] = glow_c;
    m_glow[2] = glow_r;
    for (int i = 0; i < 3; ++i) {
        m_glow_x[i] = 0;
        m_glow_saved[i] = false;
    }
    SetMoveId(move_id);
    ShowGlow(false);
}

// No origin tag: stock's destructor is not exported as a separate function.
IgdtTextItem::~IgdtTextItem() {}

// TODO(phase3b, text metrics): stock then measures the string (glyphs via
// 0x0031d1bc, extents via 0x00061984 with font & 0x7f) and calls
// SetSize(width, height); see SetText(const QString&, int) for the plan.
// 0x002cf428 IgdtTextItem::SetText
void IgdtTextItem::SetText(uint32_t str_id) {
    m_str_id = str_id;
    hmi_wrapper_igdt_set_text_id(m_text_id, str_id);
}

// DEVIATION: stock converts with QString::fromUtf8 and calls its QString
// overload (slot 0xbc, 0x002d0434); ours goes the other way: the QString
// and wchar_t forms convert to UTF-8 and end here. With tabular set stock
// reads the bytes as Latin-1 (0x000620a4); ours decodes UTF-8, so only
// non-ASCII text differs.
// 0x002cf4c8 IgdtTextItem::SetText
void IgdtTextItem::SetText(const char* utf8, int tabular) {
    if (!utf8) utf8 = "";
    if (tabular == 0) {
        hmi_wrapper_igdt_set_text_utf8(m_text_id, utf8);
        return;
    }
    // IgdtUtf8ToUtf32 writes at most 255 code points plus the terminator;
    // set_text_tabular then copies at most 100 of them.
    IgdtWchar buf[256];
    IgdtUtf8ToUtf32(utf8, buf, sizeof(buf) / sizeof(buf[0]));
    hmi_wrapper_igdt_set_text_tabular(m_text_id, buf);
}

// TODO(phase3b, text metrics): when the item's measure flag (+0x8c) is set,
// stock collects the string's UTF-16 units, measures them with stock
// function 0x00061984 (font & 0x7f), then calls SetSize(width, height).
// Plan: port that function as an igdt_wrapper text-extent call over the
// FreeType metrics the renderer already has, and call SetSize here and in
// SetText(uint32_t).
// The tuner pages reach this (presets bar numbers and names), but the size
// is only read by ShowGlow's measured layout, which is still the scene-x
// DEVIATION below, so nothing on screen changes until both land.
// 0x002d0434 IgdtTextItem::SetText
void IgdtTextItem::SetText(const QString& text, int tabular) {
    SetText(text.toUtf8().constData(), tabular);
}

// 0x002cf550 IgdtTextItem::SetText
void IgdtTextItem::SetText(const wchar_t* text, int tabular) {
    QString s;
    while (text && *text != 0) s.append(QChar((uint)*text++));
    SetText(s, tabular);
}

// 0x002cf624 IgdtTextItem::SetTextArg
// Name is ours.
void IgdtTextItem::SetTextArg(uint32_t str_id, const QString& arg1) {
    IgdtWchar buf[256];
    IgdtUtf8ToUtf32(arg1.toUtf8().constData(), buf, sizeof(buf) / sizeof(buf[0]));
    hmi_wrapper_igdt_set_text_arg(m_text_id, str_id, buf);
}

// 0x002d0414 IgdtTextItem::SetGlowIds
void IgdtTextItem::SetGlowIds(uint32_t glow_l, uint32_t glow_c, uint32_t glow_r) {
    m_glow[0] = glow_l;
    m_glow[1] = glow_c;
    m_glow[2] = glow_r;
    for (int i = 0; i < 3; ++i) m_glow_saved[i] = false;
}

// DEVIATION: ShowGlow(true) in stock lays the glow out around the measured
// text (0x001cbb70 / 0x001cbabc / 0x001cb82c, needs text measurement:
// TODO(phase3b, text metrics)); ours puts the glow images back at the x they had before
// ShowGlow(false) parked them at -2000, i.e. the scene layout.
// 0x002cfff4 IgdtTextItem::ShowGlow
void IgdtTextItem::ShowGlow(bool show) {
    for (int i = 0; i < 3; ++i) {
        if (m_glow[i] == 0) continue;
        if (!show) {
            int16_t gx = 0, gy = 0;
            if (!m_glow_saved[i] && hmi_wrapper_igdt_get_xy(m_glow[i], &gx, &gy) == IGDT_OK && gx != kGlowHiddenX) {
                m_glow_x[i] = gx;
                m_glow_saved[i] = true;
            }
            hmi_wrapper_igdt_set_x(m_glow[i], kGlowHiddenX);
        } else if (m_glow_saved[i]) {
            hmi_wrapper_igdt_set_x(m_glow[i], m_glow_x[i]);
        }
    }
}

// 0x002cf3f4 IgdtTextItem::SetColor
void IgdtTextItem::SetColor(uint32_t argb) {
    m_color = argb;
    if (m_color_tag != 0) hmi_wrapper_igdt_set_fg_color(m_color_tag, argb);
}

// Stock slot 0x100 (0x002cf8b4, no decompile export).
void IgdtTextItem::SetWidthDelta(int16_t delta) {
    hmi_wrapper_igdt_set_text_width_delta(m_text_id, delta);
}

} // namespace STDPlusLogicalControlLibrary
