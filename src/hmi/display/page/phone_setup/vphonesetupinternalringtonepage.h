// Stock source: display/page/phone_setup/vphonesetupinternalringtonepage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VPHONESETUPINTERNALRINGTONEPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VPHONESETUPINTERNALRINGTONEPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class StaticList;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VPhoneSetupInternalRingTonePage : public VBasePage {
    Q_OBJECT
public:
    VPhoneSetupInternalRingTonePage();
    virtual ~VPhoneSetupInternalRingTonePage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBackBtnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBimBtnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnOrchtnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnRingBtnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnSweetBtnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnTutBtnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void UpdateList();
    void SelectRingtone(uint8_t id);

    uint8_t m_ringtone_id;
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_rows[5];
};

#endif
