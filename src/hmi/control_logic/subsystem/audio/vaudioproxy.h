// Stock source: control_logic/subsystem/audio/vaudioproxy.cpp (printlog in
// 0x00048240).
//
// Audio manager proxy (opt/audio_proc): primary audio channel, source
// connection requests, and volume / mute status for the status bar.
//
// Threads: the channel fields (+0x07..+0x09) are written from the VMF
// thread (RecieveVmfMsg, and VControlTask::AMFMsubsystemNotifyMsg's 0x3e
// band-change branch inside VAMFMProxy::RecieveVmfMsg) and from the
// VControlTask thread (the filters' SetAudioMode), as in stock: single
// bytes, no lock.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_AUDIO_VAUDIOPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_AUDIO_VAUDIOPROXY_H

#include <stdint.h>
#include "control_logic/subsystem/audio/audio_queue.h"

#include "control_logic/subsystem/proxy_decoders.h"
#include "service/utility/vbaseproxy.h"

class VAudioProxy : public VBaseProxy {
public:
    static VAudioProxy* Instance();

    void Init();
    // Current primary audio channel (stock m_primary_audio_cur_channel).
    uint8_t GetAudioMode() const;
    // Last media source / No-Media (+0x44), for the media page recreate check.
    uint8_t GetActualAudioChannel() const;
    // Stores a media source channel as the actual channel; others are ignored.
    void SetActualAudioChannel(uint8_t channel);
    // True when opt/media device_id (0 CD, 1, 2, 3) plays on the current channel.
    bool IsCurrentMediaSource(uint8_t device_id) const;
    // +0x4c (stock 0x0004aec0; name ours): the last media channel that
    // played; VMediaMainOverview::Refresh picks its no-source text by it.
    uint8_t GetLastMediaChannel() const { return m_last_media_channel; }
    // Last selected media source channel (+0x14); No-Media leaves it.
    uint8_t GetPrevAudioMode() const;
    // Mute status for the status-line icon (+0x33, mute pData[2]). Name is ours.
    uint8_t GetMuteStatus() const;
    // 0x000472a4 VAudioProxy::SetMuteStatus
    void SetMuteStatus(uint8_t mute) { m_volume.mute_p2 = mute; }
    // 0x0004bbdc VAudioProxy::GetIpodMuteEnabled
    bool GetIpodMuteEnabled() const { return m_ipod_mute_enabled; }
    // 0x0004bbe4 VAudioProxy::SetIpodMuteEnabled
    void SetIpodMuteEnabled(uint8_t on) { m_ipod_mute_enabled = on != 0; }
    // +0x32: the HMI mute (mute status pData[1]). Name is ours.
    uint8_t GetHmiMute() const;
    void SetCurPrimaryAudioChannel(uint8_t channel);
    void SetTargetPrimaryAudioChannel(int channel);
    // 0x00047110 VAudioProxy::GetTargetAudioChannel
    uint8_t GetTargetAudioChannel() const { return m_target_channel; }
    void SetVolumeFocus(uint8_t row);
    uint8_t GetVolumeFocus() const { return m_volume_focus; }
    void onSetClickCmd();
    // Requests a new primary audio source (VPowerNotifyFilter / hardkeys).
    void InsertAudioMode(uint8_t audio_id);
    // Drops an audio source (removed media device).
    void RemoveAudioMode(uint8_t audio_id);
    uint8_t GetSecondaryAudioChannel() const;
    void Reflash();
    void ResetPrevAudioMode();
    void RecoverAudioMode();
    void SyncAudioModeFromPSS(uint8_t channel);
    void UpdateSecondaryBand(uint8_t band);
    void OnSaveAudioModeToVIP();
    void SetRequestFlag(uint8_t value) { m_request_flag = value; }
    uint8_t GetPauseMute() const { return m_pause_mute; }
    // 0x00046e94 VAudioProxy::SetPauseMute
    void SetPauseMute(uint8_t value) { m_pause_mute = value; }
    uint8_t GetAudioFlag49() const { return m_audio_flag49; }
    // 0x000472dc VAudioProxy::SetAudioFlag49
    void SetAudioFlag49(uint8_t value) { m_audio_flag49 = value; }
    int GetSetting(uint8_t selector) const;
    void SetSetting(uint8_t selector, int value, uint8_t operation = 4);
    // 0x000475a0 VAudioProxy::GetBass
    int GetBass() const { return GetSetting(0x0e); }
    // 0x00047598 VAudioProxy::GetMiddle
    int GetMiddle() const { return GetSetting(0x0f); }
    // 0x00047590 VAudioProxy::GetTreble
    int GetTreble() const { return GetSetting(0x10); }
    // 0x000475a8 VAudioProxy::GetFader
    int GetFader() const { return GetSetting(0x0c); }
    // 0x000475b0 VAudioProxy::GetBalance
    int GetBalance() const { return GetSetting(0x0b); }
    // 0x000475b8 VAudioProxy::GetLoudness
    uint8_t GetLoudness() const { return static_cast<uint8_t>(GetSetting(0x11)); }
    // 0x000475c0 VAudioProxy::GetMediaVolume
    uint8_t GetMediaVolume() const { return m_volume.primary_p2; }
    // 0x000475c8 VAudioProxy::GetPhoneVolume
    uint8_t GetPhoneVolume() const { return m_volume.primary_p3; }
    // 0x000475d0 VAudioProxy::GetGalaLevel
    uint8_t GetGalaLevel() const { return static_cast<uint8_t>(GetSetting(0x12)); }
    // 0x000475d8 VAudioProxy::GetMicInputLevel
    int GetMicInputLevel() const { return GetSetting(0x15); }
    // 0x00049520 VAudioProxy::onSetLoudnessCmd
    void onSetLoudnessCmd(uint8_t on) { SetSetting(0x11, on ? 1 : 0); }
    // 0x00049694 VAudioProxy::onGetMicLevelCmd
    void onGetMicLevelCmd(uint8_t enable);
    void OnRemoveConnectionReq(uint8_t channel);
    void onSetBeepCmd();   // stock spelling
    void onSetMuteCmd();
    void onSetUnMuteCmd();
    void onSetAudioLoweringValueCmd(uint8_t cmd, uint8_t val);
    void onSetRVCOnNotify();
    void onSetRVCOffNotify();
    // Media page source rows: device index 0 CD, 1 iPod, 2 USB, 3 SD, 4 AUX,
    // 5 BT -> target channel + InsertAudioMode + clearMediaData(0), then
    // VDisplayProxy::SetMainPage of the current mode.
    void SetAudioMediaChannelForMediaPage(uint8_t device);
    // Availability by the same device index (stock 0x00046ffc; name ours).
    bool IsMediaDeviceAvailable(int index) const;
    // Channel id audio_proc uses for an HMI audio mode.
    uint8_t channel_switch_out(int audio_mode);
    int OnBuildConnectionReq(int audio_mode);
    int OnOffConnectionReq(int audio_mode);
    void OnGetAllAudioSetting();
    // Asks the VIP for its audio mode; it answers with 0x81 (WS_RUNNING).
    void OnGetAudioModeFromVIP();
    // Notifies the VIP that HMI is running (VMF 0x8f:0x27 item 6); without it
    // the RH850 VIP watchdog resets the SoC ~15 s after WS_RUNNING.
    void OnSendHMIRunningStatusToVIP();

