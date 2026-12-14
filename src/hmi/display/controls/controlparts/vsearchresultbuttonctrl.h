// Stock source: display/controls/controlparts/vsearchresultbuttonctrl.cpp
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VSEARCHRESULTBUTTONCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VSEARCHRESULTBUTTONCTRL_H

#include <stdint.h>

#include "display/controls/controlbase/complexcontrol.h"
#include "display/controls/controlparts/vcallstacklistbuttonctrl.h"

namespace STDPlusLogicalControlLibrary {

class IgdtButton;
class IgdtImageItem;
class IgdtTextItem;

class VSearchResultButtonCtrl : public ComplexControl {
    Q_OBJECT
public:
    enum ButtonType {
        kBtnDevice = 0,
        kBtnHelp = 1
    };
    enum IconType {
        kIconAudio = 0,
        kIconPhone = 1
    };

    VSearchResultButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h, VCallStackListButton* btn_device,
                            IgdtButton* btn_help, const ImageItemContainer& imgs, const ImageItemContainer& glows,
                            uint32_t branch_id, uint32_t move_id);
    virtual ~VSearchResultButtonCtrl();

    void SetButtonType(ButtonType type);
    ButtonType GetButtonType() const { return m_btn_type; }
    void SetText(uint32_t str_id);
    void SetText(const char* utf8);
    void SetText(const wchar_t* wstr);
    void SetImgIndex(IconType icon, int state_idx);
    void SetTextMaxWidthOffset();
    void SetCursor(ItemBase* cursor) { m_cursor = cursor; }
    VCallStackListButton* GetDeviceButton() const { return m_btn_device; }
    IgdtButton* GetHelpButton() const { return m_btn_help; }

    virtual void SetSize(int32_t w, int32_t h);
    virtual bool IsSelectable() const;
    virtual void SetSelected(bool selected);
    virtual void BindEventReceiver(QObject* receiver);
    uint32_t GetTouchId() const;

private:
    uint32_t m_branch_id;
    VCallStackListButton* m_btn_device;
    IgdtButton* m_btn_help;
    ImageItemContainer m_img;
    ImageItemContainer m_glow;
    ItemBase* m_cursor;
    IgdtTextItem* m_txt;
    ButtonType m_btn_type;
};

} // namespace STDPlusLogicalControlLibrary

#endif
