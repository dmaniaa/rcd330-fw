// Stock source: display/controls/controlparts/igdttextitem.cpp
#include "display/controls/controlparts/igdttextitem.h"

#include <string.h>

#include <vector>

#include <QtCore/QByteArray>

#include "display/igdt/extend/igdt_wrapper.h"
#include "display/igdt/igdt_strings.h"
#include "display/igdt/igdt_textbuf.h"   // IGDT_OK

namespace STDPlusLogicalControlLibrary {

namespace {

// ShowGlow(false) parks the glow images at this x.
const int16_t kGlowHiddenX = -2000;
// SetText(uint32_t) (0x002cf428) measures at most this many wchars of a
// localized string.
const unsigned kStrIdMeasureChars = 0x3b;

} // namespace

// 0x002d02ac IgdtTextItem::IgdtTextItem
IgdtTextItem::IgdtTextItem(unsigned text_id)
    : ItemBase(0, 0, 0, 0, 0, 0),
      m_str_id(0),
      m_text_type(TEXT_NONE),
      m_unused70(0),
      m_text_id(text_id),
      m_font(0),
      m_color_tag(0),
      m_measure(true),
      m_color(0xffffffffu) {
    for (int i = 0; i < 3; ++i) m_glow[i] = 0;
    ShowGlow(false);
}

// 0x002d0348 IgdtTextItem::IgdtTextItem
IgdtTextItem::IgdtTextItem(int32_t x, int32_t y, int32_t w, int32_t h, unsigned text_id, uint8_t font,
                           uint32_t glow_l, uint32_t glow_c, uint32_t glow_r, uint32_t color_tag, uint32_t move_id,
                           uint32_t unused70)
    : ItemBase(x, y, w, h, 0, 0),
      m_str_id(0),
      m_text_type(TEXT_NONE),
      m_unused70(unused70),
      m_text_id(text_id),
      m_font(font),
      m_color_tag(color_tag),
      m_measure(true),
      m_color(0xffffffffu) {
    m_glow[0] = glow_l;
    m_glow[1] = glow_c;
    m_glow[2] = glow_r;
    SetMoveId(move_id);
    ShowGlow(false);
}

// No origin tag: stock's destructor is not exported as a separate function.
IgdtTextItem::~IgdtTextItem() {}

// Stock decodes string str_id (current language, 0x0031d1bc) into 0x3b
// wchars for the measure; ours converts the UTF-8 table text.
// 0x002cf428 IgdtTextItem::SetText
void IgdtTextItem::SetText(uint32_t str_id) {
    m_text_type = TEXT_STR_ID;   // 0x002f8c3c
    m_str_id = str_id;
    hmi_wrapper_igdt_set_text_id(m_text_id, str_id);
    IgdtWchar buf[kStrIdMeasureChars];
    memset(buf, 0, sizeof(buf));
    IgdtUtf8ToUtf32(IgdtGetString(str_id, hmi_wrapper_igdt_get_lang()), buf, kStrIdMeasureChars);
    MeasureAndResize(buf);
}

// 0x002cf4c8 IgdtTextItem::SetText
void IgdtTextItem::SetText(const char* utf8, int tabular) {
    SetText(QString::fromUtf8(utf8 ? utf8 : ""), tabular);
}

// DEVIATION: with tabular set stock reads the UTF-8 bytes as Latin-1
// (0x000620a4); ours decodes them as UTF-8, so only non-ASCII text differs.
// 0x002d0434 IgdtTextItem::SetText
void IgdtTextItem::SetText(const QString& text, int tabular) {
    m_text_type = TEXT_STRING;   // 0x002f8da0
    m_text = text;
    const QByteArray utf8 = text.toUtf8();
    if (tabular == 0) {
        hmi_wrapper_igdt_set_text_utf8(m_text_id, utf8.constData());
    } else {
        // IgdtUtf8ToUtf32 writes at most 255 code points plus the terminator;
        // set_text_tabular then copies at most 100 of them.
        IgdtWchar buf[256];
        IgdtUtf8ToUtf32(utf8.constData(), buf, sizeof(buf) / sizeof(buf[0]));
        hmi_wrapper_igdt_set_text_tabular(m_text_id, buf);
    }
    if (!m_measure) return;
    // Stock measures the UTF-16 units (QVector<uint> + 0).
    std::vector<IgdtWchar> units;
    const QChar* u = text.unicode();
    for (int i = 0; i < text.size(); ++i) units.push_back(u[i].unicode());
    units.push_back(0);
    MeasureAndResize(&units[0]);
}

// 0x002cf550 IgdtTextItem::SetText
void IgdtTextItem::SetText(const wchar_t* text, int tabular) {
    SetText(text ? QString::fromWCharArray(text) : QString(), tabular);
}

// The measure tail of 0x002cf428 / 0x002d0434: IGDT_MeasureText (0x00061984)
// of text in the item's layout with its style (font & 0x7f), then the width
// as the item's (0x002d0e00, height unchanged). An id without a layout
// measures 0. Name is ours.
void IgdtTextItem::MeasureAndResize(const IgdtWchar* text) {
    IgdtTextFit m;
    m.text = text;
    m.width = 0;
    m.count = 0;
    m.font = (uint8_t)(m_font & 0x7f);
    m.arg8 = 0;
    hmi_wrapper_igdt_measure_text(m_text_id, &m);
    SetSize(m.width, GetHeight());
}

// 0x002cf624 IgdtTextItem::SetTextArg
// Name is ours.
void IgdtTextItem::SetTextArg(uint32_t str_id, const QString& arg1) {
    IgdtWchar buf[256];
    IgdtUtf8ToUtf32(arg1.toUtf8().constData(), buf, sizeof(buf) / sizeof(buf[0]));
    hmi_wrapper_igdt_set_text_arg(m_text_id, str_id, buf);
}

// DEVIATION: stock's text base (0x002f8f2c) also keeps the template and
// argument ids (+0x5c..+0x68); ours keeps the type only.
// 0x002cf668 IgdtTextItem::SetTextArgIds
// Name is ours.
void IgdtTextItem::SetTextArgIds(uint32_t str_id, uint32_t a1, uint32_t a2, uint32_t a3) {
    m_text_type = TEXT_ARG_IDS;
    hmi_wrapper_igdt_set_text_arg_ids(m_text_id, str_id, a1, a2, a3);
}

// 0x002d0414 IgdtTextItem::SetGlowIds
void IgdtTextItem::SetGlowIds(uint32_t glow_l, uint32_t glow_c, uint32_t glow_r) {
    m_glow[0] = glow_l;
    m_glow[1] = glow_c;
    m_glow[2] = glow_r;
}

// ShowGlow(true) lays the glow around the text the item shows, at its x / y
// relative to its parent's displacement: a string id through 0x001cbb70,
// a string through 0x001cbabc. ShowGlow(false) parks all three images at
// x -2000 (also a zero id, as stock).
// 0x002cfff4 IgdtTextItem::ShowGlow
void IgdtTextItem::ShowGlow(bool show) {
    if (!show) {
        for (int i = 0; i < 3; ++i) hmi_wrapper_igdt_set_x(m_glow[i], kGlowHiddenX);
        return;
    }
    int32_t px = 0;
    int32_t py = 0;
    const ItemBase* parent = GetParentItem();
    if (parent) {
        px = parent->GetDisplacementX();
        py = parent->GetDisplacementY();
    }
    const int16_t x = (int16_t)(GetAbsX() - px);
    const int16_t y = (int16_t)(GetAbsY() - py);
    if (m_text_type == TEXT_STR_ID) {
        hmi_wrapper_igdt_layout_glow_id(m_str_id, m_text_id, m_font, m_glow[0], m_glow[1], m_glow[2], x, y);
    } else if (m_text_type > TEXT_STR_ID && m_text_type < 6) {
        hmi_wrapper_igdt_layout_glow_utf8(m_text.toUtf8().constData(), m_text_id, m_font, m_glow[0], m_glow[1],
                                          m_glow[2], x, y);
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
