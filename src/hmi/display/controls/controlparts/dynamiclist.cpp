// Stock source: display/controls/controlparts/dynamiclist.cpp
#include "display/controls/controlparts/dynamiclist.h"

#include "display/controls/controlbase/sliderengine.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/listdatasource.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/igdt/igdt_touch.h"
#include "service/osal/osal_api.h"

#define DYNAMICLIST_NULL_LOG(what, func, line)                                                    \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlparts/dynamiclist.cpp", func, line,         \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

namespace STDPlusLogicalControlLibrary {

namespace {
// Raw touch release (SliderEngine touch type 5) and IGDT touch press.
const int32_t kRawRelease = 5;
const uint32_t kIgdtPress = 1;
// Engine result: a tap (with or without the hold timer running).
const int32_t kTap = 2;
const int32_t kTapTimer = 3;
// Engine states that mean the list is moving (drag or coast).
const uint32_t kEngineMoving = 0xc;
// Width the engine's touch rect leaves for the scrollbar.
const int32_t kScrollbarWidth = 0x5d;

int32_t PosX(StaticList* list) { return list ? list->Moveable().GetRelaX() : 0; }
int32_t PosY(StaticList* list) { return list ? list->Moveable().GetRelaY() : 0; }
int32_t Width(StaticList* list) { return list ? list->GetWidth() : 0; }
int32_t Height(StaticList* list) { return list ? list->GetHeight() : 0; }
Scrollbar* ScrollBarOf(StaticList* list) { return list ? list->GetScrollBar() : 0; }
} // namespace

// 0x002cc5a0 DynamicList::DynamicList
DynamicList::DynamicList(StaticList* static_list, ListDataSource* data_source, int32_t offset)
    : ListBase(PosX(static_list), PosY(static_list), Width(static_list), Height(static_list),
               ScrollBarOf(static_list), new SliderEngine()),
      m_pos(0),
      m_start(-1),
      m_cursor(-1),
      m_actived(-1),
      m_static_list(static_list),
      m_data_source(data_source),
      m_pressed_touch_id(0),
      m_unknown98(0),
      m_caching(false),
      m_updating(false),
      m_cursor_pending(false),
      m_down_pending(false),
      m_up_pending(false),
      m_update_timer(0),
      m_update_pending(false),
      m_offset(offset) {
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("staticList", "DynamicList", 0x52);
    } else {
        // DEVIATION: stock __assert_fail("staticList->GetItemOriginalNum() ==
        // GetLineNumPerPage() * 3", ..., 0x54) aborts; ours logs and goes on.
        if (m_static_list->GetItemOriginalNum() != GetLineNumPerPage() * 3) {
            log_simple("ERROR", "DynamicList: staticList->GetItemOriginalNum() == GetLineNumPerPage() * 3 failed");
        }
        SetScrollBar(m_static_list->GetScrollBar());
    }
    SetItemNum(m_data_source ? m_data_source->GetItemCount() : 0, m_offset);
    SetStartIndexClamped(0);
    UpdateData();

