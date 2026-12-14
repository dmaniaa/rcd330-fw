// Stock source: display/controls/controlparts/vwidthvariablebuttonctrl.cpp
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VWIDTHVARIABLEBUTTONCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VWIDTHVARIABLEBUTTONCTRL_H

#include <stdint.h>

#include "display/controls/controlparts/igdtbutton.h"

namespace STDPlusLogicalControlLibrary {

class IgdtImageItem;

class VWidthVariableButton : public IgdtButton {
    Q_OBJECT
public:
    VWidthVariableButton(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id,
                         uint32_t touch_id, uint32_t dyn_id, ButtonBackground* background, IgdtTextItem* text,
                         ItemBase* cursor, uint32_t img_state_id, uint32_t glow_state_id, IgdtImageItem* img,
                         uint32_t move_id);
    virtual ~VWidthVariableButton();

    void SetImgIndex(uint32_t idx);
    int32_t GetImgIndex() const;
    void SetMaxWidth(int32_t max_w);
    void SetText(int idx, uint32_t str_id);
    void SetText(int idx, const char* utf8);
    void SetText(int idx, const wchar_t* wstr);

private:
    void UpdatePosition();

    uint32_t m_img_state_id;
    int32_t m_img_index;
    IgdtImageItem* m_img;
    uint32_t m_glow_state_id;
    int32_t m_max_width;
};

} // namespace STDPlusLogicalControlLibrary

#endif
