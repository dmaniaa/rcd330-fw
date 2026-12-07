// Stock source: display/controls/controlbase/listbase.cpp
//
// STDPlusLogicalControlLibrary::ListBase: the abstract base of StaticList and
// DynamicList. A ComplexControl that keeps the list's Scrollbar in step with
// the list height (SetRange / visibility) and the scroll position in a
// ListCommon. It is also the rotary-cursor owner (RREOperation): a list sets
// itself as VCursorLogic's operation when it takes the cursor and releases
// it in its destructor.
//
// Two constructors: 0x002d13e0 (scrollbar only, no ListCommon, no
// SliderEngine, no refresh timer; StaticList 0x002d49a0, the DynamicList
// item pool) and 0x002d17fc (all of them, with a 40 ms refresh timer that
// drives the SliderEngine; StaticList 0x002d4e30, the standalone lists).
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_LISTBASE_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_LISTBASE_H

#include <stdint.h>

#include "display/controls/controlbase/complexcontrol.h"
#include "display/controls/controlbase/sliderengine_core.h"
#include "display/controls/controlbase/vcursorlogic.h"

class QTimer;

namespace STDPlusLogicalControlLibrary {

class ListCommon;
class Scrollbar;
class SliderEngine;

// DEVIATION: stock also has an abstract List interface (+0x5c) mirroring
// slots 0xec..0x11c; ours folds it into this class.
class ListBase : public ComplexControl, public RREOperation, public SliderEngineCallback {
    Q_OBJECT
public:
    // 0x002d13e0.
    ListBase(int32_t x, int32_t y, int32_t w, int32_t h, Scrollbar* scrollbar);
    // 0x002d17fc: takes ownership of engine.
    ListBase(int32_t x, int32_t y, int32_t w, int32_t h, Scrollbar* scrollbar, SliderEngine* engine);
    virtual ~ListBase();

    // Stock pure virtuals (slots 0xf0..0x104). Names ours.
    virtual int32_t GetListEntireHeight() const = 0;
    virtual int32_t GetLineCount() const = 0;
    virtual int32_t GetLineHeight() const = 0;
    virtual void UpdateList() = 0;
    virtual int32_t GetDisplayedItemCount() const = 0;
    // Visible lines: height / line height (1 without a line height).
    virtual int32_t GetLineNumPerPage() const;
    // Scroll position (pixels) through the ListCommon.
    virtual void ScrollTo(int32_t pos);
    void SetScrollBarRefresh(bool refresh);
    // Name ours (slot 0x154): a fixed number of lines for the engine range.
    void SetFixedLineCount(uint16_t lines, bool fixed);
    // Starts / stops the refresh timer (slot 0x14c).
    void SetRefreshTimer(bool run);

    Scrollbar* GetScrollBar() const { return m_scrollbar; }
    void SetScrollBar(Scrollbar* scrollbar) { m_scrollbar = scrollbar; }
    SliderEngine* GetSliderEngine() const { return m_slider_engine; }
    ListCommon* GetListCom() const { return m_list_com; }

    // RREOperation: the base list ignores the encoder; ClearCursor stays
    // abstract (stock: pure).
    virtual void RREUpHandler() {}
    virtual void RREDnHandler() {}
    virtual void RREPushHandler(int32_t key) { (void)key; }

    // Name ours (slot 0x110, empty in ListBase and StaticList): the engine
    // reported a tap (raw release without a drag).
    // No origin tag: stock 0x002d1d8c is not exported.
    virtual void OnSliderTap() {}

    // SliderEngineCallback (stock +0x60): only the position matters; the
    // rest report success.
    virtual int32_t OnSliderPos(int32_t pos);
    virtual int32_t OnSliderIndex(int32_t index) { (void)index; return 0; }
    virtual int32_t OnSliderRefresh(int32_t arg) { (void)arg; return 0; }
    virtual int32_t OnSliderRequestItems(int32_t start, int32_t count, int32_t index) {
        (void)start;
        (void)count;
        (void)index;
        return 0;
    }
    virtual int32_t OnSliderHold(int32_t arg) { (void)arg; return 0; }
    virtual int32_t OnSliderStop(int32_t count, int32_t index) {
        (void)count;
        (void)index;
        return 0;
    }

signals:
    void SigDisplayedItemsChanged();
    void SigListPosChanged(int i_pos_y);
    void SigUpdateListHeight();

public slots:
    void OnUpdateListHeight();
    virtual void OnStartIndexChanged(Item* item, int32_t startIndex);
    virtual void OnDisplayedItemsChanged();
    virtual void OnScrollToUpdate(int32_t startIndex);

protected slots:
    virtual void OnRefresh();

private:
    // The Scrollbar / SliderEngine sync shared by the two slots above.
    void SyncRange(bool set_scrollbar_visibility);

    Scrollbar* m_scrollbar;            // +0x68
    SliderEngine* m_slider_engine;     // +0x6c
    ListCommon* m_list_com;            // +0x70 (m_pListCom)
    QTimer* m_refresh_timer;           // +0x74
    uint16_t m_fixed_lines;            // +0x78
    bool m_fixed;                      // +0x7a
};

} // namespace STDPlusLogicalControlLibrary

#endif
