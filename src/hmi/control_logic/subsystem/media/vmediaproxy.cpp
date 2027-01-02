// Stock source: control_logic/subsystem/media/vmediaproxy.cpp
#include "control_logic/subsystem/media/vmediaproxy.h"

#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/vcontroltask.h"
#include "display/vdisplaytask.h"
#include "service/osal/osal_api.h"

#include <string.h>

#define MEDIA_LOG(func, line, ...)                                                                   \
    do {                                                                                             \
        log_simple("INFO", __VA_ARGS__);                                                             \
        printlog(3, "INFO", "control_logic/subsystem/media/vmediaproxy.cpp", func, line, __VA_ARGS__); \
    } while (0)

namespace {

// 0x00969984 kGroups
const uint8_t kGroups[4] = {0x2a, 0x20, 0x1f, 0x70};

const uint8_t kChannelNoMedia = 0x10;
const uint8_t kMainPageMedia = 2;
const uint8_t kScreenMediaMain = 0x52;

VMediaProxy* g_mediaProxy = 0;
volatile int g_activeBrowseDevice = 0;

bool IsCallChannel(uint8_t ch) {
    return ch == 9 || ch == 0x0e || ch == 0x11;
}

} // namespace

// DEVIATION: the VMF thread reads this scalar instead of taking the page mutex.
void SetActiveMediaBrowseDevice(uint8_t screen_device) { __sync_lock_test_and_set(&g_activeBrowseDevice, screen_device); }
uint8_t GetActiveMediaBrowseDevice() { return (uint8_t)__sync_fetch_and_add(&g_activeBrowseDevice, 0); }

// Stock also builds the phone-call, version, device-name and CarPlay members;
// only those in MediaProxyState are kept.
// 0x000d7f74 VMediaProxy::VMediaProxy
VMediaProxy::VMediaProxy() {
    MediaProxyStateInit(&m_state);
}

// 0x000d82e0 VMediaProxy::Instance
VMediaProxy* VMediaProxy::Instance() {
    if (g_mediaProxy == 0) {
        g_mediaProxy = new VMediaProxy();
    }
    return g_mediaProxy;
}

// 0x000d59d0 VMediaProxy::Init
void VMediaProxy::Init() {
    RegisterVmfGroup(kGroups, sizeof(kGroups));
}

void VMediaProxy::Send(const MediaVmfMsg& msg) {
    if (msg.len) SendVmfMsg(msg.bytes, msg.len);
}

// 0x000d6fe0 VMediaProxy::OnGetMsg
void VMediaProxy::OnGetMsg(uint8_t state) {
    Send(BuildMediaGetMsg(state));
    MEDIA_LOG("OnGetMsg", 0xbe6, " ==== HMI ==== INFO: VMediaProxy::OnGetMsg MSG_MEDIA_APP_DEVICE_STATE_RET %d", state);
}

// 0x000d5b3c VMediaProxy::OnPlayOpera
void VMediaProxy::OnPlayOpera(int flag) {
    if (VPowerProxy::Instance()->GetECallMuteStatus()) {
        VDisplayProxy::Instance()->ShowPopPage(0xa4);
        return;
    }
    log_simple("HMI_MEDIA",
               " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::OnPlayOpera line =%d, m_ballacheIndex7 =%d \n", 0x7c7,
               m_state.ballache);
    MEDIA_LOG("OnPlayOpera", 0x7c8, " ==== HMI ==== INFO: [Media Proxy] &&&&&&&&onPlayOpera&&&&&&&&&&&");
    const uint8_t ballache = MediaProxyNextBallache(&m_state);
    log_simple("HMI_MEDIA",
               " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::OnPlayOpera line =%d, send to media m_ballacheIndex8 =%d \n",
               0x7e6, ballache);
    VDisplayProxy* display = VDisplayProxy::Instance();
    int context = display->GetMediaPlayContext();
    Send(BuildMediaPlay(ballache, MediaTakePlayContext(&context), flag != 0 ? 1 : 0));
    display->SetMediaPlayContext(context);
}

