// Stock source: display/page/media/vmedia_main_overview.cpp
//
// VMediaMainOverview (screen 0x52, layer 0, 0x11d8 bytes): the media main
// page of USB / SD / iPod / AUX / BT audio. Stock code 0x00066498..0x00074a94
// (constructor 0x00074a94, IGDT key handler 0x0006992c). Members keep the
// stock offsets in their comments; the +0x90 block mirrors VMediaProxy
// +0x10a0 (the proxy's copy of the daemon's track data).
#ifndef RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIA_MAIN_OVERVIEW_H
#define RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIA_MAIN_OVERVIEW_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class QTimer;
class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class Slider;
class VMultiTextCtrl;
class VSelectButtonCtrl;
class VlpushupCtrl;
}

// The track data block (stock page +0x90..+0x1063). Name is ours.
struct MediaMainTrackData {
    uint8_t playing;            // +0x90: playtime pData[7] == 1
    uint8_t position_valid;     // +0x91: total time != 0
    uint8_t playtime_received;  // +0x92
    uint32_t track_number;      // +0x98: item 0x05
    int32_t title_len;          // +0x9c
    int32_t album_len;          // +0xa0
    int32_t artist_len;         // +0xa4
    char title[400];            // +0xac
    char album[400];            // +0x23c
    char artist[400];           // +0x3cc
    int32_t total_h;            // +0xa0c
    int32_t total_m;            // +0xa10
    int32_t total_s;            // +0xa14
    int32_t elapsed_h;          // +0xa18
    int32_t elapsed_m;          // +0xa1c
    int32_t elapsed_s;          // +0xa20
    char remaining_text[400];   // +0xa24
    char elapsed_text[400];     // +0xbb4
    char folder[400];           // +0xd44
    char file[400];             // +0xed4
};

class VMediaMainOverview : public VBasePage {
    Q_OBJECT
public:
    static void SetPushUpShown(bool shown);
    VMediaMainOverview();
    virtual ~VMediaMainOverview();

    virtual void Start();
    virtual void Stop();
    virtual void Pause();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    // Always 0x52 (also before InsertPage assigns it).
    virtual int GetScreenId() const;

    // +0x88: the audio channel Refresh built the page for (VPageManager's
    // recreate check reads it inline).
    int GetAudioChannel() const { return m_channel; }

    // IGDT key handler of screen 0x52 (registered by VPageManager).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    typedef STDPlusLogicalControlLibrary::Item Item;

public slots:
    void updatePushup();

private slots:
    void OnSourceClicked(Item* item, int32_t x, int32_t y);
    void OnBrwlistClicked(Item* item, int32_t x, int32_t y);
    void OnPreClicked(Item* item, int32_t x, int32_t y);
    void OnPreHold(Item* item, int32_t x, int32_t y);
    void OnPreLeave(Item* item, int32_t x, int32_t y);
    void OnPauseClicked(Item* item, int32_t x, int32_t y);
    void OnNextClicked(Item* item, int32_t x, int32_t y);
    void OnNextHold(Item* item, int32_t x, int32_t y);
    void OnNextLeave(Item* item, int32_t x, int32_t y);
    void OnPlaypreClicked(Item* item, int32_t x, int32_t y);
    void OnPlaynextClicked(Item* item, int32_t x, int32_t y);
    void OnSetupClicked(Item* item, int32_t x, int32_t y);
    void OnRepeatClicked(Item* item, int32_t x, int32_t y);
    void OnMixClicked(Item* item, int32_t x, int32_t y);
    void OnPuSdClicked(Item* item, int32_t x, int32_t y);
    void OnPuUsbIpodClicked(Item* item, int32_t x, int32_t y);
    void OnPuBtClicked(Item* item, int32_t x, int32_t y);
    void OnPuAuxClicked(Item* item, int32_t x, int32_t y);
    void OnProgressbarPress(Item* item, int32_t x, int32_t y);
    void OnProgressbarMove(Item* item, int32_t x, int32_t y);
    void OnProgressbarRelease(Item* item, int32_t x, int32_t y);
    void OnIndicatorStartSlider(Item* item, int32_t x, int32_t y);
    void OnIndicatorSlider(Item* item, int32_t x, int32_t y);
    void OnIndicatorendSlider(Item* item, int32_t x, int32_t y);
    void OnRefreshScreen();
    void SlotPeriodicRefreshTimerOut();
    void OnDelaysendPlayToMediaIPod();

private:
    void Init();
    void Refresh();
    void SetPlayTime();
    void StartPlayback();
    void UpdateBtPlayTime();
    void UpdateBtPlayback();
    void UpdatePlayMode();
    void TrackText();
    void HideMediaMainPushUp();
    void SetRemainingTimeX(int rem_h, int rem_m);
    void SeekToX(int x, bool send);
    void MoveIndicator(int x);
    void DisplayUpdateForShortPressPreviousOrNext(int next);
    bool IsCtrlBarBtnGlow() const;
    void SetPlayPauseButton(int index, uint32_t str_id);
    void CopyProxyTrackData();
    void ClearTimeTexts(bool next);
    void SetMediaDeviceName();
    static void StartQTimer(QTimer* timer, int ms);
    static void StopQTimer(QTimer* timer);

