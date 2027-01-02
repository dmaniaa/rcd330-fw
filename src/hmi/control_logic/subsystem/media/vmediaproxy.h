// Stock source: control_logic/subsystem/media/vmediaproxy.cpp
//
// opt/media proxy: media commands (VMF group 0x29, wire bytes from
// media_cmd), the 0x2a / 0x1f / 0x20 / 0x70 receive path and the cached media
// state (MediaProxyState) the media pages and filters read.
//
// Threads: RecieveVmfMsg runs on the VMF thread with the listener mutex held;
// it never takes VPageManager's page mutex (the browse device comes from an
// atomic) and never blocks. The TX methods run on the control / display
// threads. As in stock, the single-byte state they share (m_ballacheIndex,
// play_started, the getters' fields) is not locked.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_MEDIA_VMEDIAPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_MEDIA_VMEDIAPROXY_H

#include <stdint.h>

#include "service/utility/vbaseproxy.h"
#include "control_logic/subsystem/media/media_cmd.h"
#include "control_logic/subsystem/media/media_proxy_state.h"

class VMediaProxy : public VBaseProxy {
public:
    static VMediaProxy* Instance();

    void Init();
    // Stock name (printlog): sends MSG_MEDIA_APP_DEVICE_STATE_RET.
    void OnGetMsg(uint8_t state);
    // flag: stock pData[3] (1 for a user play). The context byte comes from
    // VDisplayProxy::GetMediaPlayContext.
    void OnPlayOpera(int flag);
    void OnPauseOpera();
    void OnLongReleasePauseToIpod(uint8_t release);
    // 0x000d8834 VMediaProxy::SetSourceChanged
    void SetSourceChanged(uint8_t on) { m_state.source_changed = on; }
    void OnNextOpera();
    void OnPreviousOpera();
    void OnFfOpera();
    void OnRwOpera();
    // Mode follows the cached auto mode and audio channel.
    void OnShuffleOpera();
    void OnRepeatOpera();
    void OnDirectSeekOpera(uint32_t seconds);
    void OnStartBrowse(uint8_t dev, uint8_t p3 = 0, uint8_t p4 = 20);
    void OnBrowseIn(uint8_t dev, uint16_t index, uint8_t type, uint8_t p6);
    void OnBrowseUpdate(uint8_t dev, uint16_t start, uint8_t count);
    void OnBrowseBack(uint8_t dev, uint8_t p3 = 0, uint8_t p4 = 0);
    void OnBrowseReqPlay(uint8_t dev);
    void OnBrowseReqShuffle(uint8_t p2, uint8_t p3, uint8_t p4);
    void OnBrowseReqRepeat(uint8_t p2, uint8_t p3, uint8_t p4);
    // device: 1 / 2 pass through, 4 selects device 3, anything else 0.
    void OnUnmountOpera(int device);
    void OnLoadOrEjectOpera();
    void OnForceEjectOpera();
    // Stock printlog name is also OnLoadOrEjectOpera (item 1, the CD eject
    // key); ours is OnEjectOpera to keep 0x000d6558's name.
    void OnEjectOpera();
    void OnAutoModeScopeCmd(bool with_subfolder);
    void OnNotifyLanguage();
    void NotifyMediaUsbReset();
    void HMIPlayModeStatusNotifyCmd();
    void SetHmiPlayMode(uint8_t mode);
    void HMIAppConnectionStatusNotifyCmd(uint8_t status);
    void SwitchToNoMediaMode(uint8_t audio_channel);
    void clearMediaData(int mode);
    // DEVICE_STATE_RET availability mask, from VControlTask (VMF thread).
    void SetDeviceState(uint8_t mask);

