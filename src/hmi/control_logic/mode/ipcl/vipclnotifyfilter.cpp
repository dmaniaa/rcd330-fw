// Stock source: control_logic/mode/ipcl/vipclnotifyfilter.cpp
//
// The key state machine routes faceplate events to the source filters.
// EJECT and the remaining projection/camera paths are staged
// for later phases.
#include "control_logic/mode/ipcl/vipclnotifyfilter.h"

#include <string.h>

#include "control_logic/mode/ifilteractions.h"
#include "control_logic/subsystem/proxy_decoders.h"

namespace {

const char kFile[] = "control_logic/mode/ipcl/vipclnotifyfilter.cpp";

const int kKeyStatePress = 1;
const int kKeyStateRelease = 2;
// Re-posted key states (VHMIKey callbacks).
const int kKeyShortRelease = 4;
const int kKeyLongRelease = 6;
const int kKeyExtendRelease = 8;
const int kKeyUltralongRelease = 10;
const int kKeyUltralongPressEvent = 9;  // RADIO handles 9 separately

const int kKeyTimerMs = 1000;
const uint32_t kLongPressMs = 2000;
const int kLastKeyCode = 0x0b;

const uint8_t kScrTuner = 0xf9;
const uint8_t kScrKeyDebounce = 0xec;
const uint8_t kScrPhoneMain = 0x63;
const int kPageTuner = 1;
const int kPageAppConnectMenu = 8;
const int kPageAppNoConnection = 9;

const int kAudioModeTuner = 1;
const int kAudioModeTuner2 = 2;
const int kAudioModePhone = 9;
const int kBtIncomingCall = 5;
const uint8_t kScrBtActiveCall = 0x7f;
const uint8_t kPopBtActiveCall = 0x1c;

// VAppConnectProxy region modes that have an App-Connect page.
const int kRegionMode1 = 1;
const int kRegionMode2 = 2;

// App-Connect / projection screens: APP from one of them opens the menu
// (page 8) instead of the no-connection page (0x00041c40).
const uint8_t kAppScreens[6] = {0x01, 0x55, 0x54, 0x56, 0x1d, 0x1c};

// Popups that keep RADIO from re-showing the tuner while TA/scan is up
// (tuner state 0x0c/0x0d branch of 0x00042934).
const uint8_t kRadioBlockScreens[8] = {0xee, 0x02, 0x04, 0x39, 0x54, 0x55, 0x56, 0x57};

IFilterActions* ActionsOf(void* ctx) {
    return static_cast<IFilterActions*>(ctx);
}

// Stock callbacks build {2, 4, {4, 1, key, out_state}} and hand it to
// VControlTask 0x00032a60, which only emits SigKeyEventNotify(key, state).
// Every callback but the press one stops the key timer first.

// 0x000433e0 hard_key_short_press
// Despite its stock name this is the press callback (old state 1).
void HardKeyPress(void* ctx, int key, int old_state) {
    IFilterActions* act = ActionsOf(ctx);
    FilterLog(kFile, "hard_key_short_press", 0x87c, " ==== HMI ==== INFO: hard_key_short_press key_id=%d", key);
    act->NotifyDisplayKey(static_cast<uint8_t>(key), old_state == 1 ? 3 : 0);
}

// 0x000438d4 hard_key_short_release
// Name is ours (stock logs nothing here).
void HardKeyShortRelease(void* ctx, int key, int old_state) {
    IFilterActions* act = ActionsOf(ctx);
    act->StopKeyTimer();
    const uint8_t state = old_state == 3 ? 4 : 0;
    act->NotifyDisplayKey(static_cast<uint8_t>(key), state);
    act->NotifyBapKey(static_cast<uint8_t>(key), state);
}

// 0x000437d0 hard_key_long_press
void HardKeyLongPress(void* ctx, int key, int old_state) {
    IFilterActions* act = ActionsOf(ctx);
    FilterLog(kFile, "hard_key_long_press", 0x8bb, " ==== HMI ==== INFO: hard_key_long_press key_id key_id=%d ", key);
    act->StopKeyTimer();
    const uint8_t state = old_state == 4 ? 5 : 0;
    act->NotifyDisplayKey(static_cast<uint8_t>(key), state);
    act->NotifyBapKey(static_cast<uint8_t>(key), state);
}

// 0x000436cc hard_key_long_release
void HardKeyLongRelease(void* ctx, int key, int old_state) {
    IFilterActions* act = ActionsOf(ctx);
    FilterLog(kFile, "hard_key_long_release", 0x8de, " ==== HMI ==== INFO: hard_key_long_release key_id key_id=%d", key);
    act->StopKeyTimer();
    const uint8_t state = old_state == 7 ? 6 : 0;
    act->NotifyDisplayKey(static_cast<uint8_t>(key), state);
    act->NotifyBapKey(static_cast<uint8_t>(key), state);
}

// 0x000432f0 hard_key_extend_long_press
void HardKeyExtendLongPress(void* ctx, int key, int old_state) {
    IFilterActions* act = ActionsOf(ctx);
    act->StopKeyTimer();
    act->NotifyDisplayKey(static_cast<uint8_t>(key), old_state == 6 ? 7 : 0);
}

// 0x000435c8 hard_key_extend_long_release
// STOCK-QUIRK: BAP always gets state 6 here, not the 8 sent to the display.
void HardKeyExtendLongRelease(void* ctx, int key, int old_state) {
    IFilterActions* act = ActionsOf(ctx);
    act->StopKeyTimer();
    act->NotifyDisplayKey(static_cast<uint8_t>(key), old_state == 9 ? 8 : 0);
    act->NotifyBapKey(static_cast<uint8_t>(key), 6);
}

// 0x00043200 hard_key_ultralong_press
void HardKeyUltralongPress(void* ctx, int key, int old_state) {
    IFilterActions* act = ActionsOf(ctx);
    act->StopKeyTimer();
    act->NotifyDisplayKey(static_cast<uint8_t>(key), old_state == 10 ? 9 : 0);
}

// 0x000434c0 hard_key_ultralong_release
// STOCK-QUIRK: BAP always gets state 6 here, not the 10 sent to the display.
void HardKeyUltralongRelease(void* ctx, int key, int old_state) {
    IFilterActions* act = ActionsOf(ctx);
    act->StopKeyTimer();
    act->NotifyDisplayKey(static_cast<uint8_t>(key), old_state == 12 ? 10 : 0);
    act->NotifyBapKey(static_cast<uint8_t>(key), 6);
}

// The handlers' common return: para[0], para[1], type and valid may be
// rewritten; the rest of the message is kept.
FILTER_MSG Rewrite(const FILTER_MSG& msg, uint8_t valid, uint32_t type, uint8_t p0, uint8_t p1) {
    FILTER_MSG out = msg;
    out.valid = valid;
    out.type = type;
    out.para[0] = p0;
    out.para[1] = p1;
    return out;
}

bool IsKeyRelease(int state) {
    return state == kKeyShortRelease || state == kKeyLongRelease ||
           state == kKeyExtendRelease || state == kKeyUltralongRelease;
}

bool AcceptDebouncedKeyState(int& last, int state) {
    const bool accept = !IsKeyRelease(state) || last == state - 1;
    last = state;
    return accept;
}

// Shared phone-audio branch in 0x00043c1c and 0x00042934.
bool PhoneAudioBlocksSourceKey(IFilterActions& act, int mode, bool release) {
    if (mode != kAudioModePhone || act.IsBtVoiceDialActive()) return false;
    const int first = act.GetBtCallState(0);
    if (first == kBtIncomingCall || act.GetBtCallState(1) == kBtIncomingCall) return false;
    if (release) {
        const int count = act.GetBtCallCount();
        if ((count >= 2 || (count == 1 && first > 0 && first < kBtIncomingCall)) &&
            !act.IsScreenShown(kScrBtActiveCall)) {
            act.ShowPopPage(kPopBtActiveCall);
        }
    }
    return true;
}

void DeactivateVoiceDialForSourceKey(IFilterActions& act) {
    if (act.IsBtVoiceDialActive()) {
        act.DeactivateBtVoiceDial();
        act.RemoveAudioMode(kAudioModePhone);
    }
}

}  // namespace

