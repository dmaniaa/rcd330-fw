// Stock source: display/page/phone/vphonevoicedialpage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONEVOICEDIALPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONEVOICEDIALPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VLoadingCtrl;

class VPhoneVoiceDialPage : public VBasePage {
    Q_OBJECT
public:
    VPhoneVoiceDialPage();
    virtual ~VPhoneVoiceDialPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBackButton(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void InitDataToDynamicWare();

    VLoadingCtrl* m_loading;
};

#endif
