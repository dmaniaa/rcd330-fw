// Stock source: display/page/climate/vClimate_timer_range.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_TIMER_RANGE_H
#define RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_TIMER_RANGE_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class Slider;
} // namespace STDPlusLogicalControlLibrary

class VClimateTimerRangePage : public VBasePage {
    Q_OBJECT
public:
    VClimateTimerRangePage();
    virtual ~VClimateTimerRangePage();

    virtual int GetScreenId() const { return 0x24; }
    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual bool IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev);

private slots:
    void OnBackButton();
    void OnMinusClicked();
    void OnPlusClicked();
    void OnTuneValueChanged(int32_t x, int32_t y);
    void OnIndicatorMoveEnd(Item* item, int32_t x, int32_t y);

private:
    bool IsBlocked();
    void RefreshView();

    STDPlusLogicalControlLibrary::CompositeItem* m_barFill;
    STDPlusLogicalControlLibrary::IgdtButton* m_thumbBtn;
    STDPlusLogicalControlLibrary::Slider* m_slider;
    STDPlusLogicalControlLibrary::IgdtButton* m_minusBtn;
    STDPlusLogicalControlLibrary::IgdtButton* m_plusBtn;
    uint8_t m_duration;
    uint8_t m_parkMode;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_TIMER_RANGE_H
