// Stock source: display/controls/controlparts/vdynamicbutton.cpp
#include "display/controls/controlparts/vdynamicbutton.h"

#include <algorithm>

namespace STDPlusLogicalControlLibrary {

// STOCK-QUIRK: the three self-connections are queued (type 2), and stock
// registers no "Item*" metatype, so Qt 4.7 refuses them at connect time
// ("Cannot queue arguments of type 'Item*'") and the On* slots never run.
// The button still follows presses through ButtonBase's virtual SetState.
// Ours makes the same calls with stock's literals.
// 0x002f6538 VDynamicButton::VDynamicButton
VDynamicButton::VDynamicButton(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t dyn_id, uint32_t move_id,
                               const std::vector<uint32_t>& touch_ids)
    : IgdtButtonBase(x, y, w, h, 0, 0, 0), m_dynamic(dyn_id, VDynamicBase::DYN_BRANCH), m_touch_ids(touch_ids) {
    SetMoveId(move_id);
    Visibility().SetMoveablePtr(0);
    connect(this, "2SigPress(Item *, int32_t, int32_t)", this, "1OnDynamicBtnPress(Item *, int32_t, int32_t)",
            Qt::QueuedConnection);
    connect(this, "2SigRelease(Item *, int32_t, int32_t, int32_t)", this,
            "1OnDynamicBtnRelease(Item *, int32_t, int32_t, int32_t)", Qt::QueuedConnection);
    connect(this, "2SigLeave(Item *, int32_t, int32_t)", this, "1OnDynamicBtnLeave(Item *, int32_t, int32_t)",
            Qt::QueuedConnection);
}

// 0x002f6108 VDynamicButton::~VDynamicButton
VDynamicButton::~VDynamicButton() {}

// No origin tag: ours, the tail stock repeats in 0x002f6220..0x002f63a0.
void VDynamicButton::ApplyState() {
    m_dynamic.SetDynIndex(IsVisible() ? GetState() : -1);
}

// 0x002f6220 VDynamicButton::SetState
void VDynamicButton::SetState(int state) {
    m_dynamic.SetDynIndex(IsVisible() ? state : -1);
}

// 0x002f6264 VDynamicButton::SetVisibility
void VDynamicButton::SetVisibility(bool visible) {
    ItemBase::SetVisibility(visible);
    m_dynamic.SetDynIndex(visible ? GetState() : -1);
}

// 0x002f62f0 VDynamicButton::OnDynamicBtnPress
void VDynamicButton::OnDynamicBtnPress(Item*, int32_t, int32_t) {
    ButtonBase::SetState(STATE_PRESSED);
    ApplyState();
}

// 0x002f6348 VDynamicButton::OnDynamicBtnRelease
void VDynamicButton::OnDynamicBtnRelease(Item*, int32_t, int32_t, int32_t) {
    ButtonBase::SetState(STATE_NORMAL);
    ApplyState();
}

// 0x002f63a0 VDynamicButton::OnDynamicBtnLeave
void VDynamicButton::OnDynamicBtnLeave(Item*, int32_t, int32_t) {
    if (IsDisabled()) return;
    ButtonBase::SetState(STATE_NORMAL);
    ApplyState();
}

// 0x002f6424 VDynamicButton::IgdtTouchScreenHandler
bool VDynamicButton::IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev) {
    if (!isTouchValid(touch_id)) return false;
    TouchEventHandler(ev);
    return true;
}

// 0x002f67a4 VDynamicButton::isTouchValid
bool VDynamicButton::isTouchValid(uint32_t touch_id) {
    return std::find(m_touch_ids.begin(), m_touch_ids.end(), touch_id) != m_touch_ids.end();
}

} // namespace STDPlusLogicalControlLibrary
