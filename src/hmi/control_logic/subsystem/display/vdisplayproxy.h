// Stock source: control_logic/subsystem/display/vdisplayproxy.cpp (printlog
// in 0x00054fcc).
//
// Logical page / popup bookkeeping between the control logic and the display
// task. Page changes leave through IDisplaySink, which VDisplayTask
// implements (bound in Task 9), so this proxy does not depend on VDisplayTask.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_DISPLAY_VDISPLAYPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_DISPLAY_VDISPLAYPROXY_H

#include <stdint.h>
#include <vector>
#include <QtCore/QMutex>
#include <QtCore/QObject>
#include <QtCore/QTimer>

#include "control_logic/subsystem/display/pop_page_table.h"
#include "service/utility/vbaseproxy.h"

class IPageQuery;

// The three VDisplayTask signals stock VDisplayProxy emits directly
// (moc metaobject 0x008e3ed8): index 13 SigShowPage (0x003afa64), 14
// SigForceShowPage (0x003afa9c) and 15 SigClosePage (0x003afad4). Arguments
// are IGDT screen ids.
class IDisplaySink {
public:
    virtual ~IDisplaySink() {}
    virtual void SigShowPage(uint8_t scr_id) = 0;
    virtual void SigForceShowPage(uint8_t scr_id) = 0;
    virtual void SigClosePage(uint8_t scr_id) = 0;
};

class VDisplayProxy : public QObject, public VBaseProxy {
    Q_OBJECT
public:
    enum { kPopPageCount = 0xb4 };
    // Popup slot states (+0x14 array); 1 = shown, 2 = closed.
    enum { kPopShown = 1, kPopClosed = 2 };

    static VDisplayProxy* Instance();

    void Init();
    // NULL drops page changes (logged) until VDisplayTask binds itself.
    void SetDisplaySink(IDisplaySink* sink);

    // Main page for an audio source; force = 1 always switches.
    void SetMainPage(int audio_src, int force);
    // Shows a logical page (1 = Tuner, 9 = App-Connect, ...).
    void InsertPage(int page_id);
    // Pushes an IGDT screen on top of the current page.
    void PushPage(uint8_t scr_id);
    // Force-shows an IGDT screen directly (0x00053020).
    void ForceShowScreen(uint8_t scr_id);
    // Shows popup slot pop_id (0x00053d94).
    void ShowPopPage(uint8_t pop_id);
    // Checks whether popup pop_id may be shown in the current power/ready state (0x00050ffc).
    bool CheckPopupToShow(uint8_t pop_id, uint32_t* allow_out);
    // Top active popup slot, or kPopPageCount (0xb4) when none (0x00050ce0).
    uint8_t GetTopPopPage() const;
    // Closes popup slot pop_id unless its minimum hold time still runs (then
    // it closes when the hold ends) (0x00053b98).
    void ClosePage(uint8_t pop_id);
    // Restarts the auto-close time of popup slot pop_id (0x00050c64).
    void ResetPopTimer(uint8_t pop_id);
    // Removes the main page of an audio source (0x000506d0).
    void RemoveMainPage(int audio_src);
    // Closes popup slot pop_id immediately, ignoring minimum hold (0x000537fc).
    void ClosePopImmediate(uint8_t pop_id);
    // Alias for ClosePopImmediate (0x000537fc).
    void ForceClosePage(uint8_t pop_id);
    // +0x4e: set when a popup page consumed a hard key (0x00050b88 / 0x00050b80).
    bool GetPopupConsumedKey() const;
    void SetPopupConsumedKey(bool consumed);
    // +0x4d: ETM radio measurement mode (0x00050b64 / 0x00050b50).
    bool GetMeasurementMode() const;
    void SetMeasurementMode(bool enabled);
    // +0x4f: CarPlay DDS control flag (0x00050bb8 / 0x00050b90, default 1 in 0x00051e8c).
    bool GetCarPlayDds() const;
    void SetCarPlayDds(bool enabled);
    // Removes an IGDT screen.
    void RemovePage(uint8_t scr_id);
    // Returns from ETM (0x39) to the active main page and closes 0xee if open (0x00054ab0).
    void ReturnFromEtm();
    int GetLanguage() const;
    int GetRegion() const;
    // Stores the region and switches the language it implies (or keeps it).
    void SetRegion(int region);
    // Stores the language and switches IGDT to it.
    void SetLanguage(int lang);
    // SetRegion, then the PSS setup write.
    void ApplyRegion(int region);