    int32_t rect[4];
    rect[0] = GetAbsX();
    rect[1] = GetAbsY();
    rect[2] = GetWidth() - kScrollbarWidth;
    rect[3] = 0;
    if (m_static_list && m_static_list->GetLineHeight() != 0) {
        const int32_t lh = m_static_list->GetLineHeight();
        rect[3] = (GetHeight() / lh) * lh;
    }
    SliderEngine* engine = GetSliderEngine();
    if (!engine) {
        DYNAMICLIST_NULL_LOG("GetSliderEngine()", "DynamicList", 0x6d);
    } else {
        engine->Setup(GetLineNumPerPage(), 0, (int32_t)m_items.size(),
                      m_static_list ? m_static_list->GetLineHeight() : 0, 1, 0, rect, this);
    }

    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "DynamicList", 0x7a);
    } else {
        // The pool's height / range follow ours, not its own rows.
        disconnect(m_static_list, SIGNAL(SigDisplayedItemsChanged()), m_static_list,
                   SLOT(OnDisplayedItemsChanged()));
        disconnect(m_static_list, SIGNAL(SigUpdateListHeight()), m_static_list, SLOT(OnUpdateListHeight()));
    }
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("staticList", "DynamicList", 0x84);
    } else if (!m_static_list->GetScrollBar()) {
        DYNAMICLIST_NULL_LOG("staticList->GetScrollBar()", "DynamicList", 0x85);
    } else {
        Scrollbar* scrollbar = m_static_list->GetScrollBar();
        scrollbar->SetStep(m_static_list->GetLineHeight());
        disconnect(scrollbar, SIGNAL(SigStartlistindex(Item*, int32_t, int32_t)), m_static_list,
                   SLOT(OnStartIndexChanged(Item*, int32_t, int32_t)));
        connect(scrollbar, SIGNAL(SigStartlistindex(Item*, int32_t, int32_t)), this,
                SLOT(OnStartIndexChanged(Item*, int32_t, int32_t)));
    }
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "DynamicList", 0x8c);
    } else {
        for (int32_t i = 0; i < m_static_list->GetItemOriginalNum(); ++i) {
            Item* item = m_static_list->GetItem(i);
            if (!item) {
                DYNAMICLIST_NULL_LOG("m_staticList->GetItem(i)", "DynamicList", 0x90);
            } else {
                item->BindEventReceiver(this);
            }
        }
    }
    m_update_timer.setSingleShot(true);
    m_update_timer.stop();
    connect(&m_update_timer, SIGNAL(timeout()), this, SLOT(OnUpdateDataTimeOut()));
}

// 0x002c9cfc DynamicList::~DynamicList
DynamicList::~DynamicList() {
    if (m_static_list) {
        delete m_static_list;
        m_static_list = 0;
    }
}

// Name ours.
// 0x002c9e0c DynamicList::GetListEntireHeight
int32_t DynamicList::GetListEntireHeight() const {
    return GetLineHeight() * GetDisplayedItemCount();
}

// No origin tag: stock slot 0xf4 (0x002c9e44) is not exported.
int32_t DynamicList::GetLineCount() const {
    return GetDisplayedItemCount();
}

// No origin tag: stock slot 0xf8 (0x002c9e60) is not exported.
int32_t DynamicList::GetLineHeight() const {
    return m_static_list ? m_static_list->GetLineHeight() : 0;
}

// 0x002c9e88 DynamicList::UpdateList
void DynamicList::UpdateList() {
    if (!m_data_source) {
        DYNAMICLIST_NULL_LOG("m_dataSource", "UpdateList", 0xec);
    } else {
        SetItemNum(m_data_source->GetItemCount(), m_offset);
    }
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "UpdateList", 0xf0);
    } else {
        m_static_list->UpdateList();
    }
    UpdateData();
}

// No origin tag: stock slot 0x104 (0x002c9fb4) is not exported.
int32_t DynamicList::GetDisplayedItemCount() const {
    return (int32_t)m_items.size();
}

// Name ours.
// 0x002c9fd0 DynamicList::GetDataItem
Item* DynamicList::GetDataItem(int32_t idx) const {
    if (!m_static_list) return 0;
    if (idx < m_start) return 0;
    if (idx >= m_start + m_static_list->GetDisplayedItemCount()) return 0;
    return m_static_list->GetItem(idx - m_start);
}

// 0x002ca03c DynamicList::ScrollToInCaching
void DynamicList::ScrollToInCaching(int32_t pos) {
    m_pos = pos;
    Scrollbar* scrollbar = GetScrollBar();
    if (!scrollbar) {
        DYNAMICLIST_NULL_LOG("GetScrollBar()", "ScrollToInCaching", 0x12a);
        return;
    }
    if (scrollbar->GetStep() > 0) SetStartIndex(m_pos / scrollbar->GetStep());
}

