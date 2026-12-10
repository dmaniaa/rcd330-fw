// Stock source: display/controls/controlparts/vplaylistbuttonctrl.cpp
#include "display/controls/controlparts/vplaylistbuttonctrl.h"

#include "service/osal/osal_api.h"

namespace STDPlusLogicalControlLibrary {

namespace {

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", "display/controls/controlparts/vplaylistbuttonctrl.cpp", func, line,
             " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
}

} // namespace

// 0x00337964 VPlayListButtonCtrl::VPlayListButtonCtrl
VPlayListButtonCtrl::VPlayListButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag,
                                         uint32_t visibility_id, uint32_t touch_id, uint32_t dyn_id,
                                         IgdtTextItem* text, ItemBase* cursor, uint32_t bg_dyn_id,
                                         ButtonBackground* bg, ButtonBackground* narrow_bg,
                                         ItemBase* first_icon_normal, ItemBase* second_icon_normal,
                                         ItemBase* first_icon_pressed, ItemBase* second_icon_pressed,
                                         ItemBase* first_icon_disabled, ItemBase* second_icon_disabled,
                                         ItemBase* line, IgdtButton* play_button)
    : VMediaBrwListBtnCtrl(x, y, w, h, tag, visibility_id, touch_id, dyn_id, text, cursor, bg_dyn_id, bg, narrow_bg,
                           first_icon_normal, second_icon_normal, first_icon_pressed, second_icon_pressed,
                           first_icon_disabled, second_icon_disabled, line),
      m_has_play(false), m_play_button(play_button) {}

// Stock 0x003c49c8 (no decompile export).
VPlayListButtonCtrl::~VPlayListButtonCtrl() {}

// Stock 0x00337c58 (no decompile export).
bool VPlayListButtonCtrl::IsSelectable() const {
    return GetState() != 2;
}

// 0x00337a5c VPlayListButtonCtrl::SetSelected
void VPlayListButtonCtrl::SetSelected(bool selected) {
    if (!m_has_play) {
        IgdtButton::SetSelected(selected);
        return;
    }
    if (m_play_button == 0) {
        LogNull("m_pBtnply", "SetSelected", 0x8f);
        return;
    }
    m_play_button->SetSelected(selected);
}

// 0x00337b08 VPlayListButtonCtrl::IsSelected
bool VPlayListButtonCtrl::IsSelected() const {
    if (!m_has_play) return IgdtButton::IsSelected();
    if (m_play_button == 0) return false;
    return m_play_button->IsSelected();
}

// 0x00337b3c VPlayListButtonCtrl::SetPlayButton
void VPlayListButtonCtrl::SetPlayButton(IgdtButton* button) {
    const bool selected = IsSelected();
    m_play_button = button;
    if (selected) SetSelected(true);
    // STOCK-QUIRK: connected again on every call (Qt then emits once per
    // connection; OnPressed only sets a state, so repeats are harmless).
    connect(this, SIGNAL(SigPress(Item*, int32_t, int32_t)), this, SLOT(OnPressed()));
}

// 0x00337bb4 VPlayListButtonCtrl::OnPressed
void VPlayListButtonCtrl::OnPressed() {
    if (!m_has_play) return;
    if (m_play_button == 0) {
        LogNull("m_pBtnply", "OnPressed", 0xab);
        return;
    }
    m_play_button->SetState(1);
}

} // namespace STDPlusLogicalControlLibrary
