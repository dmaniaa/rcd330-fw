// Stock source: display/controls/controlparts/vphonecontactlistctrl.cpp
#include "display/controls/controlparts/vphonecontactlistctrl.h"

#include "display/controls/controlparts/listdatasource.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vphonecontactlistbuttonctrl.h"

namespace STDPlusLogicalControlLibrary {

// 0x002fc458 VPhoneContactListCtrl::VPhoneContactListCtrl
VPhoneContactListCtrl::VPhoneContactListCtrl(StaticList* static_list, ListDataSource* data_source, int32_t offset)
    : DynamicList(static_list, data_source, offset), m_expand_index(-1), m_sub_count(0), m_update_data_busy(false) {}

VPhoneContactListCtrl::~VPhoneContactListCtrl() {}

// 0x002fc4dc VPhoneContactListCtrl::ExpandItem
void VPhoneContactListCtrl::ExpandItem(int32_t main_idx, int32_t sub_count) {
    if (main_idx < 0 || sub_count <= 0) {
        FoldItem();
        return;
    }
    m_expand_index = main_idx;
    m_sub_count = sub_count;
    UpdateList();
}

void VPhoneContactListCtrl::FoldItem() {
    m_expand_index = -1;
    m_sub_count = 0;
    UpdateList();
}

int32_t VPhoneContactListCtrl::GetBindIndex(int32_t flat_idx) const {
    if (m_expand_index < 0 || flat_idx <= m_expand_index) return flat_idx;
    if (flat_idx <= m_expand_index + m_sub_count) {
        const int32_t sub_idx = flat_idx - m_expand_index;
        return (sub_idx << 16) | (m_expand_index & 0xffff);
    }
    return flat_idx - m_sub_count;
}

// 0x002fcecc VPhoneContactListCtrl::UpdateListItem
void VPhoneContactListCtrl::UpdateContactRow(int32_t pool_idx) {
    StaticList* sl = GetStaticList();
    if (!sl) return;
    ItemBase* item = sl->GetItem(pool_idx);
    if (!item) return;
    const int32_t flat_idx = GetStartIndex() + pool_idx - GetOffset();
    if (flat_idx < 0) return;
    if (VPhoneContactListButtonCtrl* btn = dynamic_cast<VPhoneContactListButtonCtrl*>(item)) {
        const bool is_sub = (m_expand_index >= 0 && flat_idx > m_expand_index &&
                             flat_idx <= m_expand_index + m_sub_count);
        btn->SwitchTo(is_sub ? VPhoneContactListButtonCtrl::kModeSub : VPhoneContactListButtonCtrl::kModeMain);
    }
    // Delegate binding via DynamicList::DoUpdateData / data source.
}

// 0x002fcd54 VPhoneContactListCtrl::UpdateList
void VPhoneContactListCtrl::UpdateList() {
    DynamicList::UpdateList();
}

void VPhoneContactListCtrl::DoUpdateData() {
    m_update_data_busy = true;
    DynamicList::DoUpdateData();
    m_update_data_busy = false;
}

// 0x002fc8e8 VPhoneContactListCtrl::OnClicked
void VPhoneContactListCtrl::OnClicked(Item* item, int32_t x, int32_t y, int32_t press_type) {
    DynamicList::OnClicked(item, x, y, press_type);
}

// 0x002fcaf0 VPhoneContactListCtrl::OnLongPress
void VPhoneContactListCtrl::OnLongPress(Item* item, int32_t x, int32_t y) {
    DynamicList::OnLongPress(item, x, y);
}

} // namespace STDPlusLogicalControlLibrary