// Pages the pool when the scroll leaves its middle page: before the first
// page, m_start moves back by the scrolled lines minus two pages (and the
// last page is rebound); past two pages it moves forward the same way (and
// the first page is rebound). The remaining rows follow on the next scroll
// update (OnScrollToUpdate).
// No origin tag: stock slot 0x108 (0x002ca128) is not exported.
void DynamicList::ScrollTo(int32_t pos) {
    const int32_t old_pos = m_pos;
    int32_t old_lines = GetLineHeight();
    if (old_lines != 0) old_lines = GetOffsetInCache() / GetLineHeight();
    m_pos = pos;
    const int32_t offset = GetOffsetInCache();
    const int32_t lines = GetLineNumPerPage();
    if (offset < 0 && m_start > 0) {
        int32_t start = 0;
        if (GetLineHeight() != 0) {
            start = m_start + (pos - old_pos) / GetLineHeight() - 2 * lines + old_lines;
            if (start < 0) start = 0;
        }
        SetStartIndexClamped(start);
        UpdateDataByMoveUp1();
    } else if (offset > 2 * GetLineHeight() * lines && m_start < GetDisplayedItemCount() - 3 * lines) {
        int32_t start = 0;
        if (GetLineHeight() != 0) {
            start = m_start + (offset - 2 * GetLineHeight() * lines) / GetLineHeight() + 2 * lines;
        }
        if (!m_caching && start > GetDisplayedItemCount() - 3 * lines) start = GetDisplayedItemCount() - 3 * lines;
        SetStartIndexClamped(start);
        UpdateDataByMoveDown1();
    }
    ListBase::ScrollTo(m_pos);
}

// 0x002ca3ec DynamicList::OnScrollToUpdate
void DynamicList::OnScrollToUpdate(int32_t startIndex) {
    (void)startIndex;
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "OnScrollToUpdate", 399);
        return;
    }
    m_static_list->OnScrollToUpdate(GetOffsetInCache());
    UpdateDataByMoveDown2();
    UpdateDataByMoveUp2();
    if (m_cursor_pending) {
        m_static_list->SetItemSelected(m_static_list->GetSelectedIndex());
        m_cursor_pending = false;
    }
}

// No origin tag: stock slot 0x10c (0x002ca4f4) is not exported.
void DynamicList::ScrollToItem(int32_t idx) {
    ScrollTo(GetLinePos(idx));
}

// Name ours.
// 0x002ca554 DynamicList::GetActivedItem
int32_t DynamicList::GetActivedItem() const {
    return m_actived;
}

// 0x002ca55c DynamicList::SetActivedItem
void DynamicList::SetActivedItem(int32_t idx) {
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "SetActivedItem", 499);
        return;
    }
    m_actived = idx;
    if (idx >= m_start && idx < m_start + m_static_list->GetDisplayedItemCount()) {
        m_static_list->SetCursorStartIndex(idx - m_start);
        return;
    }
    m_static_list->SetCursorStartIndex(-1);
}

// 0x002ca644 DynamicList::RREUpHandler
void DynamicList::RREUpHandler() {
    if (!m_static_list) return;
    if (m_cursor >= GetDisplayedItemCount() - 1) return;
    m_static_list->SelectNextRow();
    m_cursor = m_start + m_static_list->GetSelectedIndex();
    bool paged = false;
    // The cursor reached the pool's last row: page the pool forward.
    if (m_static_list->GetSelectedIndex() == m_static_list->GetDisplayedItemCount() - 1 &&
        m_cursor != GetDisplayedItemCount() - 1) {
        SetStartIndexClamped(m_start + GetLineNumPerPage() * 2);
        m_static_list->SetSelectedIndex(m_cursor - m_start);
        paged = true;
    }
    const int32_t top = GetLineHeight() != 0 ? m_pos / GetLineHeight() : 0;
    if (m_cursor < top + GetLineNumPerPage() &&
        m_static_list->IsOnTheView(m_static_list->GetSelectedIndex())) {
        m_static_list->SetItemSelected(m_static_list->GetSelectedIndex());
        return;
    }
    m_cursor_pending = true;
    SetScrollBarRefresh(true);
    ScrollToItem(m_start + m_static_list->GetSelectedIndex() + (1 - GetLineNumPerPage()));
    if (paged) UpdateData();
}