// 0x0004398c VIPCLNotifyFilter::VIPCLNotifyFilter
VIPCLNotifyFilter::VIPCLNotifyFilter(IFilterActions* actions)
    : VBaseFilter(actions), m_radio_last_state(0), m_phone_last_state(0), m_voice_last_state(0), m_logged_unknown_key(false),
      m_logged_phase3_app(false) {
    memset(m_logged_key, 0, sizeof(m_logged_key));
    const int keys[10] = {2, 1, 5, 3, 4, 0x0b, 6, 7, 8, 10};
    for (int i = 0; i < 10; ++i) {
        m_keys.AddKey(keys[i]);
    }
    m_keys.SetLongPressTime(kLongPressMs);
    VHMIKeyCallbacks cbs;
    cbs.press = HardKeyPress;
    cbs.short_release = HardKeyShortRelease;
    cbs.long_press = HardKeyLongPress;
    cbs.long_release = HardKeyLongRelease;
    cbs.extend_long_press = HardKeyExtendLongPress;
    cbs.extend_long_release = HardKeyExtendLongRelease;
    cbs.ultralong_press = HardKeyUltralongPress;
    cbs.ultralong_release = HardKeyUltralongRelease;
    // A NULL action sink would crash the callbacks: register none then.
    if (actions != 0) {
        m_keys.SetCallbacks(cbs, actions);
    }
}