// 0x000d5cf0 VMediaProxy::OnPauseOpera
void VMediaProxy::OnPauseOpera() {
    MEDIA_LOG("OnPauseOpera", 0x7f3, " ==== HMI ==== INFO: [Media Proxy] &&&&&&&&OnPauseOpera&&&&&&&&&&&");
    // Stock skips the index step on the iPod.
    if (VAudioProxy::Instance()->GetAudioMode() != 6) MediaProxyNextBallache(&m_state);
    VDisplayProxy* display = VDisplayProxy::Instance();
    int context = display->GetMediaPlayContext();
    Send(BuildMediaPause(m_state.ballache, MediaTakePlayContext(&context)));
    display->SetMediaPlayContext(context);
}

// 0x000d6034 VMediaProxy::onlongreleasePausetoIpod
void VMediaProxy::OnLongReleasePauseToIpod(uint8_t release) {
    if (VAudioProxy::Instance()->GetAudioMode() != 6) MediaProxyNextBallache(&m_state);
    VDisplayProxy* display = VDisplayProxy::Instance();
    int context = display->GetMediaPlayContext();
    Send(BuildMediaIpodPause(m_state.ballache, MediaTakePlayContext(&context), release));
    display->SetMediaPlayContext(context);
}

namespace {

// The tail of next / previous / seek / shuffle / repeat: unmute while the
// HMI mute is on and the VIP is outside an emergency call.
bool UnmuteIfHmiMuted() {
    VAudioProxy* audio = VAudioProxy::Instance();
    if (audio->GetHmiMute() != 1 || VPowerProxy::Instance()->GetECallMuteStatus()) return false;
    audio->onSetUnMuteCmd();
    return true;
}

} // namespace

// 0x000d612c VMediaProxy::OnNextOpera
void VMediaProxy::OnNextOpera() {
    VAudioProxy::Instance()->SetAudioFlag49(0);
    log_simple("HMI_MEDIA", " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::OnNextOpera line =%d, m_ballacheIndex1 =%d \n",
               0x882, m_state.ballache);
    const uint8_t ballache = MediaProxyNextBallache(&m_state);
    log_simple("HMI_MEDIA",
               " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::OnNextOpera line =%d, send to media m_ballacheIndex2 =%d \n",
               0x896, ballache);
    Send(BuildMediaNext(ballache));
    UnmuteIfHmiMuted();
}

// 0x000d627c VMediaProxy::OnPreviousOpera
void VMediaProxy::OnPreviousOpera() {
    VAudioProxy::Instance()->SetAudioFlag49(0);
    log_simple("HMI_MEDIA",
               " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::OnPreviousOpera line =%d, m_ballacheIndex3 =%d \n", 0x8a7,
               m_state.ballache);
    const uint8_t ballache = MediaProxyNextBallache(&m_state);
    log_simple("HMI_MEDIA",
               " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::OnPreviousOpera line =%d, send to media m_ballacheIndex4 =%d \n",
               0x8bc, ballache);
    Send(BuildMediaPrev(ballache));
    UnmuteIfHmiMuted();
}

// 0x000d63cc VMediaProxy::OnFfOpera
void VMediaProxy::OnFfOpera() {
    if (VPowerProxy::Instance()->GetECallMuteStatus()) {
        VDisplayProxy::Instance()->ShowPopPage(0xa4);
        return;
    }
    Send(BuildMediaFf());
}

// 0x000d64ec VMediaProxy::OnRwOpera
void VMediaProxy::OnRwOpera() {
    if (VPowerProxy::Instance()->GetECallMuteStatus()) {
        VDisplayProxy::Instance()->ShowPopPage(0xa4);
        return;
    }
    Send(BuildMediaRw());
}

// 0x000d7750 VMediaProxy::OnShuffleOpera
void VMediaProxy::OnShuffleOpera() {
    const uint8_t mode = MediaShuffleMode(m_state.auto_mode, VAudioProxy::Instance()->GetAudioMode());
    const uint8_t ballache = MediaProxyNextModeBallache(&m_state);
    MEDIA_LOG("OnShuffleOpera", 0x9d1, " ==== HMI ==== INFO: VMediaProxy::OnShuffleOpera pData[5] = %d", mode);
    Send(BuildMediaShuffle(mode, ballache));
    if (VAudioProxy::Instance()->GetHmiMute() == 1) {
        SetHmiPlayMode(1);
        VAudioProxy::Instance()->onSetUnMuteCmd();
    }
}

