#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
}

class VSystemSetupMainPage : public VBasePage {
    Q_OBJECT
public:
    VSystemSetupMainPage();
    virtual int GetScreenId() const { return 0xee; }
    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();
    void OnRowClicked(Item* item);
    void OnChoiceClicked(Item* item);
    virtual void OnVisibilityChanged(Item* item);

private:
    void SetViewOption();
    void UpdateAllText();
    void UpdateState();
    STDPlusLogicalControlLibrary::IgdtButton* m_rows[13];
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_choices[6];
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_unmount;
};
