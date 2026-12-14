// Stock source: display/page/phone/vphonecallstackpage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONECALLSTACKPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONECALLSTACKPAGE_H

#include <stdint.h>

#include <vector>

#include "control_logic/subsystem/bt/bt_state.h"
#include "display/controls/controlparts/listdatasource.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class DynamicList;
class IgdtButton;
class VDropdownCtrl;
} // namespace STDPlusLogicalControlLibrary

class VPhoneCallStackPage : public VBasePage, public STDPlusLogicalControlLibrary::ListDataSource {
    Q_OBJECT
public:
    VPhoneCallStackPage();
    virtual ~VPhoneCallStackPage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);
    virtual void OnVisibilityChanged(Item* item);

    virtual int32_t GetItemCount();
    virtual void BindDataToItem(int32_t index, STDPlusLogicalControlLibrary::Item* item);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnClickItem(Item* item, int32_t index, int32_t press_type);
    void OnItemLongPress(Item* item, int32_t index);
    void OnHeaderButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBackButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDropDownBtn1(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDropDownBtn2(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDropDownBtn3(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDropDownBtn4(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void RefreshList();
    void DropDownItemClicked(int idx);

    bool m_fav_mode;
    std::vector<BtContact> m_entries;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_header;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown;
    STDPlusLogicalControlLibrary::DynamicList* m_list;
};

#endif
