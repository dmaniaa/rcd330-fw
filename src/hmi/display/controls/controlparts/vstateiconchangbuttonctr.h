// Stock source: display/controls/controlparts/vstateiconchangbuttonctr.cpp
//
// STDPlusLogicalControlLibrary::VStateIconChangButtonCtr (vtable 0x0091dc90,
// 200 bytes): an IgdtButton with two icon variants, each an IGDT dynamic
// node (+0xc0 / +0xc4), and a third dynamic node (+0xb8) indexed with the
// variant. The media browser's Play / Mix / Repeat buttons use it: variant
// 0 the wide layout, 1 the narrow one (scrollbar shown).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VSTATEICONCHANGBUTTONCTR_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VSTATEICONCHANGBUTTONCTR_H

#include <stdint.h>

#include "display/controls/controlbase/vdynamicbase.h"
#include "display/controls/controlparts/igdtbutton.h"

namespace STDPlusLogicalControlLibrary {

class VStateIconChangButtonCtr : public IgdtButton {
    Q_OBJECT
public:
    // state_dyn: the node indexed with the variant (+0xb8); icon0_dyn /
    // icon1_dyn: the two variants' nodes. Names ours.
    VStateIconChangButtonCtr(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id,
                             uint32_t touch_id, uint32_t dyn_id, ButtonBackground* background, IgdtTextItem* text,
                             ItemBase* cursor, uint32_t move_id, uint32_t state_dyn, uint32_t icon0_dyn,
                             uint32_t icon1_dyn);
    virtual ~VStateIconChangButtonCtr();
    // Stock slot 0x148: shows variant `state` (0 / 1).
    virtual void SetStateIcon(int state);

private:
    VDynamicBase m_state_dynamic;   // +0xb8
    VDynamicBase* m_icons[2];       // +0xc0 / +0xc4
};

} // namespace STDPlusLogicalControlLibrary

#endif
