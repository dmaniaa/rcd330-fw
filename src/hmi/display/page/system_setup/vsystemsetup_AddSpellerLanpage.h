#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

namespace STDPlusLogicalControlLibrary {
class VSelectButtonCtrl;
class StaticList;
}

class VSystemSetupAddSpellerLanPage : public VBasePage {
    Q_OBJECT
public:
    VSystemSetupAddSpellerLanPage();
    virtual int GetScreenId() const { return 0xe9; }
    virtual void Start();
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();
    void OnRowClicked(Item* item);

private:
    void UpdateData();
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_rows[3];
    STDPlusLogicalControlLibrary::StaticList* m_list;
};
