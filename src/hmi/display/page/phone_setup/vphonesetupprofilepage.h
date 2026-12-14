// Stock source: display/page/phone_setup/vphonesetupprofilepage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VPHONESETUPPROFILEPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VPHONESETUPPROFILEPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
class VDropdownCtrl;
} // namespace STDPlusLogicalControlLibrary

class VPhoneSetupProfilePage : public VBasePage {
    Q_OBJECT
public:
    VPhoneSetupProfilePage();
    virtual ~VPhoneSetupProfilePage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);
    virtual void OnVisibilityChanged(Item* item);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBackButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDropDownBtn1Clicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDropDownBtn2Clicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItemClicked(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void InitDataToDynamicWare();
    void UpdateList();

    STDPlusLogicalControlLibrary::IgdtButton* m_rows[6];
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown;
};

#endif
