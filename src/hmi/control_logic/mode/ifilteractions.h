// File name is ours; stock name unknown.
//
// What the notify/command filters ask of the rest of the HMI. Stock filters
// call the proxy singletons, VPageManager and VControlTask directly; here
// they go through this interface so control_logic/mode builds and is tested
// on the host without Qt or VMF. VControlTask implements it on target.
// Each method names the stock function it stands for.
#ifndef RCD330_HMI_CONTROL_LOGIC_MODE_IFILTERACTIONS_H
#define RCD330_HMI_CONTROL_LOGIC_MODE_IFILTERACTIONS_H

#include <stdint.h>

class IFilterActions {
public:
    virtual ~IFilterActions() {}

    // VDisplayProxy
    virtual void SetMainPage(int audio_src, int force) = 0;  // 0x00054fcc
    virtual void InsertPage(int page_id) = 0;                // 0x00054314
    virtual void ShowPopPage(uint8_t pop_id) = 0;            // 0x00053d94
    virtual void ClosePopPage(uint8_t pop_id) = 0;           // 0x00053b98 ClosePage
    virtual int GetTopPopPage() const = 0;                   // 0x00050ce0
    virtual void ForceShowScreen(uint8_t scr_id) = 0;        // 0x00053020
    virtual void NotifyHmiOn() = 0;                          // 0x000500b4
    virtual int GetMainPage() const = 0;
    virtual int GetCurDisplayPage() const = 0;               // 0x00050590
    // +0xc8, set by the first hmi_wrapper_igdt_show (0x00060f54).
    virtual bool IsIgdtShown() const = 0;                    // 0x000517fc
    virtual void UpdateBacklight() = 0;                      // 0x00050bcc
    virtual int GetPopPageState(uint8_t pop_id) const = 0;   // 0x00050058 (1 shown)
    virtual void ForceClosePopPage(uint8_t pop_id) = 0;      // 0x000537fc ForceClosePage
    virtual void ResetPopTimer(uint8_t pop_id) = 0;          // 0x00050c64
    virtual void RemoveMainPage(int audio_src) = 0;          // 0x000506d0
    virtual bool GetPopupConsumedKey() const { return false; }  // 0x00050b88
    virtual void SetPopupConsumedKey(bool) {}                   // 0x00050b80
    virtual void RemoveHighestPage() {}                         // 0x003ae7f0 SigRemoveHighestPage

    // VPageManager (Task 9): IGDT screen ids.
    virtual int GetCurrentScreen() const = 0;                // 0x0002bb60
    virtual int GetBaseScreen() const = 0;                   // 0x0002bb70
    virtual bool IsScreenShown(uint8_t scr_id) const = 0;    // 0x0002b8b8
    virtual bool IsScreenInStack(uint8_t scr_id) const = 0;  // 0x0002bbf8
    virtual bool HasScreenEntry(uint8_t scr_id) const = 0;   // 0x0002bb78
    // A non-popup screen is shown above scr_id's layer (0x0002be30).
    virtual bool IsScreenCovered(uint8_t scr_id) const = 0;
    // Car page (screen 10) flag +0x1448 (0x0025cb18) and state +0x208
    // (0x00262fb4); 0 while screen 10 is not shown.
    virtual int GetCarPageFlag() const = 0;
    virtual int GetCarPageState() const = 0;

    // VAudioProxy
    virtual void StartHMISourceTimer(int) {}
    virtual void ClearStationPs() {}
    virtual void SetAudioRequest(bool) {}
    virtual void SetSecondaryAudioChannel(uint8_t) {}
    virtual int GetLastMediaChannel() const { return 0; }
    virtual int GetAudioMode() const = 0;                    // 0x00046fb8
    virtual void PlayKeyBeep() = 0;                          // 0x000490cc onSetBeepCmd
    virtual void SetAudioMode(int mode) = 0;                 // 0x0004875c InsertAudioMode
    virtual void RemoveAudioMode(int mode) = 0;              // 0x000484f0
    virtual void SetTargetAudioChannel(int channel) = 0;     // 0x000470ac SetTargetPrimaryAudioChannel
    virtual int GetPrevAudioMode() const = 0;                // 0x00046fc0
    virtual int GetSecondaryAudioChannel() const = 0;        // 0x00047128
    virtual int GetActualAudioChannel() const = 0;           // 0x0004aec8
    virtual void SetActualAudioChannel(int channel) = 0;     // 0x0004ae98

    // VAMFMProxy
    // OnGetCurrentInfoOpera 0x000ad104 + OnGetTunerListOpera 0x000ad1a4 +
    // OnGetSeekmodeOpera 0x000ae1f0, always called together by the filters.
    virtual void QueryTunerInfo() = 0;
    virtual int GetTunerBand() const = 0;                    // 0x000af314 (+0x12)
    virtual int GetTunerState() const = 0;                   // 0x000af304 (+0x14)
    virtual int GetPrevTunerState() const = 0;               // 0x000af30c (+0x1e)
    virtual void TunerScanStop() = 0;                        // 0x000adbd0 OnScanStopOpera

    // VPowerProxy
    virtual bool IsHMIOn() const = 0;                        // 0x0005a0b8
    virtual bool IsTempProtect() const = 0;                  // 0x0005b9cc
    virtual int GetAuxMode() const = 0;                      // 0x000563bc
    virtual int GetPowerState() const = 0;                   // 0x0005a068
    virtual int GetPlatformType() const = 0;                 // 0x0005a0a0
    virtual bool GetRemoteWakeFlag() const = 0;              // 0x0005a850
    virtual int GetSdSlotStatus() const = 0;                 // +0x17 (PA_OUT_DEV_STS)
    virtual int GetDiscStatus() const = 0;                   // +0x14 (group 0x0c sub 0x0f)
    virtual void SetKeyWakeFlag() = 0;                       // +0x0b = 1

