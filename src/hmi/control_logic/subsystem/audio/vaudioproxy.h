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
// bytes, no lock. TODO(phase3d): the stock audio queue serialises them.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_AUDIO_VAUDIOPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_AUDIO_VAUDIOPROXY_H

#include <stdint.h>

#include "control_logic/subsystem/proxy_decoders.h"
#include "service/utility/vbaseproxy.h"

class VAudioProxy : public VBaseProxy {
public:
    static VAudioProxy* Instance();

    void Init();
    // Current primary audio channel (stock m_primary_audio_cur_channel).
    uint8_t GetAudioMode() const;
    // Mute status for the status-line icon (+0x33, mute pData[2]). Name is ours.
    uint8_t GetMuteStatus() const;
    void SetCurPrimaryAudioChannel(uint8_t channel);
    void SetTargetPrimaryAudioChannel(int channel);
    // Requests a new primary audio source (VPowerNotifyFilter / hardkeys).
    void InsertAudioMode(uint8_t audio_id);
    void onSetBeepCmd();   // stock spelling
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

    // +0x05: set by 0x0004b0c8 (not ported, TODO(phase3d)); the next AM/FM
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
};

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_AUDIO_VAUDIOPROXY_H
