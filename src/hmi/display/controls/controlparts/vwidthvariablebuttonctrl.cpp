// Stock source: display/controls/controlparts/vwidthvariablebuttonctrl.cpp
#include "display/controls/controlparts/vwidthvariablebuttonctrl.h"

#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

namespace STDPlusLogicalControlLibrary {

// 0x002fd838 VWidthVariableButton::VWidthVariableButton
VWidthVariableButton::VWidthVariableButton(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag,
                                           uint32_t visibility_id, uint32_t touch_id, uint32_t dyn_id,
                                           ButtonBackground* background, IgdtTextItem* text, ItemBase* cursor,
                                           uint32_t img_state_id, uint32_t glow_state_id, IgdtImageItem* img,
                                           uint32_t move_id)
    : IgdtButton(x, y, w, h, tag, visibility_id, touch_id, dyn_id, background, text, cursor, move_id),
      m_img_state_id(img_state_id),
      m_img_index(-1),
      m_img(img),
      m_glow_state_id(glow_state_id),
      m_max_width(-1) {
    if (m_img) m_img->SetParent(this);
}

// 0x002fd7b8 VWidthVariableButton::~VWidthVariableButton
VWidthVariableButton::~VWidthVariableButton() {}

// 0x002fd924 VWidthVariableButton::SetImgIndex
void VWidthVariableButton::SetImgIndex(uint32_t idx) {
    m_img_index = static_cast<int32_t>(idx);
    if (m_img_state_id) hmi_wrapper_igdt_set_state(m_img_state_id, static_cast<uint16_t>(idx));
    if (m_glow_state_id) hmi_wrapper_igdt_set_state(m_glow_state_id, static_cast<uint16_t>(idx));
}

// 0x002fd94c VWidthVariableButton::GetImgIndex
int32_t VWidthVariableButton::GetImgIndex() const {
    return m_img_index;
}

// 0x002fdba0 VWidthVariableButton::SetMaxWidth
void VWidthVariableButton::SetMaxWidth(int32_t max_w) {
    m_max_width = max_w;
}

void VWidthVariableButton::UpdatePosition() {
    IgdtTextItem* txt = GetTextItem(0);
    if (!txt || !m_img) return;
    int32_t total_w = 0;
    if (m_img_index == -1) {
        txt->SetRelX(24);
        total_w = txt->GetWidth() + 48;
    } else {
        txt->SetRelX(60);
        total_w = txt->GetWidth() + m_img->GetWidth() + 48;
    }
    if (m_max_width == 0) {
        IgdtButton::SetSize(GetOrigWidth(), GetHeight());
        SetTextMaxWidthOffset(0, 0);
    } else if (m_max_width < 0) {
        IgdtButton::SetSize(total_w, GetHeight());
    } else {
        const int32_t clamped = total_w < m_max_width ? total_w : m_max_width;
        IgdtButton::SetSize(clamped, GetHeight());
        SetTextMaxWidthOffset(0, static_cast<int16_t>(m_max_width - GetOrigWidth()));
    }
}

// 0x002fdb88 VWidthVariableButton::SetText
void VWidthVariableButton::SetText(int idx, uint32_t str_id) {
    IgdtButton::SetText(idx, str_id);
    UpdatePosition();
}

// 0x002fdb68 VWidthVariableButton::SetText
void VWidthVariableButton::SetText(int idx, const char* utf8) {
    IgdtButton::SetText(idx, utf8);
    UpdatePosition();
}

// 0x002fdb48 VWidthVariableButton::SetText
void VWidthVariableButton::SetText(int idx, const wchar_t* wstr) {
    if (IgdtTextItem* txt = GetTextItem(idx)) txt->SetText(wstr, 0);
    UpdatePosition();
}

} // namespace STDPlusLogicalControlLibrary
