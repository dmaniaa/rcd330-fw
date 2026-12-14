// Stock source: display/controls/controlparts/vselectbuttonctrl.cpp
//
// STDPlusLogicalControlLibrary::VSelectButtonCtrl: an IgdtButton with up to
// four extra IGDT states (the "status" parts of its scene node, e.g. the
// tuner band button's FM / AM / DAB marks) that all switch together with
// SetSelectIndex. Built by ControlCreator::CreateSelectButton (0x002dcc04).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VSELECTBUTTONCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VSELECTBUTTONCTRL_H

#include <stdint.h>

#include "display/controls/controlbase/vdynamicbase.h"
#include "display/controls/controlparts/igdtbutton.h"

namespace STDPlusLogicalControlLibrary {

class VSelectButtonCtrl : public IgdtButton {
    Q_OBJECT
public:
    enum { kStatusCount = 4 };

    // status: the four state ids in member order (0 for none); user: an
    // extra item (stock +0xb8) that VDropdownCtrl::SetDropDownType resizes;
    // CreateSelectButton passes NULL.
    VSelectButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id,
                      uint32_t touch_id, uint32_t dyn_id, ButtonBackground* background,
                      const TextItemContainer& texts, ItemBase* cursor, uint32_t move_id,
                      const uint32_t status[kStatusCount], ItemBase* user);
    VSelectButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id,
                      uint32_t touch_id, uint32_t dyn_id, ButtonBackground* background, IgdtTextItem* text,
                      ItemBase* cursor, uint32_t move_id, const uint32_t status[kStatusCount], ItemBase* user);

    // Sets every status state to index. Name ours.
    void SetSelectIndex(int index);
    // The first status state's index. Name ours.
    int GetSelectIndex() const;
    // The +0xb8 item. Name ours (stock reads it inline).
    ItemBase* GetUserItem() const { return m_user; }
    // Sets the divider / extra item (+0xb8) and repositions the primary text.
    void SetDivider(ItemBase* divider);
    void SetTxtPos(int32_t x);

private:
    void InitStatus(const uint32_t status[kStatusCount]);

    ItemBase* m_user;                       // +0xb8 (setter 0x002e0744, no tuner caller)
    IgdtTextItem* m_txt;                    // +0xbc: the first text (SetTxtPos 0x002e074c)
    VDynamicBase m_status[kStatusCount];    // +0xc0, stride 8
};

} // namespace STDPlusLogicalControlLibrary

#endif
