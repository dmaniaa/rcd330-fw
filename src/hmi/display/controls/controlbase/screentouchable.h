// File name is ours; stock name unknown.
//
// STDPlusLogicalControlLibrary::ScreenTouchable (stock typeinfo string
// at 0x0044bce8): the raw touch interface. ComplexControl and VElasticCtrl
// implement it; ComplexControl::TouchScreenHandler (0x002c7b3c) hands each
// raw touch to every child that does. Separate from the IGDT touch path
// (IgdtTouchable / ItemBase::IgdtTouchScreenHandler).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_SCREENTOUCHABLE_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_SCREENTOUCHABLE_H

#include <stdint.h>

namespace STDPlusLogicalControlLibrary {

class ScreenTouchable {
public:
    virtual ~ScreenTouchable() {}
    // Slot +0x00. type: 3 press, 4 move, 5 release (VDisplayTask raw types).
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type) = 0;
};

} // namespace STDPlusLogicalControlLibrary

#endif
