// Stock source: display/page/climate/vClimate_timer_adjustment.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_TIMER_ADJUSTMENT_H
#define RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_TIMER_ADJUSTMENT_H

#include <vector>

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VClimateTimerAdjustmentPage : public VBasePage {
    Q_OBJECT
public:
    VClimateTimerAdjustmentPage();
    virtual ~VClimateTimerAdjustmentPage();

    virtual int GetScreenId() const { return 0x22; }
    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static void SetSelectedTimer(uint8_t timer1to3);
    static uint8_t GetSelectedTimer();
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnActiveButton();
    void OnBackButton();
    void OnTimeBtnClicked(Item* item, int32_t x, int32_t y, int32_t flag);
    void OnTimeSetButton(Item* item, int32_t x, int32_t y);

private:
    bool IsBlocked();
    void LoadFromProxy();
    void RefreshView();
    void StepField(int btnIdx);

    bool m_is24h;
    bool m_isPm;
    bool m_holdActive;
    uint8_t m_weekday;
    uint8_t m_hour;
    uint8_t m_minute;
    std::vector<STDPlusLogicalControlLibrary::IgdtButton*> m_btns;
    std::vector<STDPlusLogicalControlLibrary::IgdtTextItem*> m_texts;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_TIMER_ADJUSTMENT_H