    uint8_t GetDeviceState() const;
    bool IsMediaSource(uint8_t channel) const;
    uint8_t GetSubfolderScope() const;
    // 0x000d8a10 VMediaProxy::SetSubfolderScope
    void SetSubfolderScope(uint8_t value) { m_state.subfolder_scope = value != 0; }
    uint32_t GetMountPopupDevice() const;
    void SetMountPopupDevice(uint32_t device);
    // +0x28: device of the last mount report (0x000d7454).
    uint8_t GetMountDevice() const { return m_state.mount_device; }
    // +0x24..+0x27 by device id (0x000d85ac.. setters, 0x000d85b4.. getters).
    void SetErrorType(uint8_t device, uint8_t type);
    uint8_t GetErrorType(uint8_t device) const;
    // +0x04..+0x07 = 1 (HandleMediaDevice). Name is ours.
    void SetDeviceReady(uint8_t device);
    void SetErrorCode(uint8_t code);
    uint8_t GetErrorCode() const;
    uint8_t GetErrorCodeIpod() const;
    // +0x109e: set while the media error popup shows the iPod "no files"
    // OK layout (code 8); its Stop then restores the iPod error code.
    uint8_t GetErrorFlag() const;
    void SetErrorFlag(uint8_t flag);
    // +0x208c: the browse play-mode button tapped last (2 Mix, 3 Repeat),
    // which the subfolder confirm popup (0xb5) replays.
    void SetPlayModeButton(uint32_t button);
    uint32_t GetPlayModeButton() const;
    // +0x2761: the mount popup 0xc9 shows for the iPod.
    uint8_t GetIpodLoading() const;
    void SetIpodLoading(uint8_t loading);
    // Ours: the VMF send of VSystemMediaLoadingPopupPage 0x0015f6a8
    // (BuildMediaIpodLoadingEnd).
    void SendIpodLoadingEnd();
    // VControlTask 0x00033f20, before SetDeviceState.
    void ClearRemovedDeviceReady(uint8_t new_mask);
    // MEDIA key channel helpers (0x000d7328 / 0x000d71b8 / 0x000d7234 /
    // 0x000d8640); the context comes from VPowerProxy / VBTProxy.
    MediaChannelContext ChannelContext() const;

    // Cached replies (names are ours); false until the daemon sent one.
    bool GetMediaTagInfo(MediaTagInfo* out) const;
    bool GetMediaNameInfo(MediaNameInfo* out) const;
    bool GetMediaPlayTime(MediaPlayTime* out) const;
    bool GetBrowsePathInfo(uint8_t out[0xa8]) const;
    bool GetBrowseEntryData(uint8_t out[0xd20]) const;
    void GetMediaStatus(uint8_t out[5]) const;            // 0x000d8708
    void GetMediaRecord(uint8_t out[7]) const;            // 0x000d8724
    uint8_t GetPlayMode() const { return m_state.play_mode; }
    uint8_t GetAutoMode() const { return m_state.auto_mode; }
    // +0x11 (0x000d7444): the HMI play mode (1 playing, 0 paused).
    uint8_t GetHmiPlayMode() const { return m_state.hmi_play_mode; }
    uint8_t GetPendingBallacheIndex() const { return m_state.ballache; }
    const MediaProxyState& GetState() const { return m_state; }
    // Play / pause from the media page: play 0 pauses (and mutes when
    // unmute is 1), else plays and resumes the HMI play mode (unmuting when
    // unmute is 1). ipod: the iPod variant of the play command.
    void ControlHMIPlayMode(uint8_t play, uint8_t unmute, bool ipod);
    // Back to HMI play mode 1 (and unmute) after a hold / seek on a paused
    // source.
    void pauseRelease();
    // Mount status by VAudioProxy device index (MediaProxyGetMountStatus).
    uint32_t GetMediaMountStatus(uint8_t index) const;
    // +0x109c (0x000d59f4): gates the ballache steps. Name is ours.
    void SetPlayStarted(uint8_t started) { m_state.play_started = started; }
    // +0x109d: VMediaMainOverview::Start clears it inline. Name is ours.
    void ResetBallacheIndex() { m_state.ballache = 0; }
    // +0x109a (0x000dc47c) / +0x1099 (0x000dc49c). Names are ours.
    void SetRemovedAfterPlaytime(uint8_t v) { m_state.removed_after_playtime = v; }
    void SetPlaytimeSeen(uint8_t v) { m_state.playtime_seen = v; }
    // +0x1a28.. (0x000d7484): the elapsed time the page seeked to. Name is
    // ours; stock also stores the elapsed text.
    void SetPlayTimeElapsed(uint32_t seconds) { m_state.play_time.elapsed_seconds = seconds; }

    virtual void RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);

private:
    VMediaProxy();
    void Send(const MediaVmfMsg& msg);

    MediaProxyState m_state;
};

// DEVIATION: browse screen device shared with VmfThread without page access or locks.
void SetActiveMediaBrowseDevice(uint8_t screen_device);
uint8_t GetActiveMediaBrowseDevice();

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_MEDIA_VMEDIAPROXY_H
