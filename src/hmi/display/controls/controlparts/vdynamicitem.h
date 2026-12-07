// File name is ours; stock name unknown (class name is stock).
//
// STDPlusLogicalControlLibrary::VDynamicItem: a branch or state node the
// page switches by index (VDynamicBase), with no drawing of its own (the
// tuner main page 0x0012411c builds two). Built by
// ControlCreator::CreateDynamicItem (0x002d71b0).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VDYNAMICITEM_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VDYNAMICITEM_H

#include <stdint.h>

#include "display/controls/controlbase/itembase.h"
#include "display/controls/controlbase/vdynamicbase.h"

namespace STDPlusLogicalControlLibrary {

// DEVIATION: stock inherits VDynamicBase (+0x40) and pages call its
// SetDynIndex through that base; ours holds it as a member and forwards
// ItemBase::SetDynIndex to it.
class VDynamicItem : public ItemBase {
    Q_OBJECT
public:
    // dyn_type DYN_NONE derives the type from dyn_id (branch / state).
    VDynamicItem(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t dyn_id, uint32_t move_id, int dyn_type);
    virtual ~VDynamicItem();

    virtual void SetDynIndex(int index) { m_dynamic.SetDynIndex(index); }
    VDynamicBase& Dynamic() { return m_dynamic; }

private:
    VDynamicBase m_dynamic;   // +0x40
};

} // namespace STDPlusLogicalControlLibrary

#endif
