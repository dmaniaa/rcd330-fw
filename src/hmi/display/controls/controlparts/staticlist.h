// Stock source: display/controls/controlparts/staticlist.cpp
//
// STDPlusLogicalControlLibrary::StaticList: a list whose elements are all
// built up front. Every item is added as a child, wrapped in a ListElem
// (unless it already is one) and laid out row by row (UpdateList); the
// list scrolls by moving an IGDT group (ApplyScroll) and keeps the rotary
// cursor (RREOperation) on its selectable rows.
//
// Two constructors:
//  - 0x002d4e30: a standalone list (the main page's FM/AM push-up, the setup
//    pages). It has a ListCommon and a SliderEngine (ListBase 0x002d17fc)
//    and drives its own Scrollbar.
//  - 0x002d49a0: the item pool of a DynamicList (the station list). No
//    ListCommon (ListBase 0x002d13e0), so ListBase::ScrollTo logs
//    "m_pListCom == NULL" on every scroll, as stock does.
//
// Element vectors: m_original holds every element in construction order
// (stock +0x8c); m_displayed the visible ones (+0x98; Remove/RestoreItem
// rebuild it). Stock walks them with iterators; ours uses indices into
// m_displayed for the "on view" iterators.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_STATICLIST_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_STATICLIST_H

#include <stdint.h>

#include <vector>

#include "display/controls/controlbase/listbase.h"

struct IgdtTouchEvent;
struct ListRowGeom;

namespace STDPlusLogicalControlLibrary {

class ListElem;
class Scrollbar;

// True when item is one of control's children or (recursively) a child of
// a ComplexControl among them. Name ours.
bool ListItemContains(const ComplexControl* control, const ItemBase* item);

class StaticList : public ListBase {
    Q_OBJECT
public:
    // 0x002d49a0: is_dyn must be true (stock asserts).
    StaticList(int32_t x, int32_t y, int32_t w, int32_t h, const ItemContainer& items, Scrollbar* scrollbar,
               uint32_t move_id, uint32_t scroll_group, int32_t line_height, int32_t item_gap, bool is_dyn);
    // 0x002d4e30.
    StaticList(int32_t x, int32_t y, int32_t w, int32_t h, const ItemContainer& items, Scrollbar* scrollbar,
               uint32_t move_id, uint32_t scroll_group, int32_t line_height, int32_t item_gap);
    virtual ~StaticList();

    // ListBase.
    virtual int32_t GetListEntireHeight() const;
    virtual int32_t GetLineCount() const;
    virtual int32_t GetLineHeight() const;
    virtual void UpdateList();
    virtual int32_t GetDisplayedItemCount() const;
    virtual void ScrollTo(int32_t pos);

    // RREOperation: Up selects the next selectable row below the cursor,
    // Dn the one above; Push sends the knob key to the selected button.
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int32_t key);
    virtual void ClearCursor();

