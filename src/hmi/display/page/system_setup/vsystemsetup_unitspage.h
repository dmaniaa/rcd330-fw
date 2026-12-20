#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
}

class VSystemSetup_UnitsPage : public VBasePage {
    Q_OBJECT
public:
    VSystemSetup_UnitsPage();
    virtual int GetScreenId() const { return 0xf1; }
    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBackButton();
    void OnSetupItemClicked(Item* item);

private:
    void UpdateData();
    STDPlusLogicalControlLibrary::IgdtButton* m_buttons[6];
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown[6];
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_choice[6][4];
};
