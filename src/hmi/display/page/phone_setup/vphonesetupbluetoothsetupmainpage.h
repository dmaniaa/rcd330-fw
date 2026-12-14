// Stock source: display/page/phone_setup/vphonesetupbluetoothsetupmainpage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VPHONESETUPBLUETOOTHSETUPMAINPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VPHONESETUPBLUETOOTHSETUPMAINPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VPhoneSetupBluetoothSetupMainPage : public VBasePage {
    Q_OBJECT
public:
    VPhoneSetupBluetoothSetupMainPage();
    virtual ~VPhoneSetupBluetoothSetupMainPage();

    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);
    virtual void OnVisibilityChanged(Item* item);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnBluetoothEnabledClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnVisibilityClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnNameOfDeviceClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnPairedDevicesClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnSearchDevicesClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnAudioProfilesEnabledClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnDropdownVisibleClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnDropdownInvisibleClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnKeypadClicked(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void UpdateList();

    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_bt_enable;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_visibility;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_name;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_paired;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_search;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_audio;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_dd_anchor;
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown;
};

#endif
