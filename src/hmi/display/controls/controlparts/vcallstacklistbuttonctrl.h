// Stock source: display/controls/controlparts/vcallstacklistbuttonctrl.cpp
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VCALLSTACKLISTBUTTONCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VCALLSTACKLISTBUTTONCTRL_H

#include <stdint.h>

#include <vector>

#include "display/controls/controlparts/igdtbutton.h"

namespace STDPlusLogicalControlLibrary {

class CompositeItem;
class IgdtImageItem;

typedef std::vector<IgdtImageItem*> ImageItemContainer;

class VCallStackListButton : public IgdtButton {
    Q_OBJECT
public:
    VCallStackListButton(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id,
                         uint32_t touch_id, uint32_t dyn_id, ButtonBackground* background,
                         const TextItemContainer& texts, const ImageItemContainer& imgs,
                         const ImageItemContainer& glows, CompositeItem* divider, ItemBase* cursor,
                         int32_t right_margin);
    virtual ~VCallStackListButton();

    virtual void SetSize(int32_t w, int32_t h);
    virtual void SetImg(int idx, uint32_t state_idx);
    virtual void SetTextMaxWidthOffset(int16_t offset);

private:
    ImageItemContainer m_img;
    ImageItemContainer m_glow;
    CompositeItem* m_divider;
    int32_t m_right_margin;
};

} // namespace STDPlusLogicalControlLibrary

#endif
