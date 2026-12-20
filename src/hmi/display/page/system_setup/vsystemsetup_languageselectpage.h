#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
}

class VSystemSetupLanguageSelectPage : public VBasePage {
    Q_OBJECT
public:
    VSystemSetupLanguageSelectPage();
    virtual int GetScreenId() const { return 0xed; }
    virtual void Start();
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();
    void OnRowClicked(Item* item);

private:
    void UpdateList();
    STDPlusLogicalControlLibrary::IgdtButton* m_rows[6];
    STDPlusLogicalControlLibrary::StaticList* m_list;
};
