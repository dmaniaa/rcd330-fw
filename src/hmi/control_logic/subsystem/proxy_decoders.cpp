// File name is ours; stock name unknown.
#include "control_logic/subsystem/proxy_decoders.h"

#include <string.h>

namespace {

const uint8_t kVipAudioModeSelector = 0x81;  // MSG_VIPHMI_APHMI_AUDIO_MODE
const uint8_t kAudioPrimaryVolumeStatus = 0x00;
const uint8_t kAudioHmiMuteStatus = 0x04;

// AM/FM items of group 0x6f (0x000ae28c switch).
const uint8_t kAmfmItemMonitor = 0x3b;
const uint8_t kAmfmItemStationListInfo = 0x3c;
const uint8_t kAmfmItemStatus = 0x3d;
const uint8_t kAmfmItemBandChanged = 0x3e;
const uint8_t kAmfmItemPresets = 0x3f;
const uint8_t kAmfmItemStationList = 0x40;
const uint8_t kAmfmItem41 = 0x41;
const uint8_t kAmfmItemParams = 0x42;
const uint8_t kAmfmItemSeekMode = 0x43;
const uint8_t kAmfmItemBandLimits = 0x44;
const uint8_t kAmfmFmList = 1;          // 0x40 list_band
const uint8_t kAmfmFirstAmBand = 3;     // status [10] < 3 is FM
const uint8_t kAmfmStateAutoStoreFm = 0x0c;  // InitAutoStore FM; 0x0d AM
const int kAmfmPsLen = 8;
const int kAmfmListPsOffset = 3;

// Payload size the 0x000ae28c case copies (memcpy length); 0 for the items it
// forwards unread (0x3c, 0x41), -1 for the items it drops.
int AmfmItemSize(uint8_t item) {
    switch (item) {
    case kAmfmItemMonitor: return kAmfmInfoLen;
    case kAmfmItemStatus: return kAmfmStatusLen;
    case kAmfmItemBandChanged: return kAmfmStatusLen;
    case kAmfmItemPresets: return kAmfmPresetsLen;
    case kAmfmItemParams: return kAmfmExtLen;
    case kAmfmItemSeekMode: return kAmfmSeekModeLen;
    case kAmfmItemBandLimits: return kAmfmBandLimitsLen;
    case kAmfmItemStationListInfo:
    case kAmfmItem41:
        return 0;
    default:
        return -1;
    }
}

// 0x40 case of 0x000ae28c on the payload after the item byte.
void DecodeAmfmStationList(const uint8_t* payload, uint16_t avail, uint8_t* out, uint16_t* out_len) {
    if (avail == 0) {
        *out_len = 0;
        return;
    }
    // DEVIATION: stock normalises every entry starting below
    // (len / 12) * 12, which can run past len; ours keeps whole entries only.
    // For the stock (14 + 12n) and QEMU (2 + 12n) lengths both cover the
    // same entries.
    int entries = (avail - 1) / kAmfmListEntryLen;
    if (entries > kAmfmListMaxEntries) {
        entries = kAmfmListMaxEntries;
    }
    const uint16_t n = (uint16_t)(1 + entries * kAmfmListEntryLen);
    memcpy(out, payload, n);
    if (out[0] == kAmfmFmList) {
        for (int e = 0; e < entries; ++e) {
            NormalizeTunerPs(out + 1 + e * kAmfmListEntryLen + kAmfmListPsOffset);
        }
    }
    *out_len = n;
}

// 0x003f3ac4 kMainPageByAudioSource
// Logical main page for audio sources 3..16.
const int kMainPageByAudioSource[14] = {2, 2, 2, 2, 2, 2, 4, 5, 6, 7, 10, 1, 1, 2};
const int kFirstMappedAudioSource = 3;
const int kTunerMainPage = 1;
const int kMirrorLinkPage = 10;

// 0x003f3850 kScreenByPage
// IGDT screen id per logical page. Stock indexes it unchecked; entries past
// 0x14 are zero up to the next table.
const uint8_t kScreenByPage[0x15] = {
    0x00, 0xf9, 0x52, 0x0a, 0x63, 0x01, 0x1c, 0x1d, 0x02, 0x04, 0x00,
    0xee, 0x1a, 0x39, 0xdf, 0x25, 0xec, 0xe1, 0x5c, 0x26, 0x59,
};

} // namespace

