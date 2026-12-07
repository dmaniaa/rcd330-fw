// Stock source: display/controls/controlparts/vdynamicbutton.cpp
//
// STDPlusLogicalControlLibrary::VDynamicButton: a button that is an IGDT
// branch (one child per button state, e.g. a tuner preset: normal and
// pressed) instead of a background plus texts. The state selects the branch
// child; a hidden button selects none (-1). It answers every touch group in
// its touch id list (the first node of each branch child), not a single one.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VDYNAMICBUTTON_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VDYNAMICBUTTON_H

#include <stdint.h>

#include <vector>

#include "display/controls/controlbase/igdtbuttonbase.h"
#include "display/controls/controlbase/vdynamicbase.h"

namespace STDPlusLogicalControlLibrary {

class VDynamicButton : public IgdtButtonBase {
    Q_OBJECT
public:
    // dyn_id: the branch (eidx | 0x01000000); move_id: the branch tag;
    // touch_ids: one per branch child.
    VDynamicButton(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t dyn_id, uint32_t move_id,
                   const std::vector<uint32_t>& touch_ids);
    virtual ~VDynamicButton();

    // Shows / hides the item, then selects the state child (none when hidden).
    virtual void SetVisibility(bool visible);
    // STOCK-QUIRK: selects the branch child only; ButtonBase's state field
    // is not stored (stock does not call the base).
    virtual void SetState(int state);
    // True (and the event handled) when touch_id is in the touch id list.
    virtual bool IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev);
    bool isTouchValid(uint32_t touch_id);

    VDynamicBase& Dynamic() { return m_dynamic; }

protected slots:
    // Stock declares these without parameter names (moc strings).
    void OnDynamicBtnPress(Item*, int32_t, int32_t);
    void OnDynamicBtnRelease(Item*, int32_t, int32_t, int32_t);
    void OnDynamicBtnLeave(Item*, int32_t, int32_t);

private:
    // Selects GetState() when visible, else -1.
    void ApplyState();

    VDynamicBase m_dynamic;               // +0x98
    // DEVIATION: stock's m_pImpl_ (+0xa0) holds a QVector<uint32_t>.
    std::vector<uint32_t> m_touch_ids;
};

} // namespace STDPlusLogicalControlLibrary

#endif
