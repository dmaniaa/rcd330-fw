// Stock source: display/controls/controlparts/vsearchresultbuttonctrl.cpp
#include "display/controls/controlparts/vsearchresultbuttonctrl.h"

#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

namespace STDPlusLogicalControlLibrary {

// 0x0030b8f8 VSearchResultButtonCtrl::VSearchResultButtonCtrl
VSearchResultButtonCtrl::VSearchResultButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h,
                                                 VCallStackListButton* btn_device, IgdtButton* btn_help,
                                                 const ImageItemContainer& imgs, const ImageItemContainer& glows,
                                                 uint32_t branch_id, uint32_t move_id)
    : ComplexControl(x, y, w, h, ItemContainer(), 0, move_id),
      m_branch_id(branch_id),
      m_btn_device(btn_device),
      m_btn_help(btn_help),
      m_img(imgs),
      m_glow(glows),
      m_cursor(0),
      m_txt(0),
      m_btn_type(kBtnDevice) {
    if (m_btn_device) AddChild(m_btn_device);
    if (m_btn_help) AddChild(m_btn_help);
    SetButtonType(kBtnDevice);
}

VSearchResultButtonCtrl::~VSearchResultButtonCtrl() {}

// 0x0030ab40 VSearchResultButtonCtrl::SetButtonType
void VSearchResultButtonCtrl::SetButtonType(ButtonType type) {
    m_btn_type = type;
    if (m_branch_id) hmi_wrapper_igdt_set_branch(m_branch_id, static_cast<uint16_t>(type));
    IgdtButton* active = (type == kBtnDevice) ? static_cast<IgdtButton*>(m_btn_device) : m_btn_help;
    m_txt = active ? active->GetTextItem(0) : 0;
}

// 0x0030acc8 VSearchResultButtonCtrl::SetText
void VSearchResultButtonCtrl::SetText(uint32_t str_id) {
    if (m_txt) m_txt->SetText(str_id);
}

// 0x0030ad54 VSearchResultButtonCtrl::SetText
void VSearchResultButtonCtrl::SetText(const char* utf8) {
    if (m_txt) m_txt->SetText(utf8, 0);
}

void VSearchResultButtonCtrl::SetText(const wchar_t* wstr) {
    if (m_txt) m_txt->SetText(wstr, 0);
}

// 0x0030b18c VSearchResultButtonCtrl::SetImgIndex
void VSearchResultButtonCtrl::SetImgIndex(IconType icon, int state_idx) {
    if (m_btn_type != kBtnDevice) return;
    const size_t idx = static_cast<size_t>(icon);
    if (idx < m_img.size() && m_img[idx]) m_img[idx]->SetDynIndex(state_idx);
    if (idx < m_glow.size() && m_glow[idx]) m_glow[idx]->SetDynIndex(state_idx);
}

// 0x0030b268 VSearchResultButtonCtrl::SetTextMaxWidthOffset
void VSearchResultButtonCtrl::SetTextMaxWidthOffset() {
    if (!m_txt || m_img.size() < 2 || !m_img[kIconAudio] || !m_img[kIconPhone]) return;
    SetVisibility(false);
    if (m_img[kIconPhone]->GetDynIndex() == 2 && m_img[kIconAudio]->GetDynIndex() == 2) {
        m_txt->SetWidthDelta(static_cast<int16_t>((GetWidth() + GetAbsX() - 0x2de) - m_txt->GetAbsX()));
    } else {
        m_txt->SetWidthDelta(static_cast<int16_t>((m_img[kIconAudio]->GetAbsX() - 0x2d6) - m_txt->GetAbsX()));
    }
    SetVisibility(true);
}

// 0x0030b4d8 VSearchResultButtonCtrl::SetSize
void VSearchResultButtonCtrl::SetSize(int32_t w, int32_t h) {
    if (m_btn_type == kBtnDevice && m_img.size() >= 2 && m_img[kIconAudio] && m_img[kIconPhone]) {
        const int32_t x1 = GetAbsX() + w - 16 - m_img[kIconPhone]->GetWidth();
        const int32_t x0 = x1 - 16 - m_img[kIconAudio]->GetWidth();
        m_img[kIconPhone]->SetX(x1);
        m_img[kIconAudio]->SetX(x0);
        if (m_glow.size() >= 2) {
            if (m_glow[kIconPhone]) {
                m_glow[kIconPhone]->SetX(x1 - (m_glow[kIconPhone]->GetWidth() - m_img[kIconPhone]->GetWidth()) / 2);
            }
            if (m_glow[kIconAudio]) {
                m_glow[kIconAudio]->SetX(x0 - (m_glow[kIconAudio]->GetWidth() - m_img[kIconAudio]->GetWidth()) / 2);
            }
        }
    }
    ItemBase::SetSize(w, h);
    if (m_btn_device) m_btn_device->SetSize(w, h);
    if (m_btn_help) m_btn_help->SetSize(w, h);
}

// 0x0030b160 VSearchResultButtonCtrl::IsSelectable
bool VSearchResultButtonCtrl::IsSelectable() const {
    return m_cursor != 0 && IsVisible();
}

// 0x0030afe4 VSearchResultButtonCtrl::SetSelected
void VSearchResultButtonCtrl::SetSelected(bool selected) {
    ComplexControl::SetSelected(selected);
    if (!m_cursor) return;
    if (!selected) {
        m_cursor->SetX(-10000);
        return;
    }
    IgdtButton* active = (m_btn_type == kBtnDevice) ? static_cast<IgdtButton*>(m_btn_device) : m_btn_help;
    if (!active) return;
    m_cursor->SetX(active->GetAbsX());
    m_cursor->SetY(active->GetAbsY());
    m_cursor->SetSize(active->GetWidth(), active->GetHeight());
}

// 0x0030aed4 VSearchResultButtonCtrl::BindEventReceiver
void VSearchResultButtonCtrl::BindEventReceiver(QObject* receiver) {
    if (m_btn_device) m_btn_device->BindEventReceiver(receiver);
    if (m_btn_help) m_btn_help->BindEventReceiver(receiver);
}

// 0x0030adec VSearchResultButtonCtrl::GetTouchId
uint32_t VSearchResultButtonCtrl::GetTouchId() const {
    IgdtButton* active = (m_btn_type == kBtnDevice) ? static_cast<IgdtButton*>(m_btn_device) : m_btn_help;
    return active ? active->GetTouchId() : 0;
}

} // namespace STDPlusLogicalControlLibrary