// 0x000d78b4 VMediaProxy::OnRepeatOpera
void VMediaProxy::OnRepeatOpera() {
    const uint8_t mode = MediaRepeatMode(m_state.auto_mode, VAudioProxy::Instance()->GetAudioMode());
    const uint8_t ballache = MediaProxyNextModeBallache(&m_state);
    MEDIA_LOG("OnRepeatOpera", 0x98f, " ==== HMI ==== INFO: VMediaProxy::OnRepeatOpera pData[5] = %d", mode);
    Send(BuildMediaRepeat(mode, ballache));
    if (VAudioProxy::Instance()->GetHmiMute() == 1) {
        SetHmiPlayMode(1);
        VAudioProxy::Instance()->onSetUnMuteCmd();
    }
}

// DEVIATION: stock takes the five wire bytes; ours takes seconds and
// BuildMediaDirectSeek lays them out.
// 0x000d679c VMediaProxy::OnDirectSeekOpera
void VMediaProxy::OnDirectSeekOpera(uint32_t seconds) {
    const uint8_t ballache = MediaProxyNextBallache(&m_state);
    MEDIA_LOG("OnDirectSeekOpera", 0xa6a, " ==== HMI ==== INFO: VMediaProxy::OnDirectSeekOpera pData[4]=%d", 0x1a);
    Send(BuildMediaDirectSeek(seconds, ballache));
    UnmuteIfHmiMuted();
}

// 0x000d6984 VMediaProxy::OnStartBrowse
void VMediaProxy::OnStartBrowse(uint8_t dev, uint8_t p3, uint8_t p4) {
    MEDIA_LOG("OnStartBrowse", 0xabd, " ==== HMI ==== INFO: OnStartBrowse: MSG_MEDIA_BROWSE_START");
    Send(BuildMediaBrowseStart(dev, p3, p4));
}

// 0x000d6a20 VMediaProxy::OnBrowseIn
void VMediaProxy::OnBrowseIn(uint8_t dev, uint16_t index, uint8_t type, uint8_t p6) {
    log_simple("HMI_MEDIA",
               " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::OnBrowseIn line =%d, m_ballacheIndex9 =%d \n", 0xac9,
               m_state.ballache);
    MEDIA_LOG("OnBrowseIn", 0xaec, " ==== HMI ==== INFO: OnBrowseIn: MSG_MEDIA_BROWSE_IN");
    const uint8_t ballache = MediaProxyNextBallache(&m_state);
    log_simple("HMI_MEDIA",
               " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::OnBrowseIn line =%d, send to media m_ballacheIndex10 =%d \n",
               0xaee, ballache);
    Send(BuildMediaBrowseIn(dev, index, type, ballache, p6));
}

// 0x000d6b94 VMediaProxy::OnBrowseUpdate
void VMediaProxy::OnBrowseUpdate(uint8_t dev, uint16_t start, uint8_t count) {
    MEDIA_LOG("OnBrowseUpdate", 0xb16, " ==== HMI ==== INFO: OnBrowseUpdate: MSG_MEDIA_BROWSE_LIST_UPDATE");
    Send(BuildMediaBrowseUpdate(dev, start, count));
}

// 0x000d6c38 VMediaProxy::OnBrowseBack
void VMediaProxy::OnBrowseBack(uint8_t dev, uint8_t p3, uint8_t p4) {
    MEDIA_LOG("OnBrowseBack", 0xb3d, " ==== HMI ==== INFO: OnBrowseBack: MSG_MEDIA_BROWSE_BACK");
    Send(BuildMediaBrowseBack(dev, p3, p4));
}

// 0x000d6cd4 VMediaProxy::OnBrowseReqPlay
void VMediaProxy::OnBrowseReqPlay(uint8_t dev) {
    MEDIA_LOG("OnBrowseReqPlay", 0xb5f, " ==== HMI ==== INFO: OnBrowseReqPlay: MSG_MEDIA_BROWSE_PLAY");
    Send(BuildMediaBrowsePlay(dev, MediaProxyNextBallache(&m_state)));
}

// 0x000d6d9c VMediaProxy::OnBrowseReqShuffle
void VMediaProxy::OnBrowseReqShuffle(uint8_t p2, uint8_t p3, uint8_t p4) {
    MEDIA_LOG("OnBrowseReqShuffle", 0xb85, " ==== HMI ==== INFO: OnBrowseReqShuffle: MSG_MEDIA_BROWSE_SHUFFLE");
    Send(BuildMediaBrowseShuffle(p2, p3, p4, MediaProxyNextBallache(&m_state)));
}

