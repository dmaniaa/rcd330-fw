#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
}

class VSystem_DateAdjustPage : public VBasePage {
    Q_OBJECT
public:
    VSystem_DateAdjustPage();
    virtual int GetScreenId() const { return 0xe7; }
    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBackButton();
    void OnSetupItemClicked(Item* item);

private:
    void UpdateData();
    STDPlusLogicalControlLibrary::IgdtButton* m_buttons[6];
};