// 0x00043194 VIPCLNotifyFilter::~VIPCLNotifyFilter
VIPCLNotifyFilter::~VIPCLNotifyFilter() {}

void VIPCLNotifyFilter::KeyTimeout(uint32_t elapsed_ms) {
    m_keys.Tick(elapsed_ms);
}

// 0x00042fdc VIPCLNotifyFilter::HandleLPCLHardKey
// Driver press / release only move the key state (and are consumed); any
// other state is a re-posted key event for the per-key handlers.
FILTER_MSG VIPCLNotifyFilter::HandleLPCLHardKey(const FILTER_MSG& msg) {
    const int key = msg.para[2];
    const int state = msg.para[3];
    FilterLog(kFile, "HandleLPCLHardKey", 0xae, " ==== HMI ==== INFO: VIPCLNotifyFilter::HandleLPCLHardKey key=%d state=%d",
              key, state);
    if (key == 0 || key > kLastKeyCode) {
        if (!m_logged_unknown_key) {
            m_logged_unknown_key = true;
            FilterLog(kFile, "HandleLPCLHardKey", 0xae, " ==== HMI ==== WARN: unknown hard key %d dropped (logged once)", key);
        }
        FILTER_MSG dropped = msg;
        dropped.valid = kFilterInvalid;
        return dropped;
    }
    if (state == kKeyStatePress) {
        m_keys.Press(key);
        if (m_actions != 0) {
            m_actions->StartKeyTimer(kKeyTimerMs);
        }
        FILTER_MSG out = msg;
        out.valid = kFilterInvalid;
        return out;
    }
    if (state == kKeyStateRelease) {
        if (m_actions != 0) {
            m_actions->StopKeyTimer();
        }
        m_keys.Release(key);
        if (m_actions != 0 && m_actions->IsMultiHardkeyPermit()) {
            m_keys.ResetAll();
        }
        FILTER_MSG out = msg;
        out.valid = kFilterInvalid;
        return out;
    }
    return VBaseFilter::HandleLPCLHardKey(msg);
}

FILTER_MSG VIPCLNotifyFilter::Phase3Key(const FILTER_MSG& msg, const char* name) {
    const int key = msg.para[2];
    if (key >= 0 && key < kKeyCodeCount && !m_logged_key[key]) {
        m_logged_key[key] = true;
        FilterLog(kFile, name, 0, " ==== HMI ==== WARN: %s (key %d) is not implemented in phase 2; ignored (logged once)",
                  name, key);
    }
    return msg;
}

