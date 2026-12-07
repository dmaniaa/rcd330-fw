// Stock source: display/controls/controlparts/vmultitextctrl.cpp
#include "display/controls/controlparts/vmultitextctrl.h"

#include <QtCore/QString>

#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "service/osal/osal_api.h"

#define MULTI_TEXT_NULL_LOG(what, func, line)                                                     \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlparts/vmultitextctrl.cpp", func, line,      \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

namespace STDPlusLogicalControlLibrary {

// The UTF-32 buffer is handed to IgdtTextItem::SetText(const wchar_t*).
typedef char WcharIsUtf32[sizeof(wchar_t) == sizeof(IgdtWchar) ? 1 : -1];

// 0x002e2e28 VMultiTextCtrl::VMultiTextCtrl
VMultiTextCtrl::VMultiTextCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t move_id,
                               const std::vector<IgdtTextItem*>& texts, const std::vector<int>& ids)
    : VCompositeTextCtrl(x, y, w, h, move_id, texts, ids),
      m_lines(hmi_wrapper_igdt_fit_text, hmi_wrapper_igdt_set_text_wstr),
      m_line_count(0) {
    const IgdtWchar sep = '\n';
    m_lines.SetSeparators(1, &sep);
    m_lines.SetWordWrap(true, ' ');
}

// 0x002e2f14 VMultiTextCtrl::~VMultiTextCtrl
VMultiTextCtrl::~VMultiTextCtrl() {}

// 0x002e2fd4 VMultiTextCtrl::GetMaxLineCount
int32_t VMultiTextCtrl::GetMaxLineCount() const {
    return m_line_count;
}

// 0x002e3058 VMultiTextCtrl::GetFilledLineCount
int32_t VMultiTextCtrl::GetFilledLineCount() const {
    const int32_t texts = (int32_t)GetTextItems().size();
    return m_line_count < texts ? m_line_count : texts;
}

// STOCK-QUIRK: the string becomes UTF-16 units (QString::fromUtf8), one per
// wchar, so a character above U+FFFF becomes two surrogate wchars.
// TODO(phase3b): stock first stores the text in TextItemBase (0x002f8cdc:
// +0x50, kind 2 at +0x6c); ours has no TextItemBase.
// DEVIATION: stock reads ids[0] and ids[i] unchecked; ours returns when the
// ids are fewer than the texts (the creators always pass one per text).
// 0x002e3140 VMultiTextCtrl::SetText
void VMultiTextCtrl::SetText(const char* utf8, int tabular) {
    const QString s = QString::fromUtf8(utf8);
    std::vector<IgdtWchar> w;
    w.reserve((size_t)s.size() + 1);
    for (int i = 0; i < s.size(); ++i) w.push_back(s.at(i).unicode());
    w.push_back(0);

    const std::vector<IgdtTextItem*>& items = GetTextItems();
    const std::vector<int>& ids = GetTextIds();
    if (items.empty()) return;
    if (ids.size() < items.size()) return;
    if (!items[0]) {
        MULTI_TEXT_NULL_LOG("this->GetTextItems()[0]", "SetText", 0x59);
    } else {
        m_lines.Split(&w[0], (unsigned)ids[0]);
        m_line_count = m_lines.GetLineCount();
        const MultiTextPlan plan = MultiTextDistribute(m_line_count, (int32_t)items.size());
        for (int32_t i = 0; i < plan.line_texts; ++i) m_lines.SetLineText((unsigned)ids[i], i, false);
        if (plan.rest_text >= 0) {
            // The last text gets the rest of the string (all of it for one line).
            w.erase(w.begin(), w.begin() + m_lines.GetLineStart(plan.rest_text));
            items[plan.rest_text]->SetText(reinterpret_cast<const wchar_t*>(&w[0]), tabular);
        }
    }
    for (size_t i = (size_t)GetFilledLineCount(); i < items.size(); ++i) {
        if (!items[i]) {
            MULTI_TEXT_NULL_LOG("it[i]", "SetText", 0x7f);
            continue;
        }
        items[i]->SetText("", tabular);
    }
}

} // namespace STDPlusLogicalControlLibrary
