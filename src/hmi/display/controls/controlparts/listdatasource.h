// File name is ours; stock name unknown.
//
// STDPlusLogicalControlLibrary::ListDataSource (typeinfo name in .rodata):
// what a DynamicList asks its owner page for. The station list page
// (VTunerStationListPage, interface at +0x68, vtable 0x008ef38c) implements
// it: slot 0 is VTunerStationListPage::BindDataToItem (0x0016d958, through
// a thunk), slot 4 the item count (stock 0x0016ebb8).
//
// Stock declares no virtual destructor (slot 0 is BindDataToItem); ours
// keeps the destructor protected and non-virtual so the interface cannot be
// deleted through.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_LISTDATASOURCE_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_LISTDATASOURCE_H

#include <stdint.h>

#include "display/controls/controlbase/itembase.h"

namespace STDPlusLogicalControlLibrary {

class ListDataSource {
public:
    // Fills pool item `item` with data row `index` (DynamicList passes the
    // data index: pool row + start index - offset).
    virtual void BindDataToItem(int32_t index, Item* item) = 0;
    // Name ours: the number of data rows.
    virtual int32_t GetItemCount() = 0;

protected:
    ~ListDataSource() {}
};

} // namespace STDPlusLogicalControlLibrary

#endif
