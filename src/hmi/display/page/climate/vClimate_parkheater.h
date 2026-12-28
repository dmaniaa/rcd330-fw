// Stock source: display/page/climate/vClimate_parkheater.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_PARKHEATER_H
#define RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_PARKHEATER_H

#include <QtCore/QTimer>

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class CompositeBackground;
class IgdtButton;
class IgdtTextItem;
class StaticList;
class VDropdownCtrl;
class VDynamicItem;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VClimateParkheaterPage : public VBasePage {
    Q_OBJECT
public:
    VClimateParkheaterPage();
    virtual ~VClimateParkheaterPage();

    virtual int GetScreenId() const { return 0x21; }
    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual bool IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();
    void OnModeClicked();
    void OnStatusClicked();
    void OnTimerClicked();
    void OnAdjustClicked();
    void OnBtnHeatClicked();
    void OnBtnVentilationClicked();
    void OnBtnTime1Clicked();
    void OnBtnTime2Clicked();
    void OnBtnTime3Clicked();
    void OnBtnTimeoffClicked();
    void OnErrorTextTimeout();
    void OnParkheaterTimeout();

private:
    bool IsBlocked();
    void RefreshAll();
    void UpdateVehicleSprites();
    void UpdateModeAndDepartureText();
    void UpdateWarningText();
    void UpdateStatusRow();
    void UpdateTimerRow();

    int m_carModel;
    STDPlusLogicalControlLibrary::VDynamicItem* m_carBase;
    STDPlusLogicalControlLibrary::VDynamicItem* m_carHeat;
    STDPlusLogicalControlLibrary::VDynamicItem* m_carVent;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnBack;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOff;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnStatus;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnTimer;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnAdjust;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_statusHeat;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_statusVent;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_time1;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_time2;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_time3;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_timeOff;
    STDPlusLogicalControlLibrary::StaticList* m_statusList;
    STDPlusLogicalControlLibrary::StaticList* m_timeList;
    STDPlusLogicalControlLibrary::StaticList* m_mainList;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_statusDropdown;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_timeDropdown;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_modeText;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_departText1;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_departText2;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_departText3;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_warnText1;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_warnText2;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_warnText3;
    QTimer m_errorTimer;
    QTimer m_idleTimer;
    bool m_warnActive;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_PARKHEATER_H
