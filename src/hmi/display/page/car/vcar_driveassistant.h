// Stock source: display/page/car/vcar_driveassistant.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_DRIVEASSISTANT_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_DRIVEASSISTANT_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class Scrollbar;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarDriveAssistantPage : public VBasePage {
    Q_OBJECT
public:
    VCarDriveAssistantPage();
    virtual ~VCarDriveAssistantPage();

    virtual int GetScreenId() const { return 0x09; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnBtnDriveProgramClicked();
    void OnBtnLastDistanceClicked();
    void OnBtnDistanceClicked();
    void OnBtnFrontSystemActiveClicked();
    void OnBtnPrewarnClicked();
    void OnBtnPrewarnSelectClicked();
    void OnBtnLowDistanceClicked();
    void OnBtnCitySystemActiveClicked();
    void OnBtnSideSystemActiveClicked();
    void OnBtnBrightnessClicked();
    void OnBtnBlindSystemActiveClicked();
    void OnBtnWarningSoundClicked();
    void OnBtnLaneSystemActiveClicked();
    void OnBtnMiddleGuidClicked();
    void OnBtnWarnStrengthClicked();
    void OnBtnVibrationClicked();
    void OnBtnFatigueClicked();
    void OnBtnPreSystemActiveClicked();
    void OnBtnRoadSignClicked();
    void OnBtnPedestrianActiveClicked();
    void OnBtnPedestrianClicked();
    void OnBtnDriveProgramItem1Clicked();
    void OnBtnDriveProgramItem2Clicked();
    void OnBtnDriveProgramItem3Clicked();
    void OnBtnDriveProgramItem4Clicked();
    void OnBtnDistanceItem1Clicked();
    void OnBtnDistanceItem2Clicked();
    void OnBtnDistanceItem3Clicked();
    void OnBtnDistanceItem4Clicked();
    void OnBtnDistanceItem5Clicked();
    void OnBtnPrewarningItem1Clicked();
    void OnBtnPrewarningItem2Clicked();
    void OnBtnPrewarningItem3Clicked();
    void OnBtnPrewarningItem4Clicked();
    void OnBtnWarnStrengthItem1Clicked();
    void OnBtnWarnStrengthItem2Clicked();
    void OnBtnWarnStrengthItem3Clicked();
    void OnBtnPedestrianItem1Clicked();
    void OnBtnPedestrianItem2Clicked();
    void OnBtnPedestrianItem3Clicked();
    void OnBtnPedestrianItem4Clicked();

private:
    void UpdateListDisplay();
    void UpdateData();
    void UpdateDropdowns();
    bool CheckOperable(unsigned fsg_id, unsigned adapt_idx);

    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_drive_prog;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_last_dist;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_dist;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_front_active;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_prewarn;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_prewarn_sel;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_low_dist;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_city;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_side_active;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_brightness;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_blind_active;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_warn_sound;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_lane_active;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_middle_guid;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_warn_str;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_vibration;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_fatigue;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_precrash;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_roadsign;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_ped_active;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_ped_timing;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dd_dist;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dd_prog;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dd_prewarn;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dd_warnstr;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dd_ped;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_DRIVEASSISTANT_H
