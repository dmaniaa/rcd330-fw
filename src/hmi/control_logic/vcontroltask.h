// Stock source: control_logic/vcontroltask.cpp
//
// Control-logic task: owns the notify filter chain, receives power / VMF
// notifications (IPowerNotifySink) and driver hard keys, and runs the
// filters on its own thread. It is also the filters' IFilterActions, which
// it forwards to the proxies, VPageManager (IPageQuery, bound by Task 9)
// and its key timer.
//
// Threads:
// - PowersubsystemNotifyMsg runs on the VMF thread inside VmfThread::Dispatch
//   (listener mutex held). It only updates proxy state and emits
//   SigPowerSubsystemNotifyMsg, which Qt queues to this task's thread; it
//   never registers VMF groups or adds listeners.
// - PostKeyEvent may be called from any thread (input drivers); it queues
//   the key to KeyDriverNotifySlot on this task's thread.
// - KeySubsystemNotifyMsg (VDisplayTask re-posting a key no page consumed)
//   may be called from any thread; the signal is queued.
// - AMFMsubsystemNotifyMsg runs on the VMF thread inside VAMFMProxy::RecieveVmfMsg
//   (listener mutex held), like PowersubsystemNotifyMsg: it only reads and
//   updates VAudioProxy state and queues a FILTER_MSG to
//   AMFMsubsystemNotifySlot.
#ifndef RCD330_HMI_CONTROL_LOGIC_VCONTROLTASK_H
#define RCD330_HMI_CONTROL_LOGIC_VCONTROLTASK_H

#include <stdint.h>

#include "control_logic/mode/ifilteractions.h"
#include "control_logic/mode/vbasefilter.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "service/utility/vbasetask.h"

class QTimer;
class VAudioCmdFilter;
class VAudioNotifyFilter;
class VCameraNotifyFilter;
class VAMFMCmdFilter;
class VAMFMNotifyFilter;
class VDisplayCmdFilter;
class VIPCLNotifyFilter;
class VMediaNotifyFilter;
class VMediaCmdFilter;
class VPowerNotifyFilter;
class VPrehandleFilter;

// VPageManager queries the filters need (IGDT screen ids). Task 9's
// VPageManager implements it; unbound, no screen is shown.
class IPageQuery {
public:
    virtual ~IPageQuery() {}
    virtual int GetCurrentScreen() const = 0;              // 0x0002bb60
    virtual int GetBaseScreen() const = 0;                 // 0x0002bb70
    virtual bool IsScreenShown(uint8_t scr_id) const = 0;  // 0x0002b8b8
    virtual bool IsScreenInStack(uint8_t scr_id) const = 0;  // 0x0002bbf8
    virtual bool HasScreenEntry(uint8_t scr_id) const = 0;   // 0x0002bb78
    virtual bool IsScreenCovered(uint8_t scr_id) const = 0;  // 0x0002be30
};

class VControlTask : public VBaseTask, public IPowerNotifySink, public IFilterActions {
    Q_OBJECT
public:
    VControlTask();
    virtual ~VControlTask();

    // Stock returns the object the constructor registered (NULL before);
    // it does not create one.
    static VControlTask* Instance();

    // Proxy Instance()/Init() in stock order, filter metatype and signal
    // connections, then SigInitialize. Call before VmfThread::start().
    void Init();
    // Starts the task thread.
    void Run();
    // Display thread (VMediaBrwPage): queues SwitchMediaSource(type) to the
    // task thread. DEVIATION: stock emits VDisplayTask::
    // SigMediaSrcChangeByBrw, connected to this task's slot.
    void PostMediaSrcChangeByBrw(int type);

    // Any thread. code: VKeyDriver / VKnobDriver key code (1..10);
    // state: 1 pressed, 0 released.
    void PostBtAudioLost();
    void PostBtCallState(bool incoming, bool present);
    void PostBtRing(bool internal_ring);
    void PostKeyEvent(uint8_t code, uint8_t state);
    // Any thread. VDisplayTask re-posts {2, 4, {4, 1, key, state}} here when
    // no IGDT page consumed SigKeyEventNotify(key, state).
    void KeySubsystemNotifyMsg(const FILTER_MSG& msg);
    void BAPsubsystemNotifyMsg(uint8_t sub, const uint8_t* data, uint16_t len);
    void PostVolumeKey(uint8_t operation, uint8_t steps);

    // NULL unbinds.
    void SetPageQuery(IPageQuery* query);

    // IPowerNotifySink (VMF thread).
    virtual void PowersubsystemNotifyMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);

    // VMF thread (VAMFMProxy). Group 0x6f tuner notifications become
    // {notify, len + 1, {5, kind, data[1..]}} for the filter chain.
    void AMFMsubsystemNotifyMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    void AudiosubsystemNotifyMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    // VMF thread (VMediaProxy): applies DEVICE_STATE_RET to VMediaProxy and
    // queues {notify, 3 / 4, {7, kind, ...}} to the media notify filter.
    void MediasubsystemNotifyMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    // Any thread: queues {notify, 3, {0x0b, 0x03, rvc}} to VCameraNotifyFilter (0x00032184).
    void CameraSubsystemNotifyMsg(uint8_t rvc);

    // IFilterActions (task thread).
    virtual void SetMainPage(int audio_src, int force);
    virtual void InsertPage(int page_id);
    virtual void ShowPopPage(uint8_t pop_id);
    virtual void ClosePopPage(uint8_t pop_id);
    virtual int GetTopPopPage() const;
    virtual void ForceShowScreen(uint8_t scr_id);
    virtual void NotifyHmiOn();
    virtual int GetMainPage() const;
    virtual int GetCurDisplayPage() const;
    virtual bool IsIgdtShown() const;
    virtual void UpdateBacklight();
    virtual int GetCurrentScreen() const;
    virtual int GetBaseScreen() const;
    virtual bool IsScreenShown(uint8_t scr_id) const;
    virtual bool IsScreenInStack(uint8_t scr_id) const;
    virtual bool HasScreenEntry(uint8_t scr_id) const;
    virtual bool IsScreenCovered(uint8_t scr_id) const;
    virtual int GetCarPageFlag() const;
    virtual int GetCarPageState() const;
    virtual int GetPopPageState(uint8_t pop_id) const;
    virtual void ForceClosePopPage(uint8_t pop_id);
    virtual void ResetPopTimer(uint8_t pop_id);
    virtual void RemoveMainPage(int audio_src);
    virtual bool GetPopupConsumedKey() const;
    virtual void SetPopupConsumedKey(bool consumed);
    virtual void RemoveHighestPage();
    virtual void StartHMISourceTimer(int ms);
    virtual void ClearStationPs();
    virtual void SetAudioRequest(bool);
    virtual void SetSecondaryAudioChannel(uint8_t);
    virtual int GetLastMediaChannel() const;
    virtual int GetAudioMode() const;
    virtual void SetAudioMode(int mode);
    virtual void RemoveAudioMode(int mode);
    virtual void SetTargetAudioChannel(int channel);
    virtual int GetPrevAudioMode() const;
    virtual int GetSecondaryAudioChannel() const;
    virtual int GetActualAudioChannel() const;
    virtual void SetActualAudioChannel(int channel);
    virtual void QueryTunerInfo();
    virtual int GetTunerBand() const;
    virtual int GetTunerState() const;
    virtual int GetPrevTunerState() const;
    virtual void TunerScanStop();
    virtual void PlayKeyBeep();
    virtual bool IsHMIOn() const;
    virtual bool IsTempProtect() const;
    virtual int GetAuxMode() const;
    virtual int GetPowerState() const;
    virtual int GetPlatformType() const;
    virtual bool GetRemoteWakeFlag() const;
    virtual int GetSdSlotStatus() const;
    virtual int GetDiscStatus() const;
    virtual void SetKeyWakeFlag();
    virtual int GetRegionMode() const;
    virtual int GetAppDeviceType() const;
    virtual int GetAppConnectSubMode() const;
    virtual void GetAppleDeviceStatus(uint8_t* a, uint8_t* b, uint8_t* c) const;
    virtual int GetAppConnectSessionState() const;
    virtual int GetCarPlayState() const;
    virtual void ClearMediaData(int mode);
    virtual uint32_t GetMountPopupDevice() const;
    virtual void SetMountPopupDevice(uint32_t dev);
    virtual int GetMountDevice() const;
    virtual void SetMediaErrorType(uint8_t device, uint8_t type);
    virtual int GetMediaErrorType(uint8_t device) const;
    virtual void SetMediaDeviceReady(uint8_t device);
    virtual void SetMediaErrorCode(uint8_t code);
    virtual uint8_t GetFirstMediaChannel(uint8_t mask) const;
    virtual bool IsMediaChannelAvailable(uint8_t ch, uint8_t mask) const;
    virtual uint8_t GetNextMediaChannel(uint8_t ch, uint8_t mask) const;
    virtual bool MediaChannelHasError(uint8_t ch) const;
    virtual int GetMediaDeviceFlags() const;
    virtual bool IsBrowsePlayModeTimerActive() const;
    void SetBrowsePlayModeTimerActive(bool active);
    virtual void SwitchToNoMediaMode(uint8_t channel);
    virtual bool IsMediaDeviceAvailable(int index) const;
    virtual int GetMediaDeviceState() const;
    virtual void HandlePhoneKey();
    virtual int GetBtCallCount() const;
    virtual int GetBtCallState(uint8_t index) const;
    virtual void ResetBtAudioCmdComplete();
    virtual bool IsBtVoiceDialActive() const;
    virtual void DeactivateBtVoiceDial();
    virtual int GetBtA2dpConnectState() const;
    virtual bool IsCurrentMediaSource(uint8_t device) const;
    virtual int GetMirrorLinkState() const;
    virtual void StartKeyTimer(int ms);
    virtual void StopKeyTimer();
    void SetBapAckTimer(int ms, bool startup) { emit SigBapAckTimerCtl(ms, startup); }

    // Arms the "remove safely" wait for device code (2 SD, 3 USB, 4 iPod);
    // UnmountingTimeOutSlot shows popup 0x21 if it is still armed after ms.
    // Callable from any thread.
    void StartUnmountingTimer(int ms, int code);
    void StopUnmountingTimer();
    virtual int GetActiveKeyCode() const;
    virtual bool IsMultiHardkeyPermit() const;
    virtual bool IsEngineeringModeEnabled() const;
    virtual bool IsSafeCodeLocked() const;
    virtual void PrepareServiceModeEntry();
    virtual void FinishServiceModeEntry();
    virtual void CloseScreen(uint8_t scr_id);
    virtual void NotifyDisplayKey(uint8_t key, uint8_t state);
    virtual void NotifyBapKey(uint8_t key, uint8_t state);
    virtual int GetOpsPopupMode() const;
    virtual bool GetOpsRvcFlag() const;
    virtual void SetRvcOnNotify();
    virtual void SetRvcOffNotify();
    virtual void CheckBacklightAfterCamera();

    // Ours: Qt 4 signals are protected, so VMediaProxy emits through this.
    void EmitUpdatePushup();

    // 0x000343e0: start/stop the 200 ms VIP audio-mode retry timer (+0x78).
    void StartAudioRequestTimer(int ms);
    void StopAudioRequestTimer();
    // SafeCode lockout (60 s tick, 0x00035154) and assembly-line (0x00035218) timers.
    void StartSafeCodeLockTimer(bool enable);
    void StartSafeCodeAssemblyTimer();

