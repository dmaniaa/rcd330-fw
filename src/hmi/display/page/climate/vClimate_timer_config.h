// Stock source: display/page/climate/vClimate_timer_config.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_TIMER_CONFIG_H
#define RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_TIMER_CONFIG_H

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VClimateTimerConfigPage : public VBasePage {
    Q_OBJECT
public:
    VClimateTimerConfigPage();
    virtual ~VClimateTimerConfigPage();

    virtual int GetScreenId() const { return 0x23; }
    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();
    void OnBtnDuration1Clicked();
    void OnBtnDuration2Clicked();
    void OnBtnDuration3Clicked();
    void OnBtnDurationRunClicked();

private:
    bool IsBlocked();
    void RefreshRows();

    STDPlusLogicalControlLibrary::IgdtButton* m_rows[4];
    STDPlusLogicalControlLibrary::StaticList* m_list;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_TIMER_CONFIG_H