// 0x000d6e68 VMediaProxy::OnBrowseReqRepeat
void VMediaProxy::OnBrowseReqRepeat(uint8_t p2, uint8_t p3, uint8_t p4) {
    MEDIA_LOG("OnBrowseReqRepeat", 0xbac, " ==== HMI ==== INFO: OnBrowseReqRepeat: MSG_MEDIA_BROWSE_REPEAT");
    Send(BuildMediaBrowseRepeat(p2, p3, p4, MediaProxyNextBallache(&m_state)));
}

// 0x000d66d4 VMediaProxy::OnUnmountOpera
void VMediaProxy::OnUnmountOpera(int device) {
    const uint8_t dev = MediaUnmountDevice(device);
    MEDIA_LOG("OnUnmountOpera", 0xa2b, " ==== HMI ==== INFO: VMediaProxy::OnUnmountOpera pData[4]=%d %d ", 0x19, dev);
    Send(BuildMediaUnmount(dev));
}

// 0x000d6558 VMediaProxy::OnLoadOrEjectOpera
void VMediaProxy::OnLoadOrEjectOpera() {
    Send(BuildMediaLoadOrEject());
}

// 0x000d659c VMediaProxy::OnForceEjectOpera
void VMediaProxy::OnForceEjectOpera() {
    Send(BuildMediaForceEject());
}

// 0x000d6638 VMediaProxy::OnEjectOpera
void VMediaProxy::OnEjectOpera() {
    MEDIA_LOG("OnLoadOrEjectOpera", 0xa06, " ==== HMI ==== INFO: VMediaProxy::OnLoadOrEjectOpera pData[4]=%d", 1);
    Send(BuildMediaEject());
}

// 0x000d85ac VMediaProxy::SetErrorType
// One stock setter per device (0x000d85ac / bc / cc / dc).
void VMediaProxy::SetErrorType(uint8_t device, uint8_t type) {
    if (device < 4) m_state.error_type[device] = type;
}

// 0x000d85b4 VMediaProxy::GetErrorType
// One stock getter per device (0x000d85b4 / c4 / d4 / e4).
uint8_t VMediaProxy::GetErrorType(uint8_t device) const {
    return device < 4 ? m_state.error_type[device] : 0;
}

void VMediaProxy::SetDeviceReady(uint8_t device) {
    if (device < 4) m_state.device_ready[device] = 1;
}

// 0x000d8624 VMediaProxy::SetErrorCode
void VMediaProxy::SetErrorCode(uint8_t code) {
    MediaProxySetErrorCode(&m_state, code);
}

void VMediaProxy::ClearRemovedDeviceReady(uint8_t new_mask) {
    MediaProxyClearRemovedReady(&m_state, new_mask);
}

MediaChannelContext VMediaProxy::ChannelContext() const {
    MediaChannelContext ctx;
    ctx.sd_slot_status = VPowerProxy::Instance()->GetSdSlotStatus();
    ctx.iap_active = m_state.iap_active;
    ctx.bt_a2dp_connected = VBTProxy::Instance()->GetA2dpConnectState();
    ctx.error_type = m_state.error_type;
    return ctx;
}

// The scope itself only changes on MSG_MEDIA_APP_AUTO_MODE_SCOPE_RET (0x1f).
// 0x000d5a98 VMediaProxy::OnAutoModeScopeCmd
void VMediaProxy::OnAutoModeScopeCmd(bool with_subfolder) {
    MEDIA_LOG("OnAutoModeScopeCmd", 0x7ac, " ==== HMI ==== INFO: [Media Proxy] OnAutoModeScopeCmd withsubfolder = %d",
              with_subfolder ? 1 : 0);
    Send(BuildMediaAutoModeScope(with_subfolder));
}

// 0x000d6f34 VMediaProxy::OnNotifyLanguage
void VMediaProxy::OnNotifyLanguage() {
    Send(BuildMediaNotifyLanguage(static_cast<uint8_t>(VDisplayProxy::Instance()->GetLanguage())));
}

// 0x000d5e04 VMediaProxy::NotifyMediaUsbReset
void VMediaProxy::NotifyMediaUsbReset() {
    Send(BuildMediaUsbReset());
}

// 0x000d75c0 VMediaProxy::HMIPlayModeStatusNotifyCmd
void VMediaProxy::HMIPlayModeStatusNotifyCmd() {
    log_simple("INFO", " ==== HMI ==== INFO: VMediaProxy::HMIPlayModeStatusNotifyCmd %d", m_state.hmi_play_mode);
    Send(BuildMediaPlayModeNotify(m_state.hmi_play_mode));
}

