// Stock source: display/page/climate/vClimate_setup.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_SETUP_H
#define RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_SETUP_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class Scrollbar;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VClimateSetupPage : public VBasePage {
    Q_OBJECT
public:
    VClimateSetupPage();
    virtual ~VClimateSetupPage();

    virtual int GetScreenId() const { return 0x20; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnScrollBarDisplayed(bool visible);
    void OnBtnProfileClicked();
    void OnBtnDropdownProfileItem1Clicked();
    void OnBtnDropdownProfileItem2Clicked();
    void OnBtnDropdownProfileItem3Clicked();
    void OnBtnAutomaticClicked();
    void OnBtnHeaterClicked();
    void OnBtnWindowHeaterClicked();
    void OnBtnWindowClicked();
    void OnBtnSteeringHeaterClicked();
    void OnBtnSeatWheelHeaterClicked();

private:
    bool IsBlocked();
    void UpdateAllText();
    void UpdatePageState();
    void SelectProfile(uint8_t profile);

    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdownProfile;
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;
    STDPlusLogicalControlLibrary::IgdtButton* m_backBtn;
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;
    STDPlusLogicalControlLibrary::IgdtButton* m_profileRow;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_toggles[6];
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_ddItems[3];
    bool m_rowOperable[7];
    uint8_t m_rowReason[7];
};

#endif // RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_SETUP_H
