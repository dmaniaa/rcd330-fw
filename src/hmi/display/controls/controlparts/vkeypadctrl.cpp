// Stock source: display/controls/controlparts/vkeypadctrl.cpp
#include "display/controls/controlparts/vkeypadctrl.h"

#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"

namespace STDPlusLogicalControlLibrary {

namespace {

const KeypadKeyDef kNumberKeys[10] = {
    {'1', '1'}, {'2', '2'}, {'3', '3'},
    {'4', '4'}, {'5', '5'}, {'6', '6'},
    {'7', '7'}, {'8', '8'}, {'9', '9'},
    {'0', '0'},
};

const KeypadKeyDef kDialerKeys[12] = {
    {'1', '1'}, {'2', '2'}, {'3', '3'},
    {'4', '4'}, {'5', '5'}, {'6', '6'},
    {'7', '7'}, {'8', '8'}, {'9', '9'},
    {'*', '*'}, {'0', '+'}, {'#', '#'},
};

const KeypadKeyDef kQwertyUpper[28] = {
    {'Q', 'Q'}, {'W', 'W'}, {'E', 'E'}, {'R', 'R'}, {'T', 'T'}, {'Y', 'Y'}, {'U', 'U'}, {'I', 'I'}, {'O', 'O'}, {'P', 'P'},
    {'A', 'A'}, {'S', 'S'}, {'D', 'D'}, {'F', 'F'}, {'G', 'G'}, {'H', 'H'}, {'J', 'J'}, {'K', 'K'}, {'L', 'L'},
    {'Z', 'Z'}, {'X', 'X'}, {'C', 'C'}, {'V', 'V'}, {'B', 'B'}, {'N', 'N'}, {'M', 'M'}, {',', ','}, {'.', '.'},
};

const KeypadKeyDef kQwertyNumbers[28] = {
    {'1', '1'}, {'2', '2'}, {'3', '3'}, {'4', '4'}, {'5', '5'}, {'6', '6'}, {'7', '7'}, {'8', '8'}, {'9', '9'}, {'0', '0'},
    {'-', '-'}, {'/', '/'}, {':', ':'}, {';', ';'}, {'(', '('}, {')', ')'}, {'&', '&'}, {'@', '@'}, {'"', '"'},
    {'.', '.'}, {',', ','}, {'?', '?'}, {'!', '!'}, {'\'', '\''}, {'+', '+'}, {'_', '_'}, {'*', '*'}, {'#', '#'},
};

} // namespace

// 0x00319a40 VKeyPadCtrl::VKeyPadCtrl
VKeyPadCtrl::VKeyPadCtrl(const ItemContainer& key_btns, KeypadType type, VSelectButtonCtrl* shift_btn,
                         IgdtButton* switch_btn)
    : ComplexControl(0, 0, 800, 480, ItemContainer(), 0, 0),
      m_key_btns(key_btns),
      m_type(type),
      m_shift_btn(shift_btn),
      m_switch_btn(switch_btn),
      m_uppercase(true),
      m_number_mode(false) {
    for (size_t i = 0; i < m_key_btns.size(); ++i) {
        if (!m_key_btns[i]) continue;
        AddChild(m_key_btns[i]);
        connect(m_key_btns[i], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnKeyBtnClicked(Item*, int32_t, int32_t, int32_t)));
        connect(m_key_btns[i], SIGNAL(SigLongPress(Item*, int32_t, int32_t)), this,
                SLOT(OnKeyBtnLongPress(Item*, int32_t, int32_t)));
    }
    if (m_shift_btn) {
        AddChild(m_shift_btn);
        connect(m_shift_btn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnShiftClicked(Item*, int32_t, int32_t, int32_t)));
    }
    if (m_switch_btn) {
        AddChild(m_switch_btn);
        connect(m_switch_btn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnSwitchBtnClicked(Item*, int32_t, int32_t, int32_t)));
    }
    if (m_type == kTypeNumber) {
        SetKeyDefs(kNumberKeys, 10);
    } else if (m_type == kTypeDialer) {
        SetKeyDefs(kDialerKeys, 12);
    } else if (m_type == kTypeFreeSpeller || m_type == kTypeMatchSpeller) {
        SetKeyDefs(kQwertyUpper, 28);
        UpdateKeyLabels();
    }
}

