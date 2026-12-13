// Stock source: display/page/media/vmediabrwpage.cpp (printlog file names).
//
// Media browser page (screen 0x4f, layer 1; vtable 0x008e5360, ctor
// 0x0011d808), pushed by the media main page's Selection button or the
// tune knob. It lists the folder the daemon browses on the current USB /
// SD / iPod device or the connected Bluetooth player's AVRCP folders:
//  - the headline (InitHeadline 0x001133fc): source-select button, the
//    path buttons of up to four folder levels (SrcRoot / Folder1 / Folder2
//    and the folder names) and Back;
//  - the list (InitListItem 0x0011906c): an 18-row pool (row 0 a
//    VPlayListButtonCtrl carrying the Play / Mix / Repeat buttons, rows
//    1..17 VMediaBrwListBtnCtrl) under a DynamicList whose data source is
//    this page (second base ListDataSource at +0x68). Rows show
//    VMediaBrowseCache entries, which the cache fetches in windows of 20.
//
// Messages (OnReceiveMsg, 0x00117e74): 0x11 BROWSE_PATH_INFO (headline,
// cache init), 0x12 BROWSE_ENTRY_INFO (cache store, highlight), 0x19 play
// event (follow the playing track), 0x0e auto mode, 0x17 device removed.
//
// Level (+0x78): 0 the source list, 1..5 folder depth from the path info,
// 6 while the first path info is awaited. Type (+0x70): 1 USB, 2 SD, 4 iPod,
// 6 BT, 7 AUX; device (+0x74): the daemon device (1 USB, 2 SD, 3 iPod).
//
// IGDT key handler of screen 0x4f (IgdtKeyHandler, stock 0x0010fdb0): the
// tune knob moves the list cursor, the knob push presses the selection,
// RADIO on an inactive page removes the media main page's screen.
//
// Threading: VDisplayTask thread only (timers, slots, IGDT key handler,
// OnReceiveMsg under the page mutex). The browse device for the VMF thread
// is published through SetActiveMediaBrowseDevice (atomic).
#ifndef RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIABRWPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIABRWPAGE_H

#include <stdint.h>

#include "control_logic/subsystem/bt/bt_browse.h"
#include "display/cache/vmediabrowsecache.h"
#include "display/controls/controlparts/listdatasource.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class QTimer;
class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class DynamicList;
class IgdtButton;
class IgdtTextItem;
class VMediaBrwListBtnCtrl;
class VStateIconChangButtonCtr;
} // namespace STDPlusLogicalControlLibrary

class VMediaBrwPage : public VBasePage,
                      public STDPlusLogicalControlLibrary::ListDataSource,
                      public VMediaBrowseCacheClient {
    Q_OBJECT
public:
    VMediaBrwPage();
    virtual ~VMediaBrwPage();

    // Stock 0x0010ccdc (vtable slot 0xf0, no decompile export): 0x4f.
    virtual int GetScreenId() const;
    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);

    // Stock vtable slots 0x10c / 0x110 (no decompile export).
    virtual void RREUpHandler();
    virtual void RREDnHandler();

    // ListDataSource (stock slots 0x120 / 0x124).
    virtual void BindDataToItem(int32_t index, STDPlusLogicalControlLibrary::Item* item);
    virtual int32_t GetItemCount();

    // VMediaBrowseCacheClient.
    virtual void RequestBrowseUpdate(uint8_t device, uint16_t start, uint8_t count);
    virtual void CacheWindowChanged(uint16_t first_index, bool caching);

    // Stock vtable slot 0x128: the playing row of the folder shows the
    // play / pause icon, the previous one goes back to a plain row.
    virtual void SetHighLightItem();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    // VDisplayTask::SlotMediaPlayPauseNotify (0x000657ec): rows keep their
    // texts (SetBinding 0x00117e2c) while the list rebinds for the new play
    // state.
    void RefreshForPlayPause();

    // For the subfolder confirm popup (0xb5): the browsed device (+0x74),
    // SetPlayFromBrowse (0x0010d170) and 0x0010f874 (the 1 s play-mode
    // timer).
    int GetDevice() const { return m_device; }
    void SetPlayFromBrowse();
    void StartPlayModeTimer();

    // Ours (host tests / harness): the level, entry count and highlight.
    int GetLevel() const { return m_level; }
    uint16_t GetEntryCount() const { return m_entry_count; }
    uint16_t GetHighlight() const { return m_highlight; }

    // moc matches slot signatures by text: the connects say Item*.
    typedef STDPlusLogicalControlLibrary::Item Item;