    const AudioVolumeStatus& GetVolumeStatus() const { return m_volume; }

    // +0x05: set by 0x0004b0c8; the next AM/FM
    // preset matrix (VAMFMProxy::RecieveVmfMsg 0x3f) re-sets the tuner main
    // page and clears it. Names are ours.
    uint8_t GetTunerMainPagePending() const { return m_tuner_page_pending; }
    void SetTunerMainPagePending(uint8_t on) { m_tuner_page_pending = on; }

    virtual void RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);

private:
    VAudioProxy();

    uint8_t m_connect_result;   // +0x04: source connect result received
    uint8_t m_tuner_page_pending;  // +0x05
    uint8_t m_cur_channel;      // +0x07
    uint8_t m_target_channel;   // +0x08
    uint8_t m_prev_channel;     // +0x09
    uint8_t m_channel_type;     // +0x4b: last channel_switch_out result
    AudioVolumeStatus m_volume; // +0x16 / +0x32..0x3a
    uint8_t m_mute_p4;          // +0x35
    uint8_t m_prev_media_channel;  // +0x14: last media source channel
    uint8_t m_actual_channel;   // +0x44: active source for VMediaMainOverview recreate check
    AudioQueue m_queue;
    AudioSettings m_settings;
    uint8_t m_request_flag;   // +0x06
    uint8_t m_pause_mute;     // +0x45
    bool m_ipod_mute_enabled; // +0x46
    uint8_t m_audio_flag49;   // +0x49
    uint8_t m_volume_focus;   // VVolumeSetup selection, 0 when collapsed
    bool m_pause_sent;        // +0x4a
    uint8_t m_last_media_channel;  // +0x4c: like +0x14, also set by SetActualAudioChannel
};

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_AUDIO_VAUDIOPROXY_H