// 0x002ca86c DynamicList::RREDnHandler
void DynamicList::RREDnHandler() {
    if (!m_static_list) return;
    if (m_static_list->GetDisplayedItemCount() < 1) return;
    m_static_list->SelectPrevRow();
    m_cursor = m_start + m_static_list->GetSelectedIndex();
    bool paged = false;
    // The cursor reached the pool's first row: page the pool back.
    if (m_static_list->GetSelectedIndex() == 0 && m_cursor != 0) {
        SetStartIndexClamped(m_start - GetLineNumPerPage() * 2);
        m_static_list->SetSelectedIndex(m_cursor - m_start);
        paged = true;
    }
    const int32_t top = GetLineHeight() != 0 ? m_pos / GetLineHeight() : 0;
    if (top < m_cursor && m_static_list->IsOnTheView(m_static_list->GetSelectedIndex())) {
        m_static_list->SetItemSelected(m_static_list->GetSelectedIndex());
        return;
    }
    m_cursor_pending = true;
    SetScrollBarRefresh(true);
    ScrollToItem(m_start + m_static_list->GetSelectedIndex());
    if (paged) UpdateData();
}

// 0x002caa30 DynamicList::RREPushHandler
void DynamicList::RREPushHandler(int32_t key) {
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "RREPushHandler", 0x28d);
        return;
    }
    m_static_list->RREPushHandler(key);
}

// STOCK-QUIRK: with a pool cursor already set it calls UpdateList (slot
// 0x100), not a reselect.
// 0x002caac0 DynamicList::CaptureCursor
void DynamicList::CaptureCursor() {
    VCursorLogic* cursor = VCursorLogic::Instance();
    cursor->SetRREOp(this);
    if (!cursor->IsCursorShown()) {
        ClearCursor();
        return;
    }
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "CaptureCursor", 0x2a4);
        return;
    }
    if (m_static_list->GetSelectedIndex() == -1) {
        RREUpHandler();
    } else {
        UpdateList();
    }
}

// 0x002cac44 DynamicList::ClearCursor
void DynamicList::ClearCursor() {
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "ClearCursor", 0x2c3);
        return;
    }
    m_cursor = -1;
    m_static_list->ClearCursor();
}

// 0x002cace0 DynamicList::UpdateData
void DynamicList::UpdateData() {
    if (m_update_timer.isActive()) {
        m_update_pending = true;
        return;
    }
    m_update_timer.start();
    DoUpdateData();
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "UpdateData", 0x2dd);
        return;
    }
    if (GetDisplayedItemCount() != 0) m_static_list->SetItemSelected(m_static_list->GetSelectedIndex());
}

// 0x002cadd8 DynamicList::OnUpdateDataTimeOut
void DynamicList::OnUpdateDataTimeOut() {
    if (!m_update_pending) return;
    m_update_pending = false;
    DoUpdateData();
}

// No origin tag: ours, the loop body the rebinds share.
void DynamicList::BindRow(int32_t i, const char* func, int line) {
    if (!m_data_source) {
        DYNAMICLIST_NULL_LOG("m_dataSource", func, line);
        return;
    }
    m_data_source->BindDataToItem(i + m_start - m_offset, m_static_list->GetItem(i));
}

