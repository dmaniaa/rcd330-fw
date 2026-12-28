// Stock source: display/page/car/vcar_mfa.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_MFA_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_MFA_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeBackground;
class IgdtButton;
class IgdtTextItem;
class Scrollbar;
class StaticList;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

// 0x002e29fc CreateCarSubScrollbar
STDPlusLogicalControlLibrary::Scrollbar* CreateCarMfaScrollbar();

class VCarMfaPage : public VBasePage {
    Q_OBJECT
public:
    VCarMfaPage();
    virtual ~VCarMfaPage();

    virtual int GetScreenId() const { return 0x0e; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    // 0x00297220 hmi_car_mfa_event_handler
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();
    void OnBtnCurConClicked();
    void OnBtnAvgConClicked();
    void OnBtnRefuelAmountClick();
    void OnBtnConConClicked();
    void OnBtnEcoTipsClicked();
    void OnBtnTravelTimeClicked();
    void OnBtnDisTravelClicked();
    void OnBtnAvgSpeedcked();
    void OnBtnDigSpeedClicked();
    void OnBtnSpeedWarningClicked();
    void OnBtnOilTempClicked();
    void OnBtnRestStartClicked();
    void OnBtnResetLongClicked();
    void OnBtnPopRestClicked();
    void OnBtnPopCancelClicked();

private:
    void UpdateViewOption();
    void UpdateListInfo();
    void UpdateListDisplay();
    void ShowResetPopup(bool show, int reset_type);
    bool CheckOperable(int option_idx) const;
    void ToggleMfaOption(int option_idx, int mfa_idx);

    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;
    STDPlusLogicalControlLibrary::StaticList* m_static_list;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_checks[11];
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_reset_start;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_reset_long;
    STDPlusLogicalControlLibrary::IgdtButton* m_pop_reset;
    STDPlusLogicalControlLibrary::IgdtButton* m_pop_cancel;
    STDPlusLogicalControlLibrary::CompositeBackground* m_pop_bg;
    STDPlusLogicalControlLibrary::CompositeBackground* m_pop_line;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pop_txt1;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pop_txt2;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pop_txt3;
    uint8_t m_opt_state[3];
    uint8_t m_opt_detail[3];
    bool m_popup_shown;
    int m_reset_type;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_MFA_H
