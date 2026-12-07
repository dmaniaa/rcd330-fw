// Stock source: display/controls/controlparts/velasticctrl.cpp
//
// STDPlusLogicalControlLibrary::VElasticCtrl: a horizontal pager over a row
// of page items (VMoveableItem groups, 800 px apart), e.g. the tuner presets
// bar's banks. A finger drag shifts all pages (held at `margin` from the
// edges); on release a 40 ms timer eases the nearest page (or the page
// SetIndex chose) to the centre, picking it as the new index. Raw touches
// arrive through ScreenTouchable (ComplexControl::TouchScreenHandler).
//
// Threading: VDisplayTask thread only (touches and timers arrive there).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VELASTICCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VELASTICCTRL_H

#include <stdint.h>

#include <vector>

#include <QtCore/QTimer>

#include "display/controls/controlbase/itembase.h"
#include "display/controls/controlbase/screentouchable.h"

namespace STDPlusLogicalControlLibrary {

// DEVIATION: stock keeps the state below in a heap m_pImpl_ (+0x44) and logs
// when it is NULL; ours holds it inline (offsets in the comments are into
// that block).
class VElasticCtrl : public ItemBase, public ScreenTouchable {
    Q_OBJECT
public:
    // Takes the pages as children. margin: how far the first page's left
    // edge / the last page's right edge may be dragged inside the control.
    VElasticCtrl(int32_t x, int32_t y, int32_t w, int32_t h, int32_t margin, uint32_t move_id,
                 const std::vector<ItemBase*>& items);
    virtual ~VElasticCtrl();

    // True while a page is less than one page away from the centre.
    bool getShiftingState() const;
    int32_t GetCount() const;
    int32_t GetIndex() const;
    int32_t GetFactor() const;
    bool IsDragging() const;
    bool IsAdjusting() const;
    // Drops the last page from the list (the page itself stays).
    bool ReMoveLastPage();
    // Ignores raw touches while set. Stock inlines it into
    // VTunerPresetsBar::setTouchDisable (0x002fe744; its NULL log names
    // velasticctrl.cpp line 0xc6).
    void setTouchDisable(bool disable) { m_touch_disabled = disable; }
    // Stops the drag timer. Name ours. Stock has it at ItemBase vtable slot
    // 0x9c (empty in ItemBase 0x002d13d8, forwarded to the children by
    // ComplexControl 0x002c7e94, also overridden by VTunerPresetsBar
    // 0x002fe758). Our ItemBase has no such hook yet and nothing calls it
    // through an ItemBase*, so it is a plain member. TODO(phase3b): make it
    // the slot-0x9c virtual when a caller of that slot is ported.
    void StopDragging();

    // type: 3 press, 4 move, 5 release.
    virtual void TouchScreenEvent(int32_t x, int32_t y, int32_t type);
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);

public slots:
    void SetIndex(int32_t index);
    void SetFactor(int32_t factor);
    // Shifts the pages by (index - new index) pages at once, then SetIndex.
    void SetTunerIndex(int32_t index);

protected slots:
    virtual void OnDragging();
    virtual void OnAdjusting();

signals:
    void SigIndexChanged(int32_t index);
    void SigFactorChanged(int32_t factor);

private:
    // Sets the shifting flag from the current page's distance to the centre
    // and stops easing when it is there.
    void checkShifting();
    // Ends easing on page i (the new index).
    void SnapTo(int32_t i);
    int32_t CentreX() const;

    QTimer m_drag_timer;              // +0x00 (OnDragging)
    QTimer m_adjust_timer;            // +0x18 (OnAdjusting)
    int32_t m_adjust_count;           // +0x30: easing ticks so far
    int32_t m_delta;                  // +0x34: last shift
    int32_t m_factor;                 // +0x38: easing divisor (200)
    std::vector<ItemBase*> m_items;   // +0x3c
    int32_t m_press_x;                // +0x48
    int32_t m_cur_x;                  // +0x4c
    int32_t m_last_x;                 // +0x50: m_cur_x at the last drag tick
    // DEVIATION: stock uses a QVector<int>.
    std::vector<int32_t> m_start_x;   // +0x54: page x at the press
    bool m_index_set;                 // +0x58: SetIndex picked the target page
    bool m_first_move;                // +0x59: no move past 20 px yet
    bool m_touch_disabled;            // +0x5a
    bool m_shifting;                  // +0x5b
    int32_t m_index;                  // +0x5c
    int32_t m_margin;                 // +0x60
};

} // namespace STDPlusLogicalControlLibrary

#endif