// 0x002cae00 DynamicList::DoUpdateData
void DynamicList::DoUpdateData() {
    m_updating = true;
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "DoUpdateData", 0x305);
    } else {
        for (int32_t i = 0; i < m_static_list->GetDisplayedItemCount(); ++i) BindRow(i, "DoUpdateData", 0x309);
    }
    // Stock calls vtable slot 0x1b0: 0x003bf35c, QMetaObject::activate(this,
    // &staticMetaObject, 2, 0), i.e. DynamicList's third signal SigBindDataFinish.
    emit SigBindDataFinish();
    m_updating = false;
    if (GetDisplayedItemCount() != 0) m_static_list->SetItemSelected(m_static_list->GetSelectedIndex());
}

// 0x002cafa0 DynamicList::UpdateDataByMoveDown1
void DynamicList::UpdateDataByMoveDown1() {
    m_updating = true;
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "UpdateDataByMoveDown1", 0x32d);
    } else {
        for (int32_t i = 0; i < m_static_list->GetLineNumPerPage(); ++i) BindRow(i, "UpdateDataByMoveDown1", 0x331);
    }
    m_down_pending = true;
    m_updating = false;
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "UpdateDataByMoveDown1", 0x33d);
        return;
    }
    m_static_list->SetItemSelected(m_static_list->GetSelectedIndex());
}

// 0x002cb17c DynamicList::UpdateDataByMoveDown2
void DynamicList::UpdateDataByMoveDown2() {
    if (!m_down_pending) return;
    m_updating = true;
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "UpdateDataByMoveDown2", 0x34f);
    } else {
        for (int32_t i = m_static_list->GetLineNumPerPage(); i < m_static_list->GetDisplayedItemCount(); ++i) {
            BindRow(i, "UpdateDataByMoveDown2", 0x353);
        }
    }
    m_down_pending = false;
    m_updating = false;
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "UpdateDataByMoveDown2", 0x360);
        return;
    }
    m_static_list->SetItemSelected(m_static_list->GetSelectedIndex());
}

// 0x002cb388 DynamicList::UpdateDataByMoveUp1
void DynamicList::UpdateDataByMoveUp1() {
    m_updating = true;
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "UpdateDataByMoveUp1", 0x370);
    } else {
        const int32_t last = m_static_list->GetDisplayedItemCount() - 1;
        for (int32_t i = last; i > last - m_static_list->GetLineNumPerPage(); --i) {
            BindRow(i, "UpdateDataByMoveUp1", 0x374);
        }
    }
    m_up_pending = true;
    m_updating = false;
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "UpdateDataByMoveUp1", 0x381);
        return;
    }
    m_static_list->SetItemSelected(m_static_list->GetSelectedIndex());
}

// 0x002cb588 DynamicList::UpdateDataByMoveUp2
void DynamicList::UpdateDataByMoveUp2() {
    if (!m_up_pending) return;
    m_updating = true;
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "UpdateDataByMoveUp2", 0x393);
    } else {
        for (int32_t i = m_static_list->GetDisplayedItemCount() - 1 - m_static_list->GetLineNumPerPage(); i >= 0;
             --i) {
            BindRow(i, "UpdateDataByMoveUp2", 0x397);
        }
    }
    m_up_pending = false;
    m_updating = false;
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "UpdateDataByMoveUp2", 0x3a4);
        return;
    }
    m_static_list->SetItemSelected(m_static_list->GetSelectedIndex());
}

// Name ours.
// 0x002cb810 DynamicList::SetStartIndexClamped
void DynamicList::SetStartIndexClamped(int32_t start) {
    if (!m_caching) {
        const int32_t last = GetDisplayedItemCount() - GetLineNumPerPage() * 3;
        if (start > last) start = last;
    }
    if (start < 0) start = 0;
    if (m_start != start) m_start = start;
}

