// Stock source: display/controls/controlparts/staticlist.cpp
#include "display/controls/controlparts/staticlist.h"

#include <algorithm>

#include "display/controls/controlbase/igdtbuttonbase.h"
#include "display/controls/controlbase/listelem.h"
#include "display/controls/controlbase/sliderengine.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/list_math.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/igdt/igdt_touch.h"
#include "service/osal/osal_api.h"

#define STATICLIST_NULL_LOG(what, func, line)                                                     \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlparts/staticlist.cpp", func, line,          \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

namespace STDPlusLogicalControlLibrary {

namespace {
// Pending cursor moves (0x00a0f56c, shared by every StaticList): a knob
// step or push raises it, each scroll update lowers it; a touch on a row
// clears it. While it is 0 a scroll that takes the cursor row off the view
// clears the cursor.
int32_t s_cursor_counter = 0;

// Element types: 13 for the station-list rows (move group 0x4010134b), 1
// for the 758-pixel wide rows, 0 otherwise.
const uint32_t kStationRowsGroup = 0x4010134b;
const int32_t kWideRowWidth = 0x2f6;

// Knob key codes VCursorLogic passes to RREPushHandler.
const int32_t kKeyPress = 3;

// Simulated touch types for a knob push (IgdtButtonBase::TouchEventHandler).
const uint32_t kTouchPress = 1;
const uint32_t kTouchRelease = 3;
const uint32_t kTouchReleaseOutside = 0x80000003u;

// Element type of the header rows Dn scrolls into view.
const int32_t kHeaderRowType = 10;

// The owner check of stock's IgdtTouchable interface (0x002c817c): the
// item's touch group is touch_id (and not 0), recursing through
// ComplexControl rows such as VWithAssociateCtrl and VExpandButtonCtrl.
IgdtButtonBase* TouchableOwning(ItemBase* item, uint32_t touch_id) {
    if (IgdtButtonBase* button = dynamic_cast<IgdtButtonBase*>(item)) {
        if (button->GetTouchId() != 0 && button->GetTouchId() == touch_id) return button;
    }
    if (ComplexControl* complex = dynamic_cast<ComplexControl*>(item)) {
        const ItemContainer& children = complex->GetChildren();
        for (ItemContainer::const_iterator it = children.begin(); it != children.end(); ++it) {
            if (IgdtButtonBase* found = TouchableOwning(*it, touch_id)) return found;
        }
    }
    return 0;
}

IgdtButtonBase* FirstTouchableButton(ItemBase* item) {
    if (IgdtButtonBase* button = dynamic_cast<IgdtButtonBase*>(item)) return button;
    if (ComplexControl* complex = dynamic_cast<ComplexControl*>(item)) {
        const ItemContainer& children = complex->GetChildren();
        for (ItemContainer::const_iterator it = children.begin(); it != children.end(); ++it) {
            if (IgdtButtonBase* found = FirstTouchableButton(*it)) return found;
        }
    }
    return 0;
}
} // namespace

// Name ours; stock unrolls the recursion several levels deep.
// 0x002ccd68 ListItemContains
bool ListItemContains(const ComplexControl* control, const ItemBase* item) {
    const ItemContainer& children = control->GetChildren();
    for (ItemContainer::const_iterator it = children.begin(); it != children.end(); ++it) {
        if (*it == item) return true;
        const ComplexControl* nested = dynamic_cast<const ComplexControl*>(*it);
        if (nested && ListItemContains(nested, item)) return true;
    }
    return false;
}

// 0x002d49a0 StaticList::StaticList
StaticList::StaticList(int32_t x, int32_t y, int32_t w, int32_t h, const ItemContainer& items, Scrollbar* scrollbar,
                       uint32_t move_id, uint32_t scroll_group, int32_t line_height, int32_t item_gap, bool is_dyn)
    : ListBase(x, y, w, h, scrollbar),
      m_move_id(move_id),
      m_scroll_group(move_id),
      m_scroll_group2(scroll_group),
      m_list_scrollbar(scrollbar),
      m_scroll(0),
      m_selected(-1),
      m_cursor_start(-1),
      m_pressed_touch_id(0),
      m_item_gap(item_gap),
      m_line_height(line_height),
      m_clicked(-1) {
    // DEVIATION: stock __assert_fail("(1) == isDyn", ..., 0xf8) aborts; ours
    // logs and builds the list anyway.
    if (!is_dyn) {
        log_simple("ERROR", "StaticList: (1) == isDyn failed (%s ->: %d)", "StaticList", 0xf8);
    }
    Init(items, move_id, scroll_group, true);
    UpdateList();
}

// 0x002d4e30 StaticList::StaticList
StaticList::StaticList(int32_t x, int32_t y, int32_t w, int32_t h, const ItemContainer& items, Scrollbar* scrollbar,
                       uint32_t move_id, uint32_t scroll_group, int32_t line_height, int32_t item_gap)
    : ListBase(x, y, w, h, scrollbar, new SliderEngine()),
      m_move_id(move_id),
      m_scroll_group(move_id),
      m_scroll_group2(scroll_group),
      m_list_scrollbar(scrollbar),
      m_scroll(0),
      m_selected(-1),
      m_cursor_start(-1),
      m_pressed_touch_id(0),
      m_item_gap(item_gap),
      m_line_height(line_height),
      m_clicked(-1) {
    Init(items, move_id, scroll_group, false);
    if (m_list_scrollbar) {
        m_list_scrollbar->SetRange(GetListEntireHeight(), GetHeight());
        m_list_scrollbar->SetStep(m_line_height);
        connect(m_list_scrollbar, SIGNAL(SigStartlistindex(Item*, int32_t, int32_t)), this,
                SLOT(OnStartIndexChanged(Item*, int32_t, int32_t)));
    }
    // The engine scrolls whole lines over the list rect minus the scrollbar
    // strip (0x5d px), mode 1 (whole list), no wrap.
    int32_t rect[4];
    rect[0] = GetAbsX();
    rect[1] = GetAbsY();
    rect[2] = GetWidth() - 0x5d;
    rect[3] = m_line_height == 0 ? 1 : m_line_height * (GetHeight() / m_line_height);
    if (SliderEngine* engine = GetSliderEngine()) {
        const int32_t lines = m_line_height == 0 ? 1 : GetHeight() / m_line_height;
        engine->Setup(lines, 0, (int32_t)m_displayed.size(), m_line_height, 1, 0, rect, this);
    }
    SetScrollBar(m_list_scrollbar);
    UpdateList();
}

// No origin tag: ours, the element setup both constructors share.
void StaticList::Init(const ItemContainer& items, uint32_t move_id, uint32_t scroll_group, bool from_dyn_ctor) {
    (void)scroll_group;
    SetMoveId(move_id);
    AdjustButtonTouchAreas(items);
    for (ItemContainer::const_iterator it = items.begin(); it != items.end(); ++it) {
        ItemBase* item = *it;
        ListElem* elem = dynamic_cast<ListElem*>(item);
        AddChild(item);
        if (!elem) {
            int32_t type = 0;
            if (from_dyn_ctor && move_id == kStationRowsGroup) {
                type = 0xd;
            } else if (GetWidth() == kWideRowWidth) {
                type = 1;
            }
            elem = new ListElem(item, type);
        }
        m_original.push_back(elem);
        elem->SetVisibility(true);
        elem->SetSelected(false);
        if (m_list_scrollbar) {
            connect(m_list_scrollbar, SIGNAL(SigScrollBarDisplayed(bool)), elem, SLOT(OnScrollBarDisplayed(bool)));
        }
    }
    m_displayed = m_original;
}

// 0x002d299c StaticList::~StaticList
StaticList::~StaticList() {
    for (size_t i = 0; i < m_original.size(); ++i) delete m_original[i];
    m_original.clear();
    m_displayed.clear();
}

// 0x002d3bc4 StaticList::AdjustButtonTouchAreas
void StaticList::AdjustButtonTouchAreas(const ItemContainer& items) {
    for (size_t i = 1; i < items.size(); ++i) {
        IgdtButton* upper = dynamic_cast<IgdtButton*>(items[i - 1]);
        IgdtButton* lower = dynamic_cast<IgdtButton*>(items[i]);
        if (!upper || !lower) continue;
        // STOCK-QUIRK: SetTouchArea takes absolute coordinates; stock passes
        // the relative ones (the items have no parent yet, so they agree).
        upper->SetTouchArea(upper->Moveable().GetRelaX(), upper->Moveable().GetRelaY(), upper->GetWidth(),
                            upper->GetHeight() - 2);
        lower->SetTouchArea(lower->Moveable().GetRelaX(), lower->Moveable().GetRelaY() + 2, lower->GetWidth(),
                            lower->GetHeight());
    }
}

// No origin tag: ours, the snapshot of ListElem's virtuals list_math works on.
void StaticList::Rows(const std::vector<ListElem*>& elems, std::vector<ListRowGeom>* rows) const {
    rows->resize(elems.size());
    for (size_t i = 0; i < elems.size(); ++i) {
        ListRowGeom& r = (*rows)[i];
        const ListElem* e = elems[i];
        r.type = e->GetType();
        r.w = e->GetWidth();
        r.h = e->GetHeight();
        r.visible = e->IsItemVisible();
    }
}

// No origin tag: ours, the filter loop of RemoveItem / RestoreItem.
void StaticList::RebuildDisplayed() {
    m_displayed.clear();
    for (size_t i = 0; i < m_original.size(); ++i) {
        if (m_original[i]->IsItemVisible()) m_displayed.push_back(m_original[i]);
    }
}

// No origin tag: ours (std::find over the original elements).
int32_t StaticList::OriginalIndexOf(const ListElem* elem) const {
    return (int32_t)(std::find(m_original.begin(), m_original.end(), elem) - m_original.begin());
}

// DEVIATION: stock reads m_OriginalItems[idx] unchecked (the cursor
// indices can be set from outside); ours answers NULL out of range, which
// no displayed element matches.
// No origin tag: ours.
ListElem* StaticList::OriginalAt(int32_t idx) const {
    if (idx < 0 || idx >= (int32_t)m_original.size()) return 0;
    return m_original[idx];
}

// No origin tag: ours (std::find over the displayed elements).
int32_t StaticList::DisplayedIndexOf(const ListElem* elem) const {
    return (int32_t)(std::find(m_displayed.begin(), m_displayed.end(), elem) - m_displayed.begin());
}

// First selectable displayed element at or after `from`; size() for none.
// 0x002d5dd4 StaticList::GetNextSelectable
int32_t StaticList::NextSelectable(int32_t from) const {
    for (int32_t i = from; i < (int32_t)m_displayed.size(); ++i) {
        if (m_displayed[i]->IsSelectable()) return i;
    }
    return (int32_t)m_displayed.size();
}

// Last selectable displayed element before `before`; -1 for none.
// 0x002d5e9c StaticList::GetNextSelectable
int32_t StaticList::PrevSelectable(int32_t before) const {
    for (int32_t i = before - 1; i >= 0; --i) {
        if (m_displayed[i]->IsSelectable()) return i;
    }
    return -1;
}

// 0x002d2f58 StaticList::GetListEntireHeight
int32_t StaticList::GetListEntireHeight() const {
    std::vector<ListRowGeom> rows;
    Rows(m_displayed, &rows);
    return rows.empty() ? 0 : StaticListEntireHeight(&rows[0], (int)rows.size(), m_item_gap);
}

// No origin tag: stock slot 0xf4 (0x002d2f0c) is not exported.
int32_t StaticList::GetLineCount() const {
    if (m_line_height == 0) return 1;
    return GetListEntireHeight() / m_line_height;
}

// No origin tag: stock slot 0xf8 (0x002d2f48) is not exported.
int32_t StaticList::GetLineHeight() const {
    return m_line_height;
}

// No origin tag: stock slot 0x104 (0x002d2d08) is not exported.
int32_t StaticList::GetDisplayedItemCount() const {
    return (int32_t)m_displayed.size();
}

// No origin tag: stock slot 0x17c (0x002d2d1c) is not exported.
int32_t StaticList::GetItemOriginalNum() const {
    return (int32_t)m_original.size();
}

// No origin tag: stock slot 0x108 (0x002d2d38) is not exported.
void StaticList::ScrollTo(int32_t pos) {
    m_scroll = pos;
    ListBase::ScrollTo(pos);
}

// No origin tag: stock slot 0x168 (0x002d2d40) is not exported.
void StaticList::OnScrollToUpdate(int32_t startIndex) {
    m_scroll = startIndex;
    ApplyScroll(startIndex);
}

// No origin tag: stock slot 0x10c (0x002d2ed8) is not exported.
void StaticList::ScrollToItem(int32_t idx) {
    ScrollTo(GetItemY(idx < 0 ? 0 : idx));
}

// 0x002d2d58 StaticList::ApplyScroll
void StaticList::ApplyScroll(int32_t pos) {
    hmi_wrapper_igdt_set_y(m_scroll_group, (int16_t)-pos);
    hmi_wrapper_igdt_set_y(m_scroll_group2, (int16_t)pos);
    if (m_selected != -1 && !IsOnTheView(m_selected) && s_cursor_counter == 0) {
        VCursorLogic::Instance()->ClearCursor(true);
    }
    if (s_cursor_counter > 0) --s_cursor_counter;
}

// 0x002d3050 StaticList::GetItemY
int32_t StaticList::GetItemY(int32_t idx) const {
    // DEVIATION: stock __assert_fail("idx >= 0 && idx < GetItemOriginalNum()",
    // ..., 0x4b7) aborts (an empty list reaches it from UpdateList); ours
    // logs and answers 0.
    if (idx < 0 || idx >= GetItemOriginalNum()) {
        log_simple("ERROR", "StaticList: idx >= 0 && idx < GetItemOriginalNum() failed (%s ->: %d)", "GetItemY",
                   0x4b7);
        return 0;
    }
    std::vector<ListRowGeom> rows;
    Rows(m_original, &rows);
    return StaticListItemY(&rows[0], (int)rows.size(), idx, m_item_gap);
}

// 0x002d31b8 StaticList::GetFirstItemIteratorOnView
int32_t StaticList::GetFirstItemIteratorOnView() const {
    std::vector<ListRowGeom> rows;
    Rows(m_displayed, &rows);
    return rows.empty() ? 0 : StaticListFirstOnView(&rows[0], (int)rows.size(), m_scroll, m_item_gap);
}

// 0x002d32bc StaticList::GetLastItemIteratorOnView
int32_t StaticList::GetLastItemIteratorOnView() const {
    const int32_t first = GetFirstItemIteratorOnView();
    std::vector<ListRowGeom> rows;
    Rows(m_displayed, &rows);
    return rows.empty() ? 0 : StaticListLastOnView(&rows[0], (int)rows.size(), first, GetHeight(), m_item_gap);
}

// 0x002d34b8 StaticList::IsOnTheView
bool StaticList::IsOnTheView(int32_t idx) const {
    if (idx < 0 || idx >= GetItemOriginalNum()) return false;
    if (!m_original[idx]->IsItemVisible()) return false;
    return StaticListIsOnTheView(GetItemY(idx), m_scroll, GetHeight(), m_item_gap);
}

// No origin tag: stock slot 0x198 (0x002d3410) is not exported.
int32_t StaticList::GetDisplayedIndex(const ItemBase* item) const {
    for (size_t i = 0; i < m_displayed.size(); ++i) {
        if (m_displayed[i]->GetItem() == item) return (int32_t)i;
    }
    return 0;
}

// No origin tag: stock slot 0x19c (0x002d3464) is not exported.
int32_t StaticList::GetOriginalIndex(const ItemBase* item) const {
    for (size_t i = 0; i < m_original.size(); ++i) {
        if (m_original[i]->GetItem() == item) return (int32_t)i;
    }
    return 0;
}

// 0x002d3b8c StaticList::GetItem
ItemBase* StaticList::GetItem(int32_t idx) const {
    if (idx < 0 || idx >= (int32_t)m_original.size()) return 0;
    return m_original[idx]->GetItem();
}

// 0x002d39dc StaticList::SetItemSelected
void StaticList::SetItemSelected(int32_t idx) {
    for (int32_t i = 0; i < GetItemOriginalNum(); ++i) {
        ItemBase* item = GetItem(i);
        if (!item) {
            STATICLIST_NULL_LOG("GetItem(i)", "SetItemSelected", 0x6c5);
        } else if (i != idx && item->IsSelected()) {
            item->SetSelected(false);
        }
    }
    if (idx < 0 || idx >= GetItemOriginalNum()) {
        m_selected = -1;
        return;
    }
    ItemBase* item = GetItem(idx);
    if (item) item->SetSelected(true);
    m_selected = idx;
}

// 0x002d3b68 StaticList::SetCursorStartIndex
void StaticList::SetCursorStartIndex(int32_t idx) {
    m_cursor_start = idx;
}

// 0x002d3d4c StaticList::ResetCursorCounter
void StaticList::ResetCursorCounter() {
    s_cursor_counter = 0;
}

// 0x002d3d60 StaticList::SetSelectedIndex
void StaticList::SetSelectedIndex(int32_t idx) {
    m_selected = idx;
}

// 0x002d3d70 StaticList::RestoreAllItems
void StaticList::RestoreAllItems(bool update) {
    for (size_t i = 0; i < m_original.size(); ++i) m_original[i]->SetVisibility(true);
    m_displayed = m_original;
    if (update) UpdateList();
}

// DEVIATION: stock indexes m_OriginalItems[idx] unchecked; ours ignores an
// out-of-range idx (logged as the NULL element).
// 0x002d3dd0 StaticList::RemoveItem
void StaticList::RemoveItem(int32_t idx, bool update) {
    if (idx < 0 || idx >= GetItemOriginalNum()) {
        STATICLIST_NULL_LOG("m_OriginalItems[idx]", "RemoveItem", 0x3f1);
    } else {
        m_original[idx]->SetVisibility(false);
    }
    if (m_selected == idx) VCursorLogic::Instance()->ClearCursor(true);
    RebuildDisplayed();
    if (update) UpdateList();
}

// DEVIATION: as RemoveItem, an out-of-range idx is ignored.
// 0x002d3fd8 StaticList::RestoreItem
void StaticList::RestoreItem(int32_t idx, bool update) {
    if (idx < 0 || idx >= GetItemOriginalNum()) {
        STATICLIST_NULL_LOG("m_OriginalItems[idx]", "RestoreItem", 0x3cd);
    } else {
        m_original[idx]->SetVisibility(true);
    }
    RebuildDisplayed();
    if (update) UpdateList();
}

// Setup uses plain and select buttons. Stock also checks whether the last visible line is a
// VExpandButtonCtrl (typeinfo 0x00917240) whose expanded part (+0x60) is
// shown and, if so, scrolls one more line. That control is not ported, so
// the cast always fails here and only stock's "eb == NULL" log remains
// (emitted, as in stock, whenever the last visible line is the page's last
// line).
// 0x002d4564 StaticList::UpdateList
void StaticList::UpdateList() {
    std::vector<ListRowGeom> rows;
    Rows(m_displayed, &rows);
    if (!rows.empty()) {
        std::vector<int> xs(rows.size()), ys(rows.size());
        StaticListLayout(&rows[0], (int)rows.size(), m_item_gap, &xs[0], &ys[0]);
        for (size_t i = 0; i < m_displayed.size(); ++i) m_displayed[i]->MoveTo(xs[i], ys[i]);
    }
    emit SigUpdateListHeight();
    ScrollTo(m_scroll);
    if (m_selected != -1) SetItemSelected(m_selected);

    const int32_t entire = GetListEntireHeight();
    if (entire < GetHeight()) {
        ScrollToItem(0);
    } else if (!m_displayed.empty()) {
        int32_t pos = 0;
        if (StaticListEndScroll(entire, GetHeight(), m_scroll, m_item_gap, &pos)) ScrollTo(pos);
    }

    if (!m_displayed.empty()) {
        int32_t last = GetLastItemIteratorOnView();
        if (last == (int32_t)m_displayed.size()) --last;
        if (GetLineNumPerPage() - 1 == last - GetFirstItemIteratorOnView()) {
            STATICLIST_NULL_LOG("eb", "UpdateList", 0x3a0);
        }
    }
    emit SigDisplayedItemsChanged();
}

// Stock skips the cursor clear when the clicked item's
// parent is a VIgdtListExpandsliderCtrl (typeinfo 0x00915de0, not ported),
// and after finding the row applies the VExpandButtonCtrl last-line scroll
// (see UpdateList); neither control exists here.
// 0x002d4168 StaticList::OnClicked
void StaticList::OnClicked(Item* item, int32_t x, int32_t y, int32_t pressType) {
    (void)y;
    (void)pressType;
    if (!item) STATICLIST_NULL_LOG("item", "OnClicked", 0x70e);
    // x == -1: a click RREPushHandler simulated; the cursor stays.
    if (x != -1) VCursorLogic::Instance()->ClearCursor(true);

    m_clicked = -1;
    for (int32_t i = 0; i < GetItemOriginalNum(); ++i) {
        ItemBase* row = GetItem(i);
        if (!row) continue;
        bool match = (row == item);
        const ComplexControl* complex = dynamic_cast<const ComplexControl*>(row);
        if (!match && complex) {
            const ItemContainer& children = complex->GetChildren();
            for (ItemContainer::const_iterator it = children.begin(); it != children.end() && !match; ++it) {
                const ComplexControl* nested = dynamic_cast<const ComplexControl*>(*it);
                match = (*it == item) || (nested && ListItemContains(nested, item));
            }
        }
        if (match) {
            m_clicked = i;
            break;
        }
    }
}

// No origin tag: stock slot 0x1c0 (0x002d38f8) is not exported.
void StaticList::OnStartIndexChanged(Item* item, int32_t startIndex, int32_t type) {
    (void)item;
    SliderEngine* engine = GetSliderEngine();
    // A running fling stops first.
    if (engine && (engine->GetState() & (kSliderDragging | kSliderCoasting))) engine->StopScroll();
    if (type == 0) {
        s_cursor_counter = 0;
        ScrollTo(startIndex);
        return;
    }
    // A scrollbar drag: snap the engine to the nearest line.
    if (!engine) return;
    const int32_t lh = m_line_height;
    if (lh == 0) return;
    const int32_t rem = startIndex % lh;
    engine->SetStartIndex(startIndex / lh + (rem > lh / 2 ? 1 : 0));
}

// 0x002d3880 StaticList::TouchScreenHandler
void StaticList::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    if (SliderEngine* engine = GetSliderEngine()) {
        SliderPoint pt;
        pt.x = x;
        pt.y = y;
        const int32_t result = engine->TouchScreenEvent(type, &pt);
        if (result == kSliderTouchTap || result == kSliderTouchTapTimer) OnSliderTap();
    }
    if (type == 5) m_pressed_touch_id = (uint32_t)-1;
}

