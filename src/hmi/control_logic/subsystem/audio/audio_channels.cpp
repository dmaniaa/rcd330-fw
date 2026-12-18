// Stock source: control_logic/subsystem/audio/vaudioproxy.cpp
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "service/osal/osal_api.h"

// 0x00046e0c VAudioProxy::SyncAudioModeFromPSS
void VAudioProxy::SyncAudioModeFromPSS(uint8_t channel) {
    m_queue.Insert(channel >= 1 && channel <= 16 ? channel : 1);
    if (VMediaProxy::Instance()->IsMediaSource(channel))
        m_prev_media_channel = m_last_media_channel = channel;
}

// 0x00046e9c VAudioProxy::UpdateSecondaryBand
void VAudioProxy::UpdateSecondaryBand(uint8_t channel) {
    if (!AudioQueue::IsPhone(m_cur_channel)) m_queue.Remove(m_cur_channel);
    m_queue.Insert(channel);
    if (!AudioQueue::IsPhone(m_cur_channel)) m_queue.Insert(m_cur_channel);
}

// 0x00047128 VAudioProxy::GetSecondaryAudioChannel
uint8_t VAudioProxy::GetSecondaryAudioChannel() const {
    // TODO(phase3i): CarLife / CarPlay focus can also override the head.
    return m_queue.Secondary(m_cur_channel);
}

// 0x00046fc8 VAudioProxy::ResetPrevAudioMode
void VAudioProxy::ResetPrevAudioMode() {
    // Stock rejects 0x10 (region 2) as a non-media channel.
    if (VAppConnectProxy::Instance()->GetRegionMode() != 2)
        m_prev_media_channel = m_last_media_channel = 0;
}

// 0x00047810 VAudioProxy::OnSaveAudioModeToVIP
void VAudioProxy::OnSaveAudioModeToVIP() {
    if (!m_queue.Primary()) return;
    VDisplayProxy* display = VDisplayProxy::Instance();
    const uint8_t msg[] = {0x8f, 0x27, 0, 5, 1, m_queue.Primary(), m_queue.Secondary(0),
                           static_cast<uint8_t>(display->GetMainPage()),
                           static_cast<uint8_t>(display->GetSecondaryPage())};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00048428 VAudioProxy::Reflash
void VAudioProxy::Reflash() {
    const uint8_t channel = m_queue.Output(VAMFMProxy::Instance()->GetTunerBand());
    if (m_cur_channel == channel && channel != 11) {
        OnSaveAudioModeToVIP();
        return;
    }
    const uint8_t previous = m_actual_channel;
    SetCurPrimaryAudioChannel(channel);
    if (previous != m_actual_channel) VMediaProxy::Instance()->clearMediaData(0);
    OnBuildConnectionReq(channel);
}

// 0x0004875c VAudioProxy::InsertAudioMode
void VAudioProxy::InsertAudioMode(uint8_t channel) {
    if (!VPowerProxy::Instance()->GetStartupState()) return;
    if (channel == m_cur_channel && (channel < 10 || channel > 13)) return;
    if (!AudioQueue::Registered(channel) || channel == 15) return;
    const char* message = " ==== HMI ==== INFO: VAudioProxy::InsertAudioMode TargetMode=%d";
    log_simple("INFO", message, channel);
    printlog(3, "INFO", "control_logic/subsystem/audio/vaudioproxy.cpp", "InsertAudioMode", 0x226, message, channel);
    if (AudioQueue::IsPhone(channel) || channel == m_cur_channel) {
        SetCurPrimaryAudioChannel(channel);
        OnBuildConnectionReq(channel);
        return;
    }
    // TODO(phase3i): CarPlay / CarLife focus notifications.
    if (channel == 1 || channel == 2) m_queue.Remove(3 - channel);
    m_queue.Insert(channel);
    Reflash();
}

// 0x000484f0 VAudioProxy::RemoveAudioMode
void VAudioProxy::RemoveAudioMode(uint8_t channel) {
    if (!VPowerProxy::Instance()->GetStartupState()) return;
    VMediaProxy* media = VMediaProxy::Instance();
    if ((media->IsMediaSource(channel) || channel == 16) &&
        channel != m_queue.Primary() && channel != m_queue.Secondary(0)) return;
    if (!AudioQueue::IsPhone(channel)) m_queue.Remove(channel);
    if (!AudioQueue::IsPhone(channel) && AudioQueue::IsPhone(m_cur_channel)) {
        const uint8_t next = m_queue.Primary();
        if (media->IsMediaSource(next)) m_prev_media_channel = m_last_media_channel = next;
        m_actual_channel = NextActualMediaAudioChannel(m_actual_channel, next);
        OnSaveAudioModeToVIP();
    } else {
        Reflash();
    }
    if (media->IsMediaSource(channel) && !media->IsMediaSource(m_cur_channel) &&
        !media->IsMediaSource(GetSecondaryAudioChannel())) ResetPrevAudioMode();
}

// 0x0004b0c8 VAudioProxy::RecoverAudioMode
void VAudioProxy::RecoverAudioMode() {
    VPowerProxy* power = VPowerProxy::Instance();
    VMediaProxy* media = VMediaProxy::Instance();
    const int tuner = VAMFMProxy::Instance()->GetTunerState();
    const bool am = tuner == 12 || tuner == 13;
    uint8_t next = 0;
    if (m_cur_channel == 1 && !am && !(power->GetPlatformType() == 2 && power->GetCodingFlag88() == 1)) {
        next = 2;
    } else if (m_cur_channel == 1 || m_cur_channel == 2 || media->IsMediaSource(m_cur_channel) ||
               (m_cur_channel == 16 && VAppConnectProxy::Instance()->GetRegionMode() == 2)) {
        const uint8_t order[] = {3, 7, 5, 6, 4, 8};
        const uint8_t mask = media->GetDeviceState() | (power->GetAuxMode() << 4) |
                             (VBTProxy::Instance()->GetA2dpConnectState() << 5);
        int i = 0;
        if (m_cur_channel == 3) i = 1;
        if (m_cur_channel == 7) i = 2;
        if (m_cur_channel == 5 || m_cur_channel == 6) i = 4;
        if (m_cur_channel == 4) i = 5;
        if (m_cur_channel == 8) i = 6;
        for (; i < 6; ++i) {
            if (m_cur_channel == 16 && (i == 0 || i == 4)) continue;
            if (MediaChannelAvailable(order[i], mask, media->ChannelContext()) &&
                !MediaChannelErrorSet(order[i], media->GetState().error_type)) {
                next = order[i];
                break;
            }
        }
        if (!next && m_cur_channel != 1 && !(m_cur_channel == 2 && am)) next = 1;
    } else if (m_cur_channel >= 10 && m_cur_channel <= 13) {
        // TODO(phase3i): projection session-specific focus and disconnect checks.
        next = GetSecondaryAudioChannel();
        if (next == 16 || next == m_cur_channel) next = 1;
    } else {
        return;
    }
    if (next) {
        SetTargetPrimaryAudioChannel(next);
        InsertAudioMode(next);
        if (media->IsMediaSource(next)) {
            media->clearMediaData(0);
            VDisplayProxy::Instance()->SetMainPage(m_cur_channel, 0);
            VDisplayProxy::Instance()->NotifyHmiOn();
        }
    }
    if (next <= 2 || m_prev_channel == 1) m_tuner_page_pending = 1;
}
