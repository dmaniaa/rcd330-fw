// Stock source: display/controls/controlparts/vswitcherctrl.cpp
//
// STDPlusLogicalControlLibrary::VSwitcherCtrl: a page indicator bar (the
// tuner presets bar's bank switcher). An indicator composite slides along
// the bar: count pages split the width, and an extra step per index spreads
// the indicator so the last page ends at the bar's end. A touch on the bar
// is a button touch (touch id = the bar's tag); VTunerPresetsBar turns the
// click position into an index (updateIndex).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VSWITCHERCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VSWITCHERCTRL_H

#include <stdint.h>

#include "display/controls/controlbase/igdtbuttonbase.h"

namespace STDPlusLogicalControlLibrary {

// DEVIATION: stock keeps the indicator, count, index and step in a heap
// m_pImpl_ (+0x98) and logs when it is NULL; ours holds them inline.
class VSwitcherCtrl : public IgdtButtonBase {
    Q_OBJECT
public:
    // Takes the indicator as a child (NULL: logged, nothing moves).
    VSwitcherCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t touch_id, ItemBase* indicator);
    virtual ~VSwitcherCtrl();

    int32_t GetCount() const;
    int32_t GetIndex() const;
    // The index under abs_x (count * (abs_x - GetAbsX()) / GetWidth()),
    // then SigIndicatorClicked(GetIndex()).
    void updateIndex(int32_t abs_x);

public slots:
    void SetCount(int32_t iCount);
    void SetIndex(int32_t uiIndex);

signals:
    void SigIndexChanged(int32_t uiIndex);
    void SigIndicatorClicked(int32_t uiIndex);

private:
    // Moves the indicator to the current index.
    void RefreshIndicator();

    ItemBase* m_indicator;   // impl +0x00
    int32_t m_count;         // impl +0x04
    int32_t m_index;         // impl +0x08
    double m_step;           // impl +0x10
};

} // namespace STDPlusLogicalControlLibrary

#endif
