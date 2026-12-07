// Stock source: display/controls/controlparts/dynamiclist.cpp
//
// STDPlusLogicalControlLibrary::DynamicList: a long list (the tuner station
// list) shown through a fixed pool of rows. The pool is a StaticList built
// with its dynamic constructor (0x002d49a0) holding exactly three pages of
// rows; the DynamicList owns it (not as a child) and rebinds pool rows to
// data rows through a ListDataSource as the list scrolls.
//
// Indices:
//  - data rows: 0 .. count-1 from the data source, plus `offset` leading
//    rows the owner draws itself; the displayed item count is count+offset
//    (stock keeps a zero-filled int vector of that size, +0xc4).
//  - m_start: the data-plus-offset index of pool row 0. Pool row i shows
//    data row i + m_start - m_offset.
//  - m_pos: the scroll position in pixels over the whole list; the pool is
//    scrolled to m_pos - m_start * line height (GetOffsetInCache).
// Scrolling past two pages of the pool (ScrollTo) moves m_start and rebinds
// one page (UpdateDataByMoveDown1 / Up1) at once and the rest
// (UpdateDataByMoveDown2 / Up2) on the next ListCommon scroll update.
//
// It is built with ListBase 0x002d17fc: it has a ListCommon, a SliderEngine
// (whole mode over the displayed item count) and the 40 ms refresh timer.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_DYNAMICLIST_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_DYNAMICLIST_H

#include <stdint.h>

#include <vector>

#include <QtCore/QTimer>

#include "display/controls/controlbase/listbase.h"

struct IgdtTouchEvent;

namespace STDPlusLogicalControlLibrary {

class ListDataSource;
class StaticList;

class DynamicList : public ListBase {
    Q_OBJECT
public:
    // static_list: the pool (owned from here on; GetItemOriginalNum() must
    // be three pages). data_source: may be NULL (no rows). offset: leading
    // rows before the data rows.
    DynamicList(StaticList* static_list, ListDataSource* data_source, int32_t offset);
    virtual ~DynamicList();

    // ListBase.
    virtual int32_t GetListEntireHeight() const;
    virtual int32_t GetLineCount() const;
    virtual int32_t GetLineHeight() const;
    virtual void UpdateList();
    virtual int32_t GetDisplayedItemCount() const;
    virtual void ScrollTo(int32_t pos);
    // Stock slot 0x10c (name ours): ScrollTo(GetLinePos(idx)).
    virtual void ScrollToItem(int32_t idx);
    // Stock slot 0x110: empty for DynamicList.
    // No origin tag: stock 0x002ca540 is not exported.
    virtual void OnSliderTap() {}

    // RREOperation: the pool moves the cursor; the list scrolls and pages
    // the pool when the cursor reaches its ends.
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int32_t key);
    virtual void ClearCursor();
    // Stock slot 0x120.
    virtual void CaptureCursor();

