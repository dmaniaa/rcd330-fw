// Stock source: display/controls/controlparts/vfpabtnctrl.h
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VFPABTNCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VFPABTNCTRL_H

#include <stdint.h>

#include "display/controls/controlbase/igdtbuttonbase.h"

namespace STDPlusLogicalControlLibrary {

class IgdtTextItem;

class VFPABtnCtrl : public IgdtButtonBase {
    Q_OBJECT
public:
    VFPABtnCtrl(int32_t x, int32_t y, int32_t w, int32_t h,
                uint32_t vis_tag, uint32_t touch_id, uint32_t branch_tag, uint32_t state_tag,
                IgdtTextItem* text_item, uint32_t move_id);
    virtual ~VFPABtnCtrl();

    void SetActiveStatus(bool active);
    void SetBtnText(uint32_t str_id);

    using ButtonBase::OnClicked;

private slots:
    void OnPressed();
    void OnReleased();
    void OnClicked();
    void OnLeaved();

private:
    void SetBtnStatus();

    uint32_t m_branch_tag;     // +0x98
    uint32_t m_state_tag;      // +0x9c
    IgdtTextItem* m_text_item; // +0xa0
    bool m_active;             // +0xa4
};

} // namespace STDPlusLogicalControlLibrary

#endif // RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VFPABTNCTRL_H
