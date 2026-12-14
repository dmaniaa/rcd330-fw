// Stock source: display/page/phone/vphonecallstackupdatepage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONECALLSTACKUPDATEPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONECALLSTACKUPDATEPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class VDropdownCtrl;
} // namespace STDPlusLogicalControlLibrary

class VPhoneCallStackUpdatePage : public VBasePage {
    Q_OBJECT
public:
    VPhoneCallStackUpdatePage();
    virtual ~VPhoneCallStackUpdatePage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnHeaderButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBackButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDropDownBtn1(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDropDownBtn2(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDropDownBtn3(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDropDownBtn4(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void ShowUpdateScreen();
    void SelectFilter(int idx);

    STDPlusLogicalControlLibrary::IgdtButton* m_btn_header;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown;
    VLoadingCtrl* m_loading;
};

#endif
