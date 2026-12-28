// Stock source: display/controls/controlparts/vdropdownctrl.cpp
//
// STDPlusLogicalControlLibrary::VDropdownCtrl: a drop-down menu, e.g. the
// tuner setup page's preset-list / station-list choice. It holds a
// StaticList of VSelectButtonCtrl rows (68 px each), a background that
// grows with the row count, and the page's button that opens it, which is
// moved to the active row. A press on the drop-down's own touch area (the
// screen outside the rows) closes it.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VDROPDOWNCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VDROPDOWNCTRL_H

#include <stdint.h>

#include "display/controls/controlbase/complexcontrol.h"

namespace STDPlusLogicalControlLibrary {

class StaticList;

class VDropdownCtrl : public ComplexControl {
    Q_OBJECT
public:
    // count: rows in list. visibility_id: the drop-down's group. touch_id:
    // its outside-touch area. background and list become children; button
    // is the page's (not adopted). Every row starts with select index 0.
    VDropdownCtrl(int32_t count, StaticList* list, uint32_t visibility_id, uint32_t touch_id,
                  ItemBase* background, ItemBase* button);
    virtual ~VDropdownCtrl();

    // 0x002dfe68: forwards visibility to ItemBase::SetVisibility (slot +0x94).
    virtual void SetDropDownVisibility(bool visible);

    // 0: narrow layout, otherwise wide (row, list and button widths).
    virtual void SetDropDownType(int32_t type);
    // y of the index-th row, counting only visible rows before it.
    virtual int32_t GetActivedItem_PosY(int32_t index) const;
    // Shows or hides the drop-down. With anim, showing scrolls the list so
    // that row index lines up with the button and moves the button there;
    // hiding clears the list's cursor and click.
    virtual void ShowDropDown(bool show, int32_t index, bool anim);
    // Hides (show false) or restores row index; the background follows.
    virtual void ShowItem(int32_t index, bool show);
    // Marks row index active (select index 1, the others 0) and makes it
    // the list's cursor start; re-shows when visible.
    virtual void SetActive(int32_t index);

    virtual bool IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev);

    StaticList* GetList() const { return m_list; }

signals:
    // Parameter names as in stock's moc stringdata.
    void SigShowDropDown(bool visible, int32_t index = 0, bool bMoveable = true);

protected slots:
    virtual void OnShowDropDown(bool visible, int32_t index = 0, bool bMoveable = true);

protected:
    // Stock vtable slot 0x108.
    virtual void UpdateBg();

private:
    StaticList* m_list;       // +0x5c (m_static_list)
    int32_t m_count;          // +0x60: rows shown
    uint32_t m_touch_id;      // +0x64
    ItemBase* m_background;   // +0x68
    int32_t m_type;           // +0x6c
    int32_t m_rows;           // +0x70: rows built
    ItemBase* m_button;       // +0x74
    int32_t m_index;          // +0x78: index of the last ShowDropDown
    int32_t m_bg_rows;        // +0x7c: 6, rows the base background height holds
    int32_t m_row_h;          // +0x80: 0x44
    int32_t m_bg_w0;          // +0x84: 0x184, background width for type 0
    int32_t m_bg_w1;          // +0x88: 0x1a8, otherwise
    int32_t m_bg_h;           // +0x8c: 0x1ca, background height for 6 rows
};

} // namespace STDPlusLogicalControlLibrary

#endif
