// Stock source: display/page/phone/vphonecontactupdatepage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONECONTACTUPDATEPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONECONTACTUPDATEPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
} // namespace STDPlusLogicalControlLibrary

class VPhoneContactUpdatePage : public VBasePage {
    Q_OBJECT
public:
    VPhoneContactUpdatePage();
    virtual ~VPhoneContactUpdatePage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnProCeedButton(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void ShowUpdateScreen();

    VLoadingCtrl* m_loading;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_import;
};

#endif
