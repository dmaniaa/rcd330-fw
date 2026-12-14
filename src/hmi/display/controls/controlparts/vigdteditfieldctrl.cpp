// Stock source: display/controls/controlparts/vigdteditfieldctrl.cpp
#include "display/controls/controlparts/vigdteditfieldctrl.h"

#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

namespace STDPlusLogicalControlLibrary {

// 0x00307c24 VIgdtEditFieldCtrl::VIgdtEditFieldCtrl
VIgdtEditFieldCtrl::VIgdtEditFieldCtrl(IgdtTextItem* text, unsigned dtext_id, VDynamicItem* cursor, uint32_t max_len)
    : ComplexControl(0, 0, 800, 480, ItemContainer(), 0, 0),
      m_text(text),
      m_dtext_id(dtext_id),
      m_cursor(cursor),
      m_cursor_pos(0),
      m_max_len(max_len),
      m_blink_state(0) {
    if (m_text) {
        m_text->SetText("", 0);
        AddChild(m_text);
    }
    if (m_cursor) {
        m_cursor->SetDynIndex(0);
        AddChild(m_cursor);
    }
    connect(&m_cursor_timer, SIGNAL(timeout()), this, SLOT(OnCursorTimeout()));
    m_cursor_timer.start(500);
}

// 0x00308018 VIgdtEditFieldCtrl::~VIgdtEditFieldCtrl
VIgdtEditFieldCtrl::~VIgdtEditFieldCtrl() {
    m_cursor_timer.stop();
}

// 0x003090e8 VIgdtEditFieldCtrl::SetString
void VIgdtEditFieldCtrl::SetString(const QString& value) {
    m_str = value.left(static_cast<int>(m_max_len));
    m_cursor_pos = m_str.size();
    UpdateInputField();
    emit SigCharNum(m_str.size());
    emit SigString(m_str);
}

void VIgdtEditFieldCtrl::InsertChar(uint32_t ch) {
    if (static_cast<uint32_t>(m_str.size()) >= m_max_len) return;
    if (m_cursor_pos < 0 || m_cursor_pos > m_str.size()) m_cursor_pos = m_str.size();
    m_str.insert(m_cursor_pos, QChar(static_cast<ushort>(ch)));
    ++m_cursor_pos;
    UpdateInputField();
    emit SigKeyChar(ch);
    emit SigCharNum(m_str.size());
    emit SigString(m_str);
}

void VIgdtEditFieldCtrl::Backspace() {
    if (m_cursor_pos <= 0 || m_str.isEmpty()) return;
    m_str.replace(m_cursor_pos - 1, 1, QString());
    --m_cursor_pos;
    UpdateInputField();
    emit SigCharNum(m_str.size());
    emit SigString(m_str);
}

void VIgdtEditFieldCtrl::ClearAll() {
    if (m_str.isEmpty()) return;
    m_str.clear();
    m_cursor_pos = 0;
    UpdateInputField();
    emit SigCharNum(0);
    emit SigString(m_str);
}

void VIgdtEditFieldCtrl::MoveCursorLeft() {
    if (m_cursor_pos > 0) {
        --m_cursor_pos;
        UpdateInputField();
    }
}

void VIgdtEditFieldCtrl::MoveCursorRight() {
    if (m_cursor_pos < m_str.size()) {
        ++m_cursor_pos;
        UpdateInputField();
    }
}

// Stock 0x003091ec (VIgdtEditFieldCtrl::End; no decompile export)
void VIgdtEditFieldCtrl::End() {
    m_cursor_timer.stop();
    if (m_cursor) m_cursor->SetDynIndex(1);
}

// 0x00308e88 VIgdtEditFieldCtrl::OnkeyClicked
void VIgdtEditFieldCtrl::OnKeyClicked(uint32_t ch) {
    InsertChar(ch);
}

// 0x00308d0c VIgdtEditFieldCtrl::OnBackSpaceClick
void VIgdtEditFieldCtrl::OnBackSpaceClick(Item*, int32_t, int32_t, int32_t) {
    Backspace();
}

// 0x00308bc8 VIgdtEditFieldCtrl::OnBackSpaceLongPress
void VIgdtEditFieldCtrl::OnBackSpaceLongPress(Item*, int32_t, int32_t) {
    ClearAll();
}

// 0x00308b5c VIgdtEditFieldCtrl::OnPreClick
void VIgdtEditFieldCtrl::OnPreClick(Item*, int32_t, int32_t, int32_t) {
    MoveCursorLeft();
}

// 0x00308a78 VIgdtEditFieldCtrl::OnNextClick
void VIgdtEditFieldCtrl::OnNextClick(Item*, int32_t, int32_t, int32_t) {
    MoveCursorRight();
}

// 0x00308298 VIgdtEditFieldCtrl::OnCursorTimeout
void VIgdtEditFieldCtrl::OnCursorTimeout() {
    m_blink_state = m_blink_state ? 0 : 1;
    if (m_cursor) m_cursor->SetDynIndex(m_blink_state);
}

// 0x003084ac VIgdtEditFieldCtrl::UpdateInputField
void VIgdtEditFieldCtrl::UpdateInputField() {
    if (m_text) m_text->SetText(m_str, 0);
    if (!m_cursor || !m_text) return;
    IgdtWchar prefix[64];
    int len = m_cursor_pos;
    if (len > 63) len = 63;
    for (int i = 0; i < len; ++i) prefix[i] = static_cast<IgdtWchar>(m_str.at(i).unicode());
    prefix[len] = 0;
    IgdtTextFit fit = {};
    fit.text = prefix;
    fit.font = m_text->GetFont();
    fit.width = 0x7fff;
    int32_t width = 0;
    if (len > 0 && hmi_wrapper_igdt_fit_text(m_dtext_id, &fit) == 0) {
        width = fit.width;
    }
    m_blink_state = 0;
    m_cursor->SetDynIndex(0);
    m_cursor->SetX(m_text->GetAbsX() + width);
}

} // namespace STDPlusLogicalControlLibrary
