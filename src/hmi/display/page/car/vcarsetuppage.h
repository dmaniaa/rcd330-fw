// Stock source: display/page/car/vcarsetuppage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCARSETUPPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCARSETUPPAGE_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeBackground;
class IgdtButton;
class ItemBase;
class Scrollbar;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarSetupPage : public VBasePage {
    Q_OBJECT
public:
    VCarSetupPage();
    virtual ~VCarSetupPage();

    virtual int GetScreenId() const { return 0x17; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual bool DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev);

    void RefreshFromAdaptation();

    // 0x002ea7bc hmi_car_setup_event_handler
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();
    void OnBtnEscClicked();
    void OnBtnTireClicked();
    void OnBtnDiverClicked();
    void OnBtnPdcClicked();
    void OnBtnDrivingClicked();
    void OnBtnLightClicked();
    void OnBtnSightClicked();
    void OnBtnOpenCloseClicked();
    void OnBtnSeatsClicked();
    void OnBtnMfaClicked();
    void OnBtnClimateClicked();
    void OnBtnTimeDateClicked();
    void OnBtnUnitClicked();
    void OnBtnServiceClicked();
    void OnBtnFactoryClicked();
    void OnDropDownBtn1Clicked();
    void OnDropDownBtn2Clicked();
    void OnDropDownBtn3Clicked();
    void OnDropDownBtn4Clicked();
    void OnDropDownBtn5Clicked();
    void OnESCOffOkClicked();
    void OnESCOffCancelClicked();

private:
    void UpdateListDisplay();
    void UpdateValidVlue();
    void UpdateEscStatus();
    void UpdateEscTcSystemType();
    void DropDownItemClicked(int idx);
    void ShowESCOffPopUp(bool show);
    void OnScrollBarDisplayed(bool visible);
    void CheckFeatureAndPush(const unsigned* fsg_ids, unsigned count, uint8_t target_screen,
                             unsigned adapt_idx);

    STDPlusLogicalControlLibrary::StaticList* m_static_list;
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;
    STDPlusLogicalControlLibrary::IgdtButton* m_rows[15];
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_dd_btns[5];
    STDPlusLogicalControlLibrary::CompositeBackground* m_escoff_popup_bg;
    STDPlusLogicalControlLibrary::CompositeBackground* m_escoff_popup_divider;
    STDPlusLogicalControlLibrary::IgdtButton* m_escoff_btn_ok;
    STDPlusLogicalControlLibrary::IgdtButton* m_escoff_btn_cancel;
    bool m_esc_popup_shown;
    bool m_pers_active_cached; // +0xdc
    uint8_t m_esc_status;
    uint8_t m_esc_tc_type;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCARSETUPPAGE_H
