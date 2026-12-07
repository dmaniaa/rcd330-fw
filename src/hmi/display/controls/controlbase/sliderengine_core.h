// File name is ours; stock name unknown.
//
// The Qt-free half of STDPlusLogicalControlLibrary::SliderEngine: the
// kinetic-scroll state machine a ListBase drives (raw touch in, scroll
// position / index callbacks out). SliderEngine (sliderengine.h) is the
// QObject that owns the 120 ms hold timer and the moc slot; everything else
// lives here so the host tests can run it.
//
// DEVIATION: stock is a single QObject (0x108 bytes, vtable 0x00910090);
// ours splits the state machine into this base so it builds without Qt.
// The timer calls go through StartTimer / KillTimer (QObject::startTimer /
// killTimer in SliderEngine).
//
// Geometry: the engine scrolls a column of `count` lines of `line height`
// pixels, `lines` of them visible, inside a rect. Mode 1 (whole list, the
// standalone StaticList) moves the content top y (+0xa4) over the whole
// list; mode 0 (windowed, DynamicList) keeps a three-page window of items
// loaded around the start index and re-requests it as the window slides.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_SLIDERENGINE_CORE_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_SLIDERENGINE_CORE_H

#include <stdint.h>
#include <sys/time.h>

namespace STDPlusLogicalControlLibrary {

// The engine's listener (stock: an abstract interface; ListBase implements
// it at +0x60). Names ours; the return values are ignored except by
// RequestItems, where 0 means the items are ready.
class SliderEngineCallback {
public:
    virtual ~SliderEngineCallback() {}
    // Slot +0x00: the content top y moved to pos.
    virtual int32_t OnSliderPos(int32_t pos) = 0;
    // Slot +0x04: the first visible index changed.
    virtual int32_t OnSliderIndex(int32_t index) = 0;
    // Slot +0x08: redraw (always called with 1).
    virtual int32_t OnSliderRefresh(int32_t arg) = 0;
    // Slot +0x0c: load count items starting at start, index first visible.
    virtual int32_t OnSliderRequestItems(int32_t start, int32_t count, int32_t index) = 0;
    // Slot +0x10: the finger was held 120 ms without moving (always 1).
    virtual int32_t OnSliderHold(int32_t arg) = 0;
    // Slot +0x14: the animation stopped at index (of count).
    virtual int32_t OnSliderStop(int32_t count, int32_t index) = 0;
};

// A raw touch point (stock: two ints copied with memcpy).
struct SliderPoint {
    int32_t x;
    int32_t y;
};

// TouchScreenEvent results.
enum {
    kSliderTouchNone = 0,
    kSliderTouchTap = 2,      // released without a drag, no hold timer
    kSliderTouchTapTimer = 3  // released without a drag while the hold timer ran
};

// State bits (+0x54). Names ours.
enum {
    kSliderDragging = 0x4,     // following the finger / snapping
    kSliderCoasting = 0x8,     // decelerating after a fling
    kSliderJumping = 0x10,     // animating to a set index
    kSliderAnimating = 0x400,
    kSliderFinished = 0x200,
    kSliderPressed = 0x2000,
    kSliderArmed = 0x4000,     // pressed inside the rect; a drag may start
    kSliderReloading = 0x8000,
    kSliderReloadHeld = 0x10000,
    kSliderTargetSet = 0x20000,
    kSliderEdgeHeld = 0x40000
};

class SliderEngineCore {
public:
    SliderEngineCore();
    virtual ~SliderEngineCore() {}

    // 0x002c32d0: rect is {x, y, w, h}; mode 1 whole list, 0 windowed;
    // wrap 1 cycles the index.
    void Setup(int32_t lines, int32_t initial_index, int32_t count, int32_t line_height, int32_t mode,
               int32_t wrap, const int32_t rect[4], SliderEngineCallback* callback);
    uint32_t GetState() const;
    void SetItemCount(int32_t count);
    int32_t GetItemCount() const { return m_count; }
    int32_t GetLineHeight() const { return m_line_height; }
    int32_t GetIndex() const { return m_index; }
    int32_t GetContentY() const { return m_content_y; }
    int32_t GetLineShift() const { return m_line_shift; }

    // type 3 press, 4 move, 5 release; returns kSliderTouch*.
    int32_t TouchScreenEvent(int32_t type, const SliderPoint* pt);
    // One refresh-timer tick (40 ms); returns the animation phase.
    int32_t Tick();
    int32_t SetStartIndex(int32_t index);
    int32_t Stop();
    int32_t StopScroll();
    int32_t JumpTo(int32_t target, int32_t total);
    // The hold timer expired.
    void OnHoldTimer();

