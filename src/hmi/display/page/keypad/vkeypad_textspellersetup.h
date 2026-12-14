// Stock source: display/page/keypad/vkeypad_textspellersetup.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_KEYPAD_VKEYPAD_TEXTSPELLERSETUP_H
#define RCD330_HMI_DISPLAY_PAGE_KEYPAD_VKEYPAD_TEXTSPELLERSETUP_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class VIgdtEditFieldCtrl;
class VKeyPadCtrl;
} // namespace STDPlusLogicalControlLibrary

class VKeypad_TextSpellerSetupPage : public VBasePage {
    Q_OBJECT
public:
    VKeypad_TextSpellerSetupPage();
    virtual ~VKeypad_TextSpellerSetupPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnOkClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnSpaceClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnCharNum(int count);

private:
    void UpdateBtnStatus(int count);

    int m_mode;
    int m_title_type;
    STDPlusLogicalControlLibrary::VIgdtEditFieldCtrl* m_edit;
    STDPlusLogicalControlLibrary::VKeyPadCtrl* m_keypad;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_ok;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_space;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_bs;
};

#endif
