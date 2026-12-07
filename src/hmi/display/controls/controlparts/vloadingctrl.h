// Stock source: display/controls/controlparts/vloadingctrl.cpp
//
// VLoadingCtrl (global namespace in stock): a looping "loading" animation.
// A timer steps an IGDT state node through `frames` states over `period`
// ms. The control is shown and hidden by moving a second node to x 0 or
// x -10000. Pages build it directly, e.g. VCarEntryMain with 12 frames over
// 1000 ms.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VLOADINGCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VLOADINGCTRL_H

#include <stdint.h>

#include "display/controls/controlbase/itembase.h"

class QTimer;

class VLoadingCtrl : public STDPlusLogicalControlLibrary::ItemBase {
    Q_OBJECT
public:
    // pos_tag: the node moved to show / hide; state_tag: the animated state
    // node (set to state 0 here). The timer runs from the start when frames
    // is not 0, but the animation only steps while active.
    VLoadingCtrl(int32_t frames, int32_t period_ms, uint32_t pos_tag, uint32_t state_tag);
    virtual ~VLoadingCtrl();

    // Shows and restarts the animation from frame 0, or hides it and stops
    // the timer.
    virtual void SetActive(bool active);
    // Takes effect at the next SetActive(true).
    virtual void SetFrames(int32_t frames, int32_t period_ms);
    virtual bool IsActive() const;
    // Stops the timer if it runs. Name is ours. Stock has it at ItemBase
    // slot 0x9c.
    void StopTimer();
    virtual void OnStop() { StopTimer(); }

public slots:
    virtual void OnLoadingAnim();

private:
    bool m_active;          // +0x40
    QTimer* m_timer;        // +0x44
    int32_t m_frames;       // +0x48
    int32_t m_period;       // +0x4c
    uint32_t m_pos_tag;     // +0x50
    uint32_t m_state_tag;   // +0x54
    int32_t m_frame;        // +0x58
};

#endif