    // VAppConnectProxy
    virtual int GetRegionMode() const = 0;                   // 0x00347498
    virtual int GetAppDeviceType() const = 0;                // 0x00347580 (+0x1c)
    virtual int GetAppConnectSubMode() const = 0;            // 0x00347490
    // 0x003472b4: three Apple session status bytes (CarPlay / iAP).
    virtual void GetAppleDeviceStatus(uint8_t* a, uint8_t* b, uint8_t* c) const = 0;
    virtual int GetAppConnectSessionState() const = 0;       // +0x35c
    virtual int GetCarPlayState() const = 0;                 // VCarPlayProxy 0x0032d4f0

    // Phase-3 subsystem state the filters read.
    virtual bool IsBrowsePlayModeTimerActive() const = 0;    // 0x0010f8c0
    virtual int GetMediaDeviceFlags() const = 0;             // VMediaProxy 0x000d7088
    virtual int GetMediaDeviceState() const = 0;              // VMediaProxy 0x000d7088
    virtual void HandlePhoneKey() {}
    virtual int GetBtCallCount() const { return 0; }
    virtual int GetBtCallState(uint8_t index) const { (void)index; return 0; }
    virtual void ResetBtAudioCmdComplete() {}
    virtual bool IsBtVoiceDialActive() const { return false; }
    virtual void DeactivateBtVoiceDial() {}
    virtual int GetBtA2dpConnectState() const = 0;            // VBTProxy 0x000c2b90
    virtual bool IsCurrentMediaSource(uint8_t device) const = 0; // VAudioProxy 0x0004ae04
    virtual void SwitchToNoMediaMode(uint8_t channel) = 0;      // VMediaProxy 0x000d832c
    // VAudioProxy 0x00046ffc: availability by index (0 CD, 1 iPod, 2 USB, 3 SD).
    virtual bool IsMediaDeviceAvailable(int index) const = 0;

    // VMediaProxy
    virtual void ClearMediaData(int mode) = 0;                   // 0x000d7dd8
    virtual uint32_t GetMountPopupDevice() const = 0;            // 0x000d8824
    virtual void SetMountPopupDevice(uint32_t dev) = 0;          // 0x000d8814
    virtual int GetMountDevice() const = 0;                      // 0x000d7454
    virtual void SetMediaErrorType(uint8_t device, uint8_t type) = 0;  // 0x000d85ac..0x000d85dc
    virtual int GetMediaErrorType(uint8_t device) const = 0;     // 0x000d85b4..0x000d85e4
    virtual void SetMediaDeviceReady(uint8_t device) = 0;        // +0x04..+0x07 = 1
    virtual void SetMediaErrorCode(uint8_t code) = 0;            // 0x000d8624
    virtual uint8_t GetFirstMediaChannel(uint8_t mask) const = 0;            // 0x000d7328
    virtual bool IsMediaChannelAvailable(uint8_t ch, uint8_t mask) const = 0;  // 0x000d71b8
    virtual uint8_t GetNextMediaChannel(uint8_t ch, uint8_t mask) const = 0;   // 0x000d7234
    virtual bool MediaChannelHasError(uint8_t ch) const = 0;                   // 0x000d8640
    virtual int GetMirrorLinkState() const = 0;              // VMirrorLinkProxy 0x000dca70

    // VControlTask / VKeyDriver / igdt_wrapper
    virtual void StartKeyTimer(int ms) = 0;                  // 0x000306e0
    virtual void StopKeyTimer() = 0;                         // 0x00030768
    virtual int GetActiveKeyCode() const = 0;                // VKeyDriver (0x000aa64c) +0x10
    virtual bool IsMultiHardkeyPermit() const = 0;           // 0x00062d50
    // Phase 3h Task 1: SETUP long-press Service Mode / ETM entry gates.
    virtual bool IsEngineeringModeEnabled() const { return true; }  // VDiagProxy 0x001fce4c
    virtual bool IsSafeCodeLocked() const { return false; }
    virtual void PrepareServiceModeEntry() {}                       // VServiceData::SetDownloadType(0)
    virtual void FinishServiceModeEntry() {}                        // VServiceData::SetShowPageMode(0)
    virtual void CloseScreen(uint8_t scr_id) { (void)scr_id; }      // VDisplayProxy::RemovePage
    // VControlTask 0x00032a60 -> SigKeyEventNotify(key, state).
    virtual void NotifyDisplayKey(uint8_t key, uint8_t state) = 0;
    virtual void NotifyBapKey(uint8_t key, uint8_t state) = 0;  // VBAPProxy 0x000b014c

    // OPS / Camera boundary (Task 8: VCameraNotifyFilter 0x000ac2e0)
    virtual int GetOpsPopupMode() const { return 0; }           // VBAPProxy 0x000b6ca8
    virtual bool GetOpsRvcFlag() const { return false; }        // VBAPProxy +0x96c
    virtual void SetRvcOnNotify() {}                            // VAudioProxy 0x00049378
    virtual void SetRvcOffNotify() {}                           // VAudioProxy 0x00049450
    virtual void CheckBacklightAfterCamera() {}                 // VPowerProxy 0x0005a680
};

#endif // RCD330_HMI_CONTROL_LOGIC_MODE_IFILTERACTIONS_H
