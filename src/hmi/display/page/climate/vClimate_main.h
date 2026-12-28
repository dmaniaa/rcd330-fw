// Stock source: display/page/climate/vClimate_main.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_MAIN_H
#define RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_MAIN_H

#include <QtCore/QTimer>

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
class VDropdownCtrl;
class VDynamicItem;
class VlpushupCtrl;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VClimateMainPage : public VBasePage {
    Q_OBJECT
public:
    VClimateMainPage();
    virtual ~VClimateMainPage();

    virtual int GetScreenId() const { return 0x1f; }
    virtual void Start();
    virtual void Stop();
    virtual void Pause();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual bool IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnOFFButtonClick();
    void OnSyncButtonClick();
    void OnRearLockButtonClick();
    void OnPureAirButtonClick();
    void OnHeaterButtonClick();
    void OnParkHeaterClick();
    void OnSetupClick();
    void OnWindowHeaterClick();
    void OnSteerHeaterClick();
    void OnWindowPushButtonClick();
    void OnSteeringPushButtonClick();
    void OnRearTemDecreaseBtnClick();
    void OnRearTemIncreaseBtnClick();
    void OnDropDownProfileFrontBtnClick();
    void OnDropDownProfileRearBtnClick();
    void OnProFrontDDItem1Click();
    void OnProFrontDDItem2Click();
    void OnProFrontDDItem3Click();
    void OnProRearDDItem1Click();
    void OnProRearDDItem2Click();
    void OnProRearDDItem3Click();
    void OnClimateTimeout();

private:
    bool IsClimateBlocked();
    bool IsParkheaterBlocked();
    void ClosePushUp();
    void ResetDisplayTimer();
    void UpdateAllData();
    void UpdateTemperatureAndArrows();
    void UpdateControlBar();
    void UpdateFrontProfileDropdown();
    void SetArrowGroup(STDPlusLogicalControlLibrary::VDynamicItem* item,
                       bool active, bool warm, uint8_t distMode, bool visible);

    int m_carModel;
    int m_arrowBase;
    bool m_isExport;
    uint16_t m_rearTemp;
    uint8_t m_rearUnit;
    QTimer m_hideTimer;

    STDPlusLogicalControlLibrary::VDynamicItem* m_pClimateMode;
    STDPlusLogicalControlLibrary::VDynamicItem* m_pArrowTop;
    STDPlusLogicalControlLibrary::VDynamicItem* m_pArrowCoTop;
    STDPlusLogicalControlLibrary::VDynamicItem* m_pArrowMid;
    STDPlusLogicalControlLibrary::VDynamicItem* m_pArrowCoMid;
    STDPlusLogicalControlLibrary::VDynamicItem* m_pArrowBottom;
    STDPlusLogicalControlLibrary::VDynamicItem* m_pArrowCoBottom;
    STDPlusLogicalControlLibrary::VDynamicItem* m_pArrowRearMid;
    STDPlusLogicalControlLibrary::VDynamicItem* m_pArrowCoRearMid;
    STDPlusLogicalControlLibrary::VDynamicItem* m_pArrowRearBottom;
    STDPlusLogicalControlLibrary::VDynamicItem* m_pArrowCoRearBottom;

    STDPlusLogicalControlLibrary::IgdtTextItem* m_pDriverTemp;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pCoDriverTemp;
    STDPlusLogicalControlLibrary::CompositeItem* m_tempBg;
    STDPlusLogicalControlLibrary::CompositeItem* m_coTempBg;
    STDPlusLogicalControlLibrary::CompositeItem* m_topModeBg;

    STDPlusLogicalControlLibrary::CompositeItem* m_rearTempBg;
    STDPlusLogicalControlLibrary::IgdtButton* m_rearDecBtn;
    STDPlusLogicalControlLibrary::IgdtButton* m_rearIncBtn;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_rearTempText;

    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btnOff;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btnOffSingle;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btnSync;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btnRear;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btnPureAir;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnHeater;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btnParkheater;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnSetup;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btnWindowHeater;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btnSteerWheel;

    STDPlusLogicalControlLibrary::VlpushupCtrl* m_pushUp;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_puWindow;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_puSteering;

    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btnDdProFront;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btnDdProRear;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_ddProFront;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_ddProRear;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_MAIN_H
