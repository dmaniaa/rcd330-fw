// Stock source: display/controls/controlparts/vpaireddevicebuttonctrl.cpp
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VPAIREDDEVICEBUTTONCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VPAIREDDEVICEBUTTONCTRL_H

#include <stdint.h>

#include "display/controls/controlbase/complexcontrol.h"

namespace STDPlusLogicalControlLibrary {

class IgdtButton;
class IgdtImageItem;

class VPairedDeviceButtonCtrl : public ComplexControl {
    Q_OBJECT
public:
    enum IconType {
        kIconAudio = 0,
        kIconPhone = 1
    };

    VPairedDeviceButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h, IgdtButton* btn_profile, IgdtButton* btn_del,
                            IgdtImageItem* phone, IgdtImageItem* phone_glow, IgdtImageItem* audio,
                            IgdtImageItem* audio_glow, uint32_t visibility_id, uint32_t move_id);
    virtual ~VPairedDeviceButtonCtrl();

    void SetText(uint32_t str_id);
    void SetText(const char* utf8);
    void SetText(const wchar_t* wstr);
    void SetImgIndex(IconType icon, int state_idx);
    uint32_t GetTouchId() const;

    IgdtButton* GetProButton() const { return m_btn_profile; }
    IgdtButton* GetDelButton() const { return m_btn_del; }
    void SetCursor(ItemBase* cursor) { m_cursor = cursor; }

    virtual bool IsSelectable() const;
    virtual void SetSelected(bool selected);

private:
    IgdtButton* m_btn_profile;
    IgdtButton* m_btn_del;
    IgdtImageItem* m_img_phone;
    IgdtImageItem* m_img_phone_glow;
    IgdtImageItem* m_img_audio;
    IgdtImageItem* m_img_audio_glow;
    ItemBase* m_cursor;
};

} // namespace STDPlusLogicalControlLibrary

#endif
