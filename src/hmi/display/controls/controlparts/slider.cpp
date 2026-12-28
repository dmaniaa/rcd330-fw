// Stock source: display/controls/controlparts/slider.cpp
#include "display/controls/controlparts/slider.h"

#include "display/igdt/igdt_touch.h"
#include "service/osal/osal_api.h"

#define SLIDER_NULL_LOG(what, func, line)                                                         \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlparts/slider.cpp", func, line,              \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

namespace STDPlusLogicalControlLibrary {

namespace {
// Finger position minus the value point at the press (0x00a0f570 in stock:
// one pair shared by every slider, as only one finger drags at a time).
int32_t s_grab_x = 0;
int32_t s_grab_y = 0;
} // namespace

// 0x002e0b6c Slider::Slider
Slider::Slider(ItemBase* movable, uint32_t touch_id, int32_t x, int32_t y, int32_t w, int32_t h)
    : ItemBase(0, 0, 0, 0, 0, 0),
      m_min_x(x),
      m_max_x(x + w),
      m_min_y(y),
      m_max_y(y + h),
      m_off_x(0),
      m_off_y(0),
      m_touch_id(touch_id),
      m_movable(movable),
      m_move_count(0),
      m_locked(false) {
    MoveTo(0, 0);
}

// 0x002e07e8 Slider::~Slider
Slider::~Slider() {
    if (!m_movable) {
        SLIDER_NULL_LOG("m_MovableItem", "~Slider", 0x48);
    } else {
        delete m_movable;
    }
}

// No origin tag: stock slot +0xa4 (0x002e0990) is not a separate function
// in the decompilation export.
void Slider::SetRange(int32_t x, int32_t y, int32_t w, int32_t h) {
    m_min_x = x;
    m_max_x = x + w;
    m_min_y = y;
    m_max_y = y + h;
}

// No origin tag: stock slot +0xa8 (0x002e09b0), not exported.
void Slider::GetRange(int32_t* x, int32_t* y, int32_t* w, int32_t* h) const {
    if (x) *x = m_min_x;
    if (y) *y = m_min_y;
    if (w) *w = m_max_x - m_min_x;
    if (h) *h = m_max_y - m_min_y;
}

// Stock slot +0xac (not exported): sets movable anchor offset from value point.
void Slider::SetOffset(int32_t off_x, int32_t off_y) {
    m_off_x = off_x;
    m_off_y = off_y;
    MoveTo(Moveable().GetRelaX(), Moveable().GetRelaY());
}

// STOCK-QUIRK: out-of-range values clamp to min or to max itself, so the
// point can sit at max_x although the range is documented as [x, x + w).
// 0x002e0a5c Slider::MoveTo
void Slider::MoveTo(int32_t x, int32_t y) {
    const int32_t cx = x < m_min_x ? m_min_x : (x < m_max_x ? x : m_max_x);
    const int32_t cy = y < m_min_y ? m_min_y : (y < m_max_y ? y : m_max_y);
    Moveable().SetPos(cx, cy);
    if (!m_movable) {
        SLIDER_NULL_LOG("m_MovableItem", "MoveTo", 0xae);
    } else {
        m_movable->SetX(cx - m_off_x);
        m_movable->SetY(cy - m_off_y);
    }
    emit SigValueChanged(cx - m_min_x, cy - m_min_y);
}

// DEVIATION: on a move stock first reads the raw tslib snapshot
// (VDisplayTask +0x14 -> VMultiTouch +0x60) and ignores the move when the
// first finger is already released; ours keeps no raw snapshot and handles
// every move.
// No origin tag: stock slot +0xb0 (0x002e0e3c, the ScreenTouchable
// handler) is not exported.
bool Slider::IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev) {
    if (m_touch_id != touch_id || !ev) return false;
    const uint32_t action = ev->type & 0xffu;
    // The movable shows pressed / released; a cancelled move is not passed on.
    if (m_movable && ((int32_t)ev->type >= 0 || action == IGDT_TOUCH_RELEASE)) {
        m_movable->IgdtTouchScreenHandler(touch_id, ev);
    }
    switch (action) {
    case IGDT_TOUCH_MOVE:
        if (!m_locked) MoveTo(ev->x - s_grab_x, ev->y - s_grab_y);
        emit SigSliding(this, Moveable().GetRelaX(), Moveable().GetRelaY());
        ++m_move_count;
        break;
    case IGDT_TOUCH_PRESS:
        s_grab_x = ev->x - Moveable().GetRelaX();
        s_grab_y = ev->y - Moveable().GetRelaY();
        emit SigStartSliding(this, Moveable().GetRelaX(), Moveable().GetRelaY());
        break;
    case IGDT_TOUCH_RELEASE:
        if (!m_locked) MoveTo(ev->x - s_grab_x, ev->y - s_grab_y);
        emit SigEndSliding(this, Moveable().GetRelaX(), Moveable().GetRelaY());
        break;
    default:
        break;
    }
    return true;
}

// No origin tag: stock slot +0xb8 (0x002e0c64), not exported.
void Slider::SetValue(int32_t x, int32_t y) {
    MoveTo(x + m_min_x, y + m_min_y);
}

// 0x002e0c88 Slider::GetValue
void Slider::GetValue(int32_t* x, int32_t* y) const {
    if (x) *x = Moveable().GetRelaX() - m_min_x;
    if (y) *y = Moveable().GetRelaY() - m_min_y;
}

// 0x002e0ce0 Slider::GetValueRange
void Slider::GetValueRange(int32_t* w, int32_t* h) const {
    GetRange(0, 0, w, h);
}

// 0x002e0d0c Slider::SetAxisValue
void Slider::SetAxisValue(int axis, int32_t value) {
    int32_t x = 0;
    int32_t y = 0;
    GetValue(&x, &y);
    if (axis == 0) {
        SetValue(value, y);
    } else if (axis == 1) {
        SetValue(x, value);
    }
}

// 0x002e0dd8 Slider::GetAxisRange
int32_t Slider::GetAxisRange(int axis) const {
    int32_t w = 0;
    int32_t h = 0;
    GetValueRange(&w, &h);
    if (axis == 0) return w;
    if (axis == 1) return h;
    return -1;
}

// 0x002e0e24 Slider::GetMoveCount
int32_t Slider::GetMoveCount() const {
    return m_move_count;
}

// 0x002e0e2c Slider::SetMoveCount
void Slider::SetMoveCount(int32_t count) {
    m_move_count = count;
}

// 0x002e10a4 Slider::SetLocked
void Slider::SetLocked(bool locked) {
    m_locked = locked;
}

// PushBack (0x002e10ac), the offset setter (0x002e0a00),
// and GetAxisValue (0x002e0d8c) have no Tuner or Setup caller. Setup uses Scrollbar.

} // namespace STDPlusLogicalControlLibrary
