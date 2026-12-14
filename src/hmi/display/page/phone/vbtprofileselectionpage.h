// Stock source: display/page/phone/vbtprofileselectionpage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_VBTPROFILESELECTIONPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_VBTPROFILESELECTIONPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class StaticList;
class VCallStackListButton;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VBtProfileSelectionPage : public VBasePage {
    Q_OBJECT
public:
    VBtProfileSelectionPage();
    virtual ~VBtProfileSelectionPage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBackButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnAllButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnHfpButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnA2dpButton(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void UpdateTitle();
    void UpdateListData();

    STDPlusLogicalControlLibrary::VCallStackListButton* m_btn_all;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_hfp;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_a2dp;
    STDPlusLogicalControlLibrary::StaticList* m_list;
};

#endif
