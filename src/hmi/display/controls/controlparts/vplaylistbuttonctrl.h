// Stock source: display/controls/controlparts/vplaylistbuttonctrl.cpp
//
// STDPlusLogicalControlLibrary::VPlayListButtonCtrl (vtable 0x0091dfd8,
// 0x100 bytes): the media browser's first list row. It is a
// VMediaBrwListBtnCtrl that, while it carries the play-mode buttons
// (+0xfa), hands the rotary cursor and the press highlight to its play
// button (+0xfc, one of the page's Play buttons).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VPLAYLISTBUTTONCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VPLAYLISTBUTTONCTRL_H

#include <stdint.h>

#include "display/controls/controlparts/vmediabrwlistbtnctrl.h"

namespace STDPlusLogicalControlLibrary {

class VPlayListButtonCtrl : public VMediaBrwListBtnCtrl {
    Q_OBJECT
public:
    // The VMediaBrwListBtnCtrl arguments plus the initial play button.
    VPlayListButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id,
                        uint32_t touch_id, uint32_t dyn_id, IgdtTextItem* text, ItemBase* cursor, uint32_t bg_dyn_id,
                        ButtonBackground* bg, ButtonBackground* narrow_bg, ItemBase* first_icon_normal,
                        ItemBase* second_icon_normal, ItemBase* first_icon_pressed, ItemBase* second_icon_pressed,
                        ItemBase* first_icon_disabled, ItemBase* second_icon_disabled, ItemBase* line,
                        IgdtButton* play_button);
    virtual ~VPlayListButtonCtrl();

    virtual bool IsSelectable() const;
    virtual void SetSelected(bool selected);
    virtual bool IsSelected() const;
    // Stock slots 0x168 / 0x16c / 0x170 (names ours).
    virtual void SetPlayButton(IgdtButton* button);
    virtual IgdtButton* GetPlayButton() const { return m_play_button; }
    virtual void SetHasPlayButton(bool has) { m_has_play = has; }

public slots:
    // Stock slot 0x174: a press shows the play button pressed.
    void OnPressed();

private:
    bool m_has_play;              // +0xfa
    IgdtButton* m_play_button;    // +0xfc
};

} // namespace STDPlusLogicalControlLibrary

#endif
