#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
}

class VSystemSetupScreensetupPage : public VBasePage {
    Q_OBJECT
public:
    VSystemSetupScreensetupPage();
    virtual int GetScreenId() const { return 0xef; }
    virtual void Start();
    virtual void Resume();
    void Refresh();
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnKeypadClicked();
    void OnBackBtnClicked();
    void OnRowClicked(Item* item);
    void OnBrightnessClicked(Item* item);
    virtual void OnVisibilityChanged(Item* item);

private:
    void FocusList();
    void SetBrightness(int brightness);
    STDPlusLogicalControlLibrary::IgdtButton* m_rows[4];
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_choices[5];
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown;
};
