// Stock source: display/page/phone/vphonesetupselection.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONESETUPSELECTION_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONESETUPSELECTION_H

#include <stdint.h>

#include <vector>

#include "control_logic/subsystem/bt/bt_state.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class StaticList;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VPhoneSetupSelection : public VBasePage {
    Q_OBJECT
public:
    VPhoneSetupSelection();
    virtual ~VPhoneSetupSelection();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBackButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem1(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem2(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem3(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem4(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem5(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem6(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void Initialize();
    void UpdateList();
    void SelectDevice(int idx);

    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_rows[6];
    std::vector<BtDevice> m_hfp_devices;
};

#endif
