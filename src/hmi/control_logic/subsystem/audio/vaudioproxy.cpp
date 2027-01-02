// Stock source: control_logic/subsystem/audio/vaudioproxy.cpp
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/vcontroltask.h"
#include "display/page/base/pagemanager.h"
#include "display/vdisplaytask.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/phase3_stubs.h"

#include "control_logic/subsystem/power/vpowerproxy.h"
#include "service/osal/osal_api.h"

#define AUDIO_LOG(func, line, ...)                                                                   \
    do {                                                                                             \
        log_simple("INFO", __VA_ARGS__);                                                             \
        printlog(3, "INFO", "control_logic/subsystem/audio/vaudioproxy.cpp", func, line, __VA_ARGS__); \
    } while (0)

namespace {

// 0x00967984 kAudioGroups
const uint8_t kAudioGroups[3] = {0x3d, 0x3f, 0x45};

const uint8_t kGrpAudioCm = 0x3d;
const uint8_t kGrpAudioAm = 0x3f;
const uint8_t kConnectResult = 0xc1;
const uint8_t kAmPrimaryVolume = 0x00;
const uint8_t kAmHmiMute = 0x04;

VAudioProxy* g_audioProxy = 0;

// Phone / BT call channels, which only take volume and mute updates.
bool IsCallChannel(uint8_t ch) {
    return ch == 9 || ch == 0x0e || ch == 0x11;
}

} // namespace

// 0x00046a9c VAudioProxy::VAudioProxy
VAudioProxy::VAudioProxy()
    : m_connect_result(0), m_tuner_page_pending(0), m_cur_channel(0), m_target_channel(1), m_prev_channel(0),
      m_channel_type(0), m_mute_p4(0), m_prev_media_channel(0), m_actual_channel(0), m_settings(),
      m_request_flag(0), m_pause_mute(0), m_ipod_mute_enabled(true), m_audio_flag49(0), m_volume_focus(0), m_pause_sent(false),
      m_last_media_channel(0) {
    m_volume.active = 0;
    m_volume.primary_p2 = 0;
    m_volume.primary_p3 = 0;
    m_volume.mute_p2 = 0;
    m_volume.mute_p3 = 0;
    m_volume.muted = false;
}

// 0x00046b38 VAudioProxy::Instance
VAudioProxy* VAudioProxy::Instance() {
    if (g_audioProxy == 0) {
        g_audioProxy = new VAudioProxy();
    }
    return g_audioProxy;
}

// 0x00046b80 VAudioProxy::Init
void VAudioProxy::Init() {
    RegisterVmfGroup(kAudioGroups, sizeof(kAudioGroups));
    m_settings = AudioSettings();
    m_settings.value[3] = m_settings.value[0x1c] = 3;
    m_volume_focus = m_pause_mute = m_audio_flag49 = m_request_flag = m_tuner_page_pending = 0;
    m_pause_sent = false;
    SetIpodMuteEnabled(1);
    m_volume.active = 10;
    m_volume.muted = false;
    m_volume.mute_p2 = 0;
    m_volume.mute_p3 = 0;
    m_mute_p4 = 0;
    m_connect_result = 0;
    m_channel_type = 0;
}

// 0x00046fb8 VAudioProxy::GetAudioMode
uint8_t VAudioProxy::GetAudioMode() const {
    return m_cur_channel;
}

// 0x0004aec8 VAudioProxy::GetActualAudioChannel
uint8_t VAudioProxy::GetActualAudioChannel() const {
    return m_actual_channel;
}

// 0x0004ae98 VAudioProxy::SetActualAudioChannel
// Name is ours.
void VAudioProxy::SetActualAudioChannel(uint8_t channel) {
    if (VMediaProxy::Instance()->IsMediaSource(channel)) {
        m_actual_channel = channel;
        m_last_media_channel = channel;
    }
}

// 0x00046fc0 VAudioProxy::GetPrevAudioMode
uint8_t VAudioProxy::GetPrevAudioMode() const {
    return m_prev_media_channel;
}

// 0x0004ae04 VAudioProxy::IsCurrentMediaSource
bool VAudioProxy::IsCurrentMediaSource(uint8_t device_id) const {
    return AudioChannelMatchesMediaDevice(m_cur_channel, device_id);
}

