// Stock source: display/controls/controlparts/vfpabtnctrl.cpp
#include "display/controls/controlparts/vfpabtnctrl.h"

#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

namespace STDPlusLogicalControlLibrary {

// 0x0030618c VFPABtnCtrl::VFPABtnCtrl
VFPABtnCtrl::VFPABtnCtrl(int32_t x, int32_t y, int32_t w, int32_t h,
                         uint32_t vis_tag, uint32_t touch_id, uint32_t branch_tag, uint32_t state_tag,
                         IgdtTextItem* text_item, uint32_t move_id)
    : IgdtButtonBase(x, y, w, h, move_id, vis_tag, touch_id),
      m_branch_tag(branch_tag),
      m_state_tag(state_tag),
      m_text_item(text_item),
      m_active(false) {
    connect(this, SIGNAL(SigPress(Item*, int32_t, int32_t)), this, SLOT(OnPressed()));
    connect(this, SIGNAL(SigRelease(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnReleased()));
    connect(this, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnClicked()));
    connect(this, SIGNAL(SigLeave(Item*, int32_t, int32_t)), this, SLOT(OnLeaved()));
}

// 0x003062d8 VFPABtnCtrl::~VFPABtnCtrl
VFPABtnCtrl::~VFPABtnCtrl() {}

// 0x00306354 VFPABtnCtrl::OnPressed
void VFPABtnCtrl::OnPressed() {
    hmi_wrapper_igdt_set_state(m_state_tag, 1);
    hmi_wrapper_igdt_set_branch(m_branch_tag, 1);
    if (m_text_item) m_text_item->SetY(0xba);
}

void VFPABtnCtrl::OnReleased() {
    SetBtnStatus();
}

void VFPABtnCtrl::OnClicked() {
    SetBtnStatus();
}

void VFPABtnCtrl::OnLeaved() {
    SetBtnStatus();
}

// 0x00306570 VFPABtnCtrl::SetActiveStatus
void VFPABtnCtrl::SetActiveStatus(bool active) {
    m_active = active;
    SetBtnStatus();
}

void VFPABtnCtrl::SetBtnStatus() {
    if (!m_active) {
        if (m_text_item) {
            m_text_item->SetY(0xbd);
            m_text_item->SetColor(0xffffffffu);
        }
        hmi_wrapper_igdt_set_state(m_state_tag, 0);
        hmi_wrapper_igdt_set_branch(m_branch_tag, 0);
    } else {
        if (m_text_item) {
            m_text_item->SetY(0xc4);
            m_text_item->SetColor(0xff1a1a1au);
        }
        hmi_wrapper_igdt_set_state(m_state_tag, 2);
        hmi_wrapper_igdt_set_branch(m_branch_tag, 2);
    }
}

// 0x00306578 VFPABtnCtrl::SetBtnText
void VFPABtnCtrl::SetBtnText(uint32_t str_id) {
    if (m_text_item) m_text_item->SetText(str_id);
}

} // namespace STDPlusLogicalControlLibrary
