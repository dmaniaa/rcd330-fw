#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
}

class VSystem_Time_Date_SettingsPage : public VBasePage {
    Q_OBJECT
public:
    VSystem_Time_Date_SettingsPage();
    virtual int GetScreenId() const { return 0xf2; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBackButton();
    void OnSetupItemClicked(Item* item);

private:
    void UpdateData();
    STDPlusLogicalControlLibrary::IgdtButton* m_buttons[5];
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown[5];
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_choice[5][4];
};