    void NotifyMuteIcon(uint8_t mute);
    bool GetTouchTone() const;
    void SetTouchTone(bool enabled);
    void RestoreTouchTone(bool enabled);
    int GetSecondaryPage() const;
    int GetMainPage() const;
    int GetCurDisplayPage() const;
    void SetMainPageId(int page_id);
    int GetPopPageState(uint32_t pop_id) const;
    void NotifyHmiOn();
    void UpdateBacklight();
    void ScheduleBacklight(int ms);
    bool ScreenOffEnabled() const;
    void SetScreenOff(bool enabled);
    void ClearBacklightTimer();
    // SafeCode anti-theft state & transitions (0x00051b08..0x00051c48, 0x000539dc, 0x00053a54, 0x00054038, 0x000540b0).
    QString GetSystemSafecode() const;
    void SetSystemSafecode(const QString& code);
    uint8_t GetSafeCodeLockState() const;
    void SetSafeCodeLockState(uint8_t state);
    uint8_t GetSafeCodeRemainingAttempt() const;
    void SetSafeCodeRemainingAttempt(uint8_t attempts);
    uint8_t GetSafeCodeLockMinute() const;
    void SetSafeCodeLockMinute(uint8_t minutes);
    void SetSafeCodeRawState(uint8_t raw);
    void SetSafeCodeUnlockSrc(uint8_t src);
    uint8_t GetSafeCodeAssemblyUnlockEnable() const;
    void SetSafeCodeAssemblyUnlockEnable(uint8_t enable);
    uint8_t GetSafeCodeAssemblyUnlockCount() const;
    void SetSafeCodeAssemblyUnlockCount(uint8_t count);
    void SyncSafeCodeAssemblyUnlockToPSS();
    uint8_t GetSafeCodeAssemblyKeyFlag() const;
    void SetSafeCodeAssemblyKeyFlag(uint8_t flag);
    uint8_t GetSafeCodeLockingFlag() const;
    void SetSafeCodeLockingFlag(bool locking);
    void ShowSafeCodeIfLocked();
    void CloseSafeCodePopups();
    void UnlockSafeCode();
    void LockSafeCode();
    // Raw +0x2c / +0x30 stores (VControlTask 0x74:0x81 path); unlike
    // SetMainPageId they have no side effects.
    void SetMainPageValue(int page_id);
    void SetPrevMainPageValue(int page_id);
    // +0xc8: set by the first hmi_wrapper_igdt_show; hard keys are dropped
    // until then (VBaseFilter::HandleLPCLHardKey).
    void SetIgdtShown(uint8_t shown);
    uint8_t IsIgdtShown() const;
    // True when scr_id (non-zero) is the screen of a popup slot.
    bool IsPopupScreen(uint8_t scr_id) const;
    // False while an entry of the popup stack is up (pages ignore touches
    // under a popup then).
    bool IsPopupStackClear() const;
    // +0xd8: context byte of the media play / pause commands
    // (VMediaProxy::OnPlayOpera pData[2]); OnPauseOpera resets it. Names are
    // ours.
    int GetMediaPlayContext() const;
    void SetMediaPlayContext(int context);
    // Stock 0x00051c50 / 0x00051c74: MMI language list bytes (+0xea..+0xee).
    void SetMmiLanguageEnabled(uint8_t idx, uint8_t enabled);
    void GetMmiLanguageList(uint8_t out[5]) const;
    // +0xef: last selected Car main view (0 = Driving data, 1 = Vehicle status).
    uint8_t GetCarViewType() const;
    void SetCarViewType(uint8_t view);
    // Stock 0x00054194 / 0x0005158c: Car FSG restriction popup (screen 0x0c) and reason code (+0xbc).
    int ShowCarFsgOperatePop(int code);
    int GetCarFsgReason() const;

