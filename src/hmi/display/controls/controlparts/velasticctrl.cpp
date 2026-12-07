// Stock source: display/controls/controlparts/velasticctrl.cpp
#include "display/controls/controlparts/velasticctrl.h"

#include "display/controls/list_math.h"
#include "service/osal/osal_api.h"

#define ELASTIC_NULL_LOG(what, func, line)                                                        \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlparts/velasticctrl.cpp", func, line,        \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

#define ELASTIC_CHECK_LOG(what, func, line)                                                        \
    do {                                                                                           \
        log_simple("ERROR", " ==== HMI ==== ERROR: The result of %s is false !! (%s ->: %d)", what, \
                   func, line);                                                                    \
        printlog(3, "ERROR", "display/controls/controlparts/velasticctrl.cpp", func, line,         \
                 " ==== HMI ==== ERROR: The result of %s is false !! (%s ->: %d)", what, func,      \
                 line);                                                                            \
    } while (0)

namespace STDPlusLogicalControlLibrary {

namespace {

const int32_t kTimerMs = 40;
const int32_t kPageWidth = 800;
const int32_t kFirstMoveSlop = 0x14;
const char kIndexValid[] = "(m_pImpl_->m_iIndex >= 0) && (m_pImpl_->m_iIndex < this->GetCount())";

int32_t Abs(int32_t v) {
    return v < 0 ? -v : v;
}

int32_t ItemCentreX(ItemBase* item) {
    return item->Moveable().GetRelaX() + (item->GetWidth() >> 1);
}

} // namespace

// 0x002e5364 VElasticCtrl::VElasticCtrl
VElasticCtrl::VElasticCtrl(int32_t x, int32_t y, int32_t w, int32_t h, int32_t margin, uint32_t move_id,
                           const std::vector<ItemBase*>& items)
    : ItemBase(x, y, w, h, move_id, 0),
      m_drag_timer(0),
      m_adjust_timer(0),
      m_adjust_count(0),
      m_delta(0),
      m_factor(200),
      m_items(items),
      m_press_x(0),
      m_cur_x(0),
      m_last_x(0),
      m_index_set(false),
      m_first_move(false),
      m_touch_disabled(false),
      m_shifting(false),
      m_index(0),
      m_margin(margin) {
    m_drag_timer.setInterval(kTimerMs);
    m_adjust_timer.setInterval(kTimerMs);
    // DEVIATION: stock's for_each calls SetParent on a NULL page (and
    // faults); ours skips it.
    for (size_t i = 0; i < m_items.size(); ++i) {
        if (m_items[i]) m_items[i]->SetParent(this);
    }
    connect(&m_drag_timer, "2timeout()", this, "1OnDragging()");
    connect(&m_adjust_timer, "2timeout()", this, "1OnAdjusting()");
    // Re-applies each page's scene position (origin + this control's
    // displacement) through its move group.
    const std::vector<ItemBase*> pages = m_items;
    for (size_t i = 0; i < pages.size(); ++i) {
        if (!pages[i]) {
            ELASTIC_NULL_LOG("iconitem", "VElasticCtrl", 0xa5);
            continue;
        }
        // GetOrigX() + this control's displacement is the page's slot 0x80
        // (0x002d11c4: origin x plus the parent's displacement).
        pages[i]->Moveable().SetX(pages[i]->GetOrigX() + GetDisplacementX());
    }
}

// 0x002e407c VElasticCtrl::~VElasticCtrl
VElasticCtrl::~VElasticCtrl() {}

// 0x002e42cc VElasticCtrl::getShiftingState
bool VElasticCtrl::getShiftingState() const {
    return m_shifting;
}

// 0x002e4350 VElasticCtrl::GetCount
int32_t VElasticCtrl::GetCount() const {
    return (int32_t)m_items.size();
}

// 0x002e45e0 VElasticCtrl::GetIndex
int32_t VElasticCtrl::GetIndex() const {
    return m_index;
}

// 0x002e4668 VElasticCtrl::SetIndex
void VElasticCtrl::SetIndex(int32_t index) {
    index = ClampToCount(index, GetCount());
    if (index == m_index) return;
    m_index = index;
    emit SigIndexChanged(index);
    m_index_set = true;
    m_adjust_timer.start();
}

// STOCK-QUIRK: the pages' relative x goes to the absolute SetX (slot 0x38);
// the same thing while the control sits at x 0, as the presets bar does.
// 0x002e4744 VElasticCtrl::SetTunerIndex
void VElasticCtrl::SetTunerIndex(int32_t index) {
    const std::vector<ItemBase*> pages = m_items;
    for (size_t i = 0; i < pages.size(); ++i) {
        if (!pages[i]) {
            ELASTIC_NULL_LOG("it", "SetTunerIndex", 0x16c);
            continue;
        }
        pages[i]->SetX(pages[i]->Moveable().GetRelaX() + (m_index - index) * kPageWidth);
    }
    SetIndex(index);
}

// 0x002e4960 VElasticCtrl::GetFactor
int32_t VElasticCtrl::GetFactor() const {
    return m_factor;
}

// 0x002e49e4 VElasticCtrl::SetFactor
void VElasticCtrl::SetFactor(int32_t factor) {
    if (factor < 1) factor = 1;
    if (factor == m_factor) return;
    m_factor = factor;
    emit SigFactorChanged(factor);
}

// 0x002e4a88 VElasticCtrl::IsDragging
bool VElasticCtrl::IsDragging() const {
    return m_drag_timer.isActive() && m_delta != 0;
}

// 0x002e4bb8 VElasticCtrl::IsAdjusting
bool VElasticCtrl::IsAdjusting() const {
    return IsDragging() || m_adjust_timer.isActive();
}

// No origin tag: stock's centre of the control is inline.
int32_t VElasticCtrl::CentreX() const {
    return Moveable().GetRelaX() + (GetWidth() >> 1);
}

// No origin tag: stock checkShifting (0x002e43e4) is not exported.
void VElasticCtrl::checkShifting() {
    const int32_t centre = CentreX();
    if (m_index < 0 || m_index >= GetCount()) {
        ELASTIC_CHECK_LOG(kIndexValid, "checkShifting", 0xdd);
        m_shifting = false;
        return;
    }
    ItemBase* item = m_items[m_index];
    if (!item) {
        ELASTIC_NULL_LOG("it", "CheckingItem", 0x58);
    } else {
        const int32_t d = centre - ItemCentreX(item);
        if (d != 0) {
            m_shifting = Abs(d) < kPageWidth;
            return;
        }
    }
    m_adjust_timer.stop();
    m_delta = 0;
    m_adjust_count = 0;
    m_shifting = false;
}

// The drag timer: records the finger's travel per tick; once the finger
// rests, checks the current page.
// 0x002e4be0 VElasticCtrl::OnDragging
void VElasticCtrl::OnDragging() {
    const int32_t prev = m_last_x;
    m_last_x = m_cur_x;
    m_delta = m_cur_x - prev;
    if (m_delta != 0) return;
    checkShifting();
}

// No origin tag: ours, the snap stock repeats in 0x002e4c8c.
void VElasticCtrl::SnapTo(int32_t i) {
    m_adjust_timer.stop();
    m_delta = 0;
    m_adjust_count = 0;
    m_index = i;
    emit SigIndexChanged(i);
}

// The easing timer: steps all pages towards centring the target page. When
// SetIndex did not pick it and the current page is half a width or more
// away, the target is the first other page within half a width (or one
// already centred, which ends easing there).
// 0x002e4c8c VElasticCtrl::OnAdjusting
void VElasticCtrl::OnAdjusting() {
    const int32_t centre = CentreX();
    ++m_adjust_count;
    if (m_index < 0 || m_index >= GetCount()) {
        ELASTIC_CHECK_LOG(kIndexValid, "OnAdjusting", 0x1c4);
        m_shifting = false;
        return;
    }
    ItemBase* item = m_items[m_index];
    if (!item) {
        ELASTIC_NULL_LOG("it", "CheckingItem", 0x58);
        m_adjust_timer.stop();
        m_delta = 0;
        m_adjust_count = 0;
        m_shifting = false;
        return;
    }
    int32_t d = centre - ItemCentreX(item);
    if (d == 0) {
        m_adjust_timer.stop();
        m_delta = 0;
        m_adjust_count = 0;
        m_shifting = false;
        return;
    }
    const int32_t ad = Abs(d);
    m_shifting = ad < kPageWidth;
    if (!m_index_set && ad >= (GetWidth() >> 1)) {
        for (int32_t i = 0; i < GetCount(); ++i) {
            if (i == m_index) continue;
            ItemBase* other = m_items[i];
            if (!other) {
                ELASTIC_NULL_LOG("it", "CheckingItem", 0x58);
                SnapTo(i);
                return;
            }
            const int32_t di = centre - ItemCentreX(other);
            if (di == 0) {
                SnapTo(i);
                return;
            }
            d = di;
            if (Abs(di) < (GetWidth() >> 1)) break;
        }
    }
    int32_t mv = ElasticAdjustStep(d, m_adjust_count, m_factor, m_delta);
    ItemBase* front = m_items.front();
    ItemBase* back = m_items.back();
    if (!front) {
        ELASTIC_NULL_LOG("m_pImpl_->m_Items.front()", "OnAdjusting", 0x1e8);
    } else if (!back) {
        ELASTIC_NULL_LOG("m_pImpl_->m_Items.back()", "OnAdjusting", 0x1e9);
    } else {
        mv = ElasticClampShift(mv, front->Moveable().GetRelaX(), back->Moveable().GetRelaX(), back->GetWidth(),
                               Moveable().GetRelaX(), GetWidth(), m_margin);
    }
    m_delta = mv;
    const std::vector<ItemBase*> pages = m_items;
    for (size_t i = 0; i < pages.size(); ++i) {
        if (!pages[i]) {
            ELASTIC_NULL_LOG("it", "OnAdjusting", 0x1f1);
            continue;
        }
        pages[i]->Moveable().SetX(mv + pages[i]->Moveable().GetRelaX());
    }
}

// DEVIATION: stock moves the vector's end back without checking for an
// empty list; ours leaves an empty list alone.
// 0x002e52b4 VElasticCtrl::ReMoveLastPage
bool VElasticCtrl::ReMoveLastPage() {
    if (!m_items.empty()) m_items.pop_back();
    return true;
}

// No origin tag: stock slot 0x9c (0x002e5348) is not exported.
void VElasticCtrl::StopDragging() {
    if (m_drag_timer.isActive()) m_drag_timer.stop();
}

// STOCK-QUIRK: a press outside the control still arms the drag timer and
// the 20 px first-move slop; it only records no start positions, so later
// moves are ignored.
// 0x002e5688 VElasticCtrl::TouchScreenEvent
void VElasticCtrl::TouchScreenEvent(int32_t x, int32_t y, int32_t type) {
    if (m_touch_disabled) return;
    if (type == 4) {
        if (m_first_move && Abs(m_press_x - x) < kFirstMoveSlop) return;
        const int32_t n = (int32_t)m_start_x.size();
        m_first_move = false;
        if (n < 1) return;
        if (GetCount() != n) return;
        int32_t dx = x - m_press_x;
        m_cur_x = x;
        ItemBase* back = m_items.back();
        if (!back) {
            ELASTIC_NULL_LOG("m_pImpl_->m_Items.back()", "TouchScreenEvent", 0x124);
        } else {
            dx = ElasticClampShift(dx, m_start_x[0], m_start_x[n - 1], back->GetWidth(), Moveable().GetRelaX(),
                                   GetWidth(), m_margin);
        }
        for (int32_t i = 0; i < n; ++i) {
            if (!m_items[i]) {
                ELASTIC_NULL_LOG("m_pImpl_->m_Items[i]", "TouchScreenEvent", 299);
                continue;
            }
            m_items[i]->Moveable().SetX(dx + m_start_x[i]);
        }
        return;
    }
    if (type == 5) {
        m_start_x.clear();
        m_drag_timer.stop();
        m_adjust_timer.start();
        return;
    }
    if (type != 3) return;
    if (!m_start_x.empty()) return;
    m_first_move = true;
    m_adjust_timer.stop();
    m_delta = 0;
    m_adjust_count = 0;
    m_index_set = false;
    m_drag_timer.start();
    const int32_t ax = GetAbsX();
    const int32_t ay = GetAbsY();
    if (x < ax || x > ax + GetWidth() - 1 || y < ay || y > ay + GetHeight() - 1) return;
    m_press_x = x;
    m_cur_x = x;
    m_last_x = x;
    const std::vector<ItemBase*> pages = m_items;
    for (size_t i = 0; i < pages.size(); ++i) {
        if (!pages[i]) {
            ELASTIC_NULL_LOG("it", "TouchScreenEvent", 0x109);
            continue;
        }
        m_start_x.push_back(pages[i]->Moveable().GetRelaX());
    }
}

// No origin tag: the ScreenTouchable thunk (0x002e5680) into TouchScreenEvent.
void VElasticCtrl::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    TouchScreenEvent(x, y, type);
}

} // namespace STDPlusLogicalControlLibrary