// 0x0030baf8 VKeyPadCtrl::~VKeyPadCtrl
VKeyPadCtrl::~VKeyPadCtrl() {}

void VKeyPadCtrl::SetKeyDefs(const KeypadKeyDef* defs, size_t count) {
    m_key_defs.assign(defs, defs + count);
}

// 0x0030c0f8 VKeyPadCtrl::SetKeyEnabled
void VKeyPadCtrl::SetKeyEnabled(uint8_t digit, bool enabled) {
    if (m_type != kTypeNumber || digit > 9) return;
    const size_t idx = (digit == 0) ? 9u : static_cast<size_t>(digit - 1u);
    if (idx >= m_key_btns.size() || !m_key_btns[idx]) return;
    if (IgdtButton* btn = dynamic_cast<IgdtButton*>(m_key_btns[idx])) {
        btn->SetState(enabled ? 0 : 2);
    }
}

void VKeyPadCtrl::SetUppercase(bool upper) {
    m_uppercase = upper;
    if (m_shift_btn) m_shift_btn->SetSelectIndex(m_uppercase ? 1 : 0);
    UpdateKeyLabels();
}

void VKeyPadCtrl::SetNumberMode(bool numbers) {
    m_number_mode = numbers;
    if (m_switch_btn) m_switch_btn->SetText(0, m_number_mode ? "ABC" : "123");
    UpdateKeyLabels();
}

// 0x003192e0 VKeyPadCtrl::updateKeyChar
void VKeyPadCtrl::UpdateKeyLabels() {
    if (m_type == kTypeDialer) return;
    const KeypadKeyDef* table = m_number_mode ? kQwertyNumbers : kQwertyUpper;
    const size_t n = m_key_btns.size() < 28 ? m_key_btns.size() : 28;
    m_key_defs.resize(n);
    for (size_t i = 0; i < n; ++i) {
        uint32_t ch = table[i].main_char;
        if (!m_number_mode && !m_uppercase && ch >= 'A' && ch <= 'Z') ch = ch - 'A' + 'a';
        m_key_defs[i].main_char = ch;
        m_key_defs[i].long_char = ch;
        if (IgdtButton* btn = dynamic_cast<IgdtButton*>(m_key_btns[i])) {
            char buf[2] = {static_cast<char>(ch), 0};
            btn->SetText(0, buf);
        }
    }
}

int VKeyPadCtrl::FindKeyIndex(const Item* item) const {
    for (size_t i = 0; i < m_key_btns.size(); ++i) {
        if (m_key_btns[i] == item) return static_cast<int>(i);
    }
    return -1;
}

// 0x0030bf50 VKeyPadCtrl::OnPress
void VKeyPadCtrl::OnPress(Item*, int32_t, int32_t) {
    VAudioProxy* audio = VAudioProxy::Instance();
    if (m_type != kTypeDialer || audio->GetAudioMode() != 9) audio->onSetClickCmd();
}

// 0x0030bce0 VKeyPadCtrl::OnKeyBtnClicked
void VKeyPadCtrl::OnKeyBtnClicked(Item* item, int32_t, int32_t, int32_t) {
    const int idx = FindKeyIndex(item);
    if (idx < 0 || static_cast<size_t>(idx) >= m_key_defs.size()) return;
    emit SigKeyClicked(m_key_defs[idx].main_char);
}

// 0x0030bf80 VKeyPadCtrl::OnKeyBtnLongPress
void VKeyPadCtrl::OnKeyBtnLongPress(Item* item, int32_t, int32_t) {
    const int idx = FindKeyIndex(item);
    if (idx < 0 || static_cast<size_t>(idx) >= m_key_defs.size()) return;
    emit SigKeyClicked(m_key_defs[idx].long_char);
}

// 0x00319678 VKeyPadCtrl::OnFreeShiftclicked
void VKeyPadCtrl::OnShiftClicked(Item*, int32_t, int32_t, int32_t) {
    if (!m_number_mode) SetUppercase(!m_uppercase);
}

// 0x0031a898 VKeyPadCtrl::OnSwitchBtnClicked
void VKeyPadCtrl::OnSwitchBtnClicked(Item*, int32_t, int32_t, int32_t) {
    SetNumberMode(!m_number_mode);
}

} // namespace STDPlusLogicalControlLibrary