// 0x000472cc VAudioProxy::GetHmiMute
uint8_t VAudioProxy::GetHmiMute() const {
    return m_volume.muted ? 1 : 0;
}

// 0x0004729c VAudioProxy::GetMuteStatus
uint8_t VAudioProxy::GetMuteStatus() const {
    return m_volume.mute_p2;
}

// 0x00046f10 VAudioProxy::SetCurPrimaryAudioChannel
void VAudioProxy::SetCurPrimaryAudioChannel(uint8_t channel) {
    if (m_cur_channel == channel) {
        return;
    }
    m_prev_channel = m_cur_channel;
    m_cur_channel = channel;
    AUDIO_LOG("SetCurPrimaryAudioChannel", 0x66c,
              " ==== HMI ==== INFO: VAudioProxy::SetCurPrimaryAudioChannel: m_primary_audio_cur_channel=%2d", channel);
    // Media sources update +0x14, +0x44 and +0x4c; No-Media updates +0x44 only.
    if (VMediaProxy::Instance()->IsMediaSource(channel)) {
        m_prev_media_channel = channel;
        m_last_media_channel = channel;
    }
    m_actual_channel = NextActualMediaAudioChannel(m_actual_channel, channel);
}

// 0x000470ac VAudioProxy::SetTargetPrimaryAudioChannel
void VAudioProxy::SetTargetPrimaryAudioChannel(int channel) {
    if (channel != 0) {
        m_target_channel = static_cast<uint8_t>(channel);
    }
    AUDIO_LOG("SetTargetPrimaryAudioChannel", 0x6e6,
              " ==== HMI ==== INFO: VAudioProxy::SetTargetPrimaryAudioChannel! %d", channel);
}

// 0x000467f0 VAudioProxy::channel_switch_out
uint8_t VAudioProxy::channel_switch_out(int audio_mode) {
    AUDIO_LOG("channel_switch_out", 0x4e, " ==== HMI ==== INFO: channel_switch_out:", audio_mode);
    uint8_t ch = 0;
    switch (audio_mode) {
    case 1: ch = 0x01; break;
    case 2: ch = 0x02; break;
    case 3: ch = 0x07; break;
    case 4: ch = 0x03; break;
    case 5: ch = 0x04; break;
    case 6: ch = 0x06; break;
    case 7: ch = 0x05; break;
    case 8: ch = 0x08; break;
    case 9: ch = 0x09; break;
    // TODO(phase3i): 10..13 depend on the Android Auto / CarLife / CarPlay /
    // MirrorLink session state; these are the stock idle-session values.
    case 10: ch = 0x14; break;
    case 11: ch = 0x12; break;
    case 12: ch = 0x0e; break;
    case 13: ch = 0x0c; break;
    case 0x0e: ch = 0x0b; break;
    case 0x10: ch = 0x0d; break;
    case 0x11: ch = 0x0a; break;
    default: ch = 0; break;
    }
    // TODO(phase3i): 9/0x0e/0x11 stop a running ringtone (0x003b34e4), and
    // leaving 0x11 resets the MLC call state (0x000ecfac).
    m_channel_type = ch;
    AUDIO_LOG("channel_switch_out", 0xf3, " ==== HMI ==== INFO: channel_switch channel_type=:", audio_mode);
    return ch;
}

// 0x00048240 VAudioProxy::OnBuildConnectionReq
int VAudioProxy::OnBuildConnectionReq(int audio_mode) {
    const uint8_t ch = channel_switch_out(audio_mode);
    if (ch < 23 && (0x638e00U & (1U << ch)) && VPageManager::Instance()->IsScreenShown(0xfe)) {
        SetSetting(2, 0, 0);
        SetSetting(3, 0, 0);
    }
    const uint8_t msg[7] = {0x3c, 0x00, 0x00, 0x03, 0xc2, 0x3d, ch};
    AUDIO_LOG("OnBuildConnectionReq", 0x91e, " ==== HMI ==== INFO: VAudioProxy::OnBuildConnectionReq pData[6]=%d", ch);
    if (VPowerProxy::Instance()->GetHmiRunFlag() == 1) {
        SendVmfMsg(msg, sizeof(msg));
        AUDIO_LOG("OnBuildConnectionReq", 0x923,
                  " ==== HMI ==== INFO: VAudioProxy::SendVmfMsg AUDIO_CM_BUILD_SOURCE_CONNECT_REQUEST", ch);
        m_connect_result = 0;
    }
    SetTargetPrimaryAudioChannel(audio_mode);
    OnSaveAudioModeToVIP();
    VSubsystemProxy::Instance()->OnSendCurAudioSourceNotify(GetAudioMode());
    return 1;
}

