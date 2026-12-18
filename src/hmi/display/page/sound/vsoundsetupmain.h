#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
}

class VSoundSetupMain : public VBasePage {
    Q_OBJECT
public:
    VSoundSetupMain();
    virtual int GetScreenId() const { return 0xe6; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBackBtnClicked();
    void OnRowClicked(Item* item);
    void OnPresetClicked(Item* item);
    virtual void OnVisibilityChanged(Item* item);

private:
    void FocusList();
    void SetPreset(int preset);
    STDPlusLogicalControlLibrary::IgdtButton* m_rows[5];
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_presets[6];
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown;
};
