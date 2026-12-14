// Stock source: display/page/phone_setup/vphonesetuppage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VPHONESETUPPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VPHONESETUPPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VPhoneSetupPage : public VBasePage {
    Q_OBJECT
public:
    VPhoneSetupPage();
    virtual ~VPhoneSetupPage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnHandsfreeClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnPhoneSelectionClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnBluetoothSetupClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnUserProfileSettingsClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnPhoneReminderEnableClicked(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void UpdateList();

    bool m_in_call;
    bool m_reminder_enabled;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_handsfree;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_select_phone;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_bluetooth;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_profile;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_reminder;
};

#endif
