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

bool DecodeMediaMsg(uint8_t grp,uint8_t sub,const uint8_t* data,uint16_t len,MediaDecodedEvent* out) {
    if(grp!=0x2a||sub!=2||!data||!len||!out||len>sizeof(out->data))return false;
    const uint8_t item=data[0];
    unsigned minimum=0;
    switch(item){
    case 0:case 1:case 2:minimum=2;break;
    case 3:case 0x0d:case 0x0e:case 0x1a:case 0x1b:minimum=3;break;
    case 4:minimum=3;break;
    case 5:case 6:case 7:case 8:case 9:case 10:minimum=4;break;
    case 0x0b:minimum=10;break;
    case 0x0f:minimum=14;break;
    case 0x10:minimum=8;break;
    case 0x11:minimum=0xa9;break;
    case 0x12:minimum=0x29;break;
    case 0x15:case 0x17:minimum=2;break;
    case 0x16:minimum=2;break;
    case 0x19:minimum=15;break;
    case 0x1f:minimum=2;break;
    case 0x20:case 0x24:minimum=6;break;
    case 0x21:minimum=8;break;
    case 0x22:case 0x31:minimum=3;break;
    case 0x23:minimum=4;break;
    case 0x30:minimum=0x215;break;
    case 0x35:minimum=2;break;
    default:break;
    }
    if(len<minimum || (item==0x15 && len>17))return false;
    if(item==0x0f) { MediaTagInfo tags; if(!DecodeMediaTagInfo(data,len,&tags))return false; }
    if(item==0x10) { MediaNameInfo names; if(!DecodeMediaNameInfo(data,len,&names))return false; }
    // The path starts at byte 3 and the daemon sends exactly its byte count.
    if (item == 0x23 && (len > 0x83 || data[2] > 0x80 || 3u + data[2] > len)) return false;
    out->item=item; out->len=len; memcpy(out->data,data,len);
    if(item==0x12&&len<0xd49)memset(out->data+len,0,sizeof(out->data)-len);
    return true;
}

// opt/media 0x00016248 writes the header followed by up to 20 entries.
bool DecodeMediaBrowseWindow(const uint8_t* data, uint16_t len, MediaBrowseWindow* out) {
    if (!data || !out || len < 0x29 || data[0] != 0x12 ||
        data[1] > 3 || data[2] || data[3] || data[4]) return false;
    const unsigned total = data[5] | (data[6] << 8);
    const unsigned start = data[7] | (data[8] << 8);
    if (start > total) return false;
    unsigned count = (len - 0x29) / 0xa8;
    if (count > data[17]) count = data[17];
    if (count > 20) count = 20;
    if (count > total - start) count = total - start;
    out->device = data[1];
    out->total = total;
    out->start = start;
    out->count = count;
    return true;
}

// opt/media media_app_spt_send_msg_build (0x00016248) writes the position at
// +1..+3 and the total time (media_spt_analyze_total_time 0x00012c7c) at
// +4..+6, each as 16-bit minutes and 8-bit seconds.
bool DecodeMediaPlayTime(const uint8_t* d,uint16_t n,MediaPlayTime* o) {
    if(!d||!o||n<10||d[0]!=0x0b)return false;
    o->elapsed_seconds = ((d[1] << 8) | d[2]) * 60u + d[3];
    o->total_seconds = ((d[4] << 8) | d[5]) * 60u + d[6];
    o->playing=d[7];o->device=d[8];o->ballache=d[9];return true;
}

// RecieveVmfMsg (0x000d9360) case 0x0b: the index check applies when pData[4..6] (the total
// time) is non-zero.
bool ShouldAcceptMediaPlayTime(uint8_t* pending,const MediaPlayTime& pt) {
    if(!pending)return false;
    if(*pending&&pt.total_seconds) {
        if(pt.ballache!=*pending)return false;
        *pending=0;
    }
    return true;
}

bool DecodeMediaTagInfo(const uint8_t* d,uint16_t n,MediaTagInfo* o) {
    if(!d||!o||n<14||d[0]!=0x0f)return false;
    const unsigned lens[4]={(unsigned)(d[2]<<8|d[3]),(unsigned)(d[4]<<8|d[5]),(unsigned)(d[6]<<8|d[7]),(unsigned)(d[8]<<8|d[9])};
    if(lens[0]>256||lens[1]>256||lens[2]>256||lens[3]>256||14u+lens[0]+lens[1]+lens[2]+lens[3]>n)return false;
    memset(o,0,sizeof(*o));o->title_len=(uint16_t)lens[0];o->album_len=(uint16_t)lens[1];o->artist_len=(uint16_t)lens[2];o->genre_len=(uint16_t)lens[3];
    const uint8_t* p=d+14;memcpy(o->title,p,lens[0]);p+=lens[0];memcpy(o->album,p,lens[1]);p+=lens[1];memcpy(o->artist,p,lens[2]);p+=lens[2];memcpy(o->genre,p,lens[3]);return true;
}

