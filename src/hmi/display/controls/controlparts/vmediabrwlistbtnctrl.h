// Stock source: display/controls/controlparts/vmediabrwlistbtnctrl.cpp
//
// One row of the media browser list: an IgdtButton with two backgrounds
// (normal / narrow), a first and a second icon in three states each
// (normal, pressed, disabled image items, moved and indexed together) and
// a separator line. The row type (+0xbc) and folder sub type (+0xc0) pick
// which icons show, where the text starts and which background is used
// (updatelistbtndisplay; the decisions are MediaBrwListBtnLayoutFor in
// list_math.h).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VMEDIABRWLISTBTNCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VMEDIABRWLISTBTNCTRL_H

#include <stdint.h>

#include "display/controls/controlbase/vdynamicbase.h"
#include "display/controls/controlparts/igdtbutton.h"

namespace STDPlusLogicalControlLibrary {

class VMediaBrwListBtnCtrl : public IgdtButton {
    Q_OBJECT
public:
    // bg_dyn_id: the row's dynamic node indexed by ChangBg. bg / narrow_bg:
    // the backgrounds ChangBg 0 / 1 selects (bg is also the button's own).
    // The six icons are re-parented to the row; the pressed ones get orig x
    // 0x26. line: the separator, resized with the row.
    VMediaBrwListBtnCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id,
                         uint32_t touch_id, uint32_t dyn_id, IgdtTextItem* text, ItemBase* cursor, uint32_t bg_dyn_id,
                         ButtonBackground* bg, ButtonBackground* narrow_bg, ItemBase* first_icon_normal,
                         ItemBase* second_icon_normal, ItemBase* first_icon_pressed, ItemBase* second_icon_pressed,
                         ItemBase* first_icon_disabled, ItemBase* second_icon_disabled, ItemBase* line);
    virtual ~VMediaBrwListBtnCtrl();

    // Resizes the row (not the IgdtButton background), the line (width
    // only, shown), both backgrounds and the touch area.
    virtual void SetSize(int32_t w, int32_t h);
    // State 4 is shown as 0 (normal).
    virtual void SetState(int state);
    // Stock slot 0x148: 0 the normal, 1 the narrow background (other kinds
    // only set the dynamic index).
    virtual void ChangBg(int kind);
    // Stock slots 0x14c..0x158 (names ours).
    virtual void SetRowType(int type);
    virtual void SetSubType(int sub_type);
    virtual void SetSecondIconIndex(int index);
    virtual void SetFirstIconIndex(int index);
    // Stock slot 0x15c: the text width offset of the last layout.
    virtual int16_t GetWidthOffset() const;
    // Stock slot 0x160: text 0's width delta, applied while hidden.
    virtual void SetTextWidthOffset(int16_t offset);
    // Stock slot 0x164: lays the row out for its type / sub type.
    virtual void UpdateListBtnDisplay();

private:
    int m_bg_kind;              // +0xb8
    int m_type;                 // +0xbc
    int m_sub_type;             // +0xc0
    int m_second_index;         // +0xc4
    int m_first_index;          // +0xc8
    VDynamicBase m_bg_dynamic;  // +0xcc
    ButtonBackground* m_bg;            // +0xd4
    ButtonBackground* m_narrow_bg;     // +0xd8
    // +0xdc..+0xf0 (stock interleaves first / second per state); ours in
    // kMediaFirstIconNormal order.
    ItemBase* m_icons[6];
    ItemBase* m_line;           // +0xf4
    int16_t m_width_offset;     // +0xf8
};

} // namespace STDPlusLogicalControlLibrary

#endif
