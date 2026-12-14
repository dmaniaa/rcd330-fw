// Stock source: display/controls/controlparts/vpaireddevicebuttonctrl.cpp
#include "display/controls/controlparts/vpaireddevicebuttonctrl.h"

#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "service/osal/osal_api.h"

namespace STDPlusLogicalControlLibrary {

// 0x00303c70 VPairedDeviceButtonCtrl::VPairedDeviceButtonCtrl
VPairedDeviceButtonCtrl::VPairedDeviceButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h, IgdtButton* btn_profile,
                                                 IgdtButton* btn_del, IgdtImageItem* phone, IgdtImageItem* phone_glow,
                                                 IgdtImageItem* audio, IgdtImageItem* audio_glow,
                                                 uint32_t visibility_id, uint32_t move_id)
    : ComplexControl(x, y, w, h, ItemContainer(), visibility_id, move_id),
      m_btn_profile(btn_profile),
      m_btn_del(btn_del),
      m_img_phone(phone),
      m_img_phone_glow(phone_glow),
      m_img_audio(audio),
      m_img_audio_glow(audio_glow),
      m_cursor(0) {
    if (m_btn_profile) AddChild(m_btn_profile);
    if (m_btn_del) AddChild(m_btn_del);
    if (m_img_phone) m_img_phone->SetParent(this);
    else log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: phone == NULL !! (VPairedDeviceButtonCtrl ->: 29)");
    if (m_img_phone_glow) m_img_phone_glow->SetParent(this);
    else log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: phoneGlow == NULL !! (VPairedDeviceButtonCtrl ->: 33)");
    if (m_img_audio) m_img_audio->SetParent(this);
    else log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: audio == NULL !! (VPairedDeviceButtonCtrl ->: 37)");
    if (m_img_audio_glow) m_img_audio_glow->SetParent(this);
    else log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: audioGlow == NULL !! (VPairedDeviceButtonCtrl ->: 41)");
}

VPairedDeviceButtonCtrl::~VPairedDeviceButtonCtrl() {}

// 0x00303fa8 VPairedDeviceButtonCtrl::SetText
void VPairedDeviceButtonCtrl::SetText(uint32_t str_id) {
    if (m_btn_profile) m_btn_profile->SetText(0, str_id);
}

// 0x0030403c VPairedDeviceButtonCtrl::SetText
void VPairedDeviceButtonCtrl::SetText(const char* utf8) {
    if (m_btn_profile) m_btn_profile->SetText(0, utf8);
}

// 0x003040d0 VPairedDeviceButtonCtrl::SetText
void VPairedDeviceButtonCtrl::SetText(const wchar_t* wstr) {
    if (m_btn_profile) {
        if (IgdtTextItem* txt = m_btn_profile->GetTextItem(0)) txt->SetText(wstr, 0);
    }
}

// 0x00304164 VPairedDeviceButtonCtrl::SetImgIndex
void VPairedDeviceButtonCtrl::SetImgIndex(IconType icon, int state_idx) {
    if (icon == kIconAudio) {
        if (m_img_audio) m_img_audio->SetDynIndex(state_idx);
        if (m_img_audio_glow) m_img_audio_glow->SetDynIndex(state_idx);
    } else if (icon == kIconPhone) {
        if (m_img_phone) m_img_phone->SetDynIndex(state_idx);
        if (m_img_phone_glow) m_img_phone_glow->SetDynIndex(state_idx);
    }
}

// 0x00304310 VPairedDeviceButtonCtrl::GetTouchId
uint32_t VPairedDeviceButtonCtrl::GetTouchId() const {
    return m_btn_profile ? m_btn_profile->GetTouchId() : 0;
}

// 0x003044ec VPairedDeviceButtonCtrl::IsSelectable
bool VPairedDeviceButtonCtrl::IsSelectable() const {
    return m_cursor != 0 && IsVisible();
}

// 0x003043a8 VPairedDeviceButtonCtrl::SetSelected
void VPairedDeviceButtonCtrl::SetSelected(bool selected) {
    ComplexControl::SetSelected(selected);
    if (!m_cursor) return;
    if (!selected) {
        m_cursor->SetX(-10000);
        return;
    }
    m_cursor->SetX(GetAbsX());
    m_cursor->SetY(GetAbsY());
    m_cursor->SetSize(GetWidth(), GetHeight());
}

} // namespace STDPlusLogicalControlLibrary
