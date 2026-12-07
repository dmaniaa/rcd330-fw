// File name is ours; stock name unknown.
//
// STDPlusLogicalControlLibrary::VlpushupCtrl: a push-up menu (the main
// page's FM/AM band push-up): a hidden-by-default ComplexControl with its
// own visibility group that owns a StaticList of entries and a background
// item. Showing or hiding an entry grows or shrinks the background upwards
// and scrolls the list by the same amount; a touch on its own touch group
// (the area outside the menu) closes it.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VLPUSHUPCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VLPUSHUPCTRL_H

#include <stdint.h>

#include "display/controls/controlbase/complexcontrol.h"

namespace STDPlusLogicalControlLibrary {

class StaticList;

class VlpushupCtrl : public ComplexControl {
    Q_OBJECT
public:
    // 0x002f9f30: background may be NULL. The list is parented to this
    // control (not a child); the background is only stored. Starts hidden.
    VlpushupCtrl(uint32_t visibility_id, uint32_t touch_id, ItemBase* background, StaticList* list);

    // A touch on this control's own touch group closes it; other touches go
    // to the children.
    virtual bool IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev);
    // Raw touch: the children first; a push-up without a touch group then
    // closes on a release outside its background.
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    // Stock slots 0xf0 / 0xf4 / 0xf8 (names ours).
    virtual void SetPushUpVisible(bool visible);
    virtual bool IsPushUpVisible() const;
    // Shows or hides list entry idx and resizes the background to match.
    virtual void SetItemShown(int32_t idx, bool show);

private:
    StaticList* m_list;        // +0x5c
    int32_t m_bg_orig_y;       // +0x60: the background's relative y at construction
    uint32_t m_touch_id;       // +0x64
    ItemBase* m_background;    // +0x68
};

} // namespace STDPlusLogicalControlLibrary

#endif
