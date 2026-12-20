// File name is ours; stock name unknown.
//
// Portable list / scrollbar / presets-bar maths lifted from the stock
// control library (no Qt, host-testable):
//  - ListScrollTo: the start-index clamp of Scrollbar::SetStartIndex
//    (0x002e292c), which StaticList::SetListStartIndex (0x002d2e44) and
//    ListBase::ScrollTo (0x002d1cec, via the list's scrollbar) go through.
//  - ScrollIndicatorPos: the indicator offset of Scrollbar::CalcIndicatorPos
//    (0x002e2300).
//  - ScrollIndexFromDrag: the start index for a dragged indicator, as
//    Scrollbar::OnIndStopDrag (0x002e27a8) computes it.
//  - ListElemScrollbarWidth: ListElem's row width per element type.
//  - StaticList row geometry (ListRowGeom and the StaticList* functions):
//    the layout, height, row-y, on-view and end-of-list maths of
//    StaticList (0x002d4564, 0x002d2f58, 0x002d3050, 0x002d31b8,
//    0x002d32bc, 0x002d34b8), over a snapshot of the elements' virtuals.
//  - PresetsBarIndexAt: preset slot under an x coordinate. Name is ours:
//    stock VTunerPresetsBar::OnPresetPress (0x002ff084) gets the pressed
//    button as an Item* and looks its index up in a QHash<Item*, int>
//    (-1 when not found); this is the same bound check for a coordinate.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_LIST_MATH_H
#define RCD330_HMI_DISPLAY_CONTROLS_LIST_MATH_H

#include <stdint.h>

// First visible item for a request to show `index` first: index clamped to
// [0, count - visible]; 0 when the list fits (count <= visible) or index < 0.
int ListScrollTo(int index, int count, int visible);

// Indicator offset from the top of its travel for a list showing `first`:
// (track_h - ind_h) * first / (count - visible), computed unsigned as stock
// does. 0 when the list fits (stock then leaves the indicator alone).
// Unclamped: Scrollbar::CalcIndicatorPos applies stock's clamp itself.
int ScrollIndicatorPos(int first, int count, int visible, int track_h, int ind_h);

// Start index for an indicator dragged dy pixels below the top of a
// range_h-pixel travel: (count - visible) * dy / range_h, rounded to a
// multiple of step (up when the remainder exceeds step / 2; no rounding for
// step 0), capped at count - visible. 0 for an empty travel. The caller
// checks count > visible first (stock does nothing otherwise); 0 then.
int ScrollIndexFromDrag(int dy, int range_h, int count, int visible, int step);

// Row width ListElem::OnScrollBarDisplayed (0x002d27b0) gives a list
// element of `type` when the list's scrollbar shows (displayed) or hides;
// -1 when that type keeps its width (types 6..8, 12 and out of range).
int ListElemScrollbarWidth(int type, bool displayed);

// Slot i covers [bar_x + i * slot_w, bar_x + (i + 1) * slot_w - 1] for
// i in [0, slots); -1 outside the bar or for a non-positive slot width.
int PresetsBarIndexAt(int x, int bar_x, int slot_w, int slots);

// One StaticList element as the list sees it through ListElem's virtuals:
// type (slot 0xa4), width / height (0x4c / 0x50) and IsItemVisible (0xa8).
struct ListRowGeom {
    int type;
    int w;
    int h;
    bool visible;
};

// Types 0..3, 5, 8..13 (mask 0x3f2f) end a row: the next element starts
// at x 0 one row (height + gap) lower.
bool ListTypeAddsRow(int type);
// Types 4, 6, 7 (mask 0xd0) sit side by side: the next element starts to
// the right (x += width) on the same row.
bool ListTypeAddsColumn(int type);

// UpdateList's placement: element i goes to (out_x[i], out_y[i]) relative
// to the list. Visibility is not checked (the displayed vector only holds
// visible elements).
void StaticListLayout(const ListRowGeom* rows, int n, int gap, int* out_x, int* out_y);
// GetListEntireHeight: sum of height + gap over the row-ending elements.
int StaticListEntireHeight(const ListRowGeom* rows, int n, int gap);
// GetItemY over the original elements: height + gap of every visible
// row-ending element before idx (0 <= idx < n; the caller checks).
int StaticListItemY(const ListRowGeom* rows, int n, int idx, int gap);
// GetFirstItemIteratorOnView as an index: rows are consumed while the
// scroll offset left is positive, so a row scrolled up by even one pixel
// is off the view. n when everything is scrolled off.
int StaticListFirstOnView(const ListRowGeom* rows, int n, int scroll, int gap);
// GetLastItemIteratorOnView as an index: one past the last row that
// starts inside the height-pixel view, starting from `first`.
int StaticListLastOnView(const ListRowGeom* rows, int n, int first, int height, int gap);
// IsOnTheView's test for an element at item_y: scroll <= item_y <
// scroll + height + gap.
bool StaticListIsOnTheView(int item_y, int scroll, int height, int gap);
// UpdateList's end-of-list pull-back for the two stock list heights: a
// 411-pixel list keeps entire - (height + gap) as its last scroll offset,
// a 408-pixel list entire - height. True (and *out set) when the scroll
// must move; other heights never move.
bool StaticListEndScroll(int entire, int height, int scroll, int gap, int* out);