public slots:
    void OnItemClicked(Item* item, int32_t index, int32_t type);
    void OnBtnSrcSelClicked(Item* item, int32_t x, int32_t y, int32_t type);
    void OnBtnPathClicked(Item* item, int32_t x, int32_t y, int32_t type);
    void OnBtnSrcRootClicked(Item* item, int32_t x, int32_t y, int32_t type);
    void OnBtnBackClicked(Item* item, int32_t x, int32_t y, int32_t type);
    void OnBtnFolder1Clicked(Item* item, int32_t x, int32_t y, int32_t type);
    void OnBtnFolder2Clicked(Item* item, int32_t x, int32_t y, int32_t type);
    void OnBtnPlayClicked(Item* item, int32_t x, int32_t y, int32_t type);
    void OnBtnMixClicked(Item* item, int32_t x, int32_t y, int32_t type);
    void OnBtnRepeatClicked(Item* item, int32_t x, int32_t y, int32_t type);
    void OnScorllbarbgPress(Item* item, int32_t x, int32_t y, int32_t type);
    void OnUpbuttonRelease(Item* item, int32_t x, int32_t y, int32_t type);
    void OnDownbuttonRelease(Item* item, int32_t x, int32_t y, int32_t type);
    void OnUpbuttonHold(Item* item, int32_t x, int32_t y);
    void OnDownbuttonHold(Item* item, int32_t x, int32_t y);
    void OnIndicatorForPage(Item* item, int32_t x, int32_t y);
    void SlotFollowModeTimerOut();
    void SlotPlayModeTimerOut();
    void SlotLoadingTimerOut();
    void SlotPlayWaitTimerOut();
    void SlotTrackErrorTimerOut();
    void SlotNoPlayFileTimerOut();
    void OnScrollBarDisplayed(bool displayed);
    void SlotBindDataFinish();