    // Pure maths, exposed for the host tests.
    static void TimevalDiff(struct timeval* out, const struct timeval* from, const struct timeval* to);
    int32_t NormalizeIndex(int32_t delta) const;
    bool IsInside(const SliderPoint* pt) const;
    void UpdateLineShift();

protected:
    // Returns the new timer id (0 on failure).
    virtual int32_t StartTimer(int32_t interval_ms) = 0;
    virtual void KillTimer(int32_t id) = 0;
    // DEVIATION: stock calls gettimeofday directly; ours goes through this
    // virtual so the host tests can pin the press / release times.
    virtual void GetTime(struct timeval* tv) { gettimeofday(tv, 0); }

    int32_t m_count;            // +0x08 items
    int32_t m_lines;            // +0x0c visible lines
    int32_t m_initial_index;    // +0x14
    int32_t m_line_height;      // +0x18
    int32_t m_mode;             // +0x1c
    int32_t m_wrap;             // +0x20
    int32_t m_rect_x;           // +0x24
    int32_t m_rect_y;           // +0x28
    int32_t m_rect_w;           // +0x2c
    int32_t m_rect_h;           // +0x30
    int32_t m_timer;            // +0x34 hold timer id
    SliderEngineCallback* m_callback;   // +0x50
    uint32_t m_state;           // +0x54
    int32_t m_index;            // +0x58 first visible index
    int32_t m_window_start;     // +0x5c first loaded index (mode 0)
    int32_t m_offset;           // +0x60 scrolled pixels since the last reset
    int32_t m_x64;              // +0x64
    int32_t m_pos;              // +0x68 drag position
    int32_t m_x6c;              // +0x6c
    int32_t m_x70;              // +0x70
    SliderPoint m_press;        // +0x78
    SliderPoint m_cur;          // +0x80
    int32_t m_target;           // +0x8c drag target position
    int32_t m_line_shift;       // +0x90
    int32_t m_velocity;         // +0x94 (px << 10)
    int32_t m_dir;              // +0x98 0 down, 1 up
    int32_t m_drag_base;        // +0x9c
    int32_t m_step;             // +0xa0 pixels moved this tick
    int32_t m_content_y;        // +0xa4
    int32_t m_phase;            // +0xa8 0 idle, 1 animating, 2 finishing
    int32_t m_tick;             // +0xac
    int32_t m_tick_limit;       // +0xb0
    int32_t m_sub_limit;        // +0xb4
    int32_t m_sub;              // +0xb8
    int32_t m_jump_target;      // +0xbc
    int32_t m_jump_total;       // +0xc0
    bool m_snapped;             // +0xc4
    int32_t m_jump_cur;         // +0xc8
    int32_t m_move_count;       // +0xcc
    bool m_jump_pending;        // +0xd0
    SliderPoint m_first;        // +0xd4
    struct timeval m_press_tv;  // +0xdc
    struct timeval m_release_tv;    // +0xe4
    struct timeval m_hold_tv;   // +0xec
    int32_t m_fling_velocity;   // +0xf4
    double m_hold_us;           // +0xf8
    int32_t m_distance;         // +0x100

private:
    void ResetMotion();
    int32_t StartAnimation();
    int32_t CoastWhole();
    int32_t DragWhole();
    int32_t CoastWindow();
    int32_t DragWindow();
    int32_t StartJump(int32_t target);
    int32_t JumpWhole();
    int32_t JumpWindow();
    int32_t NotifyPos(int32_t pos);
    int32_t NotifyIndex(int32_t index);
    int32_t NotifyRefresh(int32_t arg);
    void ApplyWhole();
    int32_t RequestItems(int32_t start, int32_t count, int32_t index);
    int32_t LoadAround(int32_t index);
    void ApplyWindowJump();
    void ApplyWindow();
    int32_t Animate();
    int32_t EndJump();
    int32_t LoadCurrent();
    int32_t Refresh();
    int32_t NotifyHold(int32_t arg);
    int32_t NotifyStop(int32_t count, int32_t index);
    int32_t Finish();

    // Shared tails of the drag / coast steps (ours).
    int32_t StepVelocity(int32_t distance, int32_t dir);
    int32_t WindowLoadCount(int32_t start) const;
    int32_t CenteredLoadCount(int32_t index) const;
    void RequestWindowAndNotify();
};

} // namespace STDPlusLogicalControlLibrary

#endif