// 0x00043bd4 VIPCLNotifyFilter::IsMediaChannelUsable
// Name is ours: available in the mask and without a device error.
bool VIPCLNotifyFilter::IsMediaChannelUsable(uint8_t channel, uint8_t mask) const {
    if (channel == 0) return false;
    if (!m_actions->IsMediaChannelAvailable(channel, mask)) return false;
    return !m_actions->MediaChannelHasError(channel);
}

// 0x00043b50 VIPCLNotifyFilter::NextUsableMediaChannel
// Name is ours: the next media channel after channel (0 when the cycle
// comes back to it); region 2 takes it even with an error.
uint8_t VIPCLNotifyFilter::NextUsableMediaChannel(uint8_t channel, uint8_t mask) const {
    if (channel == 0) return 0;
    uint8_t candidate = channel;
    for (int tries = 5; tries > 0; --tries) {
        candidate = m_actions->GetNextMediaChannel(candidate, mask);
        if (candidate == 0 || candidate == channel) return 0;
        if (m_actions->GetRegionMode() == kRegionMode2) return candidate;
        if (!m_actions->MediaChannelHasError(candidate)) return candidate;
    }
    return 0;
}

// 0x00043c1c VIPCLNotifyFilter::HandleLPCLHardKeyMedia
// MEDIA released: back to the media page when another screen is up, else
// the next usable source (or the last one / the first one from a non-media
// source, No-Media when there is none) as {2, code} for VAudioCmdFilter.
FILTER_MSG VIPCLNotifyFilter::HandleLPCLHardKeyMedia(const FILTER_MSG& msg) {
    if (m_actions == 0) return msg;
    m_actions->StartHMISourceTimer(1000);
    const int state = msg.para[3];
    const int mode = m_actions->GetAudioMode();
    const uint8_t prev = static_cast<uint8_t>(m_actions->GetPrevAudioMode());
    const uint8_t mask = static_cast<uint8_t>(m_actions->GetMediaDeviceFlags() | (m_actions->GetAuxMode() << 4) |
                                              (m_actions->GetBtA2dpConnectState() << 5));
    m_actions->SetMountPopupDevice(0);
    if (m_actions->IsBrowsePlayModeTimerActive()) return msg;
    const bool any_release = IsKeyRelease(state);
    // Stock 0x00050b88 / 0x002018e4: if a popup page consumed the MEDIA hard key,
    // clear the flag and drop the release here.
    if (any_release && m_actions->GetPopupConsumedKey()) {
        m_actions->SetPopupConsumedKey(false);
        return msg;
    }
    const bool media_mode = mode >= kMediaChannelCd && mode <= kMediaChannelBt;  // 0x000d7120
    if (!m_actions->IsHMIOn() && !m_actions->IsTempProtect() && any_release) {
        if (media_mode && m_actions->GetCurrentScreen() == 0x52) {
            m_actions->UpdateBacklight();
            return msg;
        }
        m_actions->SetKeyWakeFlag();
    }
    if (PhoneAudioBlocksSourceKey(*m_actions, mode, any_release)) return msg;
    if (!any_release) return msg;
    const int carplay = m_actions->GetCarPlayState();
    if ((carplay == 3 || carplay == 5) && mode == 0x0c) {
        m_actions->ShowPopPage(kPopBtActiveCall);
        return msg;
    }
    DeactivateVoiceDialForSourceKey(*m_actions);
    if (media_mode || mode == kMediaChannelNone) {
        const int screen = m_actions->GetCurrentScreen();
        if (screen != 0x52 && screen != 0xff) {
            const bool media_below = m_actions->GetBaseScreen() == 0x52;
            if (!media_below || m_actions->IsScreenCovered(0x52)) {
                if (media_below) {
                    m_actions->RemoveHighestPage();
                }
                m_actions->InsertPage(2);
                // TODO(phase3j): camera close (0x0004bdb4 / 0x0004c8b0).
                return msg;
            }
        }
    }
    const int last = m_actions->GetLastMediaChannel();
    const bool retry = mode == kMediaChannelNone && m_actions->GetRegionMode() == kRegionMode2 &&
                       (last == 5 || last == 6 || last == 7) && m_actions->MediaChannelHasError(last);
    const int region = m_actions->GetRegionMode();
    uint8_t channel = 0;
    if (!media_mode && !retry) {
        // Outside region 2 (and from No-Media in region 2) the last media
        // source when usable, else the first usable one.
        const bool try_prev = region != kRegionMode2 || mode != kMediaChannelNone;
        const bool try_first = region != kRegionMode2 || mode == kMediaChannelNone;
        if (try_prev && IsMediaChannelUsable(prev, mask)) {
            channel = prev;
        } else if (try_first) {
            const uint8_t first = m_actions->GetFirstMediaChannel(mask);
            channel = IsMediaChannelUsable(first, mask) ? first : NextUsableMediaChannel(first, mask);
        }
        if (channel == 0) {
            m_actions->InsertPage(2);
            channel = kMediaChannelNone;
        }
    } else {
        channel = NextUsableMediaChannel(static_cast<uint8_t>(retry ? last : mode), mask);
        if (channel == 0) return msg;
    }
    // Table 0x003ee968: audio channel -> VAudioCmdFilter source code.
    static const uint8_t kSourceCode[7][2] = {{3, 3}, {7, 5}, {5, 4}, {6, 6}, {4, 0x0c}, {8, 0x0b}, {0x10, 0x11}};
    FILTER_MSG out = msg;
    out.para[1] = 0;
    for (int i = 0; i < 7; ++i) {
        if (kSourceCode[i][0] == channel) {
            out.para[1] = kSourceCode[i][1];
            // TODO(phase3j): camera close (0x0004bdb4 / 0x0004c8b0).
            break;
        }
    }
    out.para[0] = 2;
    out.type = 2;
    out.valid = kFilterCmd;
    return out;
}