// 0x000d7660 VMediaProxy::SetHmiPlayMode
void VMediaProxy::SetHmiPlayMode(uint8_t mode) {
    if (m_state.hmi_play_mode != mode) {
        m_state.hmi_play_mode = mode;
        HMIPlayModeStatusNotifyCmd();
    }
    // Stock emits VDisplayTask::SigMediaPlayPauseNotify on every call (the
    // browse page rebinds its rows).
    if (VDisplayTask* display = VDisplayTask::Instance()) display->NotifyMediaPlayPause();
}

// DEVIATION: stock (re)starts VControlTask's iPod play timer
// (+0x10) instead of playing while it exists; ours has no iPod timer.
// 0x000d7a08 VMediaProxy::ControlHMIPlayMode
void VMediaProxy::ControlHMIPlayMode(uint8_t play, uint8_t unmute, bool ipod) {
    VAudioProxy* audio = VAudioProxy::Instance();
    const uint8_t mode = audio->GetAudioMode();
    if (IsCallChannel(mode)) return;
    MEDIA_LOG("ControlHMIPlayMode", 0xe36, " ==== HMI ==== INFO: VMediaProxy::ControlHMIPlayMode :%d %d",
              m_state.hmi_play_mode, play);
    const bool media = mode == 3 || mode == 5 || mode == 6 || mode == 7;
    if (mode == 8 && (!play || !VPowerProxy::Instance()->GetECallMuteStatus())) {
        VBTProxy::Instance()->SendCommand(BtMakeCommand(play ? 0x12 : 0x13));
    }
    if (play == 0) {
        if (media) {
            OnPauseOpera();
        } else {
            SetHmiPlayMode(0);
        }
        if (unmute == 1) audio->onSetMuteCmd();
        return;
    }
    if (media) {
        log_simple("HMI_MEDIA",
                   " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::ControlHMIPlayMode OnPlayOpera line =%d, "
                   "m_ballacheIndex21 =%d \n",
                   0xe67, m_state.ballache);
        if (mode == 6 && ipod) {
            OnPlayOpera(1);
        } else if ((mode == 7 || mode == 5) && (unmute == 0 || !ipod)) {
            OnPlayOpera(0);
        }
        log_simple("HMI_MEDIA",
                   " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::ControlHMIPlayMode resetm_ballacheIndex1 line =%d \n",
                   0xea6);
        m_state.ballache = 0;
    }
    SetHmiPlayMode(1);
    if (unmute == 1) audio->onSetUnMuteCmd();
}

// 0x000d7690 VMediaProxy::pauseRelease
void VMediaProxy::pauseRelease() {
    MEDIA_LOG("pauseRelease", 0xec5, " ==== HMI ==== INFO: VMediaProxy::pauseRelease :%d", m_state.hmi_play_mode);
    if (m_state.hmi_play_mode != 0 || VPowerProxy::Instance()->GetECallMuteStatus() ||
        IsCallChannel(VAudioProxy::Instance()->GetAudioMode())) return;
    if (VAudioProxy::Instance()->GetAudioMode() == 8) VBTProxy::Instance()->SendCommand(BtMakeCommand(0x12));
    SetHmiPlayMode(1);
    VAudioProxy::Instance()->onSetUnMuteCmd();
}

// 0x000d8a28 VMediaProxy::GetMediaMountStatus
uint32_t VMediaProxy::GetMediaMountStatus(uint8_t index) const {
    return MediaProxyGetMountStatus(&m_state, index);
}

// 0x000d7cc0 VMediaProxy::HMIAppConnectionStatusNotifyCmd
void VMediaProxy::HMIAppConnectionStatusNotifyCmd(uint8_t status) {
    MEDIA_LOG("HMIAppConnectionStatusNotifyCmd", 0xf03,
              " ==== HMI ==== INFO: VMediaProxy::HMIAppConnectionStatusNotifyCmd %d", status);
    Send(BuildMediaAppConnNotify(status));
}

// Control thread. audio_channel is the source whose medium went away.
// 0x000d832c VMediaProxy::SwitchToNoMediaMode
void VMediaProxy::SwitchToNoMediaMode(uint8_t audio_channel) {
    VAudioProxy* audio = VAudioProxy::Instance();
    VDisplayProxy* display = VDisplayProxy::Instance();
    const uint8_t cur = audio->GetAudioMode();
    MEDIA_LOG("SwitchToNoMediaMode", 0xc52,
              " ==== HMI ==== INFO: VMediaProxy::SwitchToNoMediaMode audio_channel = %d,cur_channel = %d,"
              "VDisplayProxyIns->GetCurMainPage() = %d",
              audio_channel, cur, display->GetMainPage());
    if (IsCallChannel(cur)) {
        if (IsMediaSource(audio_channel) && audio_channel == audio->GetSecondaryAudioChannel()) {
            clearMediaData(0);
            audio->UpdateSecondaryBand(kChannelNoMedia);
            audio->RemoveAudioMode(audio_channel);
            VControlTask* control = VControlTask::Instance();
            if (control && control->IsScreenInStack(kScreenMediaMain)) display->PushPage(kScreenMediaMain);
        }
        return;
    }
    if (audio_channel == cur) {
        audio->InsertAudioMode(kChannelNoMedia);
        audio->SetActualAudioChannel(kChannelNoMedia);
        if (display->GetMainPage() == kMainPageMedia) {
            display->SetMainPageId(kMainPageMedia);
            display->PushPage(kScreenMediaMain);
        }
        return;
    }
    if (audio_channel == audio->GetSecondaryAudioChannel()) {
        clearMediaData(0);
        if (cur != kChannelNoMedia) audio->UpdateSecondaryBand(kChannelNoMedia);
        audio->RemoveAudioMode(audio_channel);
    }
}

// 0x000d7dd8 VMediaProxy::clearMediaData
void VMediaProxy::clearMediaData(int mode) {
    MEDIA_LOG("clearMediaData", 0xf42, " ==== HMI ==== INFO: [Media Proxy] clearMediaData");
    MediaProxyClearMediaData(&m_state, mode);
}

// Name is ours.
// 0x000d70a0 VMediaProxy::SetDeviceState
void VMediaProxy::SetDeviceState(uint8_t mask) {
    MediaProxySetDeviceState(&m_state, mask);
    VControlTask* control = VControlTask::Instance();
    if (control) control->EmitUpdatePushup();
}

// 0x000d7088 VMediaProxy::GetDeviceState
uint8_t VMediaProxy::GetDeviceState() const {
    return m_state.device_state;
}

// 0x000d7120 VMediaProxy::IsMediaSource
bool VMediaProxy::IsMediaSource(uint8_t ch) const {
    return ch == 3 || ch == 4 || ch == 5 || ch == 6 || ch == 7 || ch == 8;
}

// Stock printlog name: isWithSubfolder.
// 0x000d853c VMediaProxy::GetSubfolderScope
uint8_t VMediaProxy::GetSubfolderScope() const {
    MEDIA_LOG("isWithSubfolder", 0xf6d, " ==== HMI ==== INFO: [Media Proxy]  m_isSubfolder = %d",
              m_state.subfolder_scope);
    return m_state.subfolder_scope;
}

// 0x000d85ec VMediaProxy::GetErrorCode
uint8_t VMediaProxy::GetErrorCode() const {
    return m_state.error_code;
}

// 0x000d85f4 VMediaProxy::GetErrorCodeIpod
// Name is ours.
uint8_t VMediaProxy::GetErrorCodeIpod() const {
    return m_state.error_code_ipod;
}

// 0x000d8604 VMediaProxy::GetErrorFlag
// Name is ours.
uint8_t VMediaProxy::GetErrorFlag() const {
    return m_state.error_flag;
}

// 0x000d8614 VMediaProxy::SetErrorFlag
// Name is ours.
void VMediaProxy::SetErrorFlag(uint8_t flag) {
    m_state.error_flag = flag;
}

// 0x000d8bdc VMediaProxy::SetPlayModeButton
// Name is ours.
void VMediaProxy::SetPlayModeButton(uint32_t button) {
    m_state.play_mode_button = button;
}

// 0x000d8bec VMediaProxy::GetPlayModeButton
// Name is ours.
uint32_t VMediaProxy::GetPlayModeButton() const {
    return m_state.play_mode_button;
}

// 0x000dc43c VMediaProxy::GetIpodLoading
// Name is ours.
uint8_t VMediaProxy::GetIpodLoading() const {
    return m_state.ipod_loading;
}

