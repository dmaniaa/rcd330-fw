// Stock source: display/controls/controlparts/veditfavoritebuttonctrl.cpp
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VEDITFAVORITEBUTTONCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VEDITFAVORITEBUTTONCTRL_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/vcallstacklistbuttonctrl.h"

namespace STDPlusLogicalControlLibrary {

class VEditFavoriteButtonCtrl : public IgdtButton {
    Q_OBJECT
public:
    VEditFavoriteButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id,
                            uint32_t touch_id, uint32_t dyn_id, ButtonBackground* background,
                            const TextItemContainer& texts, const ImageItemContainer& imgs,
                            const ImageItemContainer& glows, ItemBase* cursor);
    virtual ~VEditFavoriteButtonCtrl();

    void SetText(int idx, uint32_t str_id);
    void SetText(int idx, const char* utf8);
    void SetText(int idx, const wchar_t* wstr);
    void SetText(const QString& first_name, const QString& last_name, const QString& number, int sort_type);
    virtual void SetImg(int idx, uint32_t state_idx);

private:
    ImageItemContainer m_img;
    ImageItemContainer m_glow;
};

} // namespace STDPlusLogicalControlLibrary

#endif