// 0x00042570 VIPCLNotifyFilter::HandleLPCLHardKeyPhone
FILTER_MSG VIPCLNotifyFilter::HandleLPCLHardKeyPhone(const FILTER_MSG& msg) {
    const uint8_t state = msg.para[3];
    IFilterActions& act = *m_actions;
    if (act.IsScreenShown(0x4f) && act.IsBrowsePlayModeTimerActive()) return msg;
    if ((act.IsScreenInStack(kScrKeyDebounce) || act.GetCurrentScreen() == kScrKeyDebounce) &&
        !AcceptDebouncedKeyState(m_phone_last_state, state)) {
        return msg;
    }
    if (!IsKeyRelease(state)) return msg;
    if (!act.IsHMIOn() && !act.IsTempProtect()) {
        if (act.GetCurrentScreen() == kScrPhoneMain) {
            act.UpdateBacklight();
            return msg;
        }
        act.SetKeyWakeFlag();
    }
    act.HandlePhoneKey();
    return msg;
}

// 0x00041470 VIPCLNotifyFilter::HandleLPCLHardKeyVoice
// Name is ours (stock logs nothing).
FILTER_MSG VIPCLNotifyFilter::HandleLPCLHardKeyVoice(const FILTER_MSG& msg) {
    IFilterActions& act = *m_actions;
    const int state = msg.para[3];
    if (act.IsScreenShown(0x4f) && act.IsBrowsePlayModeTimerActive()) return msg;
    if ((act.IsScreenInStack(kScrKeyDebounce) || act.GetCurrentScreen() == kScrKeyDebounce) &&
        !AcceptDebouncedKeyState(m_voice_last_state, state)) return msg;
    // PQ ROW translates raw key 3 to PHONE before this filter.
    // TODO(phase3i): forward projection voice events outside platform 2.
    if (act.GetPlatformType() != 2 || !IsKeyRelease(state)) return msg;
    if (act.GetBtCallState(0) == kBtIncomingCall || act.GetBtCallState(1) == kBtIncomingCall) {
        if (act.GetMainPage() != 4) act.ClosePopPage(0x2f);
        const int mode = act.GetAudioMode();
        if (mode == 0x0e || mode == 0x11 || mode == kAudioModePhone) act.RemoveAudioMode(mode);
    }
    DeactivateVoiceDialForSourceKey(act);
    act.InsertPage(3);
    // TODO(phase3j): camera release at 0x0004c8b0.
    return msg;
}

