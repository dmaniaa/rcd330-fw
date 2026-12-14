// Stock source: display/controls/controlparts/vselectbuttonctrl.cpp
#include "display/controls/controlparts/vselectbuttonctrl.h"

#include "display/controls/controlparts/igdttextitem.h"

namespace STDPlusLogicalControlLibrary {

// 0x002e0534 VSelectButtonCtrl::VSelectButtonCtrl
VSelectButtonCtrl::VSelectButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag,
                                     uint32_t visibility_id, uint32_t touch_id, uint32_t dyn_id,
                                     ButtonBackground* background, const TextItemContainer& texts,
                                     ItemBase* cursor, uint32_t move_id, const uint32_t status[kStatusCount],
                                     ItemBase* user)
    : IgdtButton(x, y, w, h, tag, visibility_id, touch_id, dyn_id, background, texts, cursor, move_id),
      m_user(user),
      m_txt(texts.empty() ? 0 : texts[0]) {
    InitStatus(status);
}

// 0x002e0394 VSelectButtonCtrl::VSelectButtonCtrl
VSelectButtonCtrl::VSelectButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag,
                                     uint32_t visibility_id, uint32_t touch_id, uint32_t dyn_id,
                                     ButtonBackground* background, IgdtTextItem* text, ItemBase* cursor,
                                     uint32_t move_id, const uint32_t status[kStatusCount], ItemBase* user)
    : IgdtButton(x, y, w, h, tag, visibility_id, touch_id, dyn_id, background, text, cursor, move_id),
      m_user(user),
      m_txt(text) {
    InitStatus(status);
}

// No origin tag: ours, the common tail of both constructors.
void VSelectButtonCtrl::InitStatus(const uint32_t status[kStatusCount]) {
    for (int i = 0; i < kStatusCount; ++i) m_status[i].SetDynId(status ? status[i] : 0);
}

// 0x002e06ec VSelectButtonCtrl::SetSelectIndex
void VSelectButtonCtrl::SetSelectIndex(int index) {
    for (int i = 0; i < kStatusCount; ++i) m_status[i].SetDynIndex(index);
}

// 0x002e072c VSelectButtonCtrl::GetSelectIndex
int VSelectButtonCtrl::GetSelectIndex() const {
    return m_status[0].GetDynIndex();
}

// 0x002e0744 VSelectButtonCtrl::SetDivider
void VSelectButtonCtrl::SetDivider(ItemBase* divider) {
    m_user = divider;
}

// 0x002e074c VSelectButtonCtrl::SetTxtPos
void VSelectButtonCtrl::SetTxtPos(int32_t x) {
    if (m_txt) m_txt->SetX(x);
}

} // namespace STDPlusLogicalControlLibrary
