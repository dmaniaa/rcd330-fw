// Stock source: display/page/system_setup/vsystemsafecodeinputpage.h
#ifndef RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMSAFECODEINPUTPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMSAFECODEINPUTPAGE_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class VDynamicItem;
class VIgdtEditFieldCtrl;
class VKeyPadCtrl;
}

class VSystemSafecodeInputPage : public VBasePage {
    Q_OBJECT
public:
    VSystemSafecodeInputPage();
    virtual ~VSystemSafecodeInputPage();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBackBtnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnOkClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnSubspellerArrowClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnCharNum(int count);
    void OnString(QString text);

private:
    void InitDataToDynamicWare();
    void SetCharIcon(bool arabic);

    STDPlusLogicalControlLibrary::IgdtTextItem* m_headline;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;
    STDPlusLogicalControlLibrary::VKeyPadCtrl* m_keypad;
    STDPlusLogicalControlLibrary::VIgdtEditFieldCtrl* m_editField;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_backspace;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_ok;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_subspellerArrow;
    STDPlusLogicalControlLibrary::IgdtButton* m_subspeller_pre;
    STDPlusLogicalControlLibrary::IgdtButton* m_subspeller_next;
    STDPlusLogicalControlLibrary::VDynamicItem* m_subspeller;
    STDPlusLogicalControlLibrary::VDynamicItem* m_flywindow_inactive;
    uint8_t m_subspeller_open;
    QString m_pin;
    int m_char_count;
};

#endif // RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMSAFECODEINPUTPAGE_H
