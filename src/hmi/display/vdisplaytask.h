// Stock source: display/vdisplaytask.cpp (printlog file names).
//
// VDisplayTask (singleton 0x00973fcc, moc metaobject 0x008e3ed8): the
// display thread. Every page lives and runs on it: the page requests of
// VDisplayProxy (IDisplaySink, called from any thread) are queued signals
// into OnShowPage / OnForceShowPage / OnClosePage, and touch input arrives
// queued from VMultiTouch (raw tslib) and from the igdtTask render thread
// (IGDT node touches, SigIgdtTouchEvent). Hard keys VControlTask reports
// (SigKeyEventNotify) go to the IGDT wrapper and back to VControlTask.
// Proxy notifications arrive through PostSubsystemMsg (any thread), queued
// as a DISPLAY_MSG to SubsystemNotifyMsgSlot, which hands them to the active
// pages (VPageManager::DispatchMsg).
//
// Start-up (main 0x00010e58), after VControlTask::Init / Run:
//   new VDisplayTask; Init(); Run();
// Init creates VPageManager and igdtTask (the render thread starts here).
#ifndef RCD330_HMI_DISPLAY_VDISPLAYTASK_H
#define RCD330_HMI_DISPLAY_VDISPLAYTASK_H

#include <QtCore/QMetaType>

#include <stdint.h>

#include "control_logic/input/input_decoders.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/display_msg.h"
#include "display/igdt/igdt_touch.h"
#include "service/utility/vbasetask.h"

class QTimer;
class VMultiTouch;

// IGDT touch carried across threads (registered as "GFX_MGR02_TOUCH_QDATA"):
// IgdtTouchEvent plus four words stock always sends as 0.
struct GFX_MGR02_TOUCH_QDATA {
    int32_t x;
    int32_t y;
    uint32_t type;
    uint32_t reserved[4];
};

class VDisplayTask : public VBaseTask, public IDisplaySink {
    Q_OBJECT
public:
    VDisplayTask();
    virtual ~VDisplayTask();
    // The object the constructor registered (NULL before).
    static VDisplayTask* Instance();

    void Init();
    // Starts the touch reader and this task's thread.
    void Run();

    // Any thread (proxies call it from RecieveVmfMsg on the VMF thread): packs
    // a DISPLAY_MSG (type kDisplayMsgVmf) and queues it to the active pages.
    // Never blocks and takes no page lock. data == NULL is ignored.
    void PostSubsystemMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    // Any thread (VMediaProxy): as PostSubsystemMsg with type kDisplayMsgMedia.
    void ScheduleBacklight(int delayMs);
    void PostCarAdaptation() { emit SigForceShowCarSetuppage(); }
    void PostBapMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    void PostPowerMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    void PostVersionMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    void PostCalendarMsg(const uint8_t* data, uint16_t len);
    void PostLanguageMsg(uint8_t lang);
    void PostDisplayMsg(uint8_t sub_code);
    void PostAudioSubsystemMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    void PostBtSubsystemMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    void PostPssSubsystemMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    void PostMediaSubsystemMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    void PostServiceMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    void NotifySwdlProgress(uint8_t progress);
    void NotifySwdlSetProgressFlag();
    void NotifySwdlClearProgressFlag();
    void PostDiagTouchCheck();
    void PostDiagAdaptationRefresh();
    void PostDiagScreenTransition(uint8_t scr_id, bool show);
    // Any thread (VMediaProxy::SetHmiPlayMode 0x000d7660): emits
    // SigMediaPlayPauseNotify (stock signal 24, stub 0x003afc90).
    void NotifyMediaPlayPause();

signals:
    // IDisplaySink: emitted from any thread, queued to the On* slots.
    void SigShowPage(unsigned char scr_id);
    void SigForceShowCarSetuppage();
    void SigForceShowPage(unsigned char scr_id);
    void SigClosePage(unsigned char scr_id);
    void SigRemoveAllPage();
    void SigIgdtTouchEvent(uint tag, GFX_MGR02_TOUCH_QDATA data);
    // Queued to SubsystemNotifyMsgSlot.
    void SigSubsystemNotifyMsg(DISPLAY_MSG msg);
    // Queued to SlotMediaPlayPauseNotify.
    void SigMediaPlayPauseNotify();
    // Phase 3h SWDL / Diag queued transitions.
    void SigVserviceGetInputSWDLProgress(unsigned char progress);
    void SigVserviceSetSWDLProgressFlag();
    void SigVserviceClearSWDLProgressFlag();
    void SigDiagTouchCheck();
    void SigDiagAdaptationRefresh();
    void SigDiagScreenTransition(unsigned char scr_id, bool show);

private slots:
    virtual void InitializeSlot();
    void SlotMediaPlayPauseNotify();
    void VserviceGetInputSWDLProgressSlot(unsigned char progress);
    void VserviceSetSWDLProgressFlagSlot();
    void VserviceClearSWDLProgressFlagSlot();
    void OnDiagTouchCheck();
    void OnTouchScanTimeOut();
    void OnDiagAdaptationRefresh();
    void OnDiagScreenTransition(unsigned char scr_id, bool show);
    void OnShowPage(unsigned char scr_id);
    void OnForceShowCarSetupPage();
    void OnForceShowPage(unsigned char scr_id);
    void OnClosePage(unsigned char scr_id);
    void OnRemoveAllPage();
    void OnRemoveHighestPage();
    void SubsystemNotifyMsgSlot(DISPLAY_MSG msg);
    void OnDisplayTimeOut();
    void OnTouchEvent(VMULTITOUCH_DATA data);
    void OnIgdtTouchEvent(uint tag, GFX_MGR02_TOUCH_QDATA data);
    void SlotKeyEventNotify(unsigned char key, unsigned char state);

private:
    static void IgdtTouchCallback(uint32_t tag, const IgdtTouchEvent& ev, void* ctx);

    VMultiTouch* m_multitouch;  // +0x14
    bool m_wake_touch;
    int m_backlight_ticks;     // +0x2c
    QTimer* m_display_timer;    // +0x1c (20 ms)
    QTimer* m_touch_scan_timer; // +0x30 (180000 ms)
    int32_t m_diag_touch_state; // +0x34 (0 pressed, 1 released/untouched)
    int m_eol_touch_check_pending; // 0x00969970 (initial 1)
};

#endif
