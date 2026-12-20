// File name is ours; stock name unknown.
#include "display/controls/controlparts/vlpushupctrl.h"

#include "display/controls/controlparts/staticlist.h"
#include "display/controls/list_math.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/vmedia_main_overview.h"

namespace STDPlusLogicalControlLibrary {

// 0x002f9f30 VlpushupCtrl::VlpushupCtrl
VlpushupCtrl::VlpushupCtrl(uint32_t visibility_id, uint32_t touch_id, ItemBase* background, StaticList* list)
    : ComplexControl(0, 0, 0, 0, ItemContainer(), 0, 0),
      m_list(list),
      m_bg_orig_y(0),
      m_touch_id(touch_id),
      m_background(background) {
    if (m_background) m_bg_orig_y = m_background->Moveable().GetRelaY();
    if (m_list) m_list->SetParent(this);
    Visibility().SetVisibilityId(visibility_id);
    SetPushUpVisible(false);
}

// 0x002f9ee8 VlpushupCtrl::SetPushUpVisible
void VlpushupCtrl::SetPushUpVisible(bool visible) {
    if (ClearMediaPushUpOnVisibility(visible, VPageManager::Instance()->FindPage(0x52) != 0))
        VMediaMainOverview::SetPushUpShown(false);
    SetVisibility(visible);
}

// No origin tag: stock slot 0xf4 (0x002fa1a8) is not exported.
bool VlpushupCtrl::IsPushUpVisible() const {
    return IsVisible();
}

// 0x002fa1c0 VlpushupCtrl::SetItemShown
void VlpushupCtrl::SetItemShown(int32_t idx, bool show) {
    if (!m_list) return;
    // DEVIATION: stock dereferences GetItem(idx) unchecked; ours returns on
    // an out-of-range idx.
    ItemBase* item = m_list->GetItem(idx);
    if (!item || item->IsVisible() == show) return;
    const int32_t before = m_list->GetListEntireHeight();
    if (show) {
        m_list->RestoreItem(idx, false);
    } else {
        m_list->RemoveItem(idx, false);
    }
    m_list->UpdateList();
    const int32_t grow = m_list->GetListEntireHeight() - before;
    if (!m_background) return;
    m_background->SetSize(m_background->GetWidth(), grow + m_background->GetHeight());
    m_background->Moveable().SetY(m_background->Moveable().GetRelaY() - grow);
    m_list->ScrollTo(m_bg_orig_y - m_background->Moveable().GetRelaY());
}

// 0x002fa304 VlpushupCtrl::IgdtTouchScreenHandler
bool VlpushupCtrl::IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev) {
    if (m_touch_id == 0 || m_touch_id != touch_id) return ComplexControl::IgdtTouchScreenHandler(touch_id, ev);
    SetPushUpVisible(false);
    return true;
}

// 0x002fa34c VlpushupCtrl::TouchScreenHandler
void VlpushupCtrl::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    ComplexControl::TouchScreenHandler(x, y, type);
    // Only a push-up without its own touch group (ctor 0x002fa064, not
    // reached yet) closes on a release outside its background.
    if (m_touch_id != 0 || type != 5 || !m_background || !IsPushUpVisible()) return;
    const int32_t bx = m_background->GetAbsX();
    const int32_t by = m_background->GetAbsY();
    const int32_t bw = m_background->GetWidth();
    if (bx <= x && x <= bx + bw - 1 && by <= y) return;
    if (x < 0 || y < 0x18c) SetPushUpVisible(false);
}

} // namespace STDPlusLogicalControlLibrary
