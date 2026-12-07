// File name is ours; stock name unknown (class name is stock).
#include "display/controls/controlparts/vdynamicitem.h"

namespace STDPlusLogicalControlLibrary {

// 0x002f84e0 VDynamicItem::VDynamicItem
VDynamicItem::VDynamicItem(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t dyn_id, uint32_t move_id,
                           int dyn_type)
    : ItemBase(x, y, w, h, move_id, 0), m_dynamic(dyn_id, dyn_type) {}

// 0x002c8d90 VDynamicItem::~VDynamicItem
VDynamicItem::~VDynamicItem() {}

} // namespace STDPlusLogicalControlLibrary