bool DecodePowerDevStatus(const uint8_t* data, uint16_t len, PowerDevStatus* out) {
    if (data == 0 || out == 0 || len < 1) {
        return false;
    }
    out->acc_status = data[0] & 0x03;
    out->ignition_status = (data[0] & 0x0c) >> 2;
    return true;
}

bool DecodePowerModeChange(const uint8_t* data, uint16_t len, uint8_t* mode_out) {
    if (data == 0 || mode_out == 0 || len < 1) {
        return false;
    }
    *mode_out = data[0];
    return true;
}

bool DecodeVipAudioMode(const uint8_t* data, uint16_t len, uint8_t* audio_mode_out) {
    if (data == 0 || audio_mode_out == 0 || len < 2 || data[0] != kVipAudioModeSelector) {
        return false;
    }
    *audio_mode_out = data[1];
    return true;
}

bool DecodeAppConnectPss(const uint8_t* data, uint16_t len, AppConnectCoding* state) {
    // Both records need pData[5].
    if (data == 0 || state == 0 || len < 6) {
        return false;
    }
    if (data[2] == 0) {
        state->region_mode = data[3];
        state->sub_mode = data[5];
        return true;
    }
    if (data[2] == 1) {
        // DEVIATION: 0x003474a8 reads pData[5..7] and pData[13] whatever the
        // length; a short record here only updates the flags it carries.
        state->cp = data[5] != 0;
        if (len > 6) state->cl = data[6] != 0;
        if (len > 7) state->ml = data[7] != 0;
        if (len > 13) state->aa = data[13] != 0;
        return true;
    }
    return false;
}

bool DecodeBapEnvStatus(const uint8_t* data, uint16_t len, BapExtTemp* out) {
    if (data == 0 || out == 0 || len < 7) {
        return false;
    }
    // Stock stores the raw byte (+0x23c, read back by 0x000b6cc8); the
    // half-degree conversion is ours.
    out->temp_half_c = static_cast<int16_t>(static_cast<int>(data[1]) - 100);
    out->unit_f = data[2];
    out->invalid = data[3] == 1 || data[1] == 0;
    out->night_mode = data[5] != 0;
    return true;
}

bool DecodeAudioVolumeOrMute(const uint8_t* data, uint16_t len, AudioVolumeStatus* state) {
    if (data == 0 || state == 0 || len < 4) {
        return false;
    }
    if (data[0] == kAudioPrimaryVolumeStatus) {
        state->active = data[1];
        state->primary_p2 = data[2];
        state->primary_p3 = data[3];
        return true;
    }
    if (data[0] == kAudioHmiMuteStatus) {
        state->muted = data[1] == 1;
        state->mute_p2 = data[2];
        state->mute_p3 = data[3];
        return true;
    }
    return false;
}

int MainPageForAudioSource(int audio_src) {
    const int index = audio_src - kFirstMappedAudioSource;
    if (index < 0 || index >= static_cast<int>(sizeof(kMainPageByAudioSource) / sizeof(kMainPageByAudioSource[0]))) {
        return kTunerMainPage;
    }
    return kMainPageByAudioSource[index];
}

uint8_t ScreenForPage(int page_id) {
    if (page_id < 0 || page_id >= static_cast<int>(sizeof(kScreenByPage))) {
        return 0;
    }
    return kScreenByPage[page_id];
}

const uint8_t kPhase2PageScreens[9] = {0xf9, 0x04, 0x03, 0xfa, 0xfb, 0xfc, 0xfd, 0xf8, 0xdd};

bool ScreenHasPhase2Page(uint8_t scr_id) {
    for (unsigned i = 0; i < sizeof(kPhase2PageScreens); ++i) {
        if (kPhase2PageScreens[i] == scr_id) {
            return true;
        }
    }
    return false;
}

