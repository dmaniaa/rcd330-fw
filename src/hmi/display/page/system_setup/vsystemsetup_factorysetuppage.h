#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class CompositeItem;
class StaticList;
}

class VSystemSetup_FactorySetupPage : public VBasePage {
    Q_OBJECT
public:
    VSystemSetup_FactorySetupPage();
    virtual int GetScreenId() const { return 0xeb; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);
    virtual bool DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();
    void OnRowClicked(Item* item);
    void OnCancelClicked();
    void OnResetClicked();

private:
    void UpdateData();
    void ShowFactoryPopup(int row);
    void CloseFactoryPopup();
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::IgdtButton* m_rows[9];
    STDPlusLogicalControlLibrary::IgdtButton* m_cancel;
    STDPlusLogicalControlLibrary::IgdtButton* m_reset;
    STDPlusLogicalControlLibrary::CompositeItem* m_dialog;
    STDPlusLogicalControlLibrary::CompositeItem* m_separator;
    int m_pending;
};