// 0x002d2be4 StaticList::TakeCursor
void StaticList::TakeCursor() {
    VCursorLogic* cursor = VCursorLogic::Instance();
    cursor->SetRREOp(this);
    if (!cursor->IsCursorShown()) {
        ClearCursor();
        return;
    }
    if (m_clicked != -1) {
        SetItemSelected(m_clicked);
        return;
    }
    if (m_selected == -1) RREUpHandler();
}

// No origin tag: stock slot 0x124 (0x002d2bcc) is not exported.
void StaticList::ClearCursor() {
    SetItemSelected(-1);
}

// No origin tag: stock slot 0x114 (0x002d53c4) is not exported.
void StaticList::RREUpHandler() {
    ++s_cursor_counter;
    m_clicked = -1;
    const int32_t end = (int32_t)m_displayed.size();
    int32_t start = 0;
    if (m_selected != -1) {
        const int32_t at = DisplayedIndexOf(OriginalAt(m_selected));
        if (at != end) start = at + 1;
    } else if (m_cursor_start != -1) {
        start = DisplayedIndexOf(OriginalAt(m_cursor_start));
    } else {
        start = GetFirstItemIteratorOnView();
    }

    const int32_t next = NextSelectable(start);
    if (next == end) {
        // Nothing selectable below: scroll the last visible row fully in.
        if (m_displayed.empty()) return;
        int32_t last = GetLastItemIteratorOnView();
        if (last == end) --last;
        const int32_t idx = OriginalIndexOf(m_displayed[last]);
        if (IsOnTheView(idx)) return;
        ScrollTo(GetItemY(idx) + (m_displayed[last]->GetHeight() - GetHeight()));
        return;
    }
    const int32_t idx = OriginalIndexOf(m_displayed[next]);
    if (!IsOnTheView(idx)) {
        const int32_t pos = GetItemY(idx) + (m_displayed[next]->GetHeight() - GetHeight());
        ScrollTo(pos > 0 ? pos : 0);
    }
    SetItemSelected(idx);
}