// 0x000476ac VAudioProxy::OnOffConnectionReq
int VAudioProxy::OnOffConnectionReq(int audio_mode) {
    const uint8_t ch = channel_switch_out(audio_mode);
    const uint8_t msg[7] = {0x3c, 0x00, 0x00, 0x03, 0xc4, 0x3d, ch};
    AUDIO_LOG("OnOffConnectionReq", 0x96b, " ==== HMI ==== INFO: VAudioProxy::OnOffConnectionReq pData[6]=%d", ch);
    SendVmfMsg(msg, sizeof(msg));
    return 1;
}

// Preview side of VSoundVolumeSetup::Select (0x001b7188).
// DEVIATION: centralize the volume page's preview commands and its flags
// here. Row 3 is the media proxy's +0x2763 APS preview exemption.
void VAudioProxy::SetVolumeFocus(uint8_t row) {
    if (row > 4) return;
    m_volume_focus = row;
    SetPauseMute(row == 1);
    if (row == 1) {
        SetSetting(3, 0, 0);
        SetSetting(2, 0, 1);
    } else {
        SetSetting(2, 0, 0);
        SetSetting(row == 4 ? 0x1c : 3, 0, row == 3 || row == 4);
    }
}

// 0x000491a4 VAudioProxy::onSetClickCmd
void VAudioProxy::onSetClickCmd() {
    if (AudioClickEnabled(VDisplayProxy::Instance()->GetTouchTone(), VPowerProxy::Instance()->GetHmiRunFlag()))
        SetSetting(0x15, 0);
}

