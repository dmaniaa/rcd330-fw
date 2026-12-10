// Stock source: display/controls/controlparts/scrollbarcontrol.cpp
//
// STDPlusLogicalControlLibrary::Scrollbar: a list scrollbar made of an up
// button, a down button, a Slider carrying the indicator and a background
// button (tap / hold above or below the indicator pages). It keeps the
// list's first visible index, item count, visible count and paging step,
// places the indicator for the first index (CalcIndicatorPos) and emits
// SigStartlistindex when the user scrolls; the list (ListBase) answers
// with SetStartIndex / SetRange.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_SCROLLBARCONTROL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_SCROLLBARCONTROL_H

#include <stdint.h>

#include "display/controls/controlbase/complexcontrol.h"

namespace STDPlusLogicalControlLibrary {

class IgdtButton;
class Slider;

class Scrollbar : public ComplexControl {
    Q_OBJECT
public:
    // The rect is fixed (stock: 0x2c3, 0x3f, 0x5d, 0x1a1); takes the four
    // parts as children. Stock passes (tag, move_id) to ComplexControl.
    Scrollbar(uint32_t tag, uint32_t move_id, IgdtButton* up, IgdtButton* down, Slider* indicator,
              IgdtButton* background, int32_t first, int32_t count, int32_t visible);
    // The generic list scrollbar (tag 0x40100343, the media lists): up /
    // down buttons, knob and a three-part track at x 0x2d2, y 0x44..0x1d6.
    // NULL only if the knob cannot be built. Name is ours.
    static Scrollbar* CreateDefault();

    // Shown only on a page that is active or on the station list / media
    // list screens (0x60, 0xfb, 0x6b); emits SigScrollBarDisplayed.
    virtual void SetVisibility(bool visible);
    // Paging step; rounds the visible count down to a multiple of it.
    void SetStep(int32_t step);
    int32_t GetStep() const;
    // Ours: +0x80 / +0x84, which VMediaBrwPage's caching callbacks
    // (0x00113b74 / 0x00113c60) write directly in stock.
    void SetMinStart(int32_t start) { m_min_start = start; }
    void SetFreeStart(bool free_start) { m_free_start = free_start; }
    // Clamped to [0, count - visible]; then places the indicator.
    void SetStartIndex(int32_t index);
    // Item count and visible count (rounded down to the step).
    void SetRange(int32_t count, int32_t visible);
    void CalcIndicatorPos();
    // The parts (+0x5c..+0x68) the media browser connects to. Names ours.
    IgdtButton* GetUpButton() const { return m_up; }
    IgdtButton* GetDownButton() const { return m_down; }
    Slider* GetIndicator() const { return m_indicator; }
    IgdtButton* GetBackground() const { return m_background; }

signals:
    void SigScrollBarDisplayed(bool displayed);
    void SigStartlistindex(Item* item, int32_t start, int32_t end_drag);

public slots:
    void OnIndStopDrag(Item* item, int32_t x, int32_t y);
    void OnIndicatorForPage(Item* item, int32_t x, int32_t y);
    void OnScorllbarbgPress(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnUpbuttonRelease(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDownbuttonRelease(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnScorllbarbgHold(Item* item, int32_t x, int32_t y);
    void OnUpbuttonHold(Item* item, int32_t x, int32_t y);
    void OnDownbuttonHold(Item* item, int32_t x, int32_t y);
    void OnScorllbarbgRelease();
    void OnScrollToUpdate(int32_t index);

private:
    // Applies the minimum start and emits SigStartlistindex(this, first, 0).
    void EmitStartIndex();

    IgdtButton* m_up;           // +0x5c
    IgdtButton* m_down;         // +0x60
    Slider* m_indicator;        // +0x64 (m_Indicatorbutton)
    IgdtButton* m_background;   // +0x68
    int32_t m_first;            // +0x6c
    int32_t m_count;            // +0x70
    int32_t m_visible;          // +0x74
    int32_t m_step;             // +0x78
    bool m_dragging;            // +0x7c
    // +0x80 / +0x84: a minimum start index and a "free start" flag (no
    // upper clamp). No setter is reached from the tuner; both stay 0.
    int32_t m_min_start;
    bool m_free_start;
    int32_t m_hold_dir;         // +0x88: -1 paging up, 1 down, 0 none
};

} // namespace STDPlusLogicalControlLibrary

#endif
