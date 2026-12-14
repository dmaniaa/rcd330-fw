// Stock source: display/controls/controlparts/vcallstacklistbuttonctrl.cpp
#include "display/controls/controlparts/vcallstacklistbuttonctrl.h"

#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "service/osal/osal_api.h"

namespace STDPlusLogicalControlLibrary {

// 0x002fa978 VCallStackListButton::VCallStackListButton
VCallStackListButton::VCallStackListButton(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag,
                                           uint32_t visibility_id, uint32_t touch_id, uint32_t dyn_id,
                                           ButtonBackground* background, const TextItemContainer& texts,
                                           const ImageItemContainer& imgs, const ImageItemContainer& glows,
                                           CompositeItem* divider, ItemBase* cursor, int32_t right_margin)
    : IgdtButton(x, y, w, h, tag, visibility_id, touch_id, dyn_id, background, texts, cursor, 0),
      m_img(imgs),
      m_glow(glows),
      m_divider(divider),
      m_right_margin(right_margin) {
    for (size_t i = 0; i < m_img.size(); ++i) {
        if (m_img[i]) m_img[i]->SetParent(this);
    }
    for (size_t i = 0; i < m_glow.size(); ++i) {
        if (m_glow[i]) m_glow[i]->SetParent(this);
    }
    if (!m_divider) {
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: m_divider == NULL !! (VCallStackListButton ->: 47)");
    } else {
        m_divider->SetParent(this);
    }
}

// 0x002fa47c VCallStackListButton::~VCallStackListButton
VCallStackListButton::~VCallStackListButton() {}

// 0x002fa5ac VCallStackListButton::SetSize
void VCallStackListButton::SetSize(int32_t w, int32_t h) {
    int32_t new_x = 0;
    const bool has_icon = !m_img.empty() && m_img.back() != 0;
    if (has_icon) {
        new_x = (GetAbsX() + w) - (m_right_margin + m_img.back()->GetWidth());
    }
    IgdtButton::SetSize(w, h);
    if (m_divider) {
        m_divider->SetSize(w, m_divider->GetHeight());
        m_divider->SetVisibility(true);
    }
    if (has_icon) {
        IgdtImageItem* img = m_img.back();
        img->SetX(new_x);
        if (!m_glow.empty() && m_glow.back()) {
            IgdtImageItem* glow = m_glow.back();
            glow->SetX(new_x - (glow->GetWidth() - img->GetWidth()) / 2);
        }
    }
}

// 0x002fa88c VCallStackListButton::SetImg
void VCallStackListButton::SetImg(int idx, uint32_t state_idx) {
    if (idx < 0 || static_cast<size_t>(idx) >= m_img.size() || static_cast<size_t>(idx) >= m_glow.size()) return;
    if (m_img[idx]) m_img[idx]->SetDynIndex(static_cast<int>(state_idx));
    if (m_glow[idx]) m_glow[idx]->SetDynIndex(static_cast<int>(state_idx));
}

// 0x002fa440 VCallStackListButton::SetTextMaxWidthOffset
void VCallStackListButton::SetTextMaxWidthOffset(int16_t offset) {
    IgdtButton::SetTextMaxWidthOffset(0, offset);
    IgdtButton::SetTextMaxWidthOffset(1, offset);
}

} // namespace STDPlusLogicalControlLibrary
