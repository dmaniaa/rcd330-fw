// Stock source: control_logic/mode/audio/vaudiocmdfilter.cpp
#include "control_logic/mode/audio/vaudiocmdfilter.h"

#include "control_logic/mode/ifilteractions.h"

namespace {

const int kRegionMode2 = 2;
const uint8_t kScrMediaMain = 0x52;
const uint8_t kScrMediaList = 0x53;
const uint8_t kScrBtAudio = 0xb9;
const int kPageMedia = 2;
const uint8_t kCodeBtAudio = 0x0b;
const uint8_t kChannelNoMedia = 0x10;

enum {
    kReqSourceBuild = 1,
    kReqSourceSelect = 2,
    kReqPrimary = 3,
    kReqSourceRemove = 4
};

bool IsMediaOrNoMedia(int mode) {
    return (mode >= 3 && mode <= 8) || mode == kChannelNoMedia;
}

}  // namespace

uint8_t AudioCmdMediaChannel(uint8_t code) {
    switch (code) {
    case 3: return 3;
    case 4: return 5;
    case 5: return 7;
    case 6: return 6;
    case kCodeBtAudio: return 8;
    case 0x0c: return 4;
    case 0x11: return kChannelNoMedia;
    default: return 0;
    }
}

// 0x0003e550 VAudioCmdFilter::VAudioCmdFilter
VAudioCmdFilter::VAudioCmdFilter(IFilterActions* actions) : VBaseFilter(actions) {}

// 0x0003e68c VAudioCmdFilter::HandleCmdMsg
// The message always passes on unchanged.
FILTER_MSG VAudioCmdFilter::HandleCmdMsg(const FILTER_MSG& msg) {
    if (!m_actions) return msg;
    const int old_mode = m_actions->GetAudioMode();
    if (old_mode == 1 || old_mode == 2) m_actions->ClearStationPs();
    const uint8_t code = msg.para[1];
    const uint8_t channel = AudioCmdMediaChannel(code);
    const int request = msg.para[0];
    const bool select = request == kReqSourceSelect;
    if (code == 0x0c && ((m_actions->GetRegionMode() == kRegionMode2 && m_actions->GetPlatformType() == 2) ||
                         m_actions->GetAppConnectSubMode() == 1)) return msg;
    if (select) m_actions->SetAudioRequest(true);
    if ((code == 1 || code == 2) && (select || request == kReqSourceBuild)) {
        m_actions->SetTargetAudioChannel(code);
        m_actions->SetAudioMode(code);
        m_actions->QueryTunerInfo();
        if (select) m_actions->InsertPage(1);
        else m_actions->SetMainPage(m_actions->GetAudioMode(), 0);
        m_actions->NotifyHmiOn();
    } else if (code == 9) {
        if (select || request == kReqSourceBuild) {
            m_actions->SetTargetAudioChannel(9);
            m_actions->SetAudioMode(9);
        } else if (request == kReqSourceRemove) {
            m_actions->ClosePopPage(0x2f);
            m_actions->RemoveAudioMode(9);
        }
    } else if (channel) {
        switch (request) {
        case kReqSourceSelect:
            SelectMediaSource(code, channel, m_actions->GetActualAudioChannel());
            break;
        case kReqSourceBuild:
            if (code == 0x11) SelectMediaSource(code, channel, m_actions->GetActualAudioChannel());
            else BuildMediaSource(code, channel, old_mode);
            break;
        case kReqPrimary:
            if (code != 0x11) {
                m_actions->SetTargetAudioChannel(channel);
                m_actions->SetAudioMode(channel);
            }
            break;
        case kReqSourceRemove:
            if (code != 0x11) RemoveMediaSource(code, channel, old_mode, m_actions->GetSecondaryAudioChannel());
            break;
        case 5:
            if ((old_mode == 9 || old_mode == 14 || old_mode == 17) && channel >= 3 && channel <= 7) {
                m_actions->ClearMediaData(0);
                m_actions->SetSecondaryAudioChannel(channel);
                m_actions->SetMainPage(channel, 0);
            }
            break;
        }
    }
    if (select) m_actions->SetAudioRequest(false);
    return msg;
}

// Name is ours: the para[0] 2 media cases of 0x0003e68c.
void VAudioCmdFilter::SelectMediaSource(uint8_t code, uint8_t channel, int actual) {
    m_actions->SetTargetAudioChannel(channel);
    m_actions->SetAudioMode(channel);
    if (code != 0x11 && actual == channel && m_actions->GetBaseScreen() == kScrMediaMain &&
        m_actions->GetCurrentScreen() == kScrMediaMain) {
        return;
    }
    if (code != kCodeBtAudio) m_actions->ClearMediaData(0);
    if (code == kCodeBtAudio || code == 0x11) m_actions->ResetBtAudioCmdComplete();
    m_actions->InsertPage(kPageMedia);
    m_actions->NotifyHmiOn();
}

// Name is ours: the para[0] 1 media cases of 0x0003e68c.
void VAudioCmdFilter::BuildMediaSource(uint8_t code, uint8_t channel, int old_mode) {
    m_actions->SetTargetAudioChannel(channel);
    m_actions->ClearMediaData(0);
    if (code == kCodeBtAudio) m_actions->ResetBtAudioCmdComplete();
    m_actions->SetAudioMode(channel);
    const bool show_main = !IsMediaOrNoMedia(old_mode) || !m_actions->HasScreenEntry(kScrMediaList);
    if (show_main) {
        m_actions->SetMainPage(m_actions->GetAudioMode(), 0);
    }
    // TODO(phase3j): 0x0003e570 (camera / screen 0xe0 handling).
    if (show_main || code != kCodeBtAudio) m_actions->NotifyHmiOn();
}

// Name is ours: the para[0] 4 media cases of 0x0003e68c (the source of a
// removed or failed device). old_mode / secondary are read before.
void VAudioCmdFilter::RemoveMediaSource(uint8_t code, uint8_t channel, int old_mode, int secondary) {
    // CD (3) has no region check.
    if (code != 3 && m_actions->GetRegionMode() == kRegionMode2) {
        m_actions->SwitchToNoMediaMode(channel);
        return;
    }
    // TODO(phase3i): SD (5) while CarPlay is the secondary source
    // (0x0032d154) removes CarPlay too and shows the tuner.
    m_actions->RemoveAudioMode(channel);
    m_actions->RemoveAudioMode(kChannelNoMedia);
    m_actions->RemoveMainPage(channel);
    const int mode = m_actions->GetAudioMode();
    if (((mode >= 3 && mode <= 7) || mode == 8) && m_actions->HasScreenEntry(kScrMediaList)) return;
    if (old_mode == channel) {
        m_actions->SetMainPage(mode, 0);
        m_actions->NotifyHmiOn();
    } else if (secondary == channel) {
        if (!m_actions->IsScreenShown(kScrBtAudio) && !m_actions->IsBtVoiceDialActive()) return;
        m_actions->SetMainPage(m_actions->GetSecondaryAudioChannel(), 0);
        m_actions->NotifyHmiOn();
    }
}