// VSwitcherCtrl::SetIndex / VElasticCtrl::SetIndex: idx at or past count
// becomes count - 1, then a negative result becomes 0 (count 0 gives 0).
int ClampToCount(int idx, int count);
// VSwitcherCtrl::SetCount (0x002e9aa0): the extra shift per index that
// spreads the indicator over the track, (width / count - ind_w) / (count -
// 1); with one page, half the free space (centred).
double SwitcherIndicatorStep(int width, int count, int ind_w);
// VSwitcherCtrl RefreshIndicator (inlined in 0x002e9770): the indicator's
// x relative to the switcher, index * width / count plus the step (index *
// step, truncated; the step itself with one page). count < 1: 0.
int SwitcherIndicatorX(int index, int count, int width, double step);
// The edge clamp of a VElasticCtrl page shift (0x002e5688 move,
// 0x002e4c8c): the first page's left edge may not pass rel_x + margin and
// the last page's right edge may not come inside rel_x + w - margin.
// first_x / last_x are the pages' x before the shift.
int ElasticClampShift(int dx, int first_x, int last_x, int last_w, int rel_x, int w, int margin);
// VElasticCtrl::OnAdjusting's step towards the target page: d is the
// remaining distance, adjust_count the ticks so far, delta the previous
// step; d * adjust_count / factor + delta (0 before the first tick or with
// factor 0), never past d.
int ElasticAdjustStep(int d, int adjust_count, int factor, int delta);
// VTunerPresetsBar: whether the Item -> index lookup result idx can index
// a list of count entries. Stock indexes with -1 when the Item is not in its
// hash (DEVIATION: ours skips). Name is ours.
bool PresetsBarSlotValid(int idx, int count);
// VlpushupCtrl::SetPushUpVisible (0x002f9ee8) also clears the Media request
// when another menu closes while the overview page exists.
inline bool ClearMediaPushUpOnVisibility(bool visible, bool overview_present) {
    return !visible && overview_present;
}

// VDropdownCtrl::ShowDropDown: how far (pixels, before negation) to scroll
// the row list so that row index lines up with the button: index * row_h
// - item_y (the cursor-start row's y), at least 0, then at most page_h -
// rows_h (which may be negative). Name is ours.
int DropdownScrollOffset(int index, int row_h, int item_y, int page_h, int rows_h);

// VMediaBrwListBtnCtrl::updatelistbtndisplay (0x003026cc) as data: what it
// does to the six icon items, the text item, the background and the text
// width offset for a row type (+0xbc) and folder sub type (+0xc0). Icons in
// stock's order: first icon normal / pressed / disabled, then the second's.
enum {
    kMediaFirstIconNormal = 0,
    kMediaFirstIconPressed,
    kMediaFirstIconDisabled,
    kMediaSecondIconNormal,
    kMediaSecondIconPressed,
    kMediaSecondIconDisabled,
    kMediaIconCount
};
struct MediaBrwIconMove {
    bool move;        // SetPos(x, y) on the icon's VMoveableBase
    int32_t x, y;     // 1000, 0 parks the icon off the row
    bool set_index;   // SetDynIndex(index) after the move
    int index;
};
struct MediaBrwListBtnLayout {
    bool valid;       // row types 0..3; any other type does nothing
    MediaBrwIconMove icons[kMediaIconCount];
    bool move_text;   // GetTextItem(0) VMoveableBase::SetX(text_x)
    int32_t text_x;
    int bg;           // ChangBg (0x00302628): 0 the normal, 1 the narrow background
    int16_t width_offset;  // +0xf8, read back by slot 0x15c
};
// first_index / second_index: the icon state indices (+0xc8 / +0xc4).
MediaBrwListBtnLayout MediaBrwListBtnLayoutFor(int type, int sub_type, int first_index, int second_index);
#endif