    // Touch: IGDT touches go to the pool (a press records the touch group);
    // raw touches drive the SliderEngine only.
    virtual bool IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev);
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void BindEventReceiver(QObject* receiver);
    // Stock slots 0x9c (0x002cc3b8) / 0xa0 (0x002cc3cc).
    virtual void OnStop();
    virtual void OnPause();

    // Stock slot 0xec (name ours): the pool item showing data-plus-offset
    // row idx, NULL when that row is not in the pool.
    virtual Item* GetDataItem(int32_t idx) const;
    // Stock slot 0x170.
    virtual void ScrollToInCaching(int32_t pos);
    // Stock slot 0x178: count data rows after `offset` leading rows; shows
    // that many pool rows (at most three pages) and hides the rest.
    virtual void SetItemNum(int32_t count, int32_t offset);
    // Stock slots 0x17c / 0x180: rebind every pool row. UpdateData binds
    // now and coalesces further calls until the event loop runs.
    virtual void UpdateData();
    virtual void DoUpdateData();
    // Stock slots 0x184..0x190: rebind the first page (Down1) and later the
    // rest (Down2), or the last page (Up1) and later the rest (Up2).
    virtual void UpdateDataByMoveDown1();
    virtual void UpdateDataByMoveDown2();
    virtual void UpdateDataByMoveUp1();
    virtual void UpdateDataByMoveUp2();
    // Stock slot 0x1d8 (name ours): m_start clamped to [0, count - three
    // pages] (no upper clamp in caching mode).
    virtual void SetStartIndexClamped(int32_t start);

    // Small accessors (stock slots 0x174, 0x194..0x1e4; names ours).
    // No origin tag: none of these stock accessors (0x002cb8e4, 0x002c9dfc,
    // 0x0032c958, 0x0032c960, 0x0032c968, 0x002ca544, 0x002ca54c,
    // 0x002cb89c, 0x002cb8b0, 0x002cb8b8, 0x002cb784, 0x002cb78c,
    // 0x002cb794, 0x0032c970, 0x002ca51c, 0x002cb8c4) is exported.
    virtual uint32_t GetPressedTouchId() const { return m_pressed_touch_id; }
    virtual void SetOffset(int32_t offset) { m_offset = offset; }
    virtual int32_t GetOffset() const { return m_offset; }
    virtual StaticList* GetStaticList() const { return m_static_list; }
    virtual int32_t GetPos() const { return m_pos; }
    virtual void SetCursorIndex(int32_t idx) { m_cursor = idx; }
    virtual int32_t GetCursorIndex() const { return m_cursor; }
    virtual void SetStartIndex(int32_t start) {
        if (start < 0) start = 0;
        if (m_start != start) m_start = start;
    }
    virtual void SetUnknown98(int32_t value) { m_unknown98 = value; }
    virtual void SetCaching(bool caching) { m_caching = caching; }
    virtual bool IsUpdating() const { return m_updating; }
    virtual void SetUpdating(bool updating) { m_updating = updating; }
    virtual int32_t GetStartIndex() const { return m_start; }
    virtual int32_t GetLinePos(int32_t idx) const { return idx * GetLineHeight(); }
    virtual int32_t GetOffsetInCache() const { return m_pos - GetLinePos(m_start); }

    // Non-virtual (the page calls them directly).
    int32_t GetActivedItem() const;
    void SetActivedItem(int32_t idx);

    // The two-argument ListBase slot stays reachable next to ours.
    using ListBase::OnStartIndexChanged;

signals:
    void SigItemClicked(Item*, int32_t, int32_t);
    void SigItemLongPress(Item*, int32_t);
    void SigBindDataFinish();

public slots:
    virtual void OnClicked(Item* item, int32_t x, int32_t y, int32_t pressType);
    virtual void OnLongPress(Item* item, int32_t x, int32_t y);
    virtual void OnScrollToUpdate(int32_t startIndex);
    virtual void OnStartIndexChanged(Item* item, int32_t startIndex, int32_t type);

protected slots:
    void OnUpdateDataTimeOut();

private:
    // The pool row holding item (directly or inside a row control);
    // the displayed row count when none does. Name ours (stock inlines it
    // in OnClicked and OnLongPress).
    int32_t FindPoolRow(const Item* item) const;
    // Binds pool row i to its data row (the shared body of the
    // DoUpdateData / UpdateDataBy* loops). Name ours.
    void BindRow(int32_t i, const char* func, int line);

    int32_t m_pos;                   // +0x7c
    int32_t m_start;                 // +0x80
    int32_t m_cursor;                // +0x84: cursor data-plus-offset row
    int32_t m_actived;               // +0x88
    StaticList* m_static_list;       // +0x8c (m_staticList)
    ListDataSource* m_data_source;   // +0x90 (m_dataSource)
    uint32_t m_pressed_touch_id;     // +0x94: -1 after a raw release
    int32_t m_unknown98;             // +0x98: only written (slot 0x1c4)
    bool m_caching;                  // +0x9c: the scrollbar drives ScrollToInCaching
    bool m_updating;                 // +0x9d: inside a rebind loop
    bool m_cursor_pending;           // +0x9e: reselect after the next scroll update
    bool m_down_pending;             // +0x9f: UpdateDataByMoveDown2 due
    bool m_up_pending;               // +0xa0: UpdateDataByMoveUp2 due
    QTimer m_update_timer;           // +0xa4: single shot, interval 0
    bool m_update_pending;           // +0xbc
    int32_t m_offset;                // +0xc0
    std::vector<int32_t> m_items;    // +0xc4: count+offset zeros
};

} // namespace STDPlusLogicalControlLibrary

#endif