// The key beep (VMF group 0x3e, item 0x15 0x3f, value 1).
// 0x000490cc VAudioProxy::onSetBeepCmd
void VAudioProxy::onSetBeepCmd() {
    const uint8_t msg[7] = {0x3e, 0x00, 0x00, 0x03, 0x15, 0x3f, 0x01};
    AUDIO_LOG("onSetBeepCmd", 0xc4d, " ==== HMI ==== INFO: VAudioProxy::onSetBeepCmd!%d,%d,%d,%d,%d", msg[0], msg[1],
              msg[4], msg[5], msg[6]);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00048f28 VAudioProxy::onSetMuteCmd
void VAudioProxy::onSetMuteCmd() {
    const uint8_t msg[8] = {0x3e, 0x00, 0x00, 0x04, 0x04, 0x3f, 0x01, 0x00};
    AUDIO_LOG("onSetMuteCmd", 0xc1f, " ==== HMI ==== INFO: VAudioProxy::SetMuteCmd!%d,%d,%d,%d,%d", msg[0], msg[1],
              msg[4], msg[5], msg[6]);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00049000 VAudioProxy::onSetUnMuteCmd
void VAudioProxy::onSetUnMuteCmd() {
    const uint8_t msg[8] = {0x3e, 0x00, 0x00, 0x04, 0x04, 0x3f, 0x00, 0x00};
    AUDIO_LOG("onSetUnMuteCmd", 0xc36, " ==== HMI ==== INFO: VAudioProxy::SetUnMuteCmd!%d,%d,%d,%d,%d", msg[0],
              msg[1], msg[4], msg[5], msg[6]);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00048b34 VAudioProxy::SetAudioMediaChannelForMediaPage
void VAudioProxy::SetAudioMediaChannelForMediaPage(uint8_t device) {
    if (IsCallChannel(GetAudioMode())) return;
    // Device index -> audio channel: CD, iPod, USB, SD, AUX, BT.
    static const uint8_t kChannel[6] = {3, 6, 5, 7, 4, 8};
    if (device < 6) {
        SetTargetPrimaryAudioChannel(kChannel[device]);
        InsertAudioMode(kChannel[device]);
        VMediaProxy::Instance()->clearMediaData(0);
    }
    VDisplayProxy::Instance()->SetMainPage(m_cur_channel, 1);
}

// 0x00046ffc VAudioProxy::IsMediaDeviceAvailable
bool VAudioProxy::IsMediaDeviceAvailable(int index) const {
    const uint8_t mask = VMediaProxy::Instance()->GetDeviceState();
    switch (index) {
    case 0: return (mask & 0x01) != 0;
    case 1: return (mask & 0x08) != 0;
    case 2: return (mask & 0x02) != 0;
    case 3: return (mask & 0x04) != 0;
    case 4:
        if (VAppConnectProxy::Instance()->GetRegionMode() == 2) return true;
        return VPowerProxy::Instance()->GetAuxMode() == 1;
    case 5: return VBTProxy::Instance()->GetA2dpConnectState() != 0;
    default: return false;
    }
}

// 0x00049da8 VAudioProxy::OnGetAllAudioSetting
void VAudioProxy::OnGetAllAudioSetting() {
    const uint8_t msg[6] = {0x3e, 0x00, 0x00, 0x02, 0x19, 0x3f};
    AUDIO_LOG("OnGetAllAudioSetting", 0x1151, " ==== HMI ==== INFO: VAudioProxy::OnGetAllAudioSetting %d,%d,%d,%d",
              msg[0], msg[1], msg[4], msg[5]);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0004776c VAudioProxy::OnGetAudioModeFromVIP
void VAudioProxy::OnGetAudioModeFromVIP() {
    AUDIO_LOG("OnGetAudioModeFromVIP", 0x9bf, " ==== HMI ==== INFO: VAudioProxy::OnGetAudioModeFromVIP pData[5]=%d",
              kGetAudioModeFromVipMsg[4]);
    SendVmfMsg(kGetAudioModeFromVipMsg, sizeof(kGetAudioModeFromVipMsg));
}

// 0x00047970 VAudioProxy::OnSendHMIRunningStatusToVIP
void VAudioProxy::OnSendHMIRunningStatusToVIP() {
    const uint8_t msg[5] = {0x8f, 0x27, 0x00, 0x01, 0x06};
    AUDIO_LOG("OnSendHMIRunningStatusToVIP", 0x9d7,
              " ==== HMI ==== INFO: VAudioProxy::OnSendHMIRunningStatusToVIP pData[5]=%d", msg[4]);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00047a14 VAudioProxy::OnRemoveConnectionReq
void VAudioProxy::OnRemoveConnectionReq(uint8_t channel) {
    const uint8_t msg[] = {0x3c, 0, 0, 3, 0xc3, 0x3d, channel};
    SendVmfMsg(msg, sizeof(msg));
}

// DEVIATION: group the individual stock getters by audio manager selector.
int VAudioProxy::GetSetting(uint8_t selector) const {
    if (selector == 0) return m_volume.active;
    if (selector == 4) return GetHmiMute();
    return selector <= 0x1c ? m_settings.value[selector] : 0;
}

// 0x0004aed0 VAudioProxy::HoldTunerVolume
static bool HoldTunerVolume(uint8_t channel) {
    if (channel != 1 && channel != 2) return false;
    const uint8_t state = VAMFMProxy::Instance()->GetTunerState();
    return (state >= 2 && state <= 7) || state == 9 || state == 12 || state == 13 ||
           VPageManager::Instance()->IsScreenShown(0xfc);
}

// 0x0004af4c VAudioProxy::onSetVolumeValueCmd
// DEVIATION: share the selector-specific TX layout with the other slider
// senders (0x47bb4..0x48184), level senders (0x48c68..0x48e7c) and resets.
void VAudioProxy::SetSetting(uint8_t selector, int value, uint8_t operation) {
    if (selector == 0 && HoldTunerVolume(m_cur_channel)) {
        operation = 4;
        value = m_volume.active;
    }
    if (value < 0 || value > 255) return;
    uint8_t msg[8];
    const uint8_t len = BuildAudioRequest(selector, static_cast<uint8_t>(value), operation, msg);
    if (len) SendVmfMsg(msg, len);
}

// 0x00048184 VAudioProxy::onSetAudioLoweringValueCmd
void VAudioProxy::onSetAudioLoweringValueCmd(uint8_t cmd, uint8_t val) {
    const uint8_t msg[8] = {0x3e, 0x00, 0x00, 0x04, 0x03, 0x3f, cmd, val};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00049378 VAudioProxy::onSetRVCOnNotify
void VAudioProxy::onSetRVCOnNotify() {
    const uint8_t msg[7] = {0x3e, 0x00, 0x00, 0x03, 0x4b, 0x3f, 0x01};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00049450 VAudioProxy::onSetRVCOffNotify
void VAudioProxy::onSetRVCOffNotify() {
    const uint8_t msg[7] = {0x3e, 0x00, 0x00, 0x03, 0x4b, 0x3f, 0x00};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00049694 VAudioProxy::onGetMicLevelCmd
void VAudioProxy::onGetMicLevelCmd(uint8_t enable) {
    const uint8_t msg[7] = {0x3e, 0x00, 0x00, 0x03, 0x14, 0x3f, enable};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00049f24 VAudioProxy::RecieveVmfMsg
void VAudioProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    if (!data || !len) return;
    const uint8_t sel = data[0];
    if (grp == kGrpAudioCm) {
        if (sel < 0xc0 || sel > 0xc2 || len < 2) return;
        // TODO(phase3i): forward connection state to the active projection client.
        if (sel == kConnectResult) {
            AUDIO_LOG("RecieveVmfMsg", 0x3c2,
                      " ==== HMI ==== INFO: VAudioProxy::RecieveVmfMsg: AUDIO_CM_BUILD_SOURCE_CONNECT_RESULT %d", data[1]);
            m_connect_result = 1;
        }
        if (len < 3) return;
    } else if (grp == kGrpAudioAm) {
        if (IsCallChannel(m_cur_channel) && sel != kAmPrimaryVolume && sel != kAmHmiMute) return;
        if (sel == kAmPrimaryVolume) {
            if (!DecodeAudioVolumeOrMute(data, len, &m_volume)) return;
            AUDIO_LOG("RecieveVmfMsg", 0x50e,
                      " ==== HMI ==== INFO: VAudioProxy::RecieveVmfMsg: AUDIO_AM_PRIMARY_VOLUME_STATUS %d %d %d",
                      m_volume.active, m_volume.primary_p2, m_volume.primary_p3);
            SetIpodMuteEnabled(m_cur_channel != 6 || data[2] == data[1] || data[1] != 0);
            VMediaProxy* media = VMediaProxy::Instance();
            const AudioVolumeAction action = AudioVolumeTransition(m_cur_channel, m_volume.active,
                media->GetPlayMode(), m_volume.mute_p2, m_pause_mute || m_volume_focus == 3, &m_audio_flag49, &m_pause_sent);
            if (action == kAudioReleaseIpod) media->OnLongReleasePauseToIpod(2);
            if (action == kAudioPause || action == kAudioResume)
                media->ControlHMIPlayMode(action == kAudioResume, 0, false);
        } else if (sel == kAmHmiMute) {
            if (len < 5) return;
            const bool prev_muted = m_volume.muted;
            const uint8_t prev_mute = m_volume.mute_p2;
            DecodeAudioVolumeOrMute(data, len, &m_volume);
            m_mute_p4 = data[4];
            AUDIO_LOG("RecieveVmfMsg", 0x52e,
                      " ==== HMI ==== INFO: VAudioProxy::RecieveVmfMsg: AUDIO_AM_HMI_MUTE_STATUS %d %d %d %d", data[1],
                      m_volume.mute_p2, m_volume.mute_p3, m_mute_p4);
            VMediaProxy* media = VMediaProxy::Instance();
            const AudioMuteMediaReaction r = DecideAudioMuteMediaReaction(prev_muted, prev_mute,
                data[1], data[2], m_cur_channel, m_volume.active, media->GetPlayMode(),
                m_pause_mute != 0, GetSecondaryAudioChannel());
            if (r.set_play_mode >= 0) media->SetHmiPlayMode(static_cast<uint8_t>(r.set_play_mode));
            if (r.pause) media->ControlHMIPlayMode(0, 0, false);
            if (data[2] == 1) {
                m_pause_sent = true;
                m_audio_flag49 = 0;
            } else if (data[2] != prev_mute) {
                m_pause_sent = false;
            }
            VDisplayProxy::Instance()->NotifyMuteIcon(data[1]);
        } else if (!DecodeAudioSetting(data, len, &m_settings)) {
            return;
        }
    } else {
        return;
    }
    VControlTask* control = VControlTask::Instance();
    if (control) control->AudiosubsystemNotifyMsg(grp, sub, data, len);
    VDisplayTask* display = VDisplayTask::Instance();
    if (display) display->PostAudioSubsystemMsg(grp, sub, data, len);
}