    // The touch rects of the popup on screen (+0xf0, a vector of x, y, w,
    // h): 0x00052360 adds one, 0x00055328 clears them, 0x00055434 tells
    // whether (x, y) is strictly inside one. Stock reads them only in the
    // CarPlay / Android Auto touch forwarders (not ported).
    void AddPopupRect(int32_t x, int32_t y, int32_t w, int32_t h);
    void ClearPopupRects();
    bool IsInPopupRect(int32_t x, int32_t y) const;
    // 0x000518b0: a popup page hands back a hard key it closed itself on;
    // the key goes on to IGDT (hmi_wrapper_igdt_release_key) when
    // PopupKeyPasses allows it. Returns the release result, else 0.
    unsigned ReleasePopupHardKey(int key, const IPageQuery& pages);

private:
    struct PopupRect {
        int32_t x, y, w, h;
    };

    VDisplayProxy();
    void ClosePopSlot(uint8_t pop_id);
    bool CanDimDisplay() const;
    void EmitForceShow(uint8_t scr_id);

private slots:
    // 1 s popup tick (0x00054c50).
    void PopupTimeOutTick();

private:
    IDisplaySink* m_sink;
    int m_state;              // +0x04: 1 = constructed, 2 = Init done
    int m_cur_display_page;   // +0x0c
    int m_main_page;          // +0x2c
    int m_prev_main_page;     // +0x30
    uint8_t m_screen_off;    // +0x35
    int m_region;             // +0x44
    int m_language;           // +0x48
    bool m_measurement_mode;  // +0x4d
    bool m_popup_consumed_key; // +0x4e
    bool m_carplay_dds;       // +0x4f
    int m_backlight_timer;    // +0x50
    PopStack m_pop_stack;     // +0x54..+0xcc: 10-entry priority stack & hidden history
    int m_pending_popup;      // +0xd4
    int m_media_play_context; // +0xd8
    int m_car_fsg_reason;     // +0xbc
    QString m_safecode;            // +0xdc (default "0000")
    uint8_t m_safecode_lock_state; // +0xe0 (0xff unknown, 0 unlocked, 1 locked)
    uint8_t m_safecode_remaining_attempt; // +0xe1 (0xff unknown, 0..2)
    uint8_t m_safecode_lock_minute; // +0xe2 (default 60)
    uint8_t m_safecode_unlock_src; // +0xe3 (0xff locked, 0 PIN, 1 BAP, 2 assembly)
    uint8_t m_safecode_raw_state;  // +0xe4 (raw BAP 0xa2:0x09 state)
    uint8_t m_safecode_assembly_unlock_enable; // +0xe6 (0xff unknown, 0/1/2)
    uint8_t m_safecode_assembly_unlock_count;  // +0xe7 (0xff unknown, 0..50)
    uint8_t m_safecode_assembly_key_flag;      // +0xe8
    uint8_t m_safecode_locking_flag;           // +0xe9
    uint8_t m_mmi_lang_list[5];                // +0xea..+0xee
    volatile uint8_t m_car_view_type; // +0xef
    volatile uint8_t m_igdt_shown;  // +0xc8 (written on the igdtTask thread)
    mutable int m_touch_tone;  // +0x40, VMF read reply and display thread
    bool m_logged_phase3_page;  // ours: InsertPage log-once for phase-3 pages
    bool m_logged_page_fallback;  // ours: InsertPage log-once for the Tuner fallback
    int m_pop_state[kPopPageCount];    // +0x14 -> array
    PopTimerSlot m_pop_timer[kPopPageCount];  // +0x18 / +0x1c / +0x20 arrays
    QTimer m_popup_tick;  // ours, see PopupTimeOutTick
    std::vector<PopupRect> m_popup_rects;  // +0xf0
    // Guards popup stack/state/timers, SafeCode state, popup rects, and display
    // bookkeeping across VMF/control/display/main threads. Never held across
    // calls into VPageManager, m_sink, or other proxies (lock-order rule).
    mutable QMutex m_lock;
};

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_DISPLAY_VDISPLAYPROXY_H