// 0x000dc44c VMediaProxy::SetIpodLoading
// Name is ours.
void VMediaProxy::SetIpodLoading(uint8_t loading) {
    m_state.ipod_loading = loading;
}

void VMediaProxy::SendIpodLoadingEnd() {
    Send(BuildMediaIpodLoadingEnd());
}

// 0x000d8824 VMediaProxy::GetMountPopupDevice
uint32_t VMediaProxy::GetMountPopupDevice() const {
    return m_state.mount_popup_device;
}

// 0x000d8814 VMediaProxy::SetMountPopupDevice
void VMediaProxy::SetMountPopupDevice(uint32_t device) {
    m_state.mount_popup_device = device;
}

bool VMediaProxy::GetMediaTagInfo(MediaTagInfo* out) const {
    if (!out || !m_state.has_tags) return false;
    *out = m_state.tags;
    return true;
}

bool VMediaProxy::GetMediaNameInfo(MediaNameInfo* out) const {
    if (!out || !m_state.has_names) return false;
    *out = m_state.names;
    return true;
}

bool VMediaProxy::GetMediaPlayTime(MediaPlayTime* out) const {
    if (!out || !m_state.has_play_time) return false;
    *out = m_state.play_time;
    return true;
}

bool VMediaProxy::GetBrowsePathInfo(uint8_t out[0xa8]) const {
    if (!out || !m_state.has_browse_path) return false;
    memcpy(out, m_state.browse_path, sizeof(m_state.browse_path));
    return true;
}

bool VMediaProxy::GetBrowseEntryData(uint8_t out[0xd20]) const {
    if (!out || !m_state.has_browse_entries) return false;
    memcpy(out, m_state.browse_entries, sizeof(m_state.browse_entries));
    return true;
}