// 0x00042088 VIPCLNotifyFilter::HandleLPCLHardKeySet
FILTER_MSG VIPCLNotifyFilter::HandleLPCLHardKeySet(const FILTER_MSG& msg) {
    IFilterActions& act = *m_actions;
    const int state = msg.para[3];
    if (act.IsScreenShown(0x4f) && act.IsBrowsePlayModeTimerActive()) return msg;
    if (state != kKeyShortRelease && state != kKeyLongRelease && state != 7 && state != 9)
        return msg;
    if (!act.IsHMIOn() && !act.IsTempProtect()) act.SetKeyWakeFlag();
    const int mode = act.GetAudioMode();
    if (state == 7) {
        if (act.IsSafeCodeLocked()) return msg;
        if (act.GetBtCallState(0) == 5 || act.GetBtCallState(1) == 5) {
            if (act.GetMainPage() != 4) act.ClosePopPage(0x2f);
            if (mode == 0xe || mode == 0x11 || mode == 9) act.RemoveAudioMode(mode);
        }
        act.PrepareServiceModeEntry();
        act.InsertPage(0x11);
        if (act.IsScreenShown(0xfe)) act.CloseScreen(0xfe);
        if (act.IsScreenShown(0x39)) act.CloseScreen(0x39);
        act.FinishServiceModeEntry();
        return msg;
    }
    if (state == 9) {
        if (act.IsSafeCodeLocked()) return msg;
        if (!act.IsEngineeringModeEnabled()) return msg;
        if (act.GetBtCallState(0) == 5 || act.GetBtCallState(1) == 5) {
            if (act.GetMainPage() != 4) act.ClosePopPage(0x2f);
            if (mode == 0xe || mode == 0x11 || mode == 9) act.RemoveAudioMode(mode);
        }
        act.InsertPage(0x0d);
        return msg;
    }
    if (act.GetBtCallState(0) == 5 || act.GetBtCallState(1) == 5) {
        if (act.GetMainPage() != 4) act.ClosePopPage(0x2f);
        if (mode == 0xe || mode == 0x11 || mode == 9) act.RemoveAudioMode(mode);
    }
    act.InsertPage(0x0b);
    return msg;
}

// 0x00041374 VIPCLNotifyFilter::HandleLPCLHardKeyEject
// Name is ours (stock logs nothing). TODO(phase3): CD eject.
FILTER_MSG VIPCLNotifyFilter::HandleLPCLHardKeyEject(const FILTER_MSG& msg) {
    return Phase3Key(msg, "HandleLPCLHardKeyEject");
}

// 0x00041b74 VIPCLNotifyFilter::HandleLPCLHardKeyTune
FILTER_MSG VIPCLNotifyFilter::HandleLPCLHardKeyTune(const FILTER_MSG& msg) {
    FilterLog(kFile, "HandleLPCLHardKeyTune", 0x69f,
              " ==== HMI ==== INFO: VIPCLNotifyFilter::HandleLPCLHardKeyTune========msg.para[2]=%d,msg.para[3]=%d",
              msg.para[2], msg.para[3]);
    return msg;
}

// 0x00041ab8 VIPCLNotifyFilter::HandleLPCLHardKeyTuneUp
FILTER_MSG VIPCLNotifyFilter::HandleLPCLHardKeyTuneUp(const FILTER_MSG& msg) {
    FilterLog(kFile, "HandleLPCLHardKeyTuneUp", 0x6ee, " ==== HMI ==== INFO: VIPCLNotifyFilter HandleLPCLHardKeyTuneUp:%d",
              msg.para[3]);
    return msg;
}