private:
    void InitPageInfo();
    void InitHeadline();
    void InitListItem();
    STDPlusLogicalControlLibrary::VStateIconChangButtonCtr* CreatePlayButton(int32_t x, int32_t y, int32_t w,
                                                                             uint32_t tag, uint32_t vis,
                                                                             uint32_t dyn_base, uint32_t bg_tag,
                                                                             int bg_form, bool with_cursor);
    STDPlusLogicalControlLibrary::VMediaBrwListBtnCtrl* CreateRow(int i);
    void SetButtonTextGlowId(STDPlusLogicalControlLibrary::IgdtButton* button);

    // Helpers named after stock where the printlog names them; the rest
    // are named for what they do.
    void UpdateSourceType();
    void SetAwaitingLevel();
    void UpdateHeadData(const uint8_t* path, const char* text = 0);
    void UpdateLevelIconStates(const uint8_t* path);
    void UpdateSourceIconStates();
    void ShowPlayModeBtnForPath(int with_path);
    void ShowPlayModeBtn(int type);
    void UpdatePlayModeStates();
    void SetPlayModeStates(bool on);
    void UpdateCacheData();
    void DispFollowModeContent();
    void ScrollToHighlight();
    void ScrollToPathItem();
    void ShowBlankList();
    void DispNoPlayableFile();
    void ShowAuxContent();
    void SetSrcListData(int32_t index, STDPlusLogicalControlLibrary::Item* item);
    void UpdateListData(int32_t index, STDPlusLogicalControlLibrary::Item* item);
    void BindEntry(int32_t index, STDPlusLogicalControlLibrary::Item* item);
    void SelectSource(int32_t index);
    void StartDeviceBrowse(int type, int device);
    void StartBtBrowse(bool reset_path);
    void EndBtBrowse();
    void NavigateBtBrowse(const BtCommand& command);
    void ShowBtStatus();
    void UpdateBTAudioHeadData();
    void UpdateBTAudioListData(int32_t index, STDPlusLogicalControlLibrary::Item* item);
    void ClickBtItem(int32_t index);
    void ReceiveBtBrowse(const DISPLAY_MSG& msg);
    void ClickUsbSdItem(STDPlusLogicalControlLibrary::Item* item, int32_t index);
    void EnterFolder(int32_t index);
    void HandlePlayEvent(const uint8_t* data);
    void DeviceRemoved(uint8_t device);
    bool FindIpodPlayingEntry();
    void ShowListLoading();
    void StopTrackError();
    void SetLineVisible(bool visible);
    void RefreshList();
    void RefreshPlayModeButtons();
    void ResetFollowMode();
    int OnKnobPush(int state);
    bool KnobPermitted();
    void PlayModeAction(int knob);
    void NoPlayFileSelect();
    void SwitchSourceFromBrowse(uint16_t index);
    void BrowseBack(uint8_t back);
    void LoadingTimeout();
    void SetFirstIndexOffsetCb(int first);
    void SetCachingStatusCb(bool caching);
    bool IsCurrentSource() const;
    bool IsFollowSource() const;
    bool HasPlayRow();
    bool IsSameDevicePath() const;
    void DeselectPlayButtons();

    void StartTimer(QTimer* timer, int ms);
    void StopTimer(QTimer* timer);
    void HideItemLoading();
    void HideListLoading();

    int m_type;                   // +0x70
    int m_device;                 // +0x74
    int m_level;                  // +0x78
    int m_ipod_category;          // +0x7c
    uint16_t m_entry_count;       // +0x80
    uint16_t m_highlight;         // +0x82: 1-based playing entry, 0xffff none
    bool m_follow;                // +0x84
    bool m_followed;              // +0x85
    int m_play_btn_type;          // +0x88
    bool m_scrollbar_shown;       // +0x8c
    bool m_awaiting_path;         // +0x8d
    bool m_list_ready;            // +0x8e
    int m_first_update;           // +0x90
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_src_sel;       // +0x94
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_path1;         // +0x98
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_path2;         // +0xa0
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_src_level2;    // +0xa4
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_path3;         // +0xac
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_src_level3;    // +0xb0
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_folder1_l3;    // +0xb4
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_path4;         // +0xbc
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_src_level4;    // +0xc0
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_folder1_l4;    // +0xc4
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_folder2_l4;    // +0xc8
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_path5;         // +0xcc
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;          // +0xd0
    STDPlusLogicalControlLibrary::VStateIconChangButtonCtr* m_btn1_play;    // +0xd4
    STDPlusLogicalControlLibrary::VStateIconChangButtonCtr* m_btn2_play;    // +0xd8
    STDPlusLogicalControlLibrary::VStateIconChangButtonCtr* m_btn2_mix;     // +0xdc
    STDPlusLogicalControlLibrary::VStateIconChangButtonCtr* m_btn3_play;    // +0xe0
    STDPlusLogicalControlLibrary::VStateIconChangButtonCtr* m_btn3_mix;     // +0xe4
    STDPlusLogicalControlLibrary::VStateIconChangButtonCtr* m_btn3_repeat;  // +0xe8
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_center;     // +0xec
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_center_b;   // +0xf0
    QTimer* m_follow_timer;       // +0xf4, 60 s
    QTimer* m_play_mode_timer;    // +0xf8, 1 s
    QTimer* m_loading_timer;      // +0xfc, 3 s
    QTimer* m_play_wait_timer;    // +0x100, 3 s
    QTimer* m_track_error_timer;  // +0x104, 3 s
    QTimer* m_no_play_file_timer; // +0x108, 2 s
    VLoadingCtrl* m_item_loading; // +0x10c
    VLoadingCtrl* m_list_loading; // +0x110
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_loading;    // +0x114
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_loading_b;  // +0x118
    uint32_t m_clicked_index;     // +0x11c
    bool m_knob_select;           // +0x120
    int m_first_offset;           // +0x12c
    bool m_caching;               // +0x129
    bool m_binding;               // +0x134
    bool m_folder_btn_lock;       // +0x136
    uint8_t m_folder_btn_level;   // +0x137
    bool m_root_btn_lock;         // +0x138
    bool m_shuffle_on;            // +0x135
    // DEVIATION: stock reads the last play event from VMediaProxy +0xe1c;
    // ours keeps payload bytes 1..15 here.
    uint8_t m_play_event[15];
    BtBrowse m_bt_browse;
    std::string m_bt_title;
    bool m_bt_browse_open;
    bool m_bt_playing;
    bool m_bt_awaiting_entries;
    int32_t m_bt_window_request;
    STDPlusLogicalControlLibrary::CompositeItem* m_cursor;         // +0x130
    STDPlusLogicalControlLibrary::DynamicList* m_list;             // +0x6c
};

#endif
