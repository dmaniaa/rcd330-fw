// Stock source: display/page/tuner/vtunerstationlist.cpp (printlog file names).
//
// Station list page (screen 0xfb, 0x7c8 bytes in stock), pushed by the tuner
// main page's control-bar "Station list" button. It is its own list data
// source (stock: ListDataSource second base at +0x68, vtable 0x008ef38c):
// the DynamicList (mDynamicList) asks it for the row count and binds its 18
// pool rows (VStationListBtnCtrl) to the station records the VIP sends in
// the 0x40 messages. The title (AM / FM station list) and the list refresh
// run from a 32 ms timer (OnUpdateTunerDynamicList); a 120 s display timer
// closes the page.
//
// IGDT key handler of screen 0xfb (IgdtKeyHandler, stock 0x0016b56c): the
// tune knob moves the list cursor, RADIO closes the page.
//
// Threading: VDisplayTask thread only (timers, slots, IGDT key handler,
// OnReceiveMsg under the page mutex).
#ifndef RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERSTATIONLIST_H
#define RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERSTATIONLIST_H

#include <stdint.h>

#include <QtCore/QTimer>

#include "display/controls/controlparts/listdatasource.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"
#include "display/page/tuner/vtunerdata.h"

namespace STDPlusLogicalControlLibrary {
class DynamicList;
class IgdtButton;
class IgdtTextItem;
class Scrollbar;
} // namespace STDPlusLogicalControlLibrary

class VTunerStationListPage : public VBasePage, public STDPlusLogicalControlLibrary::ListDataSource {
    Q_OBJECT
public:
    VTunerStationListPage();
    virtual ~VTunerStationListPage();

    virtual void Start();
    virtual void Stop();
    virtual void Pause();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    // Stock 0x0016b8e4 TouchScreenEvent (vtable slot 0xa8).
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);

    // Stock vtable slots 0x10c / 0x110 / 0x114: tune knob up / down and the
    // knob push (key 6) with its state; they move the list cursor.
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    // ListDataSource.
    virtual void BindDataToItem(int32_t index, STDPlusLogicalControlLibrary::Item* item);
    virtual int32_t GetItemCount();

    // True once the first 0x40 message arrived and DynamicList is not updating.
    bool IsListDataReady();

    // IGDT key handler of screen 0xfb (registered by VPageManager).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    typedef STDPlusLogicalControlLibrary::Item Item;
    enum { kListBufSize = 0x354, kMaxStations = 70, kStationRecSize = 12 };

    // The scrollbar of the list (stock 0x0016eef4, name ours).
    static STDPlusLogicalControlLibrary::Scrollbar* CreateScrollbar();
    // 0x40 / 0x41 message handlers and selected-station name helper (0x0016ba24).
    void FormatSelectedStation(int32_t one_based_index);
    void StationListMsgHandler(const DISPLAY_MSG& msg);
    void ListParamMsgHandler(const DISPLAY_MSG& msg);
    // The page timers restart / stop (shared by the knob and slots).
    void RestartDisplayTimer();
    void StopTimers();
    // The knob acts while the page is active, or while it is in the stack
    // with no popup over it (inlined in each RRE handler).
    bool KnobPermitted() const;

private slots:
    // Stock moc order (stringdata 0x008e6ff0).
    void OnItemClicked(Item* item, int32_t index, int32_t type);
    void OnItemLongPress(Item* item, int32_t index);
    void OnBtnBackClicked();
    void OnBtnUpdateClicked();
    void OnDisplayTimeout();
    void OnListPosChanged();
    void OnUpdateTunerDynamicList();
    void refresh_screen();
    void UpdatStationList();
    void UpdateActiveItem();

private:
    // Member names are stock's where a log string gives them (mBackBtn,
    // mBtnUpdate, mDynamicList, mNoStation), else ours. Offsets are stock's.
    uint8_t m_fm_list[kListBufSize];                          // +0x06c: 12-byte header + up to 70 FM records
    uint8_t m_am_list[kListBufSize];                          // +0x3c0: 12-byte header + up to 70 AM records
    uint8_t m_list_changed;                                   // +0x714: new station data to show
    uint8_t m_list_shown;                                     // +0x715
    uint8_t m_popup_above;                                    // +0x716: Pause found a popup above
    uint8_t m_flag717;                                        // +0x717
    STDPlusLogicalControlLibrary::IgdtButton* mBackBtn;       // +0x718
    STDPlusLogicalControlLibrary::IgdtButton* mBtnUpdate;     // +0x71c
    STDPlusLogicalControlLibrary::DynamicList* mDynamicList;  // +0x720
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;      // +0x724: "AM / FM station list"
    STDPlusLogicalControlLibrary::IgdtTextItem* mNoStation;   // +0x728
    QTimer m_display_timer;                                   // +0x72c: 120 s, OnDisplayTimeout
    QTimer m_update_timer;                                    // +0x75c: 32 ms, OnUpdateTunerDynamicList
    // Stock also constructs a third QTimer at +0x744 that nothing in the
    // page starts or connects; ours has none.
    uint8_t m_is_fm;                                          // +0x774: 1 FM list, 0 AM list
    int32_t m_fm_count;                                       // +0x778
    int32_t m_fm_index;                                       // +0x77c
    int32_t m_fm_top_idx;                                     // +0x780
    int32_t m_am_count;                                       // +0x784
    int32_t m_am_index;                                       // +0x788
    int32_t m_am_top_idx;                                     // +0x78c
    int32_t m_scroll_idx;                                     // +0x794
    int32_t m_prev_active;                                    // +0x798
    int32_t m_cur_count;                                      // +0x79c
    VTunerData::StoreStationInfo m_selected_station;          // +0x7a0..+0x7a8 (freq, ps, empty)
    uint8_t m_no_station;                                     // +0x7a8
    uint8_t m_push_pressed;                                   // +0x7ac: knob push state 3 / 5
    uint8_t m_push_held;                                      // +0x7ad: +0x7ac when a long press opened 0xfd
    uint8_t m_refresh_am;                                     // +0x7ae: UpdatStationList may redraw the AM list
    uint8_t m_refresh_fm;                                     // +0x7af: ... and the FM list
    uint8_t m_update_pressed;                                 // +0x7b0
    int32_t m_list_msgs;                                      // +0x7b4: 0x40 messages since Resume
    uint8_t m_list_header[12];                                // +0x7b8: header of the last 0x40
    int32_t m_list_ready;                                     // +0x7c4: 1 after the first 0x40
};

#endif