// VMF thread, listener mutex held: never takes the page mutex (the browse
// device is an atomic) and never blocks. MediaProxyApplyRx holds the state
// transitions; the forwards below are the tail of stock 0x000d9360.
// 0x000d9360 VMediaProxy::RecieveVmfMsg
void VMediaProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    MediaRxContext ctx;
    VAudioProxy* audio = VAudioProxy::Instance();
    ctx.audio_mode = audio->GetAudioMode();
    ctx.ecall_muted = VPowerProxy::Instance()->GetECallMuteStatus();
    ctx.actual_channel = audio->GetActualAudioChannel();
    ctx.browse_device = GetActiveMediaBrowseDevice();
    const bool was_active = m_state.has_play_time &&
                            (m_state.play_time.playing || m_state.play_time.total_seconds > 0);
    const uint8_t was_device = m_state.play_time.device;
    const uint8_t ballache_before = m_state.ballache;
    if (grp == 0x2a && sub == 2 && len >= 10 && data[0] == 0x0b) {
        log_simple("HMI_MEDIA",
                   " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::MSG_MEDIA_APP_PLAYTIME_RET line =%d, m_ballacheIndex5 =%d, "
                   "pData[9] =%d \n",
                   0x192, ballache_before, data[9]);
        MEDIA_LOG("RecieveVmfMsg", 0x1b2,
                  " ==== HMI ==== INFO: [HMI Media Proxy] PlayTime Ret, m_ballacheIndex = %d, pData[9] = %d",
                  ballache_before, data[9]);
    }
    const MediaRxResult r = MediaProxyApplyRx(&m_state, ctx, grp, sub, data, len);
    if (grp == 0x2a && sub == 2 && len >= 3 && data[0] == 0x0d &&
        audio->IsCurrentMediaSource(data[2]) && !((data[2] == 1 || data[2] == 2) && data[1] == 0x30)) {
        const uint8_t mode = data[1];
        if (ctx.ecall_muted) {
            audio->SetMuteStatus(1);
        } else if ((mode == 0x60 || mode == 0x70) && audio->GetMuteStatus() == 1) {
            audio->onSetUnMuteCmd();
        } else if (ctx.audio_mode == 6) {
            if (mode == 0x30) {
                SetHmiPlayMode(0);
                audio->onSetMuteCmd();
                audio->SetAudioFlag49(0);
            } else if (mode == 0x50) {
                SetHmiPlayMode(1);
                audio->onSetUnMuteCmd();
            } else if (mode == 0x40 && audio->GetVolumeFocus() != 3) {
                SetHmiPlayMode(0);
                if (audio->GetIpodMuteEnabled()) audio->onSetMuteCmd();
                else audio->SetIpodMuteEnabled(1);
            }
        }
    }
    if (r.pause_for_ecall) {
        VDisplayProxy* display = VDisplayProxy::Instance();
        if (display->GetPopPageState(0xa4) != 1) display->ShowPopPage(0xa4);
        ControlHMIPlayMode(0, 0, false);
    }
    if (grp == 0x2a && sub == 2 && len >= 10 && data[0] == 0x0b && ballache_before != 0 &&
        (data[4] | data[5] | data[6]) != 0) {
        if (data[9] != ballache_before) {
            log_simple("HMI_MEDIA",
                       " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::MSG_MEDIA_APP_PLAYTIME_RET Return line =%d \n", 0x1c3);
        } else {
            log_simple("HMI_MEDIA",
                       " ==== HMI ==== HMI_MEDIA: [HMI Media Proxy]::MSG_MEDIA_APP_PLAYTIME_RET set m_ballacheIndex=0 line "
                       "=%d \n",
                       0x1c7);
        }
    }
    if (grp == 0x2a && sub == 2 && len >= 1) {
        if (data[0] == 0x00 && len >= 2) {
            MEDIA_LOG("RecieveVmfMsg", 0x131,
                      " ==== HMI ==== INFO: VMediaProxy::MSG_MEDIA_APP_DEVICE_STATE_RET pData[1]=%d", data[1]);
        } else if (data[0] == 0x0b && r.forward_display &&
                   (m_state.play_time.playing || m_state.play_time.total_seconds > 0) &&
                   (!was_active || was_device != m_state.play_time.device)) {
            // Ours: QEMU harness marker (tools/tests/test_hmi_media.py).
            log_simple("INFO", " ==== HMI ==== INFO: Media playback active on device %u, duration %u seconds",
                       static_cast<unsigned>(m_state.play_time.device),
                       static_cast<unsigned>(m_state.play_time.total_seconds));
        } else if (data[0] == 0x0f && len >= 10 && r.forward_display) {
            MEDIA_LOG("RecieveVmfMsg", 0x341,
                      " ==== HMI ==== INFO: titleLen = %d, albumLen = %d, artistLen = %d, genreLen =%d\n",
                      m_state.tags.title_len, m_state.tags.album_len, m_state.tags.artist_len,
                      m_state.tags.genre_len);
            if (m_state.tags.title_len && m_state.tags.album_len && m_state.tags.artist_len) {
                // Ours: QEMU harness marker.
                log_simple("INFO", " ==== HMI ==== INFO: Media track tags received on device %u",
                           static_cast<unsigned>(data[1]));
            }
        } else if (data[0] == 0x17 && len >= 2) {
            MEDIA_LOG("RecieveVmfMsg", 0x438,
                      " ==== HMI ==== INFO: VMediaProxy::MSG_MEDIA_APP_DEVICE_REMOVED_RET  %d", data[1]);
        } else if (data[0] == 0x1f && len >= 2) {
            MEDIA_LOG("RecieveVmfMsg", 0x54a, " ==== HMI ==== INFO: [HMi Proxy] proxy MSG_MEDIA_APP_AUTO_MODE_SCOPE_RET %d",
                      data[1]);
        } else if (data[0] == 0x1b && len >= 3) {
            MEDIA_LOG("RecieveVmfMsg", 0x4d4,
                      " ==== HMI ==== INFO: VMediaProxy::MSG_MEDIA_APP_DEVICE_MOUNT_MODE_RET  %d %d", data[1],
                      data[2]);
        }
    }
    if (r.notify_play_mode) HMIPlayModeStatusNotifyCmd();
    if (r.forward_control) {
        VControlTask* control = VControlTask::Instance();
        if (control) control->MediasubsystemNotifyMsg(grp, sub, data, len);
    }
    if (r.forward_display) {
        VDisplayTask* display = VDisplayTask::Instance();
        if (display) display->PostMediaSubsystemMsg(grp, sub, data, len);
    }
}

// 0x000d8708 VMediaProxy::GetMediaStatus
void VMediaProxy::GetMediaStatus(uint8_t out[5]) const {
    if (!out) return;
    memcpy(out, m_state.media_status, sizeof(m_state.media_status));
}

// 0x000d8724 VMediaProxy::GetMediaRecord
void VMediaProxy::GetMediaRecord(uint8_t out[7]) const {
    if (!out) return;
    memcpy(out, m_state.media_record, sizeof(m_state.media_record));
}
