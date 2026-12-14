// Stock source: display/page/phone/vphonecontactpage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONECONTACTPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONECONTACTPAGE_H

#include <stdint.h>

#include <vector>

#include "control_logic/subsystem/bt/bt_state.h"
#include "display/controls/controlparts/listdatasource.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class VPhoneContactListCtrl;
} // namespace STDPlusLogicalControlLibrary

class VPhoneContactPage : public VBasePage, public STDPlusLogicalControlLibrary::ListDataSource {
    Q_OBJECT
public:
    VPhoneContactPage();
    virtual ~VPhoneContactPage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    virtual int32_t GetItemCount();
    virtual void BindDataToItem(int32_t index, STDPlusLogicalControlLibrary::Item* item);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnSearchClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnResetSearchClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnCallStackClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnNewNumberClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItemClicked(Item* item, int32_t index, int32_t press_type);

private:
    void UpdateDisplay();

    bool m_fav_mode;
    bool m_search_active;
    std::vector<BtContact> m_contacts;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_search;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_reset_search;
    STDPlusLogicalControlLibrary::VPhoneContactListCtrl* m_list;
};

#endif