signals:
    void SigAMFMsubsystemNotify(FILTER_MSG msg);
    void SigAudiosubsystemNotify(FILTER_MSG msg);
    void SigBtAudioLost();
    void SigBtHandover(bool visible);
    void SigBtCallState(bool incoming, bool present);
    void SigBtRing(bool internal_ring);
    void SigVolumeKey(unsigned char operation, unsigned char steps);
    void SigBtSteeringKey(unsigned char key);
    void SigMediaSubsystemNotifyMsg(FILTER_MSG msg);
    void SigCameraSubsystemNotifyMsg(FILTER_MSG msg);
    void SigPowerSubsystemNotifyMsg(FILTER_MSG msg);
    void SigKeySubsystemNotifyMsg(FILTER_MSG msg);
    void SigRemoveHighestPage();
    // Signal 31 (moc 0x003ae9d8). VMediaProxy::SetDeviceState (0x000d70a0)
    // emits it after each availability update; VMediaMainOverview::
    // updatePushup listens.
    void SigUpdatePushup();
    // Stock signature is (UINT8, UINT8); unsigned char needs no typedef
    // registration for queued connections.
    void SigKeyEventNotify(unsigned char key, unsigned char state);
    // Ours: carries PostMediaSrcChangeByBrw to SwitchMediaSource.
    void SigMediaSrcChangeByBrw(int type);
    void SigIgdtRefreshNotify(unsigned char scr_id);
    // Ours: carries PostKeyEvent to the task thread.
    void SigKeyDriverNotify(unsigned short code, int value);
    // Ours: carries Start / StopUnmountingTimer to the task thread (ms 0
    // stops).
    void SigUnmountingTimerCtl(int ms);
    void SigBapAckTimerCtl(int ms, bool startup);
    void SigAudioRequestTimerCtl(int ms);
    void SigSafeCodeLockTimerCtl(bool enable);
    void SigSafeCodeAssemblyTimerCtl();

