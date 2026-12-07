// Stock source: display/controls/controlparts/vcompositetextctrl.cpp
#include "display/controls/controlparts/vcompositetextctrl.h"

#include "display/controls/controlparts/igdttextitem.h"
#include "service/osal/osal_api.h"

#define COMPOSITE_TEXT_NULL_LOG(what, func, line)                                                 \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlparts/vcompositetextctrl.cpp", func, line,  \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

#define COMPOSITE_TEXT_CHECK_LOG(what, func, line)                                                 \
    do {                                                                                           \
        log_simple("ERROR", " ==== HMI ==== ERROR: The result of %s is false !! (%s ->: %d)", what, \
                   func, line);                                                                    \
        printlog(3, "ERROR", "display/controls/controlparts/vcompositetextctrl.cpp", func, line,   \
                 " ==== HMI ==== ERROR: The result of %s is false !! (%s ->: %d)", what, func,      \
                 line);                                                                            \
    } while (0)

namespace STDPlusLogicalControlLibrary {

// 0x002f7ae4 VCompositeTextCtrl::VCompositeTextCtrl
VCompositeTextCtrl::VCompositeTextCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t move_id,
                                       const std::vector<IgdtTextItem*>& texts, const std::vector<int>& ids)
    : ItemBase(x, y, w, h, 0, 0), m_ids(ids), m_draw_color(0), m_bg_color(0), m_str_id(0) {
    SetMoveId(move_id);
    if (texts.size() != ids.size()) {
        COMPOSITE_TEXT_CHECK_LOG("((int)ic.size() == ids.size())", "VCompositeTextCtrl", 0x36);
    }
    // Stock keeps the non-NULL items that cast to its text interface.
    for (size_t i = 0; i < texts.size(); ++i) {
        if (texts[i]) m_texts.push_back(texts[i]);
    }
    if (m_texts.empty()) {
        COMPOSITE_TEXT_CHECK_LOG("(m_pImpl_->m_lstTexts.isEmpty() == (0))", "VCompositeTextCtrl", 0x3f);
    }
    for (size_t i = 0; i < m_texts.size(); ++i) m_texts[i]->SetParent(this);
}

// 0x002f6a58 VCompositeTextCtrl::~VCompositeTextCtrl
VCompositeTextCtrl::~VCompositeTextCtrl() {}

// 0x002f6e18 VCompositeTextCtrl::SetDrawColor
void VCompositeTextCtrl::SetDrawColor(uint32_t argb) {
    m_draw_color = argb;
    for (size_t i = 0; i < m_texts.size(); ++i) m_texts[i]->SetColor(argb);
}

// Every IgdtTextItem's SetBgColor (stock 0x002cf41c) is empty, so only the
// value is kept.
// 0x002f6d60 VCompositeTextCtrl::SetBgColor
void VCompositeTextCtrl::SetBgColor(uint32_t argb) {
    m_bg_color = argb;
}

// TODO(phase3b): the tuner preset labels ("Empty", set through here by
// string id) draw the "p" / "y" descender one row longer than stock: about
// 21 px per label, 105 px for the five after RADIO. The "p" of the control
// bar's "Setup" (another text item and style) matches stock, so neither the
// glyphs nor stock 0x002f8c3c (it only stores the id and a flag) cause it.
// Hypothesis: the label's text box clips at its layout height + 1 in ours
// (off by one in the text item clip / baseline for this style). Owner:
// TextItemBase in 3b.
// 0x002f75f4 VCompositeTextCtrl::SetText
void VCompositeTextCtrl::SetText(uint32_t str_id) {
    m_str_id = str_id;
    for (size_t i = 0; i < m_texts.size(); ++i) {
        if (!m_texts[i]) {
            COMPOSITE_TEXT_NULL_LOG("txt", "SetText", 0x8a);
            continue;
        }
        m_texts[i]->SetText(str_id);
    }
}

// 0x002f71d0 VCompositeTextCtrl::SetText
void VCompositeTextCtrl::SetText(const char* utf8, int tabular) {
    for (size_t i = 0; i < m_texts.size(); ++i) {
        if (!m_texts[i]) {
            COMPOSITE_TEXT_NULL_LOG("txt", "SetText", 0x6b);
            continue;
        }
        m_texts[i]->SetText(utf8, tabular);
    }
}

// 0x002f6fc8 VCompositeTextCtrl::SetText
void VCompositeTextCtrl::SetText(const QString& text, int tabular) {
    for (size_t i = 0; i < m_texts.size(); ++i) {
        if (!m_texts[i]) {
            COMPOSITE_TEXT_NULL_LOG("txt", "SetText", 0x80);
            continue;
        }
        m_texts[i]->SetText(text, tabular);
    }
}

// Converts to UTF-8 and takes the char* form, as stock does.
// 0x002f68ac VCompositeTextCtrl::SetText
void VCompositeTextCtrl::SetText(const wchar_t* text, int tabular) {
    QString s;
    while (text && *text != 0) s.append(QChar((uint)*text++));
    SetText(s.toUtf8().constData(), tabular);
}

// 0x002f6c78 VCompositeTextCtrl::SetGlowIds
// Name is ours.
void VCompositeTextCtrl::SetGlowIds(uint32_t glow_l, uint32_t glow_c, uint32_t glow_r) {
    for (size_t i = 0; i < m_texts.size(); ++i) {
        if (m_texts[i]) m_texts[i]->SetGlowIds(glow_l, glow_c, glow_r);
    }
}

// 0x002f6ecc VCompositeTextCtrl::ShowGlow
void VCompositeTextCtrl::ShowGlow(bool show) {
    for (size_t i = 0; i < m_texts.size(); ++i) m_texts[i]->ShowGlow(show);
}

// 0x002f6b88 VCompositeTextCtrl::GetTextItems
const std::vector<IgdtTextItem*>& VCompositeTextCtrl::GetTextItems() const {
    return m_texts;
}

// 0x002f79f4 VCompositeTextCtrl::GetTextIds
const std::vector<int>& VCompositeTextCtrl::GetTextIds() const {
    return m_ids;
}

} // namespace STDPlusLogicalControlLibrary