// 0x00041990 VIPCLNotifyFilter::HandleLPCLHardKeyTuneDown
// Short release in tuner mode asks the AMFM command filter for {0x0c, 7}.
FILTER_MSG VIPCLNotifyFilter::HandleLPCLHardKeyTuneDown(const FILTER_MSG& msg) {
    const int mode = m_actions->GetAudioMode();
    FilterLog(kFile, "HandleLPCLHardKeyTuneDown", 0x732, " ==== HMI ==== INFO: VIPCLNotifyFilter HandleLPCLHardKeyTuneDown:%d",
              msg.para[3]);
    if (m_actions->IsBrowsePlayModeTimerActive()) return msg;
    if (msg.para[3] == kKeyShortRelease && (mode == kAudioModeTuner || mode == kAudioModeTuner2)) {
        return Rewrite(msg, kFilterCmd, 2, 0x0c, 7);
    }
    return msg;
}

// 0x00042934 VIPCLNotifyFilter::HandleLPCLHardKeyRadio
FILTER_MSG VIPCLNotifyFilter::HandleLPCLHardKeyRadio(const FILTER_MSG& msg) {
    IFilterActions* act = m_actions;
    const int s = msg.para[3];

    // While screen 0xec is up, a release only counts after its own press
    // event (3/5/7/9 -> 4/6/8/10); stock keeps the last state in a global.
    if ((act->IsScreenInStack(kScrKeyDebounce) || act->GetCurrentScreen() == kScrKeyDebounce) &&
        !AcceptDebouncedKeyState(m_radio_last_state, s)) {
        return msg;
    }

    m_actions->StartHMISourceTimer(1000);
    const int mode = act->GetAudioMode();
    const int band = act->GetTunerBand();
    const int tuner_state = act->GetTunerState();
    FilterLog(kFile, "HandleLPCLHardKeyRadio", 0x2d6, " ==== HMI ==== INFO: VIPCLNotifyFilter::HandleLPCLHardKeyRadio audio_mode=%d",
              mode);
    if (act->IsBrowsePlayModeTimerActive()) return msg;

    bool act_release = false;
    if (!act->IsHMIOn()) {
        if (act->IsTempProtect()) {
            act_release = s == kKeyShortRelease || s == kKeyLongRelease;
        } else if (mode == kAudioModeTuner || mode == kAudioModeTuner2) {
            if (s == kKeyUltralongPressEvent) {
                return msg;
            }
            act_release = s == kKeyShortRelease || s == kKeyLongRelease;
            if (act_release || s == kKeyExtendRelease || s == kKeyUltralongRelease) {
                if (act->GetCurrentScreen() == kScrTuner) {
                    act->UpdateBacklight();
                    return msg;
                }
                // TODO(phase3): stock sets VPowerProxy +0x0b (key wake) here.
            }
        } else {
            act_release = s == kKeyShortRelease || s == kKeyLongRelease;
            // TODO(phase3): for releases stock sets VPowerProxy +0x0b.
        }
    } else {
        act_release = s == kKeyShortRelease || s == kKeyLongRelease;
    }

    const bool any_release = act_release || s == kKeyExtendRelease || s == kKeyUltralongRelease;
    if (PhoneAudioBlocksSourceKey(*act, mode, any_release)) return msg;
    act->SetMountPopupDevice(0);
    if (any_release) {
        const int carplay = act->GetCarPlayState();
        if ((carplay == 3 || carplay == 5) && mode == 0x0c) {
            act->ShowPopPage(kPopBtActiveCall);
            return msg;
        }
        DeactivateVoiceDialForSourceKey(*act);
        if (tuner_state == 6 || tuner_state == 8) {
            if (act->GetCurrentScreen() != kScrTuner) {
                act->InsertPage(kPageTuner);
            }
            act->TunerScanStop();
            return msg;
        }
        if (tuner_state != 0x0c && tuner_state != 0x0d) {
            if (mode == kAudioModeTuner || mode == kAudioModeTuner2) {
                if (act->GetCurrentScreen() != kScrTuner) {
                    act->InsertPage(kPageTuner);
                    act->QueryTunerInfo();
                    // TODO(phase3j): camera close (0x0004bdb4, 0x0004c8b0).
                }
                return msg;
            }
            // Another source plays: ask the audio command filter to switch
            // to the tuner; the page follows the audio mode change.
            // TODO(phase3j): camera close (0x0004bdb4, 0x0004c8b0).
            return Rewrite(msg, kFilterCmd, 2, 2, band < 3 ? 1 : 2);
        }
        // TA / scan running (tuner state 0x0c / 0x0d).
        if (act->GetBaseScreen() == kScrTuner) {
            bool blocked = false;
            for (size_t i = 0; i < sizeof(kRadioBlockScreens); ++i) {
                if (act->IsScreenShown(kRadioBlockScreens[i])) {
                    blocked = true;
                    break;
                }
            }
            if (!blocked) {
                return msg;
            }
        }
        act->InsertPage(kPageTuner);
        // TODO(phase3j): camera close (0x0004bdb4, 0x0004c8b0).
        if (mode != kAudioModeTuner && mode != kAudioModeTuner2) {
            return Rewrite(msg, kFilterCmd, 2, 2, band < 3 ? 1 : 2);
        }
        return msg;
    }
    if (s == kKeyUltralongPressEvent) DeactivateVoiceDialForSourceKey(*act);
    // Stock's gate: tuner audio (mode 1 / 2) and VDisplayProxy (0x00052174)
    // current display page 0x00050590 == 1.
    if (s == kKeyUltralongPressEvent && (mode == kAudioModeTuner || mode == kAudioModeTuner2) &&
        act->GetCurDisplayPage() == kPageTuner) {
        // Beep, then the AMFM command filter starts the initial auto store
        // (VAMFMProxy::OnInitAutoStoreOpera).
        act->PlayKeyBeep();
        // TODO(phase3j): camera close: stock then sets the camera task's
        // +0x81 flag (0x0004bdb4 Instance, 0x0004c8b0); the camera task is
        // not ported (camera area plan).
        return Rewrite(msg, kFilterCmd, 2, 0x0c, 0x10);
    }
    return msg;
}