    STDPlusLogicalControlLibrary::VlpushupCtrl* m_pushup;  // +0x68
    uint8_t m_ff_held;            // +0x6c
    uint8_t m_rw_held;            // +0x6d
    uint8_t m_play_state;         // +0x6e: 1 while the play button shows Pause
    uint8_t m_playback_started;   // +0x6f
    uint8_t m_seeking;            // +0x70
    uint8_t m_avail_ipod;         // +0x72
    uint8_t m_avail_usb;          // +0x73
    uint8_t m_avail_sd;           // +0x74
    uint8_t m_avail_aux;          // +0x75
    uint8_t m_pushup_updated;     // +0x76
    uint8_t m_bt_ready;           // +0x77
    uint8_t m_next_pressed;       // +0x78
    uint32_t m_disabled;          // +0x7c: 0x10 browse, 0x20 prev, 0x40 play, 0x80 next
    int m_mute_status;            // +0x80: last VAudioProxy::GetMuteStatus
    int m_progress_w;             // +0x84
    int m_channel;                // +0x88
    uint8_t m_seek_ballache;      // +0x8c
    MediaMainTrackData m_data;    // +0x90
    uint8_t m_pushup_shown;       // +0x1157
    int m_prev_progress;          // +0x1164
    uint8_t m_prev_progress_valid;  // +0x1160
    uint8_t m_started;            // +0x1168
    uint8_t m_holding;            // +0x1169
    uint8_t m_skip_click;         // +0x116a
    int m_loading_countdown;      // +0x116c: -1 once playback was started
    uint8_t m_ipod_pending;       // +0x1170
    STDPlusLogicalControlLibrary::IgdtButton* m_indicator_btn;   // +0x1174
    STDPlusLogicalControlLibrary::Slider* m_slider;              // +0x1178
    STDPlusLogicalControlLibrary::IgdtButton* m_progress_btn;    // +0x117c
    STDPlusLogicalControlLibrary::CompositeItem* m_progress_fg;  // +0x1180
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_source;   // +0x1184
    STDPlusLogicalControlLibrary::IgdtButton* m_brwlist;         // +0x1188
    STDPlusLogicalControlLibrary::IgdtButton* m_pre;             // +0x118c
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_plpa;     // +0x1190
    STDPlusLogicalControlLibrary::IgdtButton* m_next;            // +0x1194
    STDPlusLogicalControlLibrary::IgdtButton* m_setup;           // +0x1198
    STDPlusLogicalControlLibrary::IgdtButton* m_pu_sd;           // +0x119c
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_pu_usb_ipod;  // +0x11a0
    STDPlusLogicalControlLibrary::IgdtButton* m_pu_bt;           // +0x11a4
    STDPlusLogicalControlLibrary::IgdtButton* m_pu_aux;          // +0x11a8
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_repeat;   // +0x11ac
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_mix;      // +0x11b0
    VLoadingCtrl* m_loading;      // +0x11b4
    STDPlusLogicalControlLibrary::VMultiTextCtrl* m_title;       // +0x11b8
    int m_indicator_w;            // +0x11bc
    QTimer* m_refresh_timer;      // +0x11c0
    QTimer* m_periodic_timer;     // +0x11c4
    uint8_t m_seek_blocked;       // +0x11c8
    uint8_t m_bt_skip;            // +0x11c9
    uint8_t m_ipod_next;          // +0x11ca
    uint8_t m_flag11cb;           // +0x11cb
    int m_ipod_seek_lock;         // +0x11cc
    int m_ipod_browse_lock;       // +0x11d0
    uint8_t m_track_text_pending;  // +0x11d4
    uint8_t m_popup_paused;       // +0x11d5
    uint8_t m_paused_under_popup;  // +0x11d6
};

#endif // RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIA_MAIN_OVERVIEW_H
