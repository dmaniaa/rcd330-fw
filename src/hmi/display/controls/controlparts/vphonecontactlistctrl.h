// Stock source: display/controls/controlparts/vphonecontactlistctrl.cpp
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VPHONECONTACTLISTCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VPHONECONTACTLISTCTRL_H

#include <stdint.h>

#include "display/controls/controlparts/dynamiclist.h"

namespace STDPlusLogicalControlLibrary {

class VPhoneContactListCtrl : public DynamicList {
    Q_OBJECT
public:
    VPhoneContactListCtrl(StaticList* static_list, ListDataSource* data_source, int32_t offset);
    virtual ~VPhoneContactListCtrl();

    virtual void ExpandItem(int32_t main_idx, int32_t sub_count);
    virtual void FoldItem();
    int32_t GetExpandIndex() const { return m_expand_index; }
    int32_t GetSubCount() const { return m_sub_count; }
    int32_t GetBindIndex(int32_t flat_idx) const;

    virtual void UpdateList();
    virtual void DoUpdateData();
    virtual void OnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    virtual void OnLongPress(Item* item, int32_t x, int32_t y);

private:
    void UpdateContactRow(int32_t pool_idx);

    int32_t m_expand_index;
    int32_t m_sub_count;
    bool m_update_data_busy;
};

} // namespace STDPlusLogicalControlLibrary

#endif