// Stock: the IgdtTouchable interface entry; ours is the ItemBase virtual.
// 0x002cb8f4 DynamicList::IgdtTouchScreenHandler
bool DynamicList::IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev) {
    if (!ev) return false;
    if (!m_static_list) return false;
    if (ev->type == kIgdtPress) m_pressed_touch_id = touch_id;
    return m_static_list->IgdtTouchScreenHandler(touch_id, ev);
}

// 0x002cb940 DynamicList::TouchScreenEvent
void DynamicList::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    SliderEngine* engine = GetSliderEngine();
    bool handled = false;
    if (engine) {
        SliderPoint pt;
        pt.x = x;
        pt.y = y;
        const int32_t result = engine->TouchScreenEvent(type, &pt);
        if (result == kTap || result == kTapTimer) {
            OnSliderTap();
            handled = true;
        } else if (result != 0) {
            handled = true;
        }
    }
    if (!handled) {
        if (!GetSliderEngine()) {
            DYNAMICLIST_NULL_LOG("GetSliderEngine()", "TouchScreenEvent", 0x4d7);
        } else {
            // STOCK-QUIRK: stock reads the engine state and drops it.
            (void)GetSliderEngine()->GetState();
        }
    }
    if (type == kRawRelease) m_pressed_touch_id = (uint32_t)-1;
}

// No origin tag: ours (stock inlines it in 0x002cba60 / 0x002cbd30).
int32_t DynamicList::FindPoolRow(const Item* item) const {
    int32_t i = 0;
    for (; i < m_static_list->GetDisplayedItemCount(); ++i) {
        ItemBase* row = m_static_list->GetItem(i);
        const ComplexControl* complex = dynamic_cast<const ComplexControl*>(row);
        if (complex) {
            const ItemContainer& children = complex->GetChildren();
            for (ItemContainer::const_iterator it = children.begin(); it != children.end(); ++it) {
                if (*it == item) return i;
                const ComplexControl* nested = dynamic_cast<const ComplexControl*>(*it);
                if (nested && ListItemContains(nested, item)) return i;
            }
        }
        if (row == item) break;
    }
    return i;
}

// 0x002cba60 DynamicList::OnClicked
void DynamicList::OnClicked(Item* item, int32_t x, int32_t y, int32_t pressType) {
    (void)x;
    (void)y;
    SliderEngine* engine = GetSliderEngine();
    if (engine) {
        // Snap the list to the nearest line first.
        engine->Stop();
        const int32_t lh = GetLineHeight();
        if (lh != 0) {
            if (m_pos % lh > lh / 2) {
                GetSliderEngine()->SetStartIndex(m_pos / lh + 1);
            } else {
                GetSliderEngine()->SetStartIndex(m_pos / lh);
            }
        }
    }
    int32_t row = 0;
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "OnClicked", 0x522);
    } else {
        row = FindPoolRow(item);
    }
    emit SigItemClicked(item, row + m_start - m_offset, pressType);
}

// 0x002cbd30 DynamicList::OnLongPress
void DynamicList::OnLongPress(Item* item, int32_t x, int32_t y) {
    (void)x;
    (void)y;
    int32_t row = 0;
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "OnLongPress", 0x541);
    } else {
        row = FindPoolRow(item);
    }
    emit SigItemLongPress(item, row + m_start - m_offset);
}