// 0x00041c40 VIPCLNotifyFilter::HandleLPCLHardKeyApp
FILTER_MSG VIPCLNotifyFilter::HandleLPCLHardKeyApp(const FILTER_MSG& msg) {
    IFilterActions* act = m_actions;
    const int s = msg.para[3];
    if (act->IsBrowsePlayModeTimerActive()) return msg;
    act->SetMountPopupDevice(0);

    bool act_release;
    if (!act->IsHMIOn() && !act->IsTempProtect()) {
        if (s == kKeyShortRelease || s == kKeyLongRelease) {
            act_release = true;
        } else if (s == kKeyExtendRelease || s == kKeyUltralongRelease) {
            act_release = false;
        } else {
            return msg;
        }
        // TODO(phase3): stock sets VPowerProxy +0x0b (key wake) here.
    } else {
        act_release = s == kKeyShortRelease || s == kKeyLongRelease;
    }
    if (!act_release) {
        return msg;
    }
    const int region = act->GetRegionMode();
    if (region != kRegionMode1 && region != kRegionMode2) {
        return msg;
    }
    // TODO(phase3): BT 0x000c54ec / 0x000c21e8 and audio mode 9 first.

    const int cur = act->GetCurrentScreen();
    for (size_t i = 0; i < sizeof(kAppScreens); ++i) {
        if (cur == kAppScreens[i] || act->IsScreenInStack(kAppScreens[i])) {
            act->InsertPage(kPageAppConnectMenu);
            return msg;
        }
    }
    if (act->GetAppDeviceType() > 1) {
        // TODO(phase3): connected CarPlay / Android Auto / CarLife /
        // MirrorLink device: projection launch (0x0034707c, 0x003497e8, ...).
        if (!m_logged_phase3_app) {
            m_logged_phase3_app = true;
            FilterLog(kFile, "HandleLPCLHardKeyApp", 0, " ==== HMI ==== WARN: APP with a connected device is phase 3 (logged once)");
        }
        return msg;
    }
    act->InsertPage(kPageAppNoConnection);
    return msg;
}