// No origin tag: stock slot 0x118 (0x002d5928) is not exported.
void StaticList::RREDnHandler() {
    ++s_cursor_counter;
    m_clicked = -1;
    const int32_t end = (int32_t)m_displayed.size();
    // Search backwards from just before `before`.
    int32_t before = end;
    if (m_selected != -1) {
        const int32_t at = DisplayedIndexOf(OriginalAt(m_selected));
        if (at != end) before = at;
    } else if (m_cursor_start != -1) {
        const int32_t at = DisplayedIndexOf(OriginalAt(m_cursor_start));
        before = (at == end) ? 0 : at + 1;
    } else {
        before = GetLastItemIteratorOnView();
    }

    const int32_t prev = PrevSelectable(before);
    if (prev < 0) {
        // Nothing selectable above: bring the row above the view in.
        if (m_displayed.empty()) return;
        int32_t first = GetFirstItemIteratorOnView();
        if (first != 0) --first;
        if (first >= end) return;
        const int32_t idx = OriginalIndexOf(m_displayed[first]);
        if (!IsOnTheView(idx)) ScrollToItem(idx);
        return;
    }

    const int32_t idx = OriginalIndexOf(m_displayed[prev]);
    if (!IsOnTheView(idx)) ScrollToItem(idx);
    SetItemSelected(idx);

    // A header row (type 10) right above the new cursor row is scrolled in.
    for (int32_t i = m_selected - 1; i >= 0; --i) {
        if (IsOnTheView(i)) return;
        const int32_t at = DisplayedIndexOf(OriginalAt(i));
        if (at != end) {
            if (m_displayed[at]->GetType() == kHeaderRowType) ScrollToItem(i);
            return;
        }
        if (m_original[i]->IsItemVisible()) return;
    }
}