bool PageHasPhase2Screen(int page_id) {
    const uint8_t scr = ScreenForPage(page_id);
    return page_id != kMirrorLinkPage && scr != 0 && ScreenHasPhase2Page(scr);
}

Phase2PageAction ResolvePhase2Page(int page_id, int last_main_page, int* show_page) {
    if (show_page == 0) {
        return kPhase2PageIgnore;
    }
    if (PageHasPhase2Screen(page_id)) {
        *show_page = page_id;
        return kPhase2PageShow;
    }
    const bool main_page = page_id >= 1 && page_id < kMirrorLinkPage;
    if (main_page && last_main_page == 0) {
        *show_page = kTunerMainPage;
        return kPhase2PageFallBack;
    }
    return kPhase2PageIgnore;
}

PowerRunAction EvaluatePowerRunMode(PowerRunFlags* flags, uint8_t audio_mode) {
    if (flags == 0) {
        return kPowerRunIgnored;
    }
    if (flags->startup_state == 1) {
        return kPowerRunIgnored;  // pwr_agent is still in WS_IDLE / hmi not started
    }
    if (flags->hmi_run == 1) {
        // 0x0005d7e4: a repeated RUN only passes once OnSaveAudioModeToVIP
        // (0x00047810) moved running_init from 1 to 2.
        if (flags->running_init != 2) {
            return kPowerRunIgnored;
        }
        flags->running_init = 1;
    }
    flags->hmi_run = 1;
    if (audio_mode == 0) {
        return kPowerRunNoAudioYet;  // stock returns here (0x0005bab4, after the camera checks)
    }
    return kPowerRunShowMainPage;
}

// Part of 0x0005bab4: the wake-state notify (group 0x6e, sub 200). Name is
// ours. Stock clears hmi_run (+0x04) for every wake state, known or not.
bool ApplyPowerWakeState(PowerRunFlags* flags, uint8_t wake_state) {
    if (flags == 0) {
        return false;
    }
    bool running_cascade = false;
    if (wake_state == kWakeStateIdle) {
        flags->startup_state = 1;
        flags->running_init = 0;
    } else if (wake_state == kWakeStateRunning) {
        flags->running_init = 1;
        running_cascade = true;
    }
    flags->hmi_run = 0;
    return running_cascade;
}

const uint8_t kGetAudioModeFromVipMsg[5] = {0x8f, 0x27, 0x00, 0x01, 0x02};

// Part of 0x001c5a90 (each PSS block's read reply). Name is ours.
PssReadOutcome ClassifyPssReadStatus(uint8_t status) {
    if (status >= 10) {
        return kPssReadIgnored;
    }
    if ((1u << status) & 0x3ecu) {
        return kPssReadFailed;
    }
    return status == 0 ? kPssReadOk : kPssReadIgnored;
}

// Part of 0x001c5a90 (block 0x4b read failure). Name is ours. Stock stores the result in the setup object (0x001ffc10 +5 via
// 0x001fe084) and passes 1 and 0xff on unchanged, anything else as 0.
uint8_t SetupNewBlkFailedRegion(int region_mode, uint8_t platform_type) {
    if (region_mode != 2) {
        return 1;
    }
    return platform_type == 1 ? 0xff : 0;
}

// Part of 0x000509b0 (the language choice). Name is ours.
bool RegionToLanguage(uint8_t region, int region_mode, uint8_t country, int* lang) {
    if (lang == 0) {
        return false;
    }
    if (region <= 4) {
        *lang = region;
        return true;
    }
    if (region != 0xff) {
        return false;
    }
    if (region_mode != 2) {
        *lang = country == 9 ? 1 : 0;
    } else if (country == 0x0d) {
        *lang = 3;
    } else if (country == 0x15 || country == 0x06) {
        *lang = 2;
    } else if (country == 0x05 || country == 0x13) {
        *lang = 4;
    } else {
        *lang = 0;
    }
    return true;
}

// Ours (no stock counterpart; see kPssStatusNotReady).
bool ShouldRetrySetupRead(uint8_t status, int retries_done) {
    return status == kPssStatusNotReady && retries_done < kSetupReadMaxRetries;
}

