#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"
namespace STDPlusLogicalControlLibrary { class IgdtTextItem; }

class VSystemSetupSystemInforPage : public VBasePage {
    Q_OBJECT
public:
    VSystemSetupSystemInforPage();
    virtual int GetScreenId() const { return 0xf0; }
    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent*) { return 0; }

private slots:
    void OnBackClicked();
    void OnUpdateBtnClicked();

private:
    void SystemsetupSysteminforUpdateData();
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text[9];
    bool m_update_btn_sent;  // +0xac
};