// No origin tag: stock slot 0x170 (0x002d56dc) is not exported.
void StaticList::SelectNextRow() {
    ++s_cursor_counter;
    m_clicked = -1;
    const int32_t end = (int32_t)m_displayed.size();
    int32_t start = 0;
    if (m_selected != -1) {
        const int32_t at = DisplayedIndexOf(OriginalAt(m_selected));
        if (at != end) start = at + 1;
    } else if (m_cursor_start != -1 && IsOnTheView(m_cursor_start)) {
        start = DisplayedIndexOf(OriginalAt(m_cursor_start));
    } else {
        start = GetFirstItemIteratorOnView();
    }
    const int32_t next = NextSelectable(start);
    if (next == end) return;
    m_selected = OriginalIndexOf(m_displayed[next]);
}

// No origin tag: stock slot 0x174 (0x002d57d4) is not exported.
void StaticList::SelectPrevRow() {
    ++s_cursor_counter;
    m_clicked = -1;
    const int32_t end = (int32_t)m_displayed.size();
    // Search backwards from just before `before`.
    int32_t before = end;
    if (m_selected != -1) {
        const int32_t at = DisplayedIndexOf(OriginalAt(m_selected));
        if (at != end) before = at;
    } else if (m_cursor_start != -1 && IsOnTheView(m_cursor_start)) {
        const int32_t at = DisplayedIndexOf(OriginalAt(m_cursor_start));
        before = (at == end) ? 0 : at + 1;
    } else {
        before = GetLastItemIteratorOnView();
    }
    const int32_t prev = PrevSelectable(before);
    if (prev < 0) return;
    m_selected = OriginalIndexOf(m_displayed[prev]);
}