// Ours (no stock counterpart; see kPssStatusNotReady).
void ResetSetupReadRetry(SetupReadRetryState* state) {
    if (state == 0) {
        return;
    }
    state->retries = 0;
    state->gave_up = false;
}

// Ours (no stock counterpart; see kPssStatusNotReady).
SetupReadRetryStep OnSetupReadReply(SetupReadRetryState* state, uint8_t status) {
    if (state == 0) {
        return kSetupReadNoRetry;
    }
    if (status != kPssStatusNotReady) {
        ResetSetupReadRetry(state);
        return kSetupReadNoRetry;
    }
    if (ShouldRetrySetupRead(status, state->retries)) {
        ++state->retries;
        return state->retries == 1 ? kSetupReadRetryFirst : kSetupReadRetry;
    }
    if (state->gave_up) {
        return kSetupReadNoRetry;
    }
    state->gave_up = true;
    return kSetupReadGiveUp;
}

const uint8_t kPssReadSystemSetupMsg[10] = {0x8c, 0x00, 0x00, 0x06, 0x72, 0x4b, 0x00, 0x00, 0x00, 0x14};

// The loop body 0x000ae28c runs on each PS field (0x3b, 0x3d, 0x40).
void NormalizeTunerPs(uint8_t ps[8]) {
    if (ps == 0) {
        return;
    }
    for (int i = kAmfmPsLen - 1; i >= 0; --i) {
        if (ps[i] == ' ') {
            ps[i] = 0;
        } else if (ps[i] != 0) {
            break;
        }
    }
    // Only spaces count as leading: a NUL ends the skip like any other byte.
    uint8_t trimmed[kAmfmPsLen] = {0};
    int n = 0;
    bool started = false;
    for (int i = 0; i < kAmfmPsLen; ++i) {
        if (ps[i] == ' ' && !started) {
            continue;
        }
        started = true;
        trimmed[n++] = ps[i];
    }
    memcpy(ps, trimmed, kAmfmPsLen);
}

bool DecodeAmfmMsg(const uint8_t* data, uint16_t len, uint8_t proxy_state, uint8_t* out, uint16_t* out_len) {
    if (data == 0 || len == 0 || out == 0 || out_len == 0) {
        return false;
    }
    const uint8_t item = data[0];
    const uint8_t* payload = data + 1;
    const uint16_t avail = (uint16_t)(len - 1);
    if (item == kAmfmItemStationList) {
        DecodeAmfmStationList(payload, avail, out, out_len);
        return true;
    }
    const int size = AmfmItemSize(item);
    if (size < 0) {
        return false;
    }
    if (size == 0) {
        const uint16_t n = avail < kAmfmListMaxLen ? avail : (uint16_t)kAmfmListMaxLen;
        memcpy(out, payload, n);
        *out_len = n;
        return true;
    }
    if (item == kAmfmItemStatus) {
        // Stock drops a status while an initial auto-store runs and the new
        // one still reports it (unsigned compare: 0x0c / 0x0d only).
        const uint8_t state = avail > kAmfmStatusState ? payload[kAmfmStatusState] : 0;
        const bool autostoring = proxy_state == kAmfmStateAutoStoreFm || proxy_state == kAmfmStateAutoStoreFm + 1;
        if (autostoring && (uint8_t)(state - kAmfmStateAutoStoreFm) < 2) {
            return false;
        }
    }
    // DEVIATION: stock copies the full record whatever len is; ours copies
    // the bytes that arrived and zero-fills the rest.
    const uint16_t n = avail < size ? avail : (uint16_t)size;
    memset(out, 0, size);
    memcpy(out, payload, n);
    *out_len = (uint16_t)size;
    // The 0x3b PS is trimmed by the caller: stock trims it only while the
    // ETM tuner setup value (0x00207eb4) is 1.
    if (item == kAmfmItemStatus && out[kAmfmStatusBand] < kAmfmFirstAmBand) {
        NormalizeTunerPs(out + kAmfmStatusPs);
    }
    return true;
}
