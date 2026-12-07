// File name is ours; stock name unknown (class name is stock).
//
// STDPlusLogicalControlLibrary::VMoveableItem: a bare item over one IGDT
// group (move id) with no drawing of its own; moving it moves the group.
// ControlCreator::CreateElastic builds one per elastic page. Stock likely
// defines it in velasticctrl.cpp (its ctor 0x002e6098 ends that file's
// span); a separate file here is harmless.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VMOVEABLEITEM_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VMOVEABLEITEM_H

#include <stdint.h>

#include "display/controls/controlbase/itembase.h"

namespace STDPlusLogicalControlLibrary {

class VMoveableItem : public ItemBase {
    Q_OBJECT
public:
    VMoveableItem(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t move_id);
    virtual ~VMoveableItem();
};

} // namespace STDPlusLogicalControlLibrary

#endif