    // Touch: the scrollbar first, then the rows; a press that leaves the
    // visible lines is turned into a cancelled release.
    virtual bool IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev);
    // Raw touch goes to the SliderEngine (not to the rows); a release
    // clears the pressed touch group.
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);

    // Stock slot 0x10c (name ours): scroll so that element idx is on top.
    virtual void ScrollToItem(int32_t idx);
    // Stock slot 0x120 (name ours): take the rotary cursor.
    virtual void TakeCursor();
    // Stock slots 0x170 / 0x174 (names ours): the DynamicList pool's knob
    // steps. Like RREUp/DnHandler they find the next / previous selectable
    // row, but only record it as the selected row (no scroll, no
    // SetItemSelected); a cursor start row counts only while on the view.
    virtual void SelectNextRow();
    virtual void SelectPrevRow();
    // Stock slot 0x178 (name ours): move the scroll groups to pos.
    virtual void ApplyScroll(int32_t pos);
    virtual int32_t GetItemOriginalNum() const;
    // Stock slot 0x180 (name ours): show every element again.
    virtual void RestoreAllItems(bool update);
    virtual void RemoveItem(int32_t idx, bool update);
    virtual void RestoreItem(int32_t idx, bool update);
    virtual bool IsOnTheView(int32_t idx) const;
    // Stock slot 0x190 (name ours): the touch group of the last press.
    virtual uint32_t GetPressedTouchId() const { return m_pressed_touch_id; }
    // Stock slots 0x198 / 0x19c (names ours): index of item in the
    // displayed / original elements; 0 when it is not there.
    virtual int32_t GetDisplayedIndex(const ItemBase* item) const;
    virtual int32_t GetOriginalIndex(const ItemBase* item) const;
    // The item of original element idx; NULL out of range.
    virtual ItemBase* GetItem(int32_t idx) const;
    virtual void SetItemSelected(int32_t idx);
    // Stock slot 0x1a8 (name ours).
    virtual int32_t GetSelectedIndex() const { return m_selected; }
    virtual int32_t GetItemY(int32_t idx) const;
    // Stock slots 0x1b4 / 0x1b8 (names ours): the row OnClicked found.
    virtual int32_t GetClickedIndex() const { return m_clicked; }
    virtual void ResetClickedIndex() { m_clicked = -1; }
    // Indices into the displayed elements (stock: iterators).
    virtual int32_t GetFirstItemIteratorOnView() const;
    virtual int32_t GetLastItemIteratorOnView() const;
    // Stock slots 0x1cc / 0x1d0 (names ours).
    virtual int32_t GetScrollPos() const { return m_scroll; }
    virtual int32_t GetItemGap() const { return m_item_gap; }

    // The two-argument ListBase slot stays reachable next to ours.
    using ListBase::OnStartIndexChanged;

    // Names ours (non-virtual, used by DynamicList / dropdowns).
    void SetCursorStartIndex(int32_t idx);
    // Name ours (stock reads +0xac inline, e.g. VDropdownCtrl::ShowDropDown).
    int32_t GetCursorStartIndex() const { return m_cursor_start; }
    void SetSelectedIndex(int32_t idx);
    static void ResetCursorCounter();

public slots:
    virtual void OnStartIndexChanged(Item* item, int32_t startIndex, int32_t type);
    virtual void OnClicked(Item* item, int32_t x, int32_t y, int32_t pressType);
    virtual void OnScrollToUpdate(int32_t startIndex);

private:
    void Init(const ItemContainer& items, uint32_t move_id, uint32_t scroll_group, bool from_dyn_ctor);
    // Stock slot 0x1bc (name ours): shrinks the seam between two adjacent
    // buttons so a touch on the line hits only one.
    void AdjustButtonTouchAreas(const ItemContainer& items);
    void Rows(const std::vector<ListElem*>& elems, std::vector<ListRowGeom>* rows) const;
    void RebuildDisplayed();
    ListElem* OriginalAt(int32_t idx) const;
    int32_t OriginalIndexOf(const ListElem* elem) const;
    int32_t DisplayedIndexOf(const ListElem* elem) const;
    int32_t NextSelectable(int32_t from) const;
    int32_t PrevSelectable(int32_t before) const;

    uint32_t m_move_id;                 // +0x7c
    uint32_t m_scroll_group;            // +0x80: content group, moved to -pos
    uint32_t m_scroll_group2;           // +0x84: moved to +pos (0: none)
    Scrollbar* m_list_scrollbar;        // +0x88 (m_Scrollbar)
    std::vector<ListElem*> m_original;  // +0x8c (m_OriginalItems)
    std::vector<ListElem*> m_displayed; // +0x98
    int32_t m_scroll;                   // +0xa4
    int32_t m_selected;                 // +0xa8: cursor row (original index)
    int32_t m_cursor_start;             // +0xac
    uint32_t m_pressed_touch_id;        // +0xb0
    int32_t m_item_gap;                 // +0xb4
    int32_t m_line_height;              // +0xb8
    int32_t m_clicked;                  // +0xbc
};

} // namespace STDPlusLogicalControlLibrary

#endif
