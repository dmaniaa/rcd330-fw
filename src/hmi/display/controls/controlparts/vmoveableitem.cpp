// File name is ours; stock name unknown (class name is stock).
#include "display/controls/controlparts/vmoveableitem.h"

namespace STDPlusLogicalControlLibrary {

// 0x002e6098 VMoveableItem::VMoveableItem
VMoveableItem::VMoveableItem(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t move_id)
    : ItemBase(x, y, w, h, 0, 0) {
    SetMoveId(move_id);
}

// 0x003c0f30 VMoveableItem::~VMoveableItem
VMoveableItem::~VMoveableItem() {}

} // namespace STDPlusLogicalControlLibrary