// The scrollbar moved (type 0: dragged, else released): a drag scrolls
// directly, a release snaps the engine to the nearest line. In caching
// mode the scrollbar is synced first and a drag goes through
// ScrollToInCaching.
// 0x002cbef8 DynamicList::OnStartIndexChanged
void DynamicList::OnStartIndexChanged(Item* item, int32_t startIndex, int32_t type) {
    (void)item;
    SliderEngine* engine = GetSliderEngine();
    if (!engine) {
        DYNAMICLIST_NULL_LOG("sliderEngine", "OnStartIndexChanged", 0x561);
    } else if (engine->GetState() & kEngineMoving) {
        engine->Stop();
    }
    if (!m_caching) {
        if (type == 0) {
            if (!m_static_list) {
                DYNAMICLIST_NULL_LOG("m_staticList", "OnStartIndexChanged", 0x5ae);
            } else {
                StaticList::ResetCursorCounter();
            }
            ScrollTo(startIndex);
            return;
        }
        const int32_t lh = GetLineHeight();
        if (lh == 0) return;
        if (startIndex % lh <= lh / 2) {
            if (!engine) {
                DYNAMICLIST_NULL_LOG("sliderEngine", "OnStartIndexChanged", 0x5c1);
                return;
            }
            engine->SetStartIndex(startIndex / lh);
            return;
        }
        if (!engine) {
            DYNAMICLIST_NULL_LOG("sliderEngine", "OnStartIndexChanged", 0x5bd);
            return;
        }
        engine->SetStartIndex(startIndex / lh + 1);
        return;
    }

    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "OnStartIndexChanged", 0x57a);
    } else if (!m_static_list->GetScrollBar()) {
        DYNAMICLIST_NULL_LOG("m_staticList->GetScrollBar()", "OnStartIndexChanged", 0x57b);
    } else {
        m_static_list->GetScrollBar()->SetStartIndex(startIndex);
    }
    if (type == 0) {
        if (!m_static_list) {
            DYNAMICLIST_NULL_LOG("m_staticList", "OnStartIndexChanged", 0x586);
        } else {
            StaticList::ResetCursorCounter();
        }
        ScrollToInCaching(startIndex);
        return;
    }
    const int32_t lh = GetLineHeight();
    if (lh == 0) return;
    if (!engine) {
        DYNAMICLIST_NULL_LOG("sliderEngine", "OnStartIndexChanged", 0x595);
        return;
    }
    if (startIndex % lh > lh / 2) {
        engine->SetStartIndex(startIndex / lh + 1);
    } else {
        engine->SetStartIndex(startIndex / lh);
    }
}

// Stock slot 0x9c (0x002cc3b8, no decompile export): stop the update timer.
void DynamicList::OnStop() {
    if (m_update_timer.isActive()) m_update_timer.stop();
}

// Stock slot 0xa0 (0x002cc3cc, no decompile export): forward to the pool.
void DynamicList::OnPause() {
    if (m_static_list) m_static_list->OnPause();
}

// 0x002cc318 DynamicList::BindEventReceiver
void DynamicList::BindEventReceiver(QObject* receiver) {
    if (!m_static_list) {
        DYNAMICLIST_NULL_LOG("m_staticList", "BindEventReceiver", 0x5d4);
    } else {
        m_static_list->BindEventReceiver(receiver);
    }
    const ItemContainer& children = GetChildren();
    for (ItemContainer::const_iterator it = children.begin(); it != children.end(); ++it) {
        (*it)->BindEventReceiver(receiver);
    }
    ItemBase::BindEventReceiver(receiver);
}

// 0x002cc3ec DynamicList::SetItemNum
void DynamicList::SetItemNum(int32_t count, int32_t offset) {
    int32_t n = count + offset;
    m_offset = offset;
    m_items.clear();
    int32_t i = 0;
    if (n != 0) {
        m_items.insert(m_items.begin(), (size_t)n, 0);
        for (; i < n; ++i) {
            if (GetLineNumPerPage() * 3 <= i) break;
            if (!m_static_list) {
                DYNAMICLIST_NULL_LOG("m_staticList", "SetItemNum", 0x43f);
            } else {
                m_static_list->RestoreItem(i, false);
            }
        }
    }
    while (n < GetLineNumPerPage() * 3) {
        if (!m_static_list) {
            DYNAMICLIST_NULL_LOG("m_staticList", "SetItemNum", 1099);
        } else {
            m_static_list->RemoveItem(n, false);
        }
        ++n;
    }
    emit SigDisplayedItemsChanged();
}

} // namespace STDPlusLogicalControlLibrary