public slots:
    // Media source buttons of the pages (moc slot 0x2f): source 1 USB, 2 SD,
    // 3 CD, 4 iPod, 6 BT, 7 AUX.
    void SwitchMediaSource(int source);

protected slots:
    virtual void InitializeSlot();

private slots:
    void KeyDriverNotifySlot(unsigned short code, int value);
    void KeysubsystemNotifySlot(FILTER_MSG msg);
    void AMFMsubsystemNotifySlot(FILTER_MSG msg);
    void AudiosubsystemNotifySlot(FILTER_MSG msg);
    void BtAudioLostSlot();
    void BtHandoverSlot(bool visible);
    void BtCallStateSlot(bool incoming, bool present);
    void BtRingSlot(bool internal_ring);
    void VolumeKeySlot(unsigned char operation, unsigned char steps);
    void BtSteeringKeySlot(unsigned char key);
    void MediasubsystemNotifySlot(FILTER_MSG msg);
    void CamerasubsystemNotifySlot(FILTER_MSG msg);
    void PowersubsystemNotifySlot(FILTER_MSG msg);
    void HMISourceTimeSlot();
    void HMIKeyTimeOutSlot();
    void StartBapAckTimer(int ms, bool startup);
    void StopBapAckTimer();
    void BapAckTimeOutSlot();
    void UnmountingTimeOutSlot();
    void UnmountingTimerCtlSlot(int ms);
    void AudioRequestTimerCtlSlot(int ms);
    void AudioRequesetTimeOutSlot();
    void SafeCodeLockTimerCtlSlot(bool enable);
    void OnSafeCodeLockTimeout();
    void SafeCodeAssemblyTimerCtlSlot();
    void OnSafeCodeAssemblyTimeout();
    void OnIgdtRefreshNotify(unsigned char scr_id);

private:
    void RegisterSignals();
    void EmitPowerMsg(const FILTER_MSG& msg);

    QTimer* m_source_timer;           // +0x18
    QTimer* m_key_timer;              // +0x14
    QTimer* m_bapAckTimer;           // +0x7c
    bool m_bapStartup;               // +0x80
    QTimer* m_audio_req_timer;        // +0x78
    QTimer* m_unmount_timer;          // +0x70
    QTimer* m_safecode_lock_timer;    // +0x8c (60 s lockout minute tick)
    QTimer* m_safecode_assembly_timer;// +0x90 (assembly-line unlock timeout)
    // +0x74: unmount wait device code, 0x11 none. Read and swapped with
    // __sync builtins (display, VMF and task threads).
    volatile int m_unmount_code;
    mutable volatile int m_browse_play_mode_timer_active;
    int m_key_tick_ms;                // +0x1c
    VAudioNotifyFilter* m_audio_notify;   // +0x24 (stock feeds it the AM/FM notifications)
    VIPCLNotifyFilter* m_ipcl_notify;     // +0x30
    VPrehandleFilter* m_prehandle;        // +0x34
    VPowerNotifyFilter* m_power_notify;   // +0x38
    VMediaNotifyFilter* m_media_notify;   // +0x44
    VMediaCmdFilter* m_media_cmd;         // +0x48
    VAudioCmdFilter* m_audio_cmd;         // +0x20
    VCameraNotifyFilter* m_camera_notify; // +0x58
    VDisplayCmdFilter* m_display_cmd;     // +0x28
    VAMFMNotifyFilter* m_amfm_notify;     // +0x4c
    VAMFMCmdFilter* m_amfm_cmd;           // +0x50
    // VMF thread only: last 0x0c:0x04 device-status fields (+0xd1..+0xd4).
    uint8_t m_dev_sts_b45;  // +0xd1
    uint8_t m_dev_sts_b01;  // +0xd2
    uint8_t m_dev_sts_b23;  // +0xd3
    uint8_t m_dev_sts_b67;  // +0xd4

    IPageQuery* m_page_query;
    bool m_logged_bad_key;     // ours: log-once flags
    bool m_logged_bap_key;
};

#endif // RCD330_HMI_CONTROL_LOGIC_VCONTROLTASK_H