// RecieveVmfMsg (0x000d9360) case 0x10: pData[2..3] is the file name length, pData[4..5] the
// folder name length; the file name starts at +8 and the folder name follows.
bool DecodeMediaNameInfo(const uint8_t* d,uint16_t n,MediaNameInfo* o) {
    if(!d||!o||n<8||d[0]!=0x10)return false;
    const unsigned file=(unsigned)(d[2]<<8|d[3]),folder=(unsigned)(d[4]<<8|d[5]);
    if(folder>256||file>256||8u+folder+file>n)return false;
    memset(o,0,sizeof(*o));o->folder_len=(uint16_t)folder;o->file_len=(uint16_t)file;
    memcpy(o->file,d+8,file);memcpy(o->folder,d+8+file,folder);return true;
}

// Name is ours: decodes stock VControlTask::MediasubsystemNotifyMsg events.
bool DecodeMediaSubsystemEvent(const uint8_t* data,uint16_t len,MediaSubsystemEvent* out) {
    if (!data || !len || !out) return false;
    out->kind = out->arg1 = out->arg2 = 0;
    switch (data[0]) {
    case 0x16:
        if (len < 2) return false;
        out->kind = 1; out->arg1 = data[1]; return true;
    case 0x17:
        if (len < 2) return false;
        out->kind = 8; out->arg1 = data[1]; return true;
    case 0x1a:
        if (len < 3) return false;
        out->kind = 7; out->arg1 = data[1]; out->arg2 = data[2]; return true;
    case 0x1b:
        if (len < 3) return false;
        out->kind = 10; out->arg1 = data[1]; out->arg2 = data[2]; return true;
    default:
        return false;
    }
}

// Name is ours; maps stock VAudioProxy media-source comparisons.
bool AudioChannelMatchesMediaDevice(uint8_t channel,uint8_t device) {
    switch (channel) {
    case 3: return device == 0;
    case 5: return device == 1;
    case 6: return device == 3;
    case 7: return device == 2;
    default: return false;
    }
}

// VAudioProxy::SetCurPrimaryAudioChannel updates m_actual_channel only for
// media sources, or No-Media.
uint8_t NextActualMediaAudioChannel(uint8_t current_actual, uint8_t requested) {
    if ((requested >= 3 && requested <= 8) || requested == 0x10) return requested;
    return current_actual;
}

bool MediaEventMatchesAudioSource(uint8_t item,const uint8_t* data,uint16_t len,uint8_t channel) {
    if (!data || len == 0 || data[0] != item) return false;
    uint8_t device = 0xff;
    switch (item) {
    case 5:
        if (len < 4) return false;
        device = data[3];
        break;
    case 0x0b:
        if (len < 10) return false;
        device = data[8];
        break;
    case 0x0d:
    case 0x0e:
        if (len < 3) return false;
        device = data[2];
        break;
    case 0x0f:
    case 0x10:
        if (len < 2) return false;
        device = data[1];
        break;
    default:
        return true;
    }
    return AudioChannelMatchesMediaDevice(channel, device);
}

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

