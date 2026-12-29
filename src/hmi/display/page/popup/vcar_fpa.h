// Stock source: display/page/popup/vcar_fpa.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCAR_FPA_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCAR_FPA_H

#include <QtCore/QTimer>

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class VFPABtnCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarFpaPage : public VBasePage {
    Q_OBJECT
public:
    VCarFpaPage();
    virtual ~VCarFpaPage();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0x9f; }
    virtual void Start();
    virtual void Stop();
    virtual void Pause();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnCloseClicked();
    void OnEcoClicked();
    void OnComfortClicked();
    void OnNormalClicked();
    void OnSportClicked();
    void OnRaceClicked();
    void OnOffroadClicked();
    void OnIndividualClicked();
    void OnAddCloseClicked();
    void OnAddSetupClicked();
    void OnDisplayTimeout();

private:
    void UpdateProfile();
    void SetProfileLayout();
    void SetBtnShow(unsigned count, STDPlusLogicalControlLibrary::VFPABtnCtrl** btns);

    STDPlusLogicalControlLibrary::IgdtButton* m_closeBtn;      // +0x68
    STDPlusLogicalControlLibrary::VFPABtnCtrl* m_btnEco;       // +0x6c
    STDPlusLogicalControlLibrary::VFPABtnCtrl* m_btnSport;     // +0x70
    STDPlusLogicalControlLibrary::VFPABtnCtrl* m_btnComfort;   // +0x74
    STDPlusLogicalControlLibrary::VFPABtnCtrl* m_btnOffroad;   // +0x78
    STDPlusLogicalControlLibrary::VFPABtnCtrl* m_btnNormal;    // +0x7c
    STDPlusLogicalControlLibrary::VFPABtnCtrl* m_btnRace;      // +0x80
    STDPlusLogicalControlLibrary::VFPABtnCtrl* m_btnIndividual;// +0x84
    STDPlusLogicalControlLibrary::IgdtButton* m_btnClose;      // +0x88
    STDPlusLogicalControlLibrary::IgdtButton* m_btnSetup;      // +0x8c
    STDPlusLogicalControlLibrary::IgdtButton* m_btnHeadSetup;  // +0x90
    QTimer m_timerDisplay;                                     // +0x94 (10000 ms)
    QTimer m_timerSelect;                                      // +0xac (3000 ms)
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCAR_FPA_H
