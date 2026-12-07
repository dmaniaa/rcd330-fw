// Stock source: display/controls/controlparts/vstationlistbtnctrl.cpp
//
// STDPlusLogicalControlLibrary::VStationListBtnCtrl: one row button of the
// tuner station list (VTunerStationListPage builds 3 pages of them for the
// DynamicList pool). An IgdtButton with:
//  - four icon nodes (dynamic branch/state ids): SetFirstIConIndex selects
//    the first two, slot 0x150 the last two;
//  - an icon-state node (+0xe8) and a second background (+0xf4, re-parented
//    and resized with the button);
//  - a separator item (+0xd8) and two IGDT nodes (+0xdc / +0xe0) that
//    SetSize lays out for the two row widths (0x2ad without and 0x2f4 with
//    the scrollbar area).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VSTATIONLISTBTNCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VSTATIONLISTBTNCTRL_H

#include <stdint.h>

#include "display/controls/controlbase/vdynamicbase.h"
#include "display/controls/controlparts/igdtbutton.h"

namespace STDPlusLogicalControlLibrary {

class VStationListBtnCtrl : public IgdtButton {
    Q_OBJECT
public:
    // background: the button's background (also kept at +0xf0);
    // background2: the second one (+0xf4). icon_ids: the four icon nodes.
    // line: the separator resized with the row. node_a / node_b: IGDT nodes
    // moved by SetSize. icon_state_id: the icon-state node (+0xe8).
    VStationListBtnCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id,
                        uint32_t touch_id, uint32_t dyn_id, uint32_t node_a, uint32_t node_b, uint32_t icon_state_id,
                        ButtonBackground* background2, ButtonBackground* background, const uint32_t icon_ids[4],
                        const TextItemContainer& texts, ItemBase* line, ItemBase* cursor, uint32_t move_id);
    virtual ~VStationListBtnCtrl();

    virtual void SetSize(int32_t w, int32_t h);
    // Stock slot 0x148 (name ours): state of the icon-state node.
    virtual void SetIconState(int32_t state);
    // Stock slot 0x14c: icons 0 and 1; -1 (no icon) moves the first text
    // to the left edge.
    virtual void SetFirstIConIndex(int32_t idx);
    // Stock slot 0x150 (name ours): icons 2 and 3.
    virtual void SetSecondIconIndex(int32_t idx);

private:
    VDynamicBase m_icons[4];          // +0xb8 / +0xc0 / +0xc8 / +0xd0
    ItemBase* m_line;                 // +0xd8
    uint32_t m_node_a;                // +0xdc
    uint32_t m_node_b;                // +0xe0
    int32_t m_icon_state;             // +0xe4
    VDynamicBase m_icon_state_node;   // +0xe8
    ButtonBackground* m_background1;  // +0xf0
    ButtonBackground* m_background2;  // +0xf4
};

} // namespace STDPlusLogicalControlLibrary

#endif