// Body of 0x00049f24 (VAudioProxy::RecieveVmfMsg), case 4.
AudioMuteMediaReaction DecideAudioMuteMediaReaction(bool prev_muted, uint8_t prev_mute_p2, uint8_t hmi_mute,
                                                    uint8_t mute, uint8_t audio_mode, uint16_t volume,
                                                    uint8_t ipod_status, bool pause_mute_flag, uint8_t secondary) {
    AudioMuteMediaReaction r = {-1, false};
    if (secondary == 8 && (audio_mode == 9 || audio_mode == 14 || audio_mode == 17)) {
        if (!prev_muted && !hmi_mute && mute <= 1 && mute != prev_mute_p2)
            r.set_play_mode = mute ? 0 : 1;
    } else if (hmi_mute == 0) {
        if (prev_muted) r.set_play_mode = 1;
    } else if (hmi_mute == 1 && !prev_muted) {
        r.set_play_mode = 0;
    }
    if (prev_mute_p2 != mute && mute == 1 && volume != 0 && !pause_mute_flag) {
        const bool media = audio_mode == 5 || audio_mode == 7 || audio_mode == 8;
        r.pause = media || (audio_mode == 6 && ipod_status == 0x50);
    }
    return r;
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

const uint8_t kPhase2PageScreens[] = {0x00, 0xf9, 0x04, 0x03, 0xfa, 0xfb, 0xfc, 0xfd, 0xf8, 0xdd, 0x52, 0x4f, 0x53, 0x50, 0x51, 0x77, 0x7f, 0xb5, 0xc8, 0xc9, 0xca, 0xcb, 0xcc,
    0x05, 0x06, 0x07, 0x5d, 0x5e, 0x5f, 0x60, 0x61, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a,
    0x6c, 0x7a, 0x8d, 0x8e, 0x8f, 0x92, 0xac, 0xaf, 0xb0, 0xb9, 0xbd, 0xf5,
    0xee, 0xed, 0xe9, 0xef, 0xeb, 0xf0, 0xf1, 0xf2, 0xf3, 0xe7, 0xec, 0xea, 0x0c, 0xde, 0xe6, 0xf6, 0xf7, 0xfe};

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

// Part of 0x000508f0. Name is ours.
uint8_t BapLanguageCode(int lang, int region_mode, uint8_t platform) {
    const uint8_t codes[] = {2, 0x17, 0x1a, 0x10, 0x14};
    if (platform != 2 || lang < 0 || lang > 4 || (lang >= 2 && region_mode != 2)) return 0;
    return codes[lang];
}

// Part of 0x000b9970. Unlike initial selection, domestic country updates
// recognize only 2 (English) and 9 (Chinese).
bool VehicleLanguageChanged(int region, int mode, uint8_t valid, uint8_t country, int current, int* lang) {
    if (region != 0xff || valid != 1 || (mode != 2 && country != 2 && country != 9)) return false;
    return RegionToLanguage(0xff, mode, country, lang) && *lang != current;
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

bool IsCompleteSetupReply(const uint8_t* data, uint16_t len) {
    return data && len == kSetupReplyBytes && data[0] == kPssBlkSystemSetupNew && data[1] == 0 &&
           data[3] == 0 && data[4] == 0 && data[5] == 0 && data[6] == 20;
}

// Stock 0x001c3b18 serializes all setup fields. Preserve the client tag and
// every other byte from opt/pss, including flags without recreated getters.
bool BuildPssWriteTouchTone(const uint8_t* data, uint16_t len, bool enabled, uint8_t (&out)[kSetupWriteBytes]) {
    return BuildPssSetupWrite(data, len, kSetupTouchTone, enabled, out);
}

// Stock factory row numbers include the section headers at 0 and 2.
// DEVIATION: without projection teardown, refuse a reset during an active connection.
bool FactoryResetAvailable(int row, bool phone_available, bool calling, bool app_available, bool connected) {
    switch (row) {
    case 1: return !calling && !connected;
    case 3: case 4: case 5: case 6: return true;
    case 7: return phone_available && !calling;
    case 8: return app_available && !connected;
    default: return false;
    }
}

// Fixed messages from 0x0005ef8c, 0x000495f8, 0x001c360c, 0x00201198,
// Stock 0x001c5064 and 0x00347d20. A reset clears all ten preference records.
const uint8_t kFactoryMedia[4] = {0x71, 4, 0, 0};
const uint8_t kFactorySound[6] = {0x3e, 0, 0, 2, 0x16, 0};
const uint8_t kFactoryPhone[4] = {0x71, 7, 0, 0};
const uint8_t kFactoryBtName[51] = {0x8c, 1, 0, 47, 0x72, 0x0b, 0, 0, 0, 0, 40};
const uint8_t kFactoryRadioName[13] = {0x22, 0x3e, 0, 9, 8, 'V', 'W', ' ', 'R', 'a', 'd', 'i', 'o'};
const uint8_t kFactoryPreferList[731] = {0x8c, 1, 2, 0xd7, 0x72, 0x5b, 0, 0, 0, 2, 0xd0};
const uint8_t kFactoryCmList[514] = {0x82, 9, 1, 0xfe};

bool FailedSetupWrite(uint8_t sub, const uint8_t* data, uint16_t len) {
    return sub == 0xca && data && len >= 2 && data[0] == kPssBlkSystemSetupNew &&
           data[1] < 10 && ((1u << data[1]) & 0x3ea) != 0;
}

bool ValidSetupField(SetupField field, uint8_t value) {
    switch (field) {
    case kSetupBrightness: return value <= 4;
    case kSetupActive:
    case kSetupPhoneFlag:
    case kSetupAppFlag:
    case kSetupKeyboard:
    case kSetupClock:
    case kSetupTouchTone: return value <= 1;
    case kSetupRegion: return value <= 4 || value == 0xff;
    default: return false;
    }
}

bool BuildPssSetupWrite(const uint8_t* data, uint16_t len, SetupField field, uint8_t value,
                        uint8_t (&out)[kSetupWriteBytes]) {
    if (!IsCompleteSetupReply(data, len) || !ValidSetupField(field, value)) return false;
    out[0] = 0x8c;
    out[1] = 1;
    out[2] = 0;
    out[3] = kSetupReplyBytes;
    out[4] = 0x72;
    out[5] = kPssBlkSystemSetupNew;
    memcpy(out + 6, data + 2, kSetupReplyBytes - 2);
    out[4 + field] = value;
    return true;
}

bool DecodeExlapReply(const uint8_t* data, uint16_t len, bool* enabled) {
    if (!enabled || !data || len < 2 || data[0] != 0x60) return false;
    if (ClassifyPssReadStatus(data[1]) == kPssReadFailed) {
        *enabled = true;
        return true;
    }
    if (data[1] || len != 8 || data[3] || data[4] || data[5] || data[6] != 1) return false;
    *enabled = data[7] == 1;
    return true;
}

const uint8_t kPssReadMediaSubfolderMsg[10] = {0x8c, 0x00, 0x00, 0x06, 0x72, 0x4f, 0x00, 0x00, 0x00, 0x01};

void BuildPssWriteMediaSubfolderincMsg(uint8_t value, uint8_t out[12]) {
    static const uint8_t kHead[11] = {0x8c, 0x01, 0x00, 0x08, 0x72, 0x4f, 0x00, 0x00, 0x00, 0x00, 0x01};
    memcpy(out, kHead, sizeof(kHead));
    out[11] = value;
}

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

// Scalar cases of VAudioProxy::RecieveVmfMsg (0x00049f24).
bool DecodeAudioSetting(const uint8_t* data, uint16_t len, AudioSettings* settings) {
    if (!data || !settings || len < 2) return false;
    int value = data[1];
    switch (data[0]) {
    case 2: case 3: case 6:
    case 0x0b: case 0x0c: case 0x0d: case 0x0e: case 0x0f:
    case 0x10: case 0x11: case 0x12: case 0x13:
        break;
    case 7: case 8: case 9:
        if (value > 2) value = 0;
        break;
    case 0x15:
        if (len < 4) return false;
        value = (value << 16) | (data[2] << 8) | data[3];
        break;
    case 0x19:
        if (len < 3) return false;
        settings->value[0x1c] = data[2];
        break;
    default:
        return false;
    }
    settings->value[data[0]] = value;
    return true;
}

// The stock slider requests carry operation (4 = set absolute), then value.
// Geometry uses the Visteon AUDIO_AM_GEOMETRY_CONTROL_REQUEST contract.
uint8_t BuildAudioRequest(uint8_t selector, uint8_t value, uint8_t operation, uint8_t (&msg)[8]) {
    msg[0] = 0x3e;
    msg[1] = msg[2] = 0;
    msg[3] = 4;
    msg[4] = selector;
    msg[5] = 0x3f;
    msg[6] = operation;
    msg[7] = value;
    switch (selector) {
    case 0: case 2: case 3: case 6: case 0x0b: case 0x0c:
    case 0x0e: case 0x0f: case 0x10: case 0x1c:
        break;
    case 4: case 0x12:
        msg[6] = value;
        msg[7] = selector == 4 ? 0 : 1;
        break;
    case 7: case 8: case 9: case 10: case 0x0d: case 0x11: case 0x15:
        msg[3] = 3;
        msg[6] = value;
        break;
    case 0x16: case 0x19:
        msg[3] = 2;
        if (selector == 0x16) msg[5] = 0;
        break;
    case 0x17:
        // DEVIATION: 0x49290 passes 7 to SendVmfMsg for an 8-byte
        // buffer. Include the requested selector to satisfy PackMsg.
        msg[6] = 1;
        msg[7] = 4;
        break;
    default:
        return 0;
    }
    return msg[3] + 4;
}

bool AudioClickEnabled(bool touch_tone, uint8_t hmi_run) {
    return touch_tone && hmi_run == 1;
}

// 0x00049f24, LAB_0004a798. Latch each edge even when a resume is inhibited.
AudioVolumeAction AudioVolumeTransition(uint8_t channel, uint8_t volume, uint8_t play_mode,
                                       uint8_t mute, bool pause_mute, uint8_t* resumed, bool* paused) {
    if (!((channel >= 1 && channel <= 8) || (channel >= 10 && channel <= 12))) return kAudioNoAction;
    const bool seeking = play_mode == 0x60 || play_mode == 0x70;
    AudioVolumeAction action = kAudioNoAction;
    if (!volume && !*paused)
        action = channel == 6 && seeking ? kAudioReleaseIpod : kAudioPause;
    if (volume && !*resumed && (channel == 8 || !seeking) && (!mute || (mute == 1 && pause_mute)))
        action = kAudioResume;
    *paused = !volume;
    *resumed = volume != 0;
    return action;
}
