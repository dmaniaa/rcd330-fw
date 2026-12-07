// File name is ours; stock name unknown.
//
// Ported from the objdump disassembly where Ghidra exported no function
// (Rule #1 allows reading disassembly). Register-level control flow is kept;
// the stock branch structure shows through as gotos in the drag steps.
//
// Not ported, because they are unexported and nothing in opt/hmi calls or
// references them: 0x002c3a80, 0x002c43c4, 0x002c5538, 0x002c5dd4,
// stock 0x002c5f00, 0x002c6008 and 0x002c6054.
#include "display/controls/controlbase/sliderengine_core.h"

#include <stddef.h>
#include <string.h>

namespace STDPlusLogicalControlLibrary {

namespace {

const int32_t kMinVelocity = 15 << 10;      // 15360: the slowest coast step
const int32_t kMaxVelocity = 350 << 10;     // 358400
const int32_t kHoldTimerMs = 120;
const int32_t kDragThreshold = 15;          // pixels before a press becomes a drag
const int32_t kTickLimit = 1000;

int32_t Abs(int32_t v) {
    return v < 0 ? -v : v;
}

// DEVIATION: stock's __aeabi_idivmod has no zero check of its own; ours
// yields 0 for a zero line height. Every engine path that takes a remainder
// by the line height is unreachable without one (no hit, no animation).
int32_t Mod(int32_t a, int32_t b) {
    return b == 0 ? 0 : a % b;
}

} // namespace

// 0x002c305c SliderEngine::SliderEngine
SliderEngineCore::SliderEngineCore()
    : m_count(0),
      m_lines(4),
      m_initial_index(0),
      m_line_height(0),
      m_mode(0),
      m_wrap(0),
      m_rect_x(0),
      m_rect_y(0),
      m_rect_w(0),
      m_rect_h(0),
      m_timer(0),
      m_callback(0),
      m_state(0),
      m_index(0),
      m_window_start(0),
      m_offset(0),
      m_x64(0),
      m_pos(0),
      m_x6c(0),
      m_x70(0),
      m_target(0),
      m_line_shift(0),
      m_velocity(0),
      m_dir(0),
      m_drag_base(0),
      m_step(0),
      m_content_y(0),
      m_phase(0),
      m_tick(0),
      m_tick_limit(0),
      m_sub_limit(1),
      m_sub(0),
      m_jump_target(0),
      m_jump_total(0xb0),
      m_snapped(false),
      m_jump_cur(0),
      m_move_count(0),
      m_jump_pending(false),
      m_fling_velocity(0),
      m_hold_us(0.0),
      m_distance(0) {
    memset(&m_press, 0, sizeof(m_press));
    memset(&m_cur, 0, sizeof(m_cur));
    memset(&m_first, 0, sizeof(m_first));
    memset(&m_press_tv, 0, sizeof(m_press_tv));
    memset(&m_release_tv, 0, sizeof(m_release_tv));
    memset(&m_hold_tv, 0, sizeof(m_hold_tv));
}

// 0x002c32d0 SliderEngine::Setup
void SliderEngineCore::Setup(int32_t lines, int32_t initial_index, int32_t count, int32_t line_height, int32_t mode,
                             int32_t wrap, const int32_t rect[4], SliderEngineCallback* callback) {
    m_line_height = line_height;
    m_count = count;
    m_wrap = wrap;
    m_rect_y = rect[1];
    m_callback = callback;
    m_lines = lines;
    m_initial_index = initial_index;
    m_mode = mode;
    m_rect_x = rect[0];
    m_rect_w = rect[2];
    m_rect_h = rect[3];
    // Windowed: the loaded window starts one page above the view.
    m_content_y = mode == 0 ? rect[1] - lines * line_height : rect[1];
    m_move_count = 0;
}

// 0x002c3390 SliderEngine::GetState
uint32_t SliderEngineCore::GetState() const {
    return m_state & 0xffffff;
}

// 0x002c33ac SliderEngine::TimevalDiff
void SliderEngineCore::TimevalDiff(struct timeval* out, const struct timeval* from, const struct timeval* to) {
    out->tv_sec = 0;
    out->tv_usec = 0;
    // A later `from` gives zero.
    if (from->tv_sec > to->tv_sec) return;
    if (from->tv_sec == to->tv_sec && from->tv_usec > to->tv_usec) return;
    int32_t usec = (int32_t)(to->tv_usec - from->tv_usec);
    int32_t sec = (int32_t)(to->tv_sec - from->tv_sec);
    if (usec < 0) {
        usec += 1000000;
        --sec;
    }
    out->tv_sec = sec;
    out->tv_usec = usec;
}

// 0x002c3414 SliderEngine::SetItemCount
void SliderEngineCore::SetItemCount(int32_t count) {
    m_count = count;
}

// 0x002c34c0 SliderEngine::UpdateLineShift
void SliderEngineCore::UpdateLineShift() {
    const int32_t lh = m_line_height;
    if (lh == 0) return;
    const int32_t off = m_offset;
    const int32_t q = off / lh;
    const int32_t a = Abs(off);
    m_line_shift = -q;
    if (a / lh != 0) return;
    if (a % lh == 0) return;
    if (off < 1) return;
    // Less than one line down from the top: one more line shows above.
    if (m_index == 0) m_line_shift = ~q;
}

// 0x002c353c SliderEngine::NormalizeIndex
int32_t SliderEngineCore::NormalizeIndex(int32_t delta) const {
    int32_t idx = delta + m_index;
    if (m_wrap == 1) {
        if (idx < 0) idx = m_count + Mod(idx, m_count);
        if (m_count <= idx) idx = Mod(idx, m_count);
    }
    if (idx < 0) return 0;
    if (m_wrap != 0) return idx;
    if (m_count <= m_lines + idx) idx = m_count - m_lines;
    return idx;
}

// 0x002c35c0 SliderEngine::IsInside
bool SliderEngineCore::IsInside(const SliderPoint* pt) const {
    if (pt->x < m_rect_x || m_rect_x + m_rect_w <= pt->x) return false;
    if (pt->y < m_rect_y) return false;
    return pt->y < m_lines * m_line_height + m_rect_y;
}

// 0x002c36bc SliderEngine::ResetMotion
void SliderEngineCore::ResetMotion() {
    int32_t d = m_cur.y - m_press.y;
    m_target = d;
    if (m_dir != 0) d = -d;
    m_pos = 0;
    m_x70 = 0;
    m_x6c = 0;
    m_offset = 0;
    m_line_shift = 0;
    m_drag_base = 0;
    m_x64 = m_rect_x;
    m_velocity = (d * 0x14000) / 100;
}

// 0x002c372c SliderEngine::StartAnimation
int32_t SliderEngineCore::StartAnimation() {
    const uint32_t st = m_state;
    m_state = st & ~(kSliderReloading | kSliderReloadHeld);
    m_dir = m_cur.y < m_press.y ? 1 : 0;
    if ((st & kSliderAnimating) == 0 && (st & 0x41c) == 0 && (st & kSliderArmed) != 0) {
        m_sub_limit = 1;
        m_state = (st & ~(kSliderArmed | kSliderReloading | kSliderReloadHeld)) | kSliderAnimating | kSliderDragging;
        ResetMotion();
        m_phase = 1;
        m_sub = 1;
        m_tick = 0;
        m_tick_limit = kTickLimit;
    }
    return 0;
}

// 0x002c37bc SliderEngine::TouchScreenEvent
int32_t SliderEngineCore::TouchScreenEvent(int32_t type, const SliderPoint* pt) {
    if (m_count <= m_lines) return kSliderTouchNone;
    if (type == 4) {
        if ((m_state & (kSliderArmed | kSliderDragging | kSliderCoasting)) == 0) return kSliderTouchNone;
        if (m_move_count > 0) ++m_move_count;
        m_cur = *pt;
        const uint32_t st = m_state;
        if ((st & kSliderArmed) == 0) return kSliderTouchNone;
        if (st & 3) {
            m_state = st & ~kSliderArmed;
            return kSliderTouchNone;
        }
        if (Abs(m_cur.y - m_press.y) < kDragThreshold) return kSliderTouchNone;
        if (m_timer != 0) {
            KillTimer(m_timer);
            m_timer = 0;
        }
        StartAnimation();
        return kSliderTouchNone;
    }
    if (type == 5) {
        GetTime(&m_release_tv);
        TimevalDiff(&m_hold_tv, &m_press_tv, &m_release_tv);
        m_hold_us = (double)(int32_t)((uint32_t)m_hold_tv.tv_usec + (uint32_t)m_hold_tv.tv_sec * 1000000u);
        const uint32_t st = m_state;
        m_distance = Abs(m_press.y - m_cur.y);
        if ((st & (kSliderArmed | kSliderDragging | kSliderCoasting)) == 0) {
            m_move_count = 0;
            return kSliderTouchNone;
        }
        m_state = st & ~kSliderPressed;
        int32_t result = kSliderTouchNone;
        if (m_timer != 0) {
            if ((st & (kSliderDragging | kSliderCoasting)) == 0) {
                m_state = st & ~(kSliderPressed | kSliderArmed);
                KillTimer(m_timer);
                result = kSliderTouchTapTimer;
                m_timer = 0;
            }
        } else if ((st & (kSliderDragging | kSliderCoasting)) == 0) {
            m_state = st & ~(kSliderPressed | kSliderArmed);
            result = kSliderTouchTap;
        }
        m_move_count = 0;
        return result;
    }
    if (type == 3) {
        if (m_state & kSliderJumping) return kSliderTouchNone;
        if (!IsInside(pt)) return kSliderTouchNone;
        m_press = *pt;
        m_cur = *pt;
        m_first = *pt;
        GetTime(&m_press_tv);
        uint32_t st = (m_state & 0xffffff) | kSliderPressed;
        m_move_count = 1;
        m_state = st;
        if ((st & 0x1f) == 0) {
            st &= ~(kSliderArmed | kSliderEdgeHeld | 0x20000u);
            m_state = st;
            if (!IsInside(pt)) return kSliderTouchNone;
            m_state = st | kSliderArmed;
            if (m_timer != 0) KillTimer(m_timer);
            m_timer = StartTimer(kHoldTimerMs);
            return kSliderTouchNone;
        }
        if (st & (kSliderDragging | kSliderCoasting)) return kSliderTouchNone;
        // STOCK-QUIRK: kSliderJumping was rejected above, so this never runs.
        if ((st & kSliderJumping) == 0) return kSliderTouchNone;
        m_state = ((st & ~kSliderJumping) | kSliderArmed) & ~kSliderAnimating;
        StartAnimation();
        return kSliderTouchNone;
    }
    return kSliderTouchNone;
}

// No origin tag: ours, the drag-speed block DragWhole / DragWindow repeat.
// Sets the direction and velocity for distance and returns the step.
int32_t SliderEngineCore::StepVelocity(int32_t distance, int32_t dir) {
    int32_t v = (distance * 0x14000) / 100;
    const int32_t limit = (m_line_height - 1) << 10;
    m_dir = dir;
    m_velocity = v;
    if (v < 1024) {
        v = 1024;
        m_velocity = v;
    }
    if (v > limit) {
        v = limit;
        m_velocity = limit;
    }
    return (v + 512) / 1024;
}

// 0x002c3ac8 SliderEngine::CoastWhole
int32_t SliderEngineCore::CoastWhole() {
    const uint32_t st = m_state;
    const int32_t index = m_index;
    if (st & kSliderPressed) {
        // The finger came back: follow it again.
        m_state = (st & ~kSliderCoasting) | kSliderDragging;
        m_drag_base = m_pos;
        return DragWhole();
    }
    // STOCK-QUIRK: the 32-bit multiply wraps (stock 0x002c3ae8..0x002c3af4
    // is add/lsl, no overflow check), so a saturated INT_MAX fling from a
    // zero hold time decays to the minimum speed. Unsigned here to keep the
    // wrap defined on the host.
    int32_t v = (int32_t)((uint32_t)m_velocity * 850u) / 1000;
    int32_t step;
    if (v < kMinVelocity) {
        step = 15;
        v = kMinVelocity;
    } else if (v <= kMaxVelocity) {
        step = (v + 512) >> 10;
    } else {
        v = kMaxVelocity;
        step = 350;
    }
    m_velocity = v;
    const int32_t dir = m_dir;
    int32_t more = 1;
    if (dir == 0) {
        if (m_wrap == 0 && step + m_content_y > m_rect_y) {
            step = m_rect_y - m_content_y;
            more = 0;
        }
    } else if (dir == 1) {
        const int32_t content_h = m_count * m_line_height;
        const int32_t bottom = m_rect_y + m_rect_h;
        if (m_content_y - step + content_h < bottom) {
            step = m_content_y + content_h - bottom;
            more = 0;
        }
    }
    if (v == kMinVelocity) {
        const int32_t lh = m_line_height;
        const int32_t to_line = lh - Mod(Abs(m_pos), lh);
        if (step >= to_line) step = to_line;
    }
    if (dir == 0) {
        m_pos += step;
        m_offset += step;
        m_step = step;
    } else if (dir == 1) {
        m_pos -= step;
        m_offset -= step;
        m_step = -step;
    }
    UpdateLineShift();
    if (m_velocity > kMinVelocity) return more;
    if (m_wrap != 1) {
        if (index < 0) return more;
        if (m_count <= index + m_lines) return more;
    }
    if (Mod(m_pos, m_line_height) == 0) more = 0;
    return more;
}

// 0x002c3cbc SliderEngine::DragWhole
int32_t SliderEngineCore::DragWhole() {
    uint32_t st = m_state;
    uint32_t held;
    int32_t pos;
    int32_t target;
    int32_t lh;
    int32_t step;
    int32_t off;
    int32_t newpos;
    int32_t rem;
    m_step = 0;

    if (st & kSliderPressed) {
        pos = m_pos;
        if (st & kSliderTargetSet) {
            st &= ~kSliderTargetSet;
            m_drag_base = pos;
            m_state = st;
            target = pos;
        } else {
            target = m_drag_base;
        }
        target += m_cur.y - m_press.y;
        m_target = target;
        if (m_wrap == 0) {
            if (m_index == 0 && m_content_y > m_rect_y) {
                if (st & kSliderEdgeHeld) {
                    if (m_cur.y < m_press.y) {
                        st &= ~kSliderEdgeHeld;
                        m_state = st;
                    } else {
                        goto edge_hold;
                    }
                }
            } else if (m_index + m_lines > m_count && (st & kSliderEdgeHeld)) {
                if (m_cur.y <= m_press.y) goto edge_hold;
                st &= ~kSliderEdgeHeld;
                m_state = st;
            }
        }
        goto move;
    }

    if (st & kSliderTargetSet) {
        target = m_target;
        pos = m_pos;
        held = st & kSliderTargetSet;
        goto compare;
    }
    st = (st & 0xffffff) | kSliderTargetSet;
    m_state = st;
    lh = m_line_height;
    pos = m_pos;
    if (m_dir == 0) {
        if (m_target - pos <= 1) {
            m_target = pos;
            if (m_wrap != 1) goto snap;
            rem = Mod(pos, lh);
            m_target = rem <= lh / 2 ? pos - rem : pos + (lh - rem);
            goto move;
        }
        if (m_count <= m_index || m_index < 0) {
            if (m_wrap == 1) goto coast;
            m_target = pos;
            goto snap;
        }
        goto coast;
    }
    if (m_dir == 1) {
        if (pos - m_target <= 1) {
            m_target = pos;
            if (m_wrap != 1) goto snap;
            rem = Mod(Abs(pos), lh);
            m_target = rem > lh / 2 ? pos + rem - lh : pos + rem;
            goto move;
        }
        if (m_index + m_lines >= 0 && m_index + m_lines < m_count) goto coast;
        if (m_wrap == 1) goto coast;
        m_target = pos;
        goto snap;
    }
    target = m_target;
    goto move_loaded;

coast:
    m_state = (st & ~kSliderDragging) | kSliderCoasting;
    return CoastWhole();

edge_hold:
    // Pulled past an end: hold the list where it is.
    m_target = pos;
    m_drag_base = pos;
    m_press.y = m_cur.y;
    return 1;

snap:
    // Settle on the content edge when it is inside the rect, otherwise on
    // the nearest line (ties toward zero).
    if (m_content_y > m_rect_y) {
        m_target = pos + m_rect_y - m_content_y;
    } else if (m_count * lh + m_content_y < m_rect_y + m_rect_h) {
        m_target = pos + (m_rect_y + m_rect_h) - (m_count * lh + m_content_y);
    } else {
        rem = Mod(Abs(pos), lh);
        if (pos == 0) {
            m_target = pos;
        } else if (rem > lh / 2) {
            m_target = pos > 0 ? pos + lh - rem : pos + rem - lh;
        } else {
            m_target = pos > 0 ? pos - rem : pos + rem;
        }
    }
    goto move;

move:
    target = m_target;
move_loaded:
    held = st & kSliderTargetSet;
compare:
    lh = m_line_height;
    if (pos < target) {
        const int32_t dist = target - pos;
        st &= 0xffffff;
        if (!held && dist <= 0) return 1;
        step = StepVelocity(dist, 0);
        off = m_offset;
        if (m_wrap == 0) {
            int32_t a = 0;
            int32_t b = 0;
            if (off >= 0 && lh != 0) {
                a = -(off / lh);
                b = -((step + off) / lh);
            }
            if (m_content_y > m_rect_y && (b - a) + m_index < 0) {
                m_press.y = m_cur.y;
                rem = Mod(pos, lh);
                st |= kSliderEdgeHeld;
                if (rem != 0) step = lh - rem;
                m_state = st;
            }
        }
        goto apply_down;
    }
    if (pos > target) {
        const int32_t dist = pos - target;
        st &= 0xffffff;
        if (!held && dist <= 0) return 1;
        step = StepVelocity(dist, 1);
        off = m_offset;
        if (m_wrap == 0) {
            int32_t a = 0;
            int32_t b = 0;
            int32_t q;
            if (off <= 0 && lh != 0) {
                a = Abs(off - step) / lh;
                b = (-off) / lh;
            }
            if (a != b) {
                q = a - b + m_index;
            } else if (m_count * lh + m_content_y < m_rect_y + m_rect_h) {
                q = m_index;
            } else {
                q = 0;
            }
            if (q + m_lines > m_count) {
                m_press.y = m_cur.y;
                if (Mod(pos, lh) != 0) step = lh - Mod(Abs(pos), lh);
                st |= kSliderEdgeHeld;
                m_state = st;
            }
        }
        goto apply_up;
    }
    // On the target.
    if (!held) return 1;
    m_velocity = 1024;
    step = 1;
    off = m_offset;
    if (m_dir == 0) goto apply_down;
    if (m_dir == 1) goto apply_up;
    UpdateLineShift();
    return 1;

apply_down:
    newpos = pos + step;
    m_pos = newpos;
    m_offset = off + step;
    m_step = step;
    if (newpos < m_target) {
        UpdateLineShift();
        return 1;
    }
    m_offset = off + step + (m_target - newpos);
    m_step = m_target - pos;
    m_pos = m_target;
    {
        const int32_t more = (m_state & kSliderTargetSet) ? 0 : 1;
        UpdateLineShift();
        return more;
    }

apply_up:
    newpos = pos - step;
    m_pos = newpos;
    m_offset = off - step;
    m_step = -step;
    if (newpos > m_target) {
        UpdateLineShift();
        return 1;
    }
    m_offset = off - step + (newpos - m_target);
    m_step = m_target - pos;
    m_pos = m_target;
    {
        const int32_t more = (m_state & kSliderTargetSet) ? 0 : 1;
        UpdateLineShift();
        return more;
    }
}

// 0x002c43f0 SliderEngine::CoastWindow
int32_t SliderEngineCore::CoastWindow() {
    const uint32_t st = m_state;
    if (st & kSliderPressed) {
        m_state = (st & ~kSliderCoasting) | kSliderDragging;
        m_drag_base = m_pos;
        return DragWindow();
    }
    // STOCK-QUIRK: the 32-bit multiply wraps (stock 0x002c440c..0x002c4418
    // is add/lsl, no overflow check), so a saturated INT_MAX fling from a
    // zero hold time decays to the minimum speed. Unsigned here to keep the
    // wrap defined on the host.
    int32_t v = (int32_t)((uint32_t)m_velocity * 850u) / 1000;
    int32_t step;
    if (v < kMinVelocity) {
        step = 15;
        v = kMinVelocity;
    } else if (v <= kMaxVelocity) {
        step = (v + 512) >> 10;
    } else {
        v = kMaxVelocity;
        step = 350;
    }
    m_velocity = v;
    const int32_t dir = m_dir;
    int32_t more = 1;
    if (dir == 0) {
        if (m_wrap == 0) {
            const int32_t lh = m_line_height;
            int32_t first = m_index;
            if (lh != 0) first = Abs(step + m_content_y - m_rect_y) / lh + m_window_start;
            if (first < 0) {
                // Stop on the next line at the top.
                step = lh - Mod(Abs(m_pos), lh);
                more = 0;
            }
        }
    } else if (dir == 1) {
        if (m_wrap == 0 && m_index + m_lines >= m_count) {
            step = 0;
            more = 0;
        }
    }
    if (v == kMinVelocity) {
        const int32_t lh = m_line_height;
        const int32_t to_line = lh - Mod(Abs(m_pos), lh);
        if (step >= to_line) step = to_line;
    }
    const int32_t page = m_line_height * m_lines;
    if (dir == 0) {
        m_pos += step;
        m_offset += step;
        m_step = step;
        if (m_pos > page) {
            m_pos -= page;
            m_drag_base -= page;
            m_target -= page;
        }
    } else if (dir == 1) {
        m_pos -= step;
        m_offset -= step;
        m_step = -step;
        if (m_pos < -page) {
            m_pos += page;
            m_drag_base += page;
            m_target += page;
        }
    }
    UpdateLineShift();
    if (m_velocity > kMinVelocity) return more;
    if (m_wrap != 1) {
        if (m_index < 0) return more;
        if (m_count <= m_index + m_lines) return more;
    }
    if (Mod(m_pos, m_line_height) == 0) more = 0;
    return more;
}

// 0x002c468c SliderEngine::DragWindow
int32_t SliderEngineCore::DragWindow() {
    const int32_t lh = m_line_height;
    const int32_t lines = m_lines;
    const int32_t window_start = m_window_start;
    uint32_t st;
    uint32_t held;
    int32_t past_end;   // r8 at 0x2c46c4: visible lines left below the window
    int32_t pos;
    int32_t step;
    int32_t off;
    int32_t newpos;
    int32_t rem;
    int32_t more;
    int32_t page;
    m_step = 0;

    {
        int32_t below = 0;
        if (lh != 0) {
            m_index = window_start + Abs(m_content_y - m_rect_y) / lh;
            const int32_t span = m_content_y + (lines * lh - m_rect_y);
            below = span / lh;
            if (span % lh != 0 && m_content_y > m_rect_y - lines * lh) ++below;
        }
        past_end = (lines + window_start) - below;
    }

    st = m_state;
    if (st & kSliderPressed) {
        pos = m_pos;
        int32_t base;
        if (st & kSliderTargetSet) {
            st &= ~kSliderTargetSet;
            base = pos;
            m_drag_base = pos;
            m_state = st;
        } else {
            base = m_drag_base;
        }
        m_fling_velocity = Abs(m_cur.y - m_first.y) << 10;
        m_first.y = m_cur.y;
        m_target = base + (m_cur.y - m_press.y);
        if (m_wrap == 0) {
            if (past_end < 0) {
                if (st & kSliderEdgeHeld) {
                    if (m_cur.y < m_press.y) {
                        st &= ~kSliderEdgeHeld;
                        m_state = st;
                    } else {
                        goto edge_hold;
                    }
                }
            } else if (past_end + lines > m_count && (st & kSliderEdgeHeld)) {
                if (m_cur.y <= m_press.y) goto edge_hold;
                st &= ~kSliderEdgeHeld;
                m_state = st;
            }
        }
        goto move;
    }

    if (st & kSliderTargetSet) {
        pos = m_pos;
        held = st & kSliderTargetSet;
        goto compare;
    }
    st = (st & 0xffffff) | kSliderTargetSet;
    m_state = st;
    pos = m_pos;
    if (m_dir == 0) {
        if (m_target - pos <= 1) {
            m_target = pos;
            if (m_wrap != 1) goto snap_end;
            rem = Mod(pos, lh);
            m_target = rem <= lh / 2 ? pos - rem : pos + lh - rem;
            goto move;
        }
        if (m_count <= m_index + lines || m_index < 0) {
            if (m_wrap == 1) goto coast;
            m_target = pos;
            goto snap_end;
        }
        goto coast;
    }
    if (m_dir == 1) {
        if (pos - m_target <= 1) {
            m_target = pos;
            if (m_wrap != 1) goto snap_start;
            rem = Mod(Abs(pos), lh);
            m_target = rem <= lh / 2 ? pos + rem : pos + rem - lh;
            goto move;
        }
        if (m_index < 0 || m_count <= m_index + lines) {
            if (m_wrap == 1) goto coast;
            m_target = pos;
            goto snap_start;
        }
        goto coast;
    }
    goto move;

coast:
    m_state = (st & ~kSliderDragging) | kSliderCoasting;
    // A quick short flick (under 0.3 s, over 49 px) sets a minimum speed.
    if (m_hold_us <= 300000.0 && m_distance > 49) {
        // DEVIATION: the zero check and the clamp are ours. Stock divides
        // unchecked and ARM's vcvt saturates: a zero hold time (release in
        // the same microsecond) gives INT_MAX, and a negative one (the wall
        // clock stepped back) gives a negative speed that never wins below.
        // The division and cast are undefined behaviour on the host, so ours
        // saturates explicitly for a zero hold and clamps like vcvt otherwise.
        if (m_hold_us == 0.0) {
            m_fling_velocity = INT32_MAX;
        } else {
            const double v = (double)(m_distance * 1000) / m_hold_us * 358400.0;
            m_fling_velocity = v >= 2147483647.0 ? INT32_MAX : (v <= -2147483648.0 ? INT32_MIN : (int32_t)v);
        }
    }
    if (m_velocity < m_fling_velocity) m_velocity = m_fling_velocity;
    return CoastWindow();

edge_hold:
    m_target = pos;
    m_drag_base = pos;
    m_press.y = m_cur.y;
    return 1;

snap_end:
    // Settling after a downward drag.
    if (past_end < 0) {
        m_target = pos - Mod(Abs(pos), lh);
        goto move;
    }
    if (lines + m_index == m_count) {
        if (pos < 0) {
            rem = Mod(-pos, lh);
            if (rem != 0) m_target = pos + lh - rem;
            goto move;
        }
    } else if (lines + m_index > m_count) {
        m_target = pos + lh;
        goto move;
    }
    goto snap_nearest;

snap_start:
    // Settling after an upward drag.
    if (past_end < 0) {
        m_target = pos + Mod(Abs(pos), lh) - lh;
        goto move;
    }
    if (lines + m_index == m_count) {
        rem = Mod(Abs(pos), lh);
        if (rem != 0) m_target = pos + rem;
        goto move;
    }
    if (lines + m_index > m_count) {
        m_target = pos + lh;
        goto move;
    }
    goto snap_nearest;

snap_nearest:
    rem = Mod(Abs(pos), lh);
    if (pos != 0) {
        if (rem > lh / 2) {
            m_target = pos > 0 ? pos + lh - rem : pos + rem - lh;
        } else {
            m_target = pos > 0 ? pos - rem : pos + rem;
        }
    }
    goto move;

move:
    held = st & kSliderTargetSet;
compare:
    if (pos < m_target) {
        const int32_t dist = m_target - pos;
        st &= 0xffffff;
        if (!held && dist <= 0) return 1;
        step = StepVelocity(dist, 0);
        if (m_wrap == 0) {
            int32_t first_after = 0;
            if (lh != 0) first_after = (m_rect_y - lines * lh - (m_content_y + step)) / lh;
            if (lines + window_start + first_after < 0) {
                m_press.y = m_cur.y;
                rem = Mod(pos, lh);
                st |= kSliderEdgeHeld;
                if (rem != 0) step = lh - rem;
                m_state = st;
            }
        }
        goto apply_down;
    }
    if (pos > m_target) {
        const int32_t dist = pos - m_target;
        st &= 0xffffff;
        if (!held && dist <= 0) return 1;
        step = StepVelocity(dist, 1);
        if (m_wrap == 0) {
            int32_t last = 0;
            if (lh != 0) last = ((step - m_content_y) + (m_rect_y - lines * lh)) / lh;
            if (last + 2 * lines + window_start > m_count) {
                m_press.y = m_cur.y;
                if (Mod(pos, lh) != 0) step = lh - Mod(Abs(pos), lh);
                st |= kSliderEdgeHeld;
                m_state = st;
            }
        }
        goto apply_up;
    }
    if (!held) return 1;
    m_velocity = 1024;
    step = 1;
    if (m_dir == 0) goto apply_down;
    if (m_dir == 1) goto apply_up;
    UpdateLineShift();
    return 1;

apply_down:
    off = m_offset;
    newpos = pos + step;
    m_pos = newpos;
    m_offset = off + step;
    m_step = step;
    if (newpos < m_target) {
        more = 1;
    } else {
        m_offset = off + step + (m_target - newpos);
        m_step = m_target - pos;
        m_pos = m_target;
        newpos = m_target;
        more = (m_state & kSliderTargetSet) ? 0 : 1;
    }
    // Keep the position inside one page; the window slides instead.
    page = lines * lh;
    if (newpos > page) {
        m_pos = newpos - page;
        m_drag_base -= page;
        m_target -= page;
    }
    UpdateLineShift();
    return more;

apply_up:
    off = m_offset;
    newpos = pos - step;
    m_pos = newpos;
    m_offset = off - step;
    m_step = -step;
    if (newpos > m_target) {
        more = 1;
    } else {
        m_offset = off - step + (newpos - m_target);
        m_step = m_target - pos;
        m_pos = m_target;
        newpos = m_target;
        more = (m_state & kSliderTargetSet) ? 0 : 1;
    }
    page = lines * lh;
    if (newpos < -page) {
        m_pos = newpos + page;
        m_drag_base += page;
        m_target += page;
    }
    UpdateLineShift();
    return more;
}

// 0x002c4ec4 SliderEngine::StartJump
int32_t SliderEngineCore::StartJump(int32_t target) {
    const uint32_t old = m_state;
    uint32_t st = old & ~(kSliderReloading | kSliderReloadHeld);
    m_state = st;
    if (m_jump_pending && m_jump_cur != m_jump_target) {
        st = (old & ~(kSliderArmed | kSliderReloading | kSliderReloadHeld)) | kSliderAnimating | kSliderJumping;
        m_state = st;
        m_phase = 1;
        m_sub = 1;
        m_tick = 0;
        m_tick_limit = kTickLimit;
        m_jump_pending = false;
    }
    if ((st & 0x41c) == 0) {
        m_sub_limit = 1;
        m_state = (st & 0xffffff) | kSliderPressed;
        m_drag_base = m_pos;
        m_pos = 0;
        m_x64 = m_rect_x;
        m_x70 = 0;
        m_x6c = 0;
        m_offset = 0;
        m_line_shift = 0;
        m_target = 0;
        m_step = 0;
        m_snapped = true;
        m_jump_cur = target;
        m_jump_pending = true;
    }
    return 0;
}

// 0x002c4f88 SliderEngine::JumpWhole
int32_t SliderEngineCore::JumpWhole() {
    const uint32_t st = m_state;
    int32_t more;
    int32_t lh;
    int32_t rem;
    m_step = 0;
    if (st & kSliderPressed) {
        const int32_t total = m_jump_total;
        if (total == 0) {
            more = 1;
        } else {
            m_index = (m_jump_target * (m_count - m_lines)) / total;
            m_content_y = m_rect_y + ((m_lines - m_count) * m_line_height * m_jump_target) / total;
            more = 1;
        }
        if (m_snapped) return more;
    } else {
        lh = m_line_height;
        if ((st & kSliderTargetSet) == 0) m_state = (st & 0xffffff) | kSliderTargetSet;
        rem = Mod(Abs(m_content_y - m_rect_y), lh);
        more = rem;
        if (rem != 0) {
            m_dir = rem <= lh / 2 ? 0 : 1;
            m_snapped = false;
            more = 1;
        } else if (m_snapped) {
            return more;
        }
    }

    if (m_wrap == 1) return more;
    {
        const int32_t dir = m_dir;
        const int32_t y = m_content_y;
        const int32_t top = m_rect_y;
        int32_t step = 15;
        m_velocity = kMinVelocity;
        lh = m_line_height;
        if (dir == 0) {
            if (m_wrap == 0 && y + 15 > top) {
                step = top - y;
                more = 0;
            }
        } else if (dir == 1 && m_wrap == 0) {
            const int32_t bottom = m_rect_y + m_rect_h;
            if (y - 15 + m_count * lh < bottom) {
                step = y + m_count * lh - bottom;
                more = 0;
            }
        }
        rem = Mod(Abs(y - top), lh);
        if (rem > lh / 2) {
            if (lh - rem < step) step = lh - rem;
        } else if (rem < step) {
            step = rem;
        }
        if (dir == 1 || dir == 0) {
            const int32_t ny = dir == 1 ? y - step : y + step;
            m_content_y = ny;
            rem = Mod(Abs(ny - top), lh);
        }
        if (rem == 0) {
            m_snapped = true;
            more = 0;
        }
    }
    return more;
}

// 0x002c51f0 SliderEngine::JumpWindow
int32_t SliderEngineCore::JumpWindow() {
    uint32_t st = m_state;
    int32_t more;
    int32_t lh;
    int32_t rem;
    m_step = 0;
    if (st & kSliderPressed) {
        if (st & kSliderTargetSet) {
            st &= ~kSliderTargetSet;
            m_state = st;
        }
        const int32_t total = m_jump_total;
        if (total != 0) {
            if (m_jump_cur != m_jump_target) {
                m_step = ((m_count - m_lines) * m_line_height * (m_jump_cur - m_jump_target)) / total;
            }
            m_index = ((m_count - m_lines) * m_jump_target) / total;
        }
        m_jump_cur = m_jump_target;
        more = 1;
        if (m_snapped) return more;
    } else {
        lh = m_line_height;
        if ((st & kSliderTargetSet) == 0) m_state = (st & 0xffffff) | kSliderTargetSet;
        rem = Mod(Abs(m_content_y - m_rect_y), lh);
        more = rem;
        if (rem != 0) {
            m_dir = rem <= lh / 2 ? 0 : 1;
            m_snapped = false;
            more = 1;
        } else if (m_snapped) {
            return more;
        }
    }

    if (m_wrap == 1) return more;
    lh = m_line_height;
    rem = Mod(Abs(m_content_y - m_rect_y), lh);
    if (rem == 0) {
        m_step = 0;
        m_snapped = true;
        return 0;
    }
    m_velocity = kMinVelocity;
    if (rem > lh / 2) rem = lh - rem;
    if (rem >= 15) rem = 15;
    if (m_dir == 1) {
        m_step = -rem;
    } else if (m_dir == 0) {
        m_step = rem;
    }
    return more;
}

// 0x002c53c8 SliderEngine::NotifyPos
int32_t SliderEngineCore::NotifyPos(int32_t pos) {
    // DEVIATION: stock falls back to a C function pointer (+0x38..+0x4c,
    // one per callback) without a callback object; nothing sets them.
    if (!m_callback) return 0;
    return m_callback->OnSliderPos(pos);
}

// 0x002c540c SliderEngine::NotifyIndex
int32_t SliderEngineCore::NotifyIndex(int32_t index) {
    if (!m_callback) return 0;
    return m_callback->OnSliderIndex(index);
}

// 0x002c5450 SliderEngine::NotifyRefresh
int32_t SliderEngineCore::NotifyRefresh(int32_t arg) {
    if (!m_callback) return 0;
    return m_callback->OnSliderRefresh(arg);
}

// 0x002c5494 SliderEngine::ApplyWhole
void SliderEngineCore::ApplyWhole() {
    m_content_y += m_step;
    NotifyPos(m_content_y);
    NotifyRefresh(1);
    const int32_t d = m_content_y - m_rect_y;
    if (d > 0) {
        m_index = 0;
    } else if (d == 0) {
        m_index = m_window_start;
    } else if (m_line_height != 0) {
        m_index = m_window_start + (-d) / m_line_height;
    }
    if ((m_state & kSliderJumping) == 0) NotifyIndex(m_index);
}

// 0x002c5540 SliderEngine::RequestItems
int32_t SliderEngineCore::RequestItems(int32_t start, int32_t count, int32_t index) {
    if (!m_callback) return 0;
    return m_callback->OnSliderRequestItems(start, count, index);
}

// No origin tag: ours, the window size SetStartIndex / LoadAround /
// LoadCurrent compute: three pages around index, cut at both ends.
int32_t SliderEngineCore::CenteredLoadCount(int32_t index) const {
    int32_t n = 3 * m_lines;
    if (m_count <= index + m_lines) {
        n = 2 * m_lines;
    } else if (m_count <= index + 2 * m_lines) {
        n += m_count - (index + 2 * m_lines);
    }
    if (index - m_lines < 0) n += index - m_lines;
    return n;
}

// No origin tag: ours, the window size ApplyWindowJump / ApplyWindow
// request from start: three pages, cut at the end of the list.
int32_t SliderEngineCore::WindowLoadCount(int32_t start) const {
    const int32_t full = 3 * m_lines + start;
    if (start < 0) return m_count < full ? m_count : full;
    return m_count < full ? m_count - start : 3 * m_lines;
}

// No origin tag: ours, the tail ApplyWindowJump / ApplyWindow share.
void SliderEngineCore::RequestWindowAndNotify() {
    RequestItems(m_window_start, WindowLoadCount(m_window_start), m_index);
    NotifyPos(m_content_y);
    NotifyRefresh(1);
    if ((m_state & kSliderJumping) == 0) NotifyIndex(m_index);
}

// 0x002c5598 SliderEngine::LoadAround
int32_t SliderEngineCore::LoadAround(int32_t index) {
    if (index < 0 || index >= m_count) return 0;
    const int32_t first = index < m_count - m_lines ? index : m_count - m_lines;
    const int32_t result = RequestItems(first - m_lines, CenteredLoadCount(first), first);
    if (result != 0) return result;
    m_content_y = m_rect_y - m_lines * m_line_height;
    m_window_start = first - m_lines;
    m_index = first;
    NotifyPos(m_content_y);
    NotifyRefresh(1);
    if ((m_state & kSliderJumping) == 0) NotifyIndex(m_index);
    return result;
}

// 0x002c5670 SliderEngine::ApplyWindowJump
void SliderEngineCore::ApplyWindowJump() {
    const int32_t top = m_rect_y;
    const int32_t lines = m_lines;
    const int32_t lh = m_line_height;
    int32_t y = m_content_y + m_step;
    int32_t jt;
    int32_t jtotal;
    int32_t d;
    m_content_y = y;
    if (y < top) {
        const int32_t window_h = lh * 3 * lines;
        const int32_t bottom = m_rect_y + m_rect_h;
        if (y + window_h >= bottom) goto settle;
        if (m_index == m_count - lines + 1) goto settle;
        {
            const int32_t page = lh * lines;
            const int32_t start = lines + m_window_start;
            y += page;
            m_window_start = start;
            if (m_count < start + 2 * lines) m_window_start = m_count - 2 * lines;
            m_content_y = y;
            if (bottom <= window_h + y) goto settle;
            jtotal = m_jump_total;
            jt = m_jump_target;
            int32_t idx = m_index;
            if (jtotal != 0) {
                idx = (jt * (m_count - lines)) / jtotal;
                m_index = idx;
            }
            m_window_start = idx - lines;
            y = top - page;
            m_content_y = y;
            goto measure;
        }
    }
    {
        const int32_t page = lh * lines;
        y -= page;
        m_content_y = y;
        m_window_start -= lines;
        if (top <= y) {
            jtotal = m_jump_total;
            jt = m_jump_target;
            int32_t idx = m_index;
            if (jtotal != 0) {
                idx = (jt * (m_count - lines)) / jtotal;
                m_index = idx;
            }
            y = top - page;
            m_content_y = y;
            m_window_start = idx - lines;
            d = y - top;
            goto check;
        }
    }
settle:
    jt = m_jump_target;
    jtotal = m_jump_total;
measure:
    d = y - top;
check:
    if (d > 0) {
        m_index = m_window_start > 0 ? m_window_start - lines : 0;
    } else if (d == 0) {
        m_index = m_window_start;
    } else {
        int32_t idx = m_index;
        if (lh != 0) {
            idx = m_window_start + (-d) / lh;
            m_index = idx;
        }
        if (idx < 0) {
            m_index = 0;
            m_content_y = top - lines * lh;
            m_window_start = -lines;
        } else if (idx == 0) {
            if (jt == 0) {
                m_content_y = top - lines * lh;
                m_window_start = -lines;
            }
        } else if (idx >= m_count - lines && idx != m_count - lines + 1) {
            m_index = m_count - lines;
            m_content_y = top - lines * lh;
            m_window_start = m_count - lines - lines;
        }
    }
    if (jtotal == jt) {
        // Arrived: show the last page.
        m_index = m_count - lines;
        m_content_y = top - lh * lines;
        m_window_start = m_index - lines;
    }
    if (m_index < 0 || m_index >= m_count) return;
    RequestWindowAndNotify();
}

// 0x002c5958 SliderEngine::ApplyWindow
void SliderEngineCore::ApplyWindow() {
    const int32_t top = m_rect_y;
    const int32_t lines = m_lines;
    const int32_t lh = m_line_height;
    int32_t y = m_content_y + m_step;
    int32_t d;
    int32_t idx;
    m_content_y = y;
    if (y < top) {
        const int32_t window_h = lh * 3 * lines;
        const int32_t bottom = m_rect_y + m_rect_h;
        if (y + window_h < bottom && m_index != m_count - lines + 1) {
            const int32_t page = lh * lines;
            const int32_t start = lines + m_window_start;
            const int32_t end = start + 2 * lines;
            y += page;
            m_content_y = y;
            m_window_start = start;
            if (m_count < end) {
                y += (end - m_count) * lh;
                m_content_y = y;
                m_window_start = m_count - 2 * lines;
            }
            if (bottom > window_h + y) {
                idx = m_index;
                if (m_jump_total != 0) {
                    idx = (m_jump_target * (m_count - lines)) / m_jump_total;
                    m_index = idx;
                }
                m_window_start = idx - lines;
                y = top - page;
                m_content_y = y;
            }
        }
    } else {
        const int32_t page = lh * lines;
        const int32_t old_start = m_window_start;
        y -= page;
        m_content_y = y;
        m_window_start = old_start - lines;
        if (old_start - lines < -lines) {
            y += Abs(old_start) * lh;
            m_window_start = -lines;
            m_content_y = y;
        }
        if (top <= y) {
            idx = m_index;
            if (m_jump_total != 0) {
                idx = ((m_count - lines) * m_jump_target) / m_jump_total;
                m_index = idx;
            }
            m_window_start = idx - lines;
            y = top - page;
            m_content_y = y;
        }
    }

    d = y - top;
    if (d > 0) {
        if (m_window_start > 0) {
            idx = m_window_start - lines;
            m_index = idx;
            goto load;
        }
        goto from_top;
    }
    if (d == 0) {
        idx = m_window_start;
        m_index = idx;
        if (idx < 0) return;
        goto load;
    }
    idx = m_index;
    if (lh != 0) {
        idx = m_window_start + (-d) / lh;
        m_index = idx;
    }
    if (idx < 0) {
        if (idx != -1) m_content_y = idx * lh + y;
        goto from_top;
    }
    if (idx > m_count - lines) {
        if (idx != m_count - lines + 1) {
            idx = m_count - lines;
            m_index = idx;
        }
    }
    goto load;

from_top:
    idx = 0;
    m_index = 0;
    if (m_count <= 0) return;
    RequestWindowAndNotify();
    return;

load:
    if (idx < 0) return;
    if (m_count <= idx) return;
    RequestWindowAndNotify();
}

// 0x002c5c20 SliderEngine::Animate
int32_t SliderEngineCore::Animate() {
    uint32_t st = m_state;
    int32_t mode = m_mode;
    int32_t more = 0;
    if (st & kSliderDragging) {
        if (mode == 1) {
            more = DragWhole();
        } else if (mode == 0) {
            more = DragWindow();
        } else {
            goto finish;
        }
    } else if (st & kSliderCoasting) {
        if (mode == 1) {
            more = CoastWhole();
        } else if (mode == 0) {
            more = CoastWindow();
        } else {
            goto finish;
        }
    } else if (st & kSliderJumping) {
        if (mode == 1) {
            more = JumpWhole();
        } else if (mode == 0) {
            more = JumpWindow();
        } else {
            goto finish;
        }
    }

    mode = m_mode;
    if (mode == 1) {
        ApplyWhole();
    } else if (mode == 0) {
        if (m_state & kSliderJumping) {
            ApplyWindowJump();
        } else {
            ApplyWindow();
        }
    }
    if (more != 0) {
        if (m_tick == m_tick_limit) {
            m_phase = 1;
            m_sub = 1;
            m_tick = 0;
            m_tick_limit = kTickLimit;
        }
        return 0;
    }
    st = m_state;
    mode = m_mode;

finish:
    m_phase = m_phase == 1 ? 2 : 0;
    st &= ~(kSliderAnimating | kSliderJumping | kSliderDragging | kSliderCoasting);
    m_state = st;
    m_tick = 0;
    m_tick_limit = 0;
    m_sub_limit = 1;
    m_sub = 0;
    if (mode == 0) {
        LoadAround(m_index);
        st = m_state;
    }
    m_state = st | kSliderFinished;
    return 0;
}

// 0x002c5da8 SliderEngine::EndJump
int32_t SliderEngineCore::EndJump() {
    if (m_state & kSliderJumping) {
        Animate();
        m_state &= ~kSliderPressed;
    }
    return 0;
}

// 0x002c5df8 SliderEngine::LoadCurrent
int32_t SliderEngineCore::LoadCurrent() {
    int32_t result;
    if (m_mode != 0) {
        result = RequestItems(0, m_count, m_index);
    } else {
        if (m_index < 0 || m_index >= m_count) return 0;
        const int32_t first = m_index < m_count - m_lines ? m_index : m_count - m_lines;
        result = RequestItems(m_window_start, CenteredLoadCount(first), first);
    }
    if (result != 0) return result;
    if (m_mode == 0) m_content_y = m_rect_y - m_lines * m_line_height;
    NotifyPos(m_content_y);
    NotifyRefresh(1);
    if ((m_state & kSliderJumping) == 0) NotifyIndex(m_index);
    return result;
}

// 0x002c5f94 SliderEngine::Refresh
int32_t SliderEngineCore::Refresh() {
    const uint32_t st = m_state;
    if (st & 0x1f) return 0;
    if (m_lines * m_line_height <= 0 || m_lines >= m_count) return 0;
    if (st & kSliderReloading) return 0;
    m_state = (st & 0xffffff) | kSliderReloading | kSliderReloadHeld;
    const int32_t result = LoadCurrent();
    if (result == 0) m_state &= ~(kSliderReloading | kSliderReloadHeld);
    return result;
}

// 0x002c6080 SliderEngine::SetStartIndex
int32_t SliderEngineCore::SetStartIndex(int32_t index) {
    if (m_state & 0x1f) return 0;
    const int32_t lines = m_lines;
    if (lines * m_line_height <= 0 || lines >= m_count) return 0;
    int32_t first;
    if (index < 0) {
        if (index != -1) return 0;
        first = m_index;
    } else {
        if (m_count <= index) return 0;
        first = index < m_count - lines ? index : m_count - lines;
    }
    int32_t result;
    if (m_mode == 0) {
        result = RequestItems(first - lines, CenteredLoadCount(first), first);
    } else {
        result = RequestItems(0, m_count, first);
    }
    if (result != 0) return result;
    m_index = first;
    if (m_mode == 0) {
        m_window_start = first - m_lines;
        m_content_y = m_rect_y - m_lines * m_line_height;
    } else {
        m_content_y = m_rect_y - m_line_height * first;
    }
    NotifyPos(m_content_y);
    NotifyRefresh(1);
    if ((m_state & kSliderJumping) == 0) NotifyIndex(m_index);
    return result;
}

// 0x002c61e0 SliderEngine::NotifyHold
int32_t SliderEngineCore::NotifyHold(int32_t arg) {
    if (!m_callback) return 0;
    return m_callback->OnSliderHold(arg);
}

// 0x002c625c SliderEngine::NotifyStop
int32_t SliderEngineCore::NotifyStop(int32_t count, int32_t index) {
    if (!m_callback) return 0;
    return m_callback->OnSliderStop(count, index);
}

// 0x002c62ac SliderEngine::Finish
int32_t SliderEngineCore::Finish() {
    const uint32_t st = m_state;
    m_state = st & ~0x1cu;
    if (st & kSliderFinished) Refresh();
    m_state = 0;
    NotifyStop(m_count, m_index);
    ResetMotion();
    m_phase = 0;
    return 0;
}

// No origin tag: stock 0x002c62f8 (ListBase::OnRefresh's tail call) is not
// exported.
int32_t SliderEngineCore::Tick() {
    if (m_phase == 1) {
        if (m_sub_limit > m_sub) {
            ++m_sub;
            return m_phase;
        }
        m_sub = 1;
        ++m_tick;
        if (m_tick > m_tick_limit) return m_phase;
        Animate();
        return m_phase;
    }
    if (m_phase == 2) Finish();
    return m_phase;
}

// 0x002c6364 SliderEngine::Stop
int32_t SliderEngineCore::Stop() {
    uint32_t st = m_state;
    int32_t result = 0;
    if ((st & kSliderAnimating) == 0) {
        result = 0;
    } else if ((st & 0x1c) == 0) {
        // Animating between steps: finish on the next tick.
        m_phase = m_phase == 1 ? 2 : 0;
        st = (st & ~0x61cu) | kSliderFinished;
        m_state = st;
        m_tick = 0;
        m_tick_limit = 0;
        m_sub_limit = 1;
        m_sub = 0;
    } else {
        m_phase = 0;
        m_tick = 0;
        m_tick_limit = 0;
        m_sub = 0;
        m_state = 0;
        m_sub_limit = 1;
        NotifyStop(m_count, m_index);
        st = m_state;
        result = 1;
    }
    uint32_t cleared = st & ~3u;
    m_state = cleared;
    if (st & kSliderArmed) {
        cleared = st & ~(3u | kSliderArmed);
        m_state = cleared;
    }
    if (cleared & kSliderReloading) m_state = cleared & ~kSliderReloading;
    return result;
}

// 0x002c6418 SliderEngine::StopScroll
int32_t SliderEngineCore::StopScroll() {
    return Stop();
}

// 0x002c641c SliderEngine::JumpTo
int32_t SliderEngineCore::JumpTo(int32_t target, int32_t total) {
    m_jump_target = target;
    m_jump_total = total;
    if (m_state & 0xf) Stop();
    StartJump(target);
    return 0;
}

// No origin tag: stock SliderEngine::timerEvent (0x002c6224) is not
// exported; this is its body after the timer id check.
void SliderEngineCore::OnHoldTimer() {
    KillTimer(m_timer);
    NotifyHold(1);
    m_timer = 0;
}

} // namespace STDPlusLogicalControlLibrary