// DEVIATION: stock casts the selected row to the IgdtTouchable interface;
// ours walks ComplexControl rows down to IgdtButtonBase.
// 0x002d2abc StaticList::RREPushHandler
void StaticList::RREPushHandler(int32_t key) {
    if (m_selected < 0 || m_selected >= GetItemOriginalNum()) return;
    IgdtButtonBase* button = FirstTouchableButton(m_original[m_selected]->GetItem());
    if (!button) return;
    ++s_cursor_counter;
    IgdtTouchEvent ev;
    ev.x = -1;
    ev.y = -1;
    if (key == kKeyPress) {
        ev.type = kTouchPress;
    } else if (key == 4 || key == 6 || key == 8 || key == 10) {
        ev.type = kTouchRelease;
    } else {
        return;
    }
    button->IgdtTouchScreenHandler(button->GetTouchId(), &ev);
}

// DEVIATION: stock casts each row to the IgdtTouchable interface; ours to
// IgdtButtonBase, the only touchable class the lists hold.
// 0x002d35cc StaticList::IgdtTouchScreenHandler
bool StaticList::IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev) {
    if (!ev) return false;
    if ((ev->type & 0xff) == kTouchPress) m_pressed_touch_id = touch_id;
    if (!m_list_scrollbar) {
        STATICLIST_NULL_LOG("m_Scrollbar", "IgdtTouchScreenHandler", 0x5de);
    } else if (m_list_scrollbar->IgdtTouchScreenHandler(touch_id, ev)) {
        s_cursor_counter = 0;
        return true;
    }
    for (size_t i = 0; i < m_displayed.size(); ++i) {
        IgdtButtonBase* button = TouchableOwning(m_displayed[i]->GetItem(), touch_id);
        if (!button) continue;
        const int32_t abs_x = GetAbsX();
        const int32_t abs_y = GetAbsY();
        const bool outside = ev->x < abs_x || abs_x + GetWidth() <= ev->x || ev->y < abs_y ||
                             GetLineNumPerPage() * GetLineHeight() + abs_y <= ev->y;
        if (outside && (int32_t)ev->type >= 0) {
            // Off the visible lines: cancel the press.
            ev->type = kTouchReleaseOutside;
            button->IgdtTouchScreenHandler(touch_id, ev);
            return true;
        }
        if (button->IgdtTouchScreenHandler(touch_id, ev)) {
            s_cursor_counter = 0;
            return true;
        }
    }
    return false;
}

} // namespace STDPlusLogicalControlLibrary
