// File name is ours; stock name unknown.
#include "control_logic/subsystem/proxy_decoders.h"

#include <stdio.h>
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

const uint8_t kPhase2PageScreens[] = {0x00, 0x08, 0x09, 0x0a, 0x0b, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x58, 0x74, 0x9f, 0xa0, 0xa2, 0xa4, 0xa5, 0xa6, 0xb1, 0xb2, 0xb3, 0xb4, 0xb6, 0xc4, 0xd5, 0xd6, 0xf9, 0x04, 0x03, 0xfa, 0xfb, 0xfc, 0xfd, 0xf8, 0xdd, 0x52, 0x4f, 0x53, 0x50, 0x51, 0x77, 0x7f, 0xb5, 0xc8, 0xc9, 0xca, 0xcb, 0xcc,
    0x05, 0x06, 0x07, 0x5d, 0x5e, 0x5f, 0x60, 0x61, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a,
    0x6c, 0x75, 0x76, 0x79, 0x7a, 0x7e, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a, 0x8b, 0x8c,
    0x8d, 0x8e, 0x8f, 0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e,
    0xa7, 0xa8, 0xa9, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf, 0xb0, 0xb7, 0xb8, 0xb9, 0xba, 0xbb, 0xbc, 0xbd, 0xbe, 0xbf,
    0xc0, 0xc1, 0xc2, 0xc3, 0xc5, 0xc6, 0xc7,
    0xcf, 0xd0, 0xd1, 0xd2, 0xd3, 0xd4, 0xd7, 0xd9, 0xda, 0xdb, 0xdc, 0xe8, 0xf5,
    0xee, 0xed, 0xe9, 0xef, 0xeb, 0xf0, 0xf1, 0xf2, 0xf3, 0xe7, 0xec, 0xea, 0x0c, 0xde, 0xe6, 0xf6, 0xf7, 0xfe,
    0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5,
    0x25, 0x27, 0x28, 0x59,
    0x39, 0x4e, 0x4d, 0x3e, 0x2a, 0x2b, 0x2c, 0x3f,
    0x3d, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x4c,
    0x34, 0x35, 0x36, 0x37, 0x38, 0x42, 0x43, 0x44, 0x46,
    0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x3a, 0x3b, 0x40, 0x41, 0x45,
    0x29, 0x32, 0x33, 0x3c};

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

// 0x001fd628 DecodeCarAdaptation
// DEVIATION: check the record length before reading any field. The short
// diagnostic Setup fixture supplies only Time and Units enable bits.
bool DecodeCarAdaptation(uint8_t group, uint8_t sub, const uint8_t* data, uint16_t len, CarAdaptation* state) {
    if (!data || !state) return false;
    if (group == 0x70 && sub == 1) {
        if (!len || *data != 0x70) return false;
        ++data;
        --len;
    } else if (group == 0xa1 && sub == 0x0f) {
        if (len == 24) {
            state->flags[0x14] = (state->flags[0x14] & 0x0e) | (data[0x14] & 1);
            state->flags[0x17] = (state->flags[0x17] & 0x0e) | (data[0x17] & 1);
            return true;
        }
    } else {
        return false;
    }
    if (len < sizeof(state->flags)) return false;
    for (unsigned i = 0; i < sizeof(state->flags); ++i) state->flags[i] = data[i] & 15;
    return true;
}

static uint16_t CarWord(const uint8_t* p) {
    return (uint16_t(p[0]) << 8) | p[1];
}

static uint32_t CarDword(const uint8_t* p) {
    return (uint32_t(CarWord(p)) << 16) | CarWord(p + 2);
}

// 0x000b9970 DecodeCarStatus
// DEVIATION: validate all reads before publishing the selected record.
// The proxy holds its snapshot lock for the duration of this call.
bool DecodeCarStatus(const uint8_t* data, uint16_t len, CarStatus* state) {
    if (!data || !len || !state) return false;
    switch (data[0]) {
    case 0x00:
        if (len < 2) return false;
        state->opsMute = data[1] != 0;
        return true;
    case 0x01:
        if (len < 5) return false;
        // Reversed: vla->[3], vlm->[2], vrm->[1], vra->[0] (+0x29a..+0x297)
        state->opsDist[3] = data[1];
        state->opsDist[2] = data[2];
        state->opsDist[1] = data[3];
        state->opsDist[0] = data[4];
        return true;
    case 0x02:
        if (len < 5) return false;
        state->opsDist[8] = data[1];
        state->opsDist[9] = data[2];
        state->opsDist[10] = data[3];
        state->opsDist[11] = data[4];
        return true;
    case 0x03:
        if (len < 5) return false;
        // Reversed: hla->[7], hlm->[6], hrm->[5], hra->[4] (+0x29e..+0x29b)
        state->opsDist[7] = data[1];
        state->opsDist[6] = data[2];
        state->opsDist[5] = data[3];
        state->opsDist[4] = data[4];
        return true;
    case 0x04:
        if (len < 5) return false;
        state->opsDist[12] = data[1];
        state->opsDist[13] = data[2];
        state->opsDist[14] = data[3];
        state->opsDist[15] = data[4];
        return true;
    case 0x05:
        if (len < 5) return false;
        state->opsStat[3] = data[1];
        state->opsStat[2] = data[2];
        state->opsStat[1] = data[3];
        state->opsStat[0] = data[4];
        return true;
    case 0x06:
        if (len < 5) return false;
        state->opsStat[8] = data[1];
        state->opsStat[9] = data[2];
        state->opsStat[10] = data[3];
        state->opsStat[11] = data[4];
        return true;
    case 0x07:
        if (len < 5) return false;
        state->opsStat[7] = data[1];
        state->opsStat[6] = data[2];
        state->opsStat[5] = data[3];
        state->opsStat[4] = data[4];
        return true;
    case 0x08:
        if (len < 5) return false;
        state->opsStat[12] = data[1];
        state->opsStat[13] = data[2];
        state->opsStat[14] = data[3];
        state->opsStat[15] = data[4];
        return true;
    case 0x09:
        if (len < 2) return false;
        state->opsTrailer = data[1] != 0;
        return true;
    case 0x0c:
        if (len < 5) return false;
        state->opsSensorCount[0] = data[1];
        state->opsSensorCount[1] = data[2];
        state->opsSensorCount[2] = data[3];
        state->opsSensorCount[3] = data[4];
        return true;
    case 0x42:
        if (len < 3) return false;
        state->pdcFrontFreq = data[1];
        state->pdcFrontVol = data[2];
        return true;
    case 0x43:
        if (len < 3) return false;
        state->pdcRearFreq = data[1];
        state->pdcRearVol = data[2];
        return true;
    case 0xa0:
        if (len < 2) return false;
        state->pdcAutoActivate = data[1] == 1;
        return true;
    case 0xa6:
        if (len < 2) return false;
        state->pdcSetupManeuver = data[1] != 0;
        return true;
    case 0xa7:
        if (len < 2) return false;
        state->opsManeuver = data[1] != 0;
        return true;
    case 0x0a: {
        if (len < 4 || data[1] >= 0x91) return false;
        CarStatus::Feature feature = {data[2], data[3]};
        state->fsg[data[1]] = feature;
        state->tripEnabled[0] = state->fsg[0x19].status != 0;
        state->tripEnabled[1] = state->fsg[0x18].status != 0;
        state->tripEnabled[2] = state->fsg[0x17].status != 0;
        return true;
    }
    case 0x10:
        if (len < 2) return false;
        state->escStatus = data[1];
        return true;
    case 0x11: if (len < 2) return false; state->lightPanel = data[1]; return true;
    case 0x12: if (len < 2) return false; state->lightCockpit = data[1]; return true;
    case 0x13: if (len < 2) return false; state->lightDoor = data[1]; return true;
    case 0x14: if (len < 2) return false; state->lightFoot = data[1]; return true;
    case 0x74: if (len < 2) return false; state->lightRoof = data[1]; return true;
    case 0x7a: {
        if (len < 6) return false;
        if (data[1] == 5) {
            state->fpaLength = CarWord(data + 4);
            return true;
        }
        if (data[1] == 1) {
            state->fpaStart = CarWord(data + 2);
            state->fpaCount = CarWord(data + 4);
            for (uint16_t i = 0; i < state->fpaCount && (state->fpaStart + i) < 32; ++i) {
                const uint16_t off = static_cast<uint16_t>(8 + i * 6);
                if (off + 6 > len) break;
                CarStatus::FpaItem& it = state->fpaItems[state->fpaStart + i];
                it.funcId = data[off];
                it.validMask = (static_cast<uint32_t>(data[off + 1]) << 24) |
                               (static_cast<uint32_t>(data[off + 2]) << 16) |
                               (static_cast<uint32_t>(data[off + 3]) << 8) | data[off + 4];
                it.curValue = data[off + 5];
            }
            return true;
        }
        return false;
    }
    case 0x7b: if (len < 2) return false; state->daAccDist = data[1]; return true;
    case 0x7c: if (len < 2) return false; state->daAccLastDist = data[1] == 1 ? 1 : 0; return true;
    case 0x7d: if (len < 2) return false; state->daAccProgram = data[1]; return true;
    case 0x7e: if (len < 2) return false; state->daFrontActive = data[1] == 1 ? 1 : 0; return true;
    case 0x7f: if (len < 2) return false; state->daFrontAdvWarn = data[1] == 1 ? 1 : 0; return true;
    case 0x80: if (len < 2) return false; state->daFrontPrewarn = data[1]; return true;
    case 0x81: if (len < 2) return false; state->daFrontDistWarn = data[1] == 1 ? 1 : 0; return true;
    case 0x82: if (len < 2) return false; state->daSideActive = data[1] == 1 ? 1 : 0; return true;
    case 0x83: if (len < 2) return false; state->daSideBright = data[1]; return true;
    case 0x84: if (len < 2) return false; state->daBlindSound = data[1] == 1 ? 1 : 0; return true;
    case 0x85: if (len < 2) return false; state->daLaneActive = data[1] == 1 ? 1 : 0; return true;
    case 0x86: if (len < 2) return false; state->daLaneGuidance = data[1] == 1 ? 1 : 0; return true;
    case 0x87: if (len < 2) return false; state->daLaneWarnStr = data[1]; return true;
    case 0x88: if (len < 2) return false; state->daFatigue = data[1] == 1 ? 1 : 0; return true;
    case 0x8a: if (len < 2) return false; state->daPreCrash = data[1] == 1 ? 1 : 0; return true;
    case 0x8b: if (len < 2) return false; state->daRoadSign = data[1] == 1 ? 1 : 0; return true;
    case 0x8c: if (len < 2) return false; state->daPedActive = data[1] == 1 ? 1 : 0; return true;
    case 0x8d: if (len < 2) return false; state->daPedTiming = data[1]; return true;
    case 0x8e: if (len < 2) return false; state->lightDynAssist = data[1] == 1 ? 1 : 0; return true;
    case 0x8f: if (len < 2) return false; state->lightAssist = data[1] == 1 ? 1 : 0; return true;
    case 0x90: if (len < 2) return false; state->lightAfs = data[1] == 1 ? 1 : 0; return true;
    case 0x91: if (len < 2) return false; state->lightSwitchTime = data[1]; return true;
    case 0x92: if (len < 2) return false; state->lightRain = data[1] == 1 ? 1 : 0; return true;
    case 0x93: if (len < 2) return false; state->lightDaytime = data[1] == 1 ? 1 : 0; return true;
    case 0x94: if (len < 2) return false; state->lightMotorway = data[1] == 1 ? 1 : 0; return true;
    case 0x95: if (len < 2) return false; state->lightTravelMode = data[1]; return true;
    case 0x96: if (len < 2) return false; state->lightHeadlight = data[1]; return true;
    case 0x97: if (len < 2) return false; state->lightComing = data[1]; return true;
    case 0x98: if (len < 2) return false; state->lightLeaving = data[1]; return true;
    case 0x9a: if (len < 2) return false; state->daFrontCity = data[1] == 1 ? 1 : 0; return true;
    case 0x9b: if (len < 2) return false; state->daBlindActive = data[1] == 1 ? 1 : 0; return true;
    case 0x1f:
        if (len < 2) return false;
        state->winAutoClose = data[1];
        return true;
    case 0x20:
        if (len < 3) return false;
        state->doorUnlockZone = data[1];
        state->doorUnlockMode = data[2];
        return true;
    case 0x21:
        if (len < 2) return false;
        state->autoLock = data[1];
        return true;
    case 0x22:
        if (len < 2) return false;
        state->autoUnlock = data[1];
        return true;
    case 0x23:
        if (len < 2) return false;
        state->alarmSystem = data[1];
        return true;
    case 0x24:
        if (len < 2) return false;
        state->intMonitor = data[1];
        return true;
    case 0x25:
        if (len < 6) return false;
        if (state->escTcType == 0) {
            state->escValid[0] = data[4] != 0; // +0x75
            state->escValid[1] = data[3] != 0; // +0x74
        } else {
            state->escValid[0] = data[4] != 0; // +0x75
            state->escValid[1] = data[3] != 0; // +0x74
            state->escValid[2] = data[2] != 0; // +0x73
            state->escValid[3] = data[1] != 0; // +0x72
            state->escValid[4] = data[5] != 0; // +0x76
        }
        return true;
    case 0x27: if (len < 2) return false; state->climProfile = data[1]; return true;
    case 0x28: if (len < 2) return false; state->climAutoRecirc = data[1]; return true;
    case 0x29: if (len < 2) return false; state->climAutoAuxHeater = data[1]; return true;
    case 0x2a: if (len < 2) return false; state->climAutoWinHeater = data[1]; return true;
    case 0x2c:
        if (len < 4) return false;
        state->mirrorSync = data[1];
        state->mirrorLower = data[2];
        state->mirrorFold = data[3];
        return true;
    case 0x2d:
        if (len < 2) return false;
        state->autoWiper = data[1];
        return true;
    case 0x2e:
        if (len < 2) return false;
        state->rearWiper = data[1];
        return true;
    case 0x2f: if (len < 2) return false; state->climParkMode = data[1]; return true;
    case 0x30:
        if (len < 2) return false;
        state->heaterPark = data[1] != 0 ? 1 : 0;
        state->climParkActive = state->heaterPark;
        return true;
    case 0x31:
        if (len < 5) return false;
        for (int i = 0; i < 4; ++i) state->climParkStatus[i] = data[1 + i];
        return true;
    case 0x32: if (len < 2) return false; state->climParkTimerSel = data[1]; return true;
    case 0x33:
    case 0x34:
    case 0x35: {
        if (len < 4) return false;
        const uint8_t mode = data[1];
        if (mode == 1 || mode == 2) return false;
        CarStatus::ClimTimer& t = state->climTimers[data[0] - 0x33];
        if (mode == 3) {
            memset(&t, 0, sizeof(t));
            t.minute = data[2];
            t.hour = data[3];
            t.weekday = 8;
            return true;
        }
        if (mode == 0) {
            if (len < 8) return false;
            return true;
        }
        return true;
    }
    case 0x3b:
        if (len < 4) return false;
        state->climTempLeft[0] = data[1];
        state->climTempLeft[1] = data[2];
        state->climTempLeft[2] = data[3];
        return true;
    case 0x3c:
        if (len < 4) return false;
        state->climTempRight[0] = data[1];
        state->climTempRight[1] = data[2];
        state->climTempRight[2] = data[3];
        return true;
    case 0x3d:
        if (len < 6) return false;
        for (int i = 0; i < 5; ++i) state->climZoneLeft[i] = data[1 + i];
        return true;
    case 0x3e:
        if (len < 6) return false;
        for (int i = 0; i < 5; ++i) state->climZoneRight[i] = data[1 + i];
        return true;
    case 0x4e:
        if (len < 3) return false;
        state->climParkDuration = data[1];
        state->climParkDurStep = data[2];
        return true;
    case 0x4f: if (len < 2) return false; state->climSeatFL = data[1]; return true;
    case 0x50: if (len < 2) return false; state->climSeatFR = data[1]; return true;
    case 0x51: if (len < 2) return false; state->climSeatRL = data[1]; return true;
    case 0x52: if (len < 2) return false; state->climSeatRR = data[1]; return true;
    case 0x5c: if (len < 2) return false; state->climMaster = data[1]; return true;
    case 0x6a: if (len < 2) return false; state->climParkRemain = data[1]; return true;
    case 0x76:
        if (len < 3) return false;
        state->climPureAirActive = data[1];
        state->climPureAirProgress = data[2] != 0;
        return true;
    case 0x9e: if (len < 2) return false; state->climSync = data[1]; return true;
    case 0x9f:
        if (len < 4) return false;
        state->climTempRear[0] = data[1];
        state->climTempRear[1] = data[2];
        state->climTempRear[2] = data[3];
        return true;
    case 0xa5: if (len < 2) return false; state->climRearLock = data[1]; return true;
    case 0x6e:
        if (len < 4) return false;
        state->mirrorCfg[0] = data[1] != 0; // lower (+0x292)
        state->mirrorCfg[1] = data[2] != 0; // fold (+0x293)
        state->mirrorCfg[2] = data[3] != 0; // sync (+0x294)
        return true;
    case 0x77:
        if (len < 2) return false;
        state->easyOpen = data[1];
        return true;
    case 0x78:
        if (len < 2) return false;
        state->winComfort = data[1];
        return true;
    case 0x79:
        if (len < 2) return false;
        state->winRainClose = data[1];
        return true;
    case 0x89:
        if (len < 3) return false;
        state->seatEasyLeft = data[1];
        state->seatEasyRight = data[2];
        return true;
    case 0x99: {
        if (len < 6) return false;
        const uint8_t op = data[1];
        if (op == 5) return true;
        if (op == 1) {
            uint16_t count = CarWord(data + 4);
            if (count > 4) count = 4;
            uint16_t pos = 6;
            for (uint16_t i = 0; i < count; ++i) {
                if (pos + 2u > len) break;
                uint8_t type = data[pos];
                uint8_t nlen = data[pos + 1];
                if (nlen > 66) nlen = 66;
                if (pos + 2u + nlen > len) break;
                state->persUsers[i].type = type;
                state->persUsers[i].len = nlen;
                memcpy(state->persUsers[i].name, data + pos + 2, nlen);
                state->persUsers[i].name[nlen] = '\0';
                pos = static_cast<uint16_t>(pos + 2u + data[pos + 1]);
            }
            return true;
        }
        return false;
    }
    case 0xa9:
        if (len < 2) return false;
        state->persActiveUser = data[1];
        return true;
    case 0xaa:
        if (len < 3) return false;
        state->persSystemActive = data[1] != 0 ? 1 : 0;
        state->persKeyAssign = data[2];
        return true;
    case 0xab:
        if (len < 2) return false;
        state->persStatus = data[1];
        return true;
    case 0xb7:
        if (len < 4) return false;
        state->persCfg[0] = data[1] != 0;
        state->persCfg[1] = data[2] != 0;
        state->persCfg[2] = data[3] != 0;
        return true;
    case 0x9c:
        if (len < 2) return false;
        state->seatKeyActive = data[1];
        return true;
    case 0xa8:
        if (len < 2) return false;
        state->bootCover = data[1];
        return true;
    case 0xac:
        if (len < 4) return false;
        state->doorUnlockValid[0] = data[1] != 0;
        state->doorUnlockValid[1] = data[2] != 0;
        state->doorUnlockValid[2] = data[3] != 0;
        return true;
    case 0xb8:
        if (len < 2) return false;
        state->escTcType = data[1];
        return true;
    case 0xb9:
        if (len < 3) return false;
        state->seatEasyCfg[0] = data[1] != 0;
        state->seatEasyCfg[1] = data[2] != 0;
        return true;
    case 0x44:
        if (len < 2) return false;
        state->tpmsCalcResult = data[1];
        return true;
    case 0x45:
        if (len < 10) return false;
        for (int i = 0; i < 9; ++i) state->mfaFlags[i] = data[1 + i];
        return true;
    case 0x46:
        if (len < 3) return false;
        state->mfaFlags[9] = data[1];   // eco tips (+0x269)
        state->mfaFlags[10] = data[2];  // convenience consumers (+0x268)
        return true;
    case 0x49:
        if (len < 2) return false;
        state->drivingProfile = data[1];
        return true;
    case 0x4a:
        if (len < 2) return false;
        state->drivingLock = data[1] != 0;
        return true;
    case 0x5b:
        if (len < 2) return false;
        state->climatronicMode = data[1];
        return true;
    case 0x5e:
        if (len < 10) return false;
        for (int i = 0; i < 9; ++i) state->mfaCfg[i] = data[1 + i] != 0;
        return true;
    case 0x5f:
        if (len < 3) return false;
        state->mfaCfg[9] = data[1] != 0;
        state->mfaCfg[10] = data[2] != 0;
        return true;
    case 0x9d:
        if (len < 2) return false;
        state->ssState = data[1];
        return true;
    case 0xa2: {
        if (len < 6) return false;
        const uint8_t op = data[1];
        if (op != 5 && op != 1) return false;
        const uint16_t cnt = CarWord(data + 4);
        if (op == 1 && len < 6u + cnt) return false;
        state->ssReasonCount = cnt;
        if (cnt == 0) {
            memset(state->ssReasons, 0, sizeof(state->ssReasons));
        } else if (op == 1) {
            const uint16_t n = cnt < sizeof(state->ssReasons) ? cnt : static_cast<uint16_t>(sizeof(state->ssReasons));
            memcpy(state->ssReasons, data + 6, n);
        }
        return true;
    }
    case 0xa3: {
        if (len < 6) return false;
        const uint8_t op = data[1];
        if (op != 5 && op != 1) return false;
        const uint8_t cnt = data[5];
        if (op == 1 && cnt != 0 && len < 7) return false;
        state->ssRestartCount = cnt;
        if (cnt == 0) state->ssRestartReason = 0;
        else if (op == 1) state->ssRestartReason = data[6];
        return true;
    }
    case 0xa4: {
        if (len < 6) return false;
        const uint8_t op = data[1];
        if (op != 5 && op != 1) return false;
        const uint16_t cnt = CarWord(data + 4);
        if (op == 1 && len < 6u + cnt) return false;
        state->ssProhibitCount = cnt;
        if (cnt == 0) {
            memset(state->ssProhibitReasons, 0, sizeof(state->ssProhibitReasons));
        } else if (op == 1) {
            const uint16_t n = cnt < sizeof(state->ssProhibitReasons) ? cnt : static_cast<uint16_t>(sizeof(state->ssProhibitReasons));
            memcpy(state->ssProhibitReasons, data + 6, n);
        }
        return true;
    }
    case 0x1b:
    case 0x1c:
    case 0x1d:
    case 0x1e: {
        const bool distance = data[0] & 1;
        if (len < (distance ? 5 : 4)) return false;
        CarStatus::Service service = {};
        service.status = data[1];
        if (distance) service.unit = data[2];
        service.value = distance ? CarWord(data + 3) * 100u : CarWord(data + 2);
        state->service[data[0] - 0x1b] = service;
        return true;
    }
    case 0x3f:
        if (len < 2) return false;
        state->sensor1 = data[1];
        state->heaterWindow = data[1] != 0 ? 1 : 0;
        state->climWinHeater = data[1];
        return true;
    case 0x2b:
    case 0x40:
        if (len < 5) return false;
        state->sensor2 = data[1];
        state->climSwHeater[0] = data[1];
        state->climSwHeater[1] = data[2];
        state->climSwHeater[2] = data[3];
        state->climSwHeater[3] = data[4];
        state->climSwSyncSeat = data[4];
        state->heaterSteer = data[1] != 0 ? 1 : 0;
        state->climSwHeaterAuto = data[2] != 0 ? 1 : 0;
        state->climSwHeaterLevel = data[3];
        state->climSwHeaterSync = data[4] != 0 ? 1 : 0;
        return true;
    case 0x60:
        if (len < 8) return false;
        state->fpaProfiles[0] = data[1] != 0;  // +0x524 comfort
        state->fpaProfiles[1] = data[2] != 0;  // +0x525 normal
        state->fpaProfiles[2] = data[3] != 0;  // +0x526 sport
        state->fpaProfiles[5] = data[4] != 0;  // +0x529 offroad
        state->fpaProfiles[3] = data[5] != 0;  // +0x527 eco
        state->fpaProfiles[4] = data[6] != 0;  // +0x528 race
        state->fpaProfiles[6] = data[7] != 0;  // +0x52a individual
        return true;
    case 0x61:
        if (len < 5) return false;
        state->sensor2Enabled = data[1] != 0;
        state->climCfgFlags[0] = data[1] != 0;
        state->climCfgFlags[1] = data[2] != 0;
        state->climCfgFlags[2] = data[4] != 0;
        return true;
    case 0x53:
        if (len < 7) return false;
        state->range = CarWord(data + 1);
        state->secondaryRange = CarWord(data + 3);
        state->rangeUnit = data[5];
        state->rangeStatus = data[6];
        return true;
    case 0x55:
        if (len < 5) return false;
        state->temperature = static_cast<int16_t>(CarWord(data + 1));
        state->temperatureUnit = data[3];
        state->temperatureValid = data[4] == 1;
        return true;
    case 0x56:
    case 0x57:
    case 0x58: {
        if (len < 19) return false;
        CarStatus::Trip trip = {true, CarWord(data + 1), CarWord(data + 3), data[5], data[6],
                                CarDword(data + 7), CarDword(data + 11), CarWord(data + 15), data[17], data[18]};
        state->trip[data[0] - 0x56] = trip;
        return true;
    }
    default:
        return false;
    }
}

// 0x000b6cc8 CarHeadlineTemperature
// Includes the ignition and FSG checks from 0x0002ad60.
int CarHeadlineTemperature(const CarStatus& car, bool ignition) {
    return ignition && car.fsg[0x16].status == 2 && car.temperatureValid ? car.temperature : -1000;
}

// 0x0002ad60 CarHeadlineBranch
// Stock 0x000b6db8 maps FSG states other than 0, 1 and FF to available.
unsigned CarHeadlineBranch(const CarStatus& car, bool ignition) {
    if (!ignition) return 0;
    const unsigned first = car.fsg[0x3c].status, second = car.fsg[0x3a].status;
    const bool a = first > 1 && first != 0xff && car.sensor1 == 1;
    const bool b = second > 1 && second != 0xff && car.sensor2Enabled && car.sensor2 == 1;
    return (a ? 1u : 0u) | (b ? 2u : 0u);
}

static uint32_t ClimateFsgLevel(uint8_t status) {
    if (status == 0) return 0;
    if (status == 1 || status == 0xff) return 1;
    return 2;
}

// 0x000b6db8 UpdateClimateFunctionList
void UpdateClimateFunctionList(CarStatus* car, const CarAdaptation& adapt, bool ignition) {
    if (!car) return;
    const uint8_t a9 = adapt.flags[9];
    bool any_setup_fsg = false;
    bool any_setup_avail = false;
    for (unsigned id = 2; id <= 10; ++id) {
        if (car->fsg[id].status != 0) any_setup_fsg = true;
        if (car->fsg[id].status == 2) any_setup_avail = true;
    }
    if ((a9 & 1) == 0 || !any_setup_fsg) {
        car->climFuncSetup = 0;
    } else if (!ignition && ((a9 >> 1) & 1) == 0) {
        car->climFuncSetup = 1;
    } else if (car->vehicleSpeed != 0 && ((a9 >> 3) & 1) != 0) {
        car->climFuncSetup = 1;
    } else if (car->speedDrivingLock && ((a9 >> 2) & 1) == 0) {
        car->climFuncSetup = 1;
    } else {
        car->climFuncSetup = any_setup_avail ? 2u : 1u;
    }
    car->climFuncMaster = ClimateFsgLevel(car->fsg[0x30].status);
    car->climFuncPureAir = ClimateFsgLevel(car->fsg[0x79].status);
    car->climFuncSync = ClimateFsgLevel(car->fsg[0x80].status);
    car->climFuncRearTemp = ClimateFsgLevel(car->fsg[0x51].status);
    car->climFuncWinHeater = ClimateFsgLevel(car->fsg[0x3c].status);
    if (car->fsg[0x3a].status == 0 || !car->climCfgFlags[0]) {
        car->climFuncSwHeater = 0;
    } else {
        car->climFuncSwHeater = ClimateFsgLevel(car->fsg[0x3a].status);
    }
    car->climSeatFunc[0] = car->fsg[0x39].status != 0;
    car->climSeatFunc[1] = car->fsg[0x38].status != 0;
    car->climSeatFunc[2] = car->fsg[0x37].status != 0;
    car->climSeatFunc[3] = car->fsg[0x36].status != 0;
    car->climFuncRearLock = ClimateFsgLevel(car->fsg[0x7a].status);
}

// 0x000b7710 ComputeClimateDisplayMode
uint32_t ComputeClimateDisplayMode(uint8_t powerState, uint8_t callNum, uint8_t audioMode,
                                   bool standbyClock, bool screenOff) {
    if (powerState == 7) {
        if (callNum == 0) {
            if (audioMode != 0x0c) {
                return standbyClock ? 3u : 4u;
            }
            // CarPlay active during standby falls through to mode 3/4 unless voice/call active.
            return standbyClock ? 3u : 4u;
        }
        return 1u;
    }
    if (screenOff) {
        return callNum == 0 ? 2u : 1u;
    }
    return 1u;
}

static bool IsLeapYear(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

static int DaysInMonth(int y, int m) {
    static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1 || m > 12) return 31;
    if (m == 2 && IsLeapYear(y)) return 29;
    return kDays[m - 1];
}

// Returns 1=Monday .. 7=Sunday (matches QDate::dayOfWeek()).
static uint8_t DayOfWeekIso(int y, int m, int d) {
    static const int t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int yy = y;
    if (m < 3) --yy;
    int dow0 = (yy + yy / 4 - yy / 100 + yy / 400 + t[m - 1] + d) % 7;
    return static_cast<uint8_t>(dow0 == 0 ? 7 : dow0);
}

static void AddDays(int* y, int* m, int* d, int delta) {
    int yy = *y, mm = *m, dd = *d + delta;
    while (dd > DaysInMonth(yy, mm)) {
        dd -= DaysInMonth(yy, mm);
        if (++mm > 12) {
            mm = 1;
            ++yy;
        }
    }
    *y = yy;
    *m = mm;
    *d = dd;
}

// 0x000b7bfc ComputeClimateTimerNextDate
void ComputeClimateTimerNextDate(uint8_t minute, uint8_t hour, uint8_t weekday,
                                 int nowYear, int nowMonth, int nowDay,
                                 int nowHour, int nowMinute, CarStatus::ClimTimer* out) {
    if (!out) return;
    if (minute > 59) minute = 59;
    if (hour > 23) hour = 23;
    if (weekday < 1 || weekday > 7) weekday = 1;
    const uint8_t nowDow = DayOfWeekIso(nowYear, nowMonth, nowDay);
    int delta = 0;
    if (weekday == nowDow) {
        const int nowMins = nowHour * 60 + nowMinute;
        const int tgtMins = hour * 60 + minute;
        delta = (tgtMins > nowMins) ? 0 : 7;
    } else if (weekday < nowDow) {
        delta = 7 - (nowDow - weekday);
    } else {
        delta = weekday - nowDow;
    }
    int y = nowYear, m = nowMonth, d = nowDay;
    AddDays(&y, &m, &d, delta);
    out->minute = minute;
    out->hour = hour;
    out->weekday = weekday;
    out->day = static_cast<uint8_t>(d);
    out->month = static_cast<uint8_t>(m);
    out->yearHi = static_cast<uint8_t>((y >> 8) & 0xff);
    out->yearLo = static_cast<uint8_t>(y & 0xff);
    out->pad = 0;
}

// 0x000b7970 DecodeClimateTimerMode0
void DecodeClimateTimerMode0(const uint8_t raw[6], int nowYear, int nowMonth, int nowDay,
                             int nowHour, int nowMinute, CarStatus::ClimTimer* out) {
    if (!raw || !out) return;
    uint8_t minute = raw[0] > 59 ? 59 : raw[0];
    uint8_t hour = raw[1] > 23 ? 23 : raw[1];
    int day = raw[2];
    if (day == 0) day = 1;
    else if (day > 31) day = 31;
    int month = raw[3];
    if (month == 0) month = 1;
    else if (month > 12) month = 12;
    int year = (static_cast<int>(raw[4]) << 8) | raw[5];
    if (year < 2000) year = 2000;
    else if (year > 0x8ce) year = 0x8ce;
    const int maxDay = DaysInMonth(year, month);
    if (day > maxDay) day = maxDay;
    const uint8_t dow = DayOfWeekIso(year, month, day);
    ComputeClimateTimerNextDate(minute, hour, dow, nowYear, nowMonth, nowDay, nowHour, nowMinute, out);
}

// 0x00053020 SafeCodeSuppressesScreen
// Shared with 0x000530e4 (PushPage).
bool SafeCodeSuppressesScreen(uint8_t lockState, int regionMode, uint8_t scrId) {
    return lockState == 1 && regionMode == 2 && scrId == 0x1f;
}

// 0x00053d94 SafeCodeAllowsPopup
bool SafeCodeAllowsPopup(uint8_t lockState, int regionMode, uint8_t popId) {
    if (lockState != 1 || regionMode != 2) return true;
    return popId == 0x6f || popId == 0x70 || popId == 0x71 || popId == 0xa8;
}

// 0x001c5a90 SafeCodeSuppressesExlap
// Shared with 0x003abb40 (VExlapProxy).
bool SafeCodeSuppressesExlap(uint8_t lockState, int regionMode) {
    return lockState == 1 && regionMode == 2;
}

// 0x000afbe4 IsOpsAvailable
bool IsOpsAvailable(uint8_t platform, const CarStatus& car, const CarAdaptation& adapt, bool ignition) {
    if (platform == 1) return true;
    const uint8_t a2 = adapt.flags[2];
    if ((a2 & 1) == 0) return false;
    if (!ignition && ((a2 >> 1) & 1) == 0) return false;
    for (unsigned id = 0x22; id <= 0x2b; ++id) {
        if (car.fsg[id].status == 2) return true;
    }
    return false;
}

// 0x000afcc0 IsFpaAvailable
bool IsFpaAvailable(const CarStatus& car, const CarAdaptation& adapt, bool ignition) {
    const uint8_t a11 = adapt.flags[0x11];
    if ((a11 & 1) == 0) return false;
    if (!ignition && ((a11 >> 1) & 1) == 0) return false;
    if (car.vehicleSpeed != 0 && ((a11 >> 3) & 1) == 1) return false;
    if (car.speedDrivingLock && ((a11 >> 2) & 1) == 0) return false;
    return car.fsg[1].status == 2;
}

// 0x000b1ec0 GetOpsSensorLayout
int GetOpsSensorLayout(const CarStatus& car) {
    const uint8_t nf = car.opsSensorCount[0];
    const uint8_t nr = car.opsSensorCount[2];
    const uint8_t nl = car.opsSensorCount[3];
    if (static_cast<uint8_t>(nr - 1) < 4u || static_cast<uint8_t>(nl - 1) < 4u) return 2;
    if (static_cast<uint8_t>(nf - 1) < 4u) return 1;
    return 0;
}

static bool RefreshBatteryPop(uint8_t next_val, uint8_t prev_val, uint8_t platform_type,
                              uint8_t ignition, uint8_t last_ign, bool* show_out, bool* close_out) {
    if (next_val == prev_val) {
        if (platform_type != 1 || last_ign == ignition) {
            return false;
        }
    }
    if (next_val == 1) {
        if (platform_type == 2 || ignition == 0) {
            *show_out = true;
            return true;
        }
    } else if (next_val == 0) {
        *close_out = true;
        return false;
    }
    if (platform_type != 1 || ignition == 0) {
        return false;
    }
    *close_out = true;
    return false;
}

// 0x000b7130 EvaluateBatteryLowWarning
// Also covers 0x000b71f4 (VBAPProxy::SetSystemBatteryLowWarningOnOff).
BatteryWarningAction EvaluateBatteryLowWarning(
    BatteryWarningState* state, uint8_t power_state, uint8_t platform_type,
    uint8_t ignition, uint8_t warn1, uint8_t warn2,
    bool safecode_locked_region2, bool scr_be_shown, bool scr_93_shown) {
    BatteryWarningAction a = {false, false, false, false};
    if (!state) return a;
    if (power_state != 2 && power_state != 3 && power_state != 6 &&
        power_state != 7 && power_state != 0x0b) {
        state->warn1 = 0;
        state->warn2 = 0;
        if (scr_be_shown) a.close_6b = true;
        if (scr_93_shown) a.close_64 = true;
        return a;
    }
    const bool showed_64 = RefreshBatteryPop(
        warn2, state->warn2, platform_type, ignition, state->last_ign, &a.show_64, &a.close_64);
    if (showed_64) {
        a.close_6b = true;
    } else {
        if (safecode_locked_region2) {
            return a;
        }
        RefreshBatteryPop(
            warn1, state->warn1, platform_type, ignition, state->last_ign, &a.show_6b, &a.close_6b);
        if (warn2 == 0 && warn1 == 1 && state->warn2 != 0 &&
            (platform_type == 2 || ignition == 0)) {
            a.show_6b = true;
        }
    }
    state->warn1 = warn1;
    state->warn2 = warn2;
    state->last_ign = ignition;
    return a;
}

// 0x0005bab4 EvaluateVipTemperature
VipTempAction EvaluateVipTemperature(
    uint8_t* prev_temp_state, uint8_t* temp_protect,
    int16_t disp_temp, uint8_t temp_state,
    bool pop_69_shown, bool pop_6a_shown) {
    VipTempAction a = {false, false, false, false, false, false, false, false, false};
    if (!prev_temp_state || !temp_protect) return a;
    switch (temp_state) {
    case 0:
    case 1:
        if (*prev_temp_state > 1 && *temp_protect == 0 && !pop_6a_shown) {
            a.show_6a = true;
            a.reset_media_temp_ui = true;
        }
        break;
    case 2:
        if (*temp_protect == 0) {
            if (pop_69_shown) a.close_69 = true;
            if (pop_6a_shown) a.close_6a = true;
            if (disp_temp >= 0x52) {
                a.show_6d = true;
                *temp_protect = 1;
                a.reset_media_temp_ui = true;
            } else if (disp_temp <= -0x25) {
                a.turn_off_backlight = true;
                *temp_protect = 1;
                a.reset_media_temp_ui = true;
            }
        } else if (disp_temp >= -31 && disp_temp <= 66) {
            *temp_protect = 0;
            a.close_6d = true;
            a.restore_backlight_check = true;
        }
        break;
    case 3:
    case 4:
        if (static_cast<uint8_t>(*prev_temp_state - 3) > 1 && *temp_protect == 0 && !pop_69_shown) {
            a.show_69 = true;
            a.reset_media_temp_ui = true;
        }
        break;
    default:
        break;
    }
    *prev_temp_state = temp_state;
    return a;
}

// 0x000b80f4 ShouldShowClimateErrorPopup
bool ShouldShowClimateErrorPopup(uint8_t platform_type, uint8_t fsg_id,
                                 uint8_t fsg35_status, uint8_t fsg35_detail,
                                 uint8_t climate_err_once_flag) {
    return platform_type == 2 && fsg_id == 0x35 && fsg35_status == 1 &&
           (fsg35_detail == 1 || fsg35_detail == 5) && climate_err_once_flag != 0;
}

// 0x000b8180 ShouldShowOpsErrorPopup
bool ShouldShowOpsErrorPopup(uint8_t fsg_id, uint8_t status, uint8_t detail,
                             uint8_t ops_err_once_flag) {
    return fsg_id >= 0x25 && fsg_id <= 0x28 && status == 1 &&
           (detail == 1 || detail == 5) && ops_err_once_flag != 0;
}

// 0x001c5a90 DecodeSafeCodePasswordPss
bool DecodeSafeCodePasswordPss(const uint8_t* data, uint16_t len, char out[5]) {
    if (!data || !out || len < 12 || data[0] != 0x58 || data[1] != 0) return false;
    for (int i = 0; i < 4; ++i) {
        if (data[8 + i] > 9) return false;
        out[i] = static_cast<char>('0' + data[8 + i]);
    }
    out[4] = '\0';
    return true;
}

// 0x00051b8c BuildSafeCodeRemainingAttemptWrite
void BuildSafeCodeRemainingAttemptWrite(uint8_t attempts, uint8_t out[12]) {
    const uint8_t msg[12] = {0x8c, 1, 0, 8, 0x72, 0x59, 0, 0, 0, 0, 1, attempts};
    memcpy(out, msg, sizeof(msg));
}

// 0x001c4ed0 BuildSafeCodeAssemblyUnlockWrite
void BuildSafeCodeAssemblyUnlockWrite(uint8_t enable, uint8_t count, uint8_t out[13]) {
    const uint8_t msg[13] = {0x8c, 1, 0, 9, 0x72, 0x5c, 0, 0, 0, 0, 2, enable, count};
    memcpy(out, msg, sizeof(msg));
}

// 0x0005656c BuildSafeCodeShutdownRadioMsg
void BuildSafeCodeShutdownRadioMsg(uint8_t out[6]) {
    const uint8_t msg[6] = {0x8f, 0x2e, 0, 2, 4, 0};
    memcpy(out, msg, sizeof(msg));
}

// 0x00056614 BuildSafeCodeDisableHourModeMsg
void BuildSafeCodeDisableHourModeMsg(bool disable, uint8_t out[6]) {
    const uint8_t msg[6] = {0x8f, 0x2e, 0, 2, 4, static_cast<uint8_t>(disable ? 1 : 2)};
    memcpy(out, msg, sizeof(msg));
}

// 0x0037d034 EvaluateSafeCodePinSubmit
SafeCodePinResult EvaluateSafeCodePinSubmit(const char* entered, const char* expected,
                                            uint8_t* remaining_attempts) {
    if (entered && expected && strcmp(entered, expected) == 0) {
        return kSafeCodePinMatch;
    }
    if (remaining_attempts) {
        const uint8_t prev = *remaining_attempts;
        const uint8_t next = static_cast<uint8_t>(prev - 1u);
        if (next < 2u) {
            *remaining_attempts = next;
            if (prev == 1u) return kSafeCodePinWrongLock;
        }
    }
    return kSafeCodePinWrong;
}

// 0x0005bab4 EvaluateSafeCodeAssemblyUnlock
SafeCodeAssemblyAction EvaluateSafeCodeAssemblyUnlock(uint8_t key_code, uint8_t* key_flag,
                                                      uint8_t* enable, uint8_t* count) {
    SafeCodeAssemblyAction act = {false, false};
    if (!key_flag || !enable || !count) return act;
    if (key_code != 0x54 && key_code != 0x94 && key_code != 0xd4) return act;
    if (*key_flag == 0) return act;
    *key_flag = 0;
    if (*enable == 1 && *count != 0) {
        if (*count > 0x32) return act;
        *count = static_cast<uint8_t>(*count - 1u);
        if (*count == 0) *enable = 0;
        act.sync_pss = true;
        act.unlock = true;
        return act;
    }
    if (*enable == 2) {
        act.unlock = true;
        return act;
    }
    return act;
}

// 0x002016f4 BuildServiceSWDownloadModeMsg
void BuildServiceSWDownloadModeMsg(uint8_t mode, uint8_t out[5]) {
    if (!out) return;
    out[0] = 0xbd;
    out[1] = 0x05;
    out[2] = 0x00;
    out[3] = 0x01;
    out[4] = mode;
}

// 0x00201744 BuildServiceSystemUpdateEntryMsg
void BuildServiceSystemUpdateEntryMsg(uint8_t mode, uint8_t out[5]) {
    if (!out) return;
    out[0] = 0xbd;
    out[1] = 0x06;
    out[2] = 0x00;
    out[3] = 0x01;
    out[4] = mode;
}

// 0x00201794 BuildServiceReleasePackageMsg
void BuildServiceReleasePackageMsg(uint8_t idx, uint8_t out[5]) {
    if (!out) return;
    out[0] = 0xbd;
    out[1] = 0x07;
    out[2] = 0x00;
    out[3] = 0x01;
    out[4] = idx;
}

// 0x002017e4 BuildServiceUpdateStartMsg
void BuildServiceUpdateStartMsg(uint8_t out[4]) {
    if (!out) return;
    out[0] = 0xbd;
    out[1] = 0x08;
    out[2] = 0x00;
    out[3] = 0x00;
}

// 0x00201828 BuildServiceUpdateExitMsg
void BuildServiceUpdateExitMsg(uint8_t out[4]) {
    if (!out) return;
    out[0] = 0xbd;
    out[1] = 0x09;
    out[2] = 0x00;
    out[3] = 0x00;
}

// 0x0020186c BuildServiceRadioMonitorTypeMsg
void BuildServiceRadioMonitorTypeMsg(uint8_t type, uint8_t out[6]) {
    if (!out) return;
    out[0] = 0x8f;
    out[1] = 0x22;
    out[2] = 0x00;
    out[3] = 0x02;
    out[4] = 0x30;
    out[5] = type;
}

// 0x002018f4 BuildServiceScreenShotMsg
bool BuildServiceScreenShotMsg(bool projection_active, const uint8_t* path, uint8_t path_len,
                               uint8_t out[256], uint16_t* out_len) {
    if (!out || !out_len || (!path && path_len > 0)) return false;
    memset(out, 0, 256);
    const uint8_t n = path_len > 0xfa ? 0xfa : path_len;
    out[0] = 0xc0;
    out[1] = projection_active ? 1 : 0;
    out[2] = 0x00;
    out[3] = static_cast<uint8_t>(n + 1u);
    out[4] = n;
    if (n > 0) memcpy(out + 5, path, n);
    *out_len = static_cast<uint16_t>(n + 5u);
    return true;
}

// 0x00201390 DecodeServiceVmfMsg
// DEVIATION: validates payload length before every byte read and clamps
// progress > 100 to 100; stock copies unchecked and stores raw progress byte.
bool DecodeServiceVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len,
                         ServiceRxEvent* out) {
    if (!data || len == 0 || !out) return false;
    memset(out, 0, sizeof(*out));
    if (grp == 0x80 && sub == 1) {
        out->action = kServiceRxBeep;
        return true;
    }
    if (grp != 0xbe) return false;
    if (sub == 0) {
        const uint8_t kind = data[0];
        if (kind > 2) return false;
        const uint16_t avail = static_cast<uint16_t>(len - 1u);
        const uint8_t copy_len = avail > 0x3e ? 0x3e : static_cast<uint8_t>(avail);
        if (copy_len > 0) memcpy(out->text, data + 1, copy_len);
        out->text[copy_len] = 0;
        out->text_len = copy_len;
        if (kind == 0) out->action = kServiceRxSwdlInfo0;
        else if (kind == 1) out->action = kServiceRxSwdlInfo1;
        else out->action = kServiceRxSwdlInfo2PushE4;
        return true;
    }
    if (sub == 1) {
        const uint8_t kind = data[0];
        if (kind == 0) {
            out->action = kServiceRxSwdlExitPushE2;
            return true;
        }
        if (len < 2) return false;
        if (kind == 3) {
            out->set_update_btn_flag = true;
            if (data[1] == 0) {
                out->action = kServiceRxSwdlAbortPushE2;
                return true;
            }
            if (data[1] == 1) {
                const uint16_t avail = static_cast<uint16_t>(len - 2u);
                const uint8_t copy_len = avail > 99 ? 99 : static_cast<uint8_t>(avail);
                if (copy_len > 0) memcpy(out->text, data + 2, copy_len);
                out->text[copy_len] = 0;
                out->text_len = copy_len;
                out->action = kServiceRxSwdlDetail;
                return true;
            }
            return false;
        }
        if (kind == 1) {
            const uint16_t avail = static_cast<uint16_t>(len - 2u);
            const uint8_t copy_len = avail > 100 ? 100 : static_cast<uint8_t>(avail);
            if (copy_len > 0) memcpy(out->text, data + 2, copy_len);
            out->text[copy_len] = 0;
            out->text_len = copy_len;
            out->pkg_slot = 0;
            out->action = kServiceRxSwdlReleasePkg1;
            return true;
        }
        if (kind == 2) {
            if (data[1] != 1 && data[1] != 2) return false;
            const uint16_t avail = static_cast<uint16_t>(len - 2u);
            const uint8_t copy_len = avail > 100 ? 100 : static_cast<uint8_t>(avail);
            if (copy_len > 0) memcpy(out->text, data + 2, copy_len);
            out->text[copy_len] = 0;
            out->text_len = copy_len;
            out->pkg_slot = static_cast<uint8_t>(data[1] - 1u);
            out->action = kServiceRxSwdlReleasePkg2;
            return true;
        }
        return false;
    }
    if (sub == 3) {
        if (data[0] > 1) return false;
        out->action = kServiceRxSwdlClearProgress;
        return true;
    }
    if (sub == 4) {
        out->action = kServiceRxSwdlProgress;
        out->progress = data[0] > 100 ? 100 : data[0];
        return true;
    }
    return false;
}

// 0x001fe10c DecodeDiagThresholds (0xa1:0x11)
bool DecodeDiagThresholds(const uint8_t* data, uint16_t len, DiagThresholdState* out) {
    if (!data || len < 6 || !out) return false;
    out->speed_limit = data[0];
    out->speed_hyst = data[1];
    out->carmenu_limit = data[2];
    out->carmenu_hyst = data[3];
    out->bt_limit = data[4];
    out->bt_hyst = data[5];
    out->invalid = (data[0] < data[1]) || (data[2] < data[3]) || (data[4] < data[5]);
    return true;
}

// 0x001fe10c DecodeDiagEngineeringMode (0xa1:0x0a)
bool DecodeDiagEngineeringMode(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len,
                               uint8_t* out) {
    if (grp != 0xa1 || sub != 0x0a || !data || len < 1 || !out) return false;
    *out = data[0];
    return true;
}

// 0x0042c0d0 DiagMapRegionFromBrand (0xa1:0x12)
uint8_t DiagMapRegionFromBrand(uint8_t raw) {
    static const uint8_t kBrandRegion[5] = {0, 1, 3, 2, 4};
    return raw < 5 ? kBrandRegion[raw] : 5;
}

// 0x001fe10c DiagMapMlCountryCode (0xa1:0x15)
uint8_t DiagMapMlCountryCode(int region_mode, uint8_t raw) {
    if (raw == 0) return 0;
    if (region_mode == 0 || region_mode == 1) return 1;
    if (region_mode == 2) {
        if (raw == 2) return 3;
        if (raw == 3) return 2;
        if (raw == 4) return 4;
        return 0;
    }
    return 0xff;
}

// 0x001fe10c DecodeDiagMmiLangMask (0xa1:0x1a)
void DecodeDiagMmiLangMask(uint8_t mask, uint8_t out[5]) {
    if (!out) return;
    out[0] = (mask & 0x01) != 0 ? 1 : 0;
    out[1] = (mask & 0x02) != 0 ? 1 : 0;
    out[3] = (mask & 0x04) != 0 ? 1 : 0;
    out[2] = (mask & 0x08) != 0 ? 1 : 0;
    out[4] = (mask & 0x10) != 0 ? 1 : 0;
}

// 0x001fdf74 DecodeDiagDisplayTestCmd (0x73:0x1a)
bool DecodeDiagDisplayTestCmd(const uint8_t* data, uint16_t len, bool disp_ready,
                              DiagDisplayTestState* out) {
    if (!data || len < 4 || !out) return false;
    out->show_screen_59 = false;
    out->close_screen_59 = false;
    const uint8_t cmd = data[2];
    if (cmd == 0) {
        out->status = 0;
        out->color = 0;
        out->sub_pattern = 0;
        out->pattern = 0;
        out->close_screen_59 = true;
        return true;
    }
    if (cmd != 3) return true;
    if (!disp_ready) return false;
    if (len < 5) return false;
    const uint8_t color = data[3];
    const uint8_t pattern = data[4];
    if (pattern == 0) {
        out->status = 0xc0;
        if (color != 0xff) out->sub_pattern = color;
        out->close_screen_59 = true;
        return true;
    }
    if (pattern >= 1 && pattern <= 9) {
        if (color != 0xff) out->color = color;
        out->pattern = pattern;
        out->status = 0xc0;
        out->show_screen_59 = true;
        return true;
    }
    out->status = 0;
    return false;
}

// 0x001fc5d0 StepDiagEolStatus (0x73:0x02/0x03/0x0f)
uint8_t StepDiagEolStatus(int step_mode, DiagEolState* state) {
    if (!state) return 0;
    if (step_mode == 2) {
        state->status = 9;
    } else if (step_mode == 4) {
        state->status = 0x0b;
    }
    const uint8_t reply = state->status;
    if (state->status == 0x0b) {
        state->status = 0x0d;
    }
    return reply;
}

// Leaf stub at 0x00205358 (outside Ghidra export): vdiag_displaytest::TimeOut (style transition)
uint8_t DiagDisplayTestNextStyle(uint8_t style) {
    if (style == 0) return 1;
    if (style == 1) return 2;
    if (style == 2) return 3;
    return 0;
}

// Leaf stub at 0x00205358 (outside Ghidra export): vdiag_displaytest::TimeOut
bool DiagDisplayTestTick(uint8_t* style, uint8_t* ticks, uint8_t* out_state) {
    if (!style || !ticks) return false;
    *ticks = static_cast<uint8_t>(*ticks - 1u);
    if (*ticks != 0) return false;
    *ticks = 200;
    *style = DiagDisplayTestNextStyle(*style);
    if (out_state) *out_state = *style;
    return true;
}

// 0x002a3990 hmi_mqb_display_test_presentation_handler
int DiagMqbDisplayTestStateIndex(uint8_t pattern) {
    if (pattern < 1 || pattern > 9) return -1;
    return static_cast<int>(pattern - 1);
}

// 0x001fc5d0 BuildDiagEolResponse
void BuildDiagEolResponse(uint8_t hdr0, uint8_t hdr1, uint8_t status, uint8_t out[5]) {
    if (!out) return;
    out[0] = hdr0;
    out[1] = hdr1;
    out[2] = 0x00;
    out[3] = 0x01;
    out[4] = status;
}

// 0x001fc9e4 BuildDiagStatusResponse0x14
void BuildDiagStatusResponse0x14(uint8_t key_status, uint8_t disp_status, uint8_t bt_status,
                                 uint8_t hdr0, uint8_t hdr1, uint8_t out[6]) {
    if (!out) return;
    uint16_t status = 0;
    if (key_status == 0xc0) status = 0x00c0;
    if (disp_status == 0xc0) status = static_cast<uint16_t>(0x01c0 | status);
    if (bt_status == 0xc0) status = static_cast<uint16_t>(0x02c0 | status);
    out[0] = hdr0;
    out[1] = hdr1;
    out[2] = 0x00;
    out[3] = 0x02;
    out[4] = static_cast<uint8_t>(status & 0xff);
    out[5] = static_cast<uint8_t>((status >> 8) & 0xff);
}

// 0x00064cf0 BuildDiagTouchCheckResponse
void BuildDiagTouchCheckResponse(bool touched, uint8_t out[8]) {
    if (!out) return;
    out[0] = 0xa0;
    out[1] = 0x01;
    out[2] = 0x00;
    out[3] = 0x04;
    out[4] = 0x00;
    out[5] = 0x00;
    out[6] = 0x7c;
    out[7] = touched ? 0x00 : 0x01;
}

// 0x00064cf0 VDisplayTask::OnDiagTouchCheck (state machine helper)
bool StepDiagTouchCheck(uint8_t platform_type, int32_t touch_state, bool timer_active,
                        DiagTouchTimerAction* timer_action, uint8_t out_msg[8]) {
    if (timer_action) *timer_action = kDiagTouchTimerNone;
    if (platform_type != 2) return false;
    if (touch_state == 0) {
        if (!timer_active) {
            if (timer_action) *timer_action = kDiagTouchTimerStart;
            return false;
        }
        if (timer_action) *timer_action = kDiagTouchTimerStop;
    } else if (timer_active) {
        if (timer_action) *timer_action = kDiagTouchTimerStop;
    }
    if (out_msg) BuildDiagTouchCheckResponse(touch_state != 0, out_msg);
    return true;
}

// 0x00065308 VDisplayTask::OnTouchEvent (touch-state +0x34 transition helper)
bool UpdateDiagTouchState(int32_t gesture, uint32_t count, const int32_t state[3],
                          int32_t* touch_state) {
    if (gesture != 0 || !state || !touch_state) return false;
    bool pressed = false;
    bool released = false;
    if (count == 1) {
        pressed = (state[0] == 1);
        released = (state[0] == 2);
    } else if (count == 2) {
        pressed = (state[0] == 1 || state[1] == 1);
        released = (state[0] == 2 && state[1] == 2);
    } else if (count == 3) {
        pressed = (state[0] == 1 || state[1] == 1 || state[2] == 1);
        released = (state[0] == 2 && state[1] == 2 && state[2] == 2);
    } else {
        return false;
    }
    if (pressed) {
        if (*touch_state == 0) return false;
        *touch_state = 0;
        return true;
    }
    if (released) {
        *touch_state = 1;
        return true;
    }
    return false;
}

// 0x000b21d4 VBAPProxy::OnSetBAPEolResponse
void BuildBapEolResponse(uint8_t type, uint8_t ok, uint8_t out[6]) {
    if (!out) return;
    out[0] = 0xa4;
    out[1] = 0x14;
    out[2] = 0x00;
    out[3] = 0x02;
    out[4] = type;
    out[5] = ok;
}

// 0x000b9970 DecodeBapEolCmd (group 0x7b sub 0x06 / 0x08)
bool DecodeBapEolCmd(uint8_t sub, const uint8_t* data, uint16_t len, BapEolAction* out) {
    if (!data || !out) return false;
    memset(out, 0, sizeof(*out));
    if (sub == 0x06) {
        if (len < 3) return false;
        if (data[2] == 0x0c) {
            out->push_screen_28 = true;
            return true;
        }
        return false;
    }
    if (sub != 0x08 || len < 4) return false;
    const uint8_t type = data[2];
    const uint8_t val = data[3];
    out->update_eol_type = true;
    out->eol_type = type;
    out->send_resp = true;
    out->resp_type = type;
    switch (type) {
    case 6:
        out->update_lcd_style = true;
        out->lcd_style = val;
        if (val < 3) {
            out->resp_ok = 1;
            out->push_screen_27 = true;
        } else if (val == 0xff) {
            out->resp_ok = 1;
            out->close_screen_27 = true;
        }
        return true;
    case 7:
        out->update_pattern = true;
        out->pattern = val;
        if (val >= 1 && val <= 14) {
            out->resp_ok = 1;
            out->push_screen_27 = true;
        } else if (val == 0xff) {
            out->resp_ok = 1;
            out->close_screen_27 = true;
        }
        return true;
    case 8:
        out->update_gesture = true;
        out->gesture = val;
        if (val == 1 || val == 2) {
            out->resp_ok = 1;
            out->push_screen_27 = true;
        }
        return true;
    case 10:
        out->update_gesture = true;
        out->gesture = val;
        out->resp_ok = 1;
        out->push_screen_27 = true;
        return true;
    case 11:
        out->update_gesture = true;
        out->gesture = val;
        out->resp_ok = 1;
        out->close_screen_27 = true;
        return true;
    default:
        out->resp_type = 0;
        if ((type - 6u) <= 7u) {
            out->resp_ok = 1;
            out->push_screen_27 = true;
        }
        return true;
    }
}

// Outside Ghidra export (0x001fa9fc): VEol_TestPage::displayLCDScreenStyle
int EolTestStyleStateIndex(uint8_t style) {
    return style < 3 ? static_cast<int>(style) : -1;
}

// Outside Ghidra export (0x001faa4c): VEol_TestPage::displayEOLPatternName
int EolTestPatternStateIndex(uint8_t pattern) {
    return (pattern >= 1 && pattern <= 14) ? static_cast<int>(pattern - 1) : -1;
}

// 0x001faba8 VEol_TestPage::TimeOut (auto-cycle pattern index)
uint8_t EolTestAutoCyclePattern(uint32_t ticks) {
    return static_cast<uint8_t>(((ticks / 100u) % 14u) + 1u);
}

// 0x003a534c VEolTouchPanelTestPage::IgdtTouchScreenHandler
uint8_t EolTouchPanelTagBit(uint32_t tag) {
    switch (tag) {
    case 0x100003u: return 0x01;
    case 0x100382u: return 0x02;
    case 0x100383u: return 0x04;
    case 0x100384u: return 0x08;
    case 0x100385u: return 0x10;
    default: return 0;
    }
}

// Stock guards in 0x000612d4 / 0x000322bc / 0x000576b0: EolTouchBlocked
bool EolTouchBlocked(uint8_t diag_mode, uint8_t eol_touch_block) {
    return diag_mode == 1 || eol_touch_block == 1;
}

// Stock guards in 0x000322bc / 0x000576b0: ShouldSwallowHardKeyForDiag
bool ShouldSwallowHardKeyForDiag(uint8_t diag_mode, uint8_t eol_touch_block) {
    return diag_mode == 1 || eol_touch_block == 1;
}

// 0x001e3ed8 ServiceDataInit
void ServiceDataInit(ServiceDataState* state) {
    if (!state) return;
    memset(state, 0, sizeof(*state));
    state->fm_am_input_rre = 1;
    state->release_number = 2;
    state->eng_frequency = 0x28c8;
    state->signal_quality = 0x32;
    state->field_strength = 0x23;
}

// Leaf stub at 0x001e4124 (outside Ghidra export): ServiceDataSetProgress
// DEVIATION: clamp > 100 to 100 to protect progress bars.
void ServiceDataSetProgress(ServiceDataState* state, uint8_t progress) {
    if (!state) return;
    state->swdl_progress = progress > 100 ? 100 : progress;
}

void ServiceDataSetInfo(ServiceDataState* state, uint8_t slot, const uint8_t* src, uint16_t len) {
    if (!state || slot >= 3) return;
    const uint8_t n = (!src || len == 0) ? 0 : (len > 62 ? 62 : static_cast<uint8_t>(len));
    memset(state->info[slot], 0, sizeof(state->info[slot]));
    if (n > 0) memcpy(state->info[slot], src, n);
    state->info_len[slot] = n;
}

void ServiceDataSetDetail(ServiceDataState* state, const uint8_t* src, uint16_t len) {
    if (!state) return;
    const uint8_t n = (!src || len == 0) ? 0 : (len > 99 ? 99 : static_cast<uint8_t>(len));
    memset(state->swdl_detail, 0, sizeof(state->swdl_detail));
    if (n > 0) memcpy(state->swdl_detail, src, n);
    state->swdl_detail_len = n;
}

void ServiceDataSetReleasePkg(ServiceDataState* state, uint8_t slot, const uint8_t* src, uint16_t len) {
    if (!state || slot >= 2) return;
    const uint8_t n = (!src || len == 0) ? 0 : (len > 100 ? 100 : static_cast<uint8_t>(len));
    memset(state->release_pkg[slot], 0, sizeof(state->release_pkg[slot]));
    if (n > 0) memcpy(state->release_pkg[slot], src, n);
    state->release_pkg_len[slot] = n;
}

// Stock 0x001e65ec / 0x001e8a50 DecodeServiceRadioMonitor
// DEVIATION: validates payload length before reading item or monitor bytes;
// stock assumes full 0x16-byte record length.
bool DecodeServiceRadioMonitor(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len,
                               ServiceDataState* state, bool update_field_strength,
                               bool* is_full_status) {
    if (!data || len < 1 || !state || grp != 0x6f || sub != 0x00) return false;
    if (is_full_status) *is_full_status = false;
    const uint8_t item = data[0];
    if (item != 0x3b && item != 0x3d) return false;
    uint8_t buf[0x16];
    memset(buf, 0, sizeof(buf));
    const uint16_t avail = static_cast<uint16_t>(len - 1u);
    const uint16_t n = avail > sizeof(buf) ? static_cast<uint16_t>(sizeof(buf)) : avail;
    if (n > 0) memcpy(buf, data + 1, n);
    state->eng_frequency = static_cast<uint16_t>(buf[0] | (static_cast<uint16_t>(buf[1]) << 8));
    if (item == 0x3b) {
        state->signal_quality = static_cast<uint16_t>(buf[10] | (static_cast<uint16_t>(buf[11]) << 8));
        state->multipath = buf[12];
        state->nk = buf[13];
        state->antenna = buf[15];
        state->field_strength = update_field_strength ? buf[16] : 0;
        for (int i = 0; i < 8; ++i) {
            state->eng_ps[i] = static_cast<uint32_t>(buf[2 + i]);
        }
        if (is_full_status) *is_full_status = true;
    }
    return true;
}

// 0x001ec7a4 ServiceSwdlProgressWidth
// Maps clamped 0..100% progress onto the 576 px SWDL progress bar.
uint16_t ServiceSwdlProgressWidth(uint8_t progress) {
    const uint32_t p = progress > 100 ? 100u : static_cast<uint32_t>(progress);
    return static_cast<uint16_t>((p * 0x240u) / 100u);
}

// Stock 0x001e65ec / 0x001e6754 ServiceFmAmFieldWidth
// Maps field strength (clamped 0..120 dBuV, floor 20) onto the 464 px bar.
uint16_t ServiceFmAmFieldWidth(uint8_t field_strength) {
    uint32_t fs = field_strength > 120u ? 120u : static_cast<uint32_t>(field_strength);
    if (fs < 21u) return 0;
    return static_cast<uint16_t>((fs * 0x1d0u - 0x2440u) / 100u);
}

// 0x00207bfc EtmDataInit
void EtmDataInit(EtmDataState* state) {
    if (!state) return;
    memset(state, 0, sizeof(*state));
    state->radio_monitor_type = 2;
    state->adjust_value_type = 6;
}

// 0x00207fac EtmDataSetSetting
void EtmDataSetSetting(EtmDataState* state, const EtmSettingData* data) {
    if (!state || !data) return;
    memcpy(state->setting_data.bytes, data->bytes, sizeof(state->setting_data.bytes));
}

// 0x00207fc0 EtmDataGetSetting
void EtmDataGetSetting(const EtmDataState* state, EtmSettingData* out) {
    if (!state || !out) return;
    memcpy(out->bytes, state->setting_data.bytes, sizeof(out->bytes));
}

// 0x0020818c EtmDataSetBtInquiry
bool EtmDataSetBtInquiry(EtmDataState* state, const EtmBtInquiryEntry* entry) {
    if (!state || !entry) return false;
    const uint8_t idx = entry->bytes[2];
    if (idx >= 30) return false;
    memcpy(state->bt_inquiry[idx].bytes, entry->bytes, sizeof(entry->bytes));
    state->bt_inquiry_count = static_cast<int32_t>(idx) + 1;
    return true;
}

// 0x002081d4 EtmDataGetBtInquiry
int EtmDataGetBtInquiry(const EtmDataState* state, EtmBtInquiryEntry out[30]) {
    if (!state || !out) return 0;
    memcpy(out, state->bt_inquiry, sizeof(state->bt_inquiry));
    return state->bt_inquiry_count;
}

// Helpers for VETMMainPage navigation targets (0x001b1508..0x001b1560).
uint8_t EtmMainTargetScreen(int row) {
    switch (row) {
    case 0: return 0x4e;  // Versions
    case 1: return 0x34;  // Hardware
    case 2: return 0x3d;  // Radio Monitor
    case 3: return 0x3b;  // Media Monitor
    case 4: return 0x3e;  // Software System
    default: return 0;
    }
}

// 0x0020a930..0x0020a9e8 EtmSoftwareTargetScreen
uint8_t EtmSoftwareTargetScreen(int row) {
    switch (row) {
    case 0: return 0x43;  // Power Management
    case 1: return 0x2b;  // Audio Management
    case 2: return 0x37;  // HMI Look and Feel
    case 3: return 0x41;  // Car
    case 4: return 0x45;  // Phone
    case 5: return 0x40;  // Bluetooth
    case 6: return 0x3c;  // Mirrorlink
    case 7: return 0x32;  // Carplay
    case 8: return 0x29;  // Androidauto
    default: return 0;
    }
}

// Helper for VETMMainPage Radio Monitor disable logic (0x001b1a4c / 0x001b1c44).
bool EtmRadioMonitorDisabled(uint8_t audio_mode, uint8_t bt_call_num, int carplay_state) {
    if (bt_call_num != 0) return true;
    if (audio_mode == 9) return true;
    if (audio_mode == 12 && (carplay_state == 3 || carplay_state == 5)) return true;
    return false;
}

// 0x0020a9fc EtmSoftwareRowVisible
bool EtmSoftwareRowVisible(int row, int region_mode, bool ml, bool cp, bool aa) {
    if (row < 0 || row > 8) return false;
    if (row <= 5) return true;
    if (region_mode == 0) return false;
    if (row == 6) return ml;
    if (row == 7) return cp;
    return aa;
}

// 0x0020eb94 EtmFormatSignedToneOffset
void EtmFormatSignedToneOffset(int raw_value, char out[16]) {
    if (!out) return;
    const int delta = raw_value - 9;
    if (delta > 0) snprintf(out, 16, "+%d", delta);
    else snprintf(out, 16, "%d", delta);
}

// 0x00211744 EtmFormatGalaSpeedKmh
void EtmFormatGalaSpeedKmh(uint16_t raw_speed, char out[24]) {
    if (!out) return;
    snprintf(out, 24, "%u km/h", static_cast<unsigned>(raw_speed / 100u));
}

// 0x00211744 EtmFormatMicLevelMv
void EtmFormatMicLevelMv(int32_t mv, char out[24]) {
    if (!out) return;
    snprintf(out, 24, "%dmV", static_cast<int>(mv));
}

// 0x00211744 EtmYesNo
const char* EtmYesNo(uint8_t flag) {
    return flag == 1 ? "Yes" : "No";
}

// 0x002281d8 VETMTunerSpellerPage::inputString (validation predicate)
bool EtmSpellerInputAllowed(const char* current, const char* ch) {
    if (!current || !ch || ch[0] == '\0') return false;
    const size_t len = strlen(current);
    if (len >= 5) return false;
    if (len == 0 && (strcmp(ch, ".") == 0 || strcmp(ch, "0") == 0)) return false;
    const char* dot = strchr(current, '.');
    if (dot) {
        if (strcmp(ch, ".") == 0) return false;
        if (static_cast<int>(len - static_cast<size_t>(dot - current)) > 1) return false;
    }
    return true;
}

static uint16_t ReadLe16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | static_cast<uint16_t>(static_cast<uint16_t>(p[1]) << 8);
}

static void WriteLe16(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v & 0xffu);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xffu);
}

// 0x00226b2c VETMTunerSpellerPage::updateSpeller (range check)
bool EtmValidateSpellerFreq(const char* text, bool is_am, int region_mode,
                            const uint8_t band_limits[kAmfmBandLimitsLen], uint16_t* parsed_out) {
    if (!text || text[0] == '\0') return false;
    if (is_am) {
        uint32_t val = 0;
        for (const char* p = text; *p != '\0'; ++p) {
            if (*p < '0' || *p > '9') return false;
            val = val * 10u + static_cast<uint32_t>(*p - '0');
            if (val > 0xffffu) return false;
        }
        const uint16_t freq = static_cast<uint16_t>(val);
        if (parsed_out) *parsed_out = freq;
        if (region_mode == 2 && band_limits) {
            const uint16_t lo = ReadLe16(band_limits + 4);
            const uint16_t hi = ReadLe16(band_limits + 6);
            const uint8_t step = band_limits[9];
            if (lo == 0 || hi == 0 || lo > hi || step == 0) return false;
            return freq >= lo && freq <= hi && (freq % step) == 0;
        }
        return freq >= 531u && freq <= 1602u && (freq % 9u) == 0;
    }
    // FM: parse decimal MHz with integer arithmetic to avoid IEEE-754 rounding
    // bugs (e.g. 101.1 * 100.0 == 10109.999999999998).
    uint32_t whole = 0;
    uint32_t frac = 0;
    uint32_t frac_digits = 0;
    bool seen_dot = false;
    bool seen_digit = false;
    for (const char* p = text; *p != '\0'; ++p) {
        if (*p == '.') {
            if (seen_dot) return false;
            seen_dot = true;
        } else if (*p >= '0' && *p <= '9') {
            seen_digit = true;
            const uint32_t d = static_cast<uint32_t>(*p - '0');
            if (!seen_dot) {
                whole = whole * 10u + d;
                if (whole > 655u) return false;
            } else if (frac_digits == 0) {
                frac = d * 10u;
                ++frac_digits;
            } else if (frac_digits == 1) {
                frac += d;
                ++frac_digits;
            } else {
                return false;
            }
        } else {
            return false;
        }
    }
    if (!seen_digit) return false;
    const uint32_t scaled = whole * 100u + frac;
    if (scaled > 0xffffu) return false;
    const uint16_t freq = static_cast<uint16_t>(scaled);
    if (parsed_out) *parsed_out = freq;
    if (region_mode == 2 && band_limits) {
        const uint16_t lo = ReadLe16(band_limits + 0);
        const uint16_t hi = ReadLe16(band_limits + 2);
        if (lo == 0 || hi == 0 || lo > hi) return false;
        return freq >= lo && freq <= hi;
    }
    return freq >= 8700u && freq <= 10800u;
}

// 0x0021ae10 EtmSpecialSetupStep: OnLeftButton (OnRightButton at 0x0021aff8)
bool EtmSpecialSetupStep(uint8_t setting[0x1a], int param_id, bool inc, uint8_t* off_station_idx) {
    if (!setting) return false;
    switch (param_id) {
    case 1: // IF Bandwidth selection: 1..15 step 1
        if (inc) {
            if (setting[1] >= 15) return false;
            setting[1] = static_cast<uint8_t>(setting[1] + 1);
            return true;
        }
        if (setting[1] <= 1) return false;
        setting[1] = static_cast<uint8_t>(setting[1] - 1);
        return true;
    case 2: // High-Cut static: 0..12 step 1
        if (inc) {
            if (setting[2] == 0) return false;
            setting[2] = static_cast<uint8_t>(setting[2] - 1);
            return true;
        }
        if (setting[2] >= 12) return false;
        setting[2] = static_cast<uint8_t>(setting[2] + 1);
        return true;
    case 3: { // High-Cut dynamic: table 0..10
        if (!off_station_idx) return false;
        if (inc) {
            if (*off_station_idx >= 10) return false;
            *off_station_idx = static_cast<uint8_t>(*off_station_idx + 1);
            setting[3] = *off_station_idx;
            return true;
        }
        if (*off_station_idx == 0) return false;
        *off_station_idx = static_cast<uint8_t>(*off_station_idx - 1);
        setting[3] = *off_station_idx;
        return true;
    }
    case 4: // Soft mute: 0..20 step 2
        if (inc) {
            if (setting[4] >= 20) return false;
            setting[4] = static_cast<uint8_t>(setting[4] + 2);
            return true;
        }
        if (setting[4] == 0) return false;
        setting[4] = static_cast<uint8_t>(setting[4] - 2);
        return true;
    case 5: { // Off station noise: int8 -40..-10 step 2
        int8_t v = static_cast<int8_t>(setting[5]);
        if (inc) {
            if (v >= -10) return false;
            v = static_cast<int8_t>(v + 2);
            setting[5] = static_cast<uint8_t>(v);
            return true;
        }
        if (v <= -40) return false;
        v = static_cast<int8_t>(v - 2);
        setting[5] = static_cast<uint8_t>(v);
        return true;
    }
    case 6: // -3dB Limiter starting point: 6..20 step 1
        if (inc) {
            if (setting[6] >= 20) return false;
            setting[6] = static_cast<uint8_t>(setting[6] + 1);
            return true;
        }
        if (setting[6] <= 6) return false;
        setting[6] = static_cast<uint8_t>(setting[6] - 1);
        return true;
    case 7: // AGC starting point: 80..110 step 2
        if (inc) {
            if (setting[7] >= 110) return false;
            setting[7] = static_cast<uint8_t>(setting[7] + 2);
            return true;
        }
        if (setting[7] <= 80) return false;
        setting[7] = static_cast<uint8_t>(setting[7] - 2);
        return true;
    case 8: // Mono/Stereo transition: 20..40 step 2
        if (inc) {
            if (setting[8] >= 40) return false;
            setting[8] = static_cast<uint8_t>(setting[8] + 2);
            return true;
        }
        if (setting[8] <= 20) return false;
        setting[8] = static_cast<uint8_t>(setting[8] - 2);
        return true;
    case 9: { // Mono/Stereo Blending timing: u16 LE [10..11], 5..30 step 1
        uint16_t v = ReadLe16(setting + 10);
        if (inc) {
            if (v >= 30) return false;
            WriteLe16(setting + 10, static_cast<uint16_t>(v + 1));
            return true;
        }
        if (v <= 5) return false;
        WriteLe16(setting + 10, static_cast<uint16_t>(v - 1));
        return true;
    }
    case 10: // Q-Level List in: 50..80 step 5
        if (inc) {
            if (setting[12] >= 80) return false;
            setting[12] = static_cast<uint8_t>(setting[12] + 5);
            return true;
        }
        if (setting[12] <= 50) return false;
        setting[12] = static_cast<uint8_t>(setting[12] - 5);
        return true;
    case 11: // Q-Level List out: 20..60 step 5
        if (inc) {
            if (setting[13] >= 60) return false;
            setting[13] = static_cast<uint8_t>(setting[13] + 5);
            return true;
        }
        if (setting[13] <= 20) return false;
        setting[13] = static_cast<uint8_t>(setting[13] - 5);
        return true;
    case 12: // AM acceptance level: 6..32 step 2 (clamp 7->6, 31->32)
        if (inc) {
            if (setting[14] >= 32) return false;
            setting[14] = setting[14] == 31 ? 32 : static_cast<uint8_t>(setting[14] + 2);
            return true;
        }
        if (setting[14] <= 6) return false;
        setting[14] = setting[14] == 7 ? 6 : static_cast<uint8_t>(setting[14] - 2);
        return true;
    case 13: // Noise blanker: 0..100 step 5
        if (inc) {
            if (setting[15] >= 100) return false;
            setting[15] = static_cast<uint8_t>(setting[15] + 5);
            return true;
        }
        if (setting[15] == 0) return false;
        setting[15] = static_cast<uint8_t>(setting[15] - 5);
        return true;
    case 14: // De-emphasis: 50 ('2') <-> 75 ('K')
        if (inc) {
            if (setting[17] != 50) return false;
            setting[17] = 75;
            return true;
        }
        if (setting[17] != 75) return false;
        setting[17] = 50;
        return true;
    default:
        return false;
    }
}

// 0x00224b5c VETMAdjustValuerPage::init_screen (spec table)
bool EtmAdjustLoadSpec(int type, const uint8_t setting[0x1a], EtmAdjustSpec* out) {
    if (!out || (!setting && type != 5)) return false;
    switch (type) {
    case 0:
        out->value = ReadLe16(setting + 18);
        out->min_val = 0;
        out->max_val = 255;
        out->step = 5;
        return true;
    case 1:
        out->value = ReadLe16(setting + 20);
        out->min_val = 250;
        out->max_val = 750;
        out->step = 50;
        return true;
    case 2:
        out->value = setting[22];
        out->min_val = 3;
        out->max_val = 10;
        out->step = 1;
        return true;
    case 3:
        out->value = setting[23];
        out->min_val = 5;
        out->max_val = 15;
        out->step = 1;
        return true;
    case 4:
        out->value = setting[24];
        out->min_val = 5;
        out->max_val = 15;
        out->step = 1;
        return true;
    case 5:
        out->value = 0;
        out->min_val = 1;
        out->max_val = 100;
        out->step = 1;
        return true;
    default:
        return false;
    }
}

// 0x00224a10 VETMAdjustValuerPage::setValue
bool EtmAdjustApplyStep(int type, EtmAdjustSpec* spec, bool inc, uint8_t setting[0x1a]) {
    if (!spec || (!setting && type != 5)) return false;
    const int32_t prev = spec->value;
    if (inc) {
        if (spec->value >= spec->max_val) return false;
        spec->value += spec->step;
        if (spec->value > spec->max_val) spec->value = spec->max_val;
    } else {
        if (spec->value <= spec->min_val) return false;
        spec->value -= spec->step;
        if (spec->value < spec->min_val) spec->value = spec->min_val;
    }
    if (spec->value == prev) return false;
    switch (type) {
    case 0:
        WriteLe16(setting + 18, static_cast<uint16_t>(spec->value));
        return true;
    case 1:
        WriteLe16(setting + 20, static_cast<uint16_t>(spec->value));
        return true;
    case 2:
        setting[22] = static_cast<uint8_t>(spec->value);
        return true;
    case 3:
        setting[23] = static_cast<uint8_t>(spec->value);
        return true;
    case 4:
        setting[24] = static_cast<uint8_t>(spec->value);
        return true;
    case 5:
        return spec->value >= 1 && spec->value <= 100;
    default:
        spec->value = prev;
        return false;
    }
}

// 0x00214bb0 VETMTunerMonitorPage::refreshScreen (CO/ANT/IB helpers)
int EtmRadioMonitorCo(uint8_t b21, uint8_t b22) {
    return static_cast<int>((static_cast<double>(b21) * 0.5 + static_cast<double>(b22) * 0.5) / 24.0);
}

// 0x00214bb0 VETMTunerMonitorPage::refreshScreen (ANT status)
const char* EtmRadioMonitorAnt(uint8_t ant) {
    if (ant == 1 || ant == 2) return "S";
    if (ant == 4) return "A";
    return "O";
}

// 0x00214bb0 VETMTunerMonitorPage::refreshScreen (IF bandwidth table, bounds-guarded)
const char* EtmRadioMonitorIb(bool is_am, uint8_t ib) {
    static const char* const kAmIb[16] = {
        "--", "1.8", "2.2", "3.0", "3.8", "4.6", "5.4", "6.2",
        "7.0", "7.8", "8.6", "9.4", "10.2", "11.0", "12", "13.6",
    };
    static const char* const kFmIb[16] = {
        "55", "72", "89", "106", "123", "140", "157", "174",
        "191", "208", "225", "242", "259", "276", "297", "314",
    };
    if (ib >= 16) ib = 0;
    return is_am ? kAmIb[ib] : kFmIb[ib];
}

// 0x000af200 VAMFMProxy::OnSendItem32Opera (0x1a-byte ETM setting payload)
int EtmBuildItem32Frame(const uint8_t setting[0x1a], uint8_t out[5 + 0x1a]) {
    if (!setting || !out) return 0;
    out[0] = 0x8f;
    out[1] = 0x22;
    out[2] = 0x00;
    out[3] = 0x1b;
    out[4] = 0x32;
    memcpy(out + 5, setting, 0x1a);
    return 5 + 0x1a;
}

// 0x00244998 VETMPowerSpellerPage::updateSpeller
bool EtmValidatePowerSpellerValue(uint8_t type, const char* text, uint16_t* out) {
    if (!text || !out) return false;
    const size_t max_len = (type == 1) ? 4u : 3u;
    size_t len = 0;
    uint32_t val = 0;
    for (const char* p = text; *p; ++p) {
        if (*p < '0' || *p > '9') return false;
        ++len;
        if (len > max_len) return false;
        val = val * 10u + static_cast<uint32_t>(*p - '0');
    }
    if (len == 0) return false;
    uint32_t max_val = 0;
    switch (type) {
    case 1: max_val = 3600u; break;
    case 2: max_val = 30u; break;
    case 3:
    case 4: max_val = 120u; break;
    default: return false;
    }
    if (val < 1u || val > max_val) return false;
    *out = static_cast<uint16_t>(val);
    return true;
}

// 0x002448d8 VETMPowerSpellerPage::OnBtnEnterClicked (0x8f:0x27 timer set)
int EtmBuildPowerTimerSetFrame(uint8_t type, uint16_t value, uint8_t out[7]) {
    if (!out) return 0;
    switch (type) {
    case 1:
        if (value < 1 || value > 3600) return 0;
        out[0] = 0x8f; out[1] = 0x27; out[2] = 0x00; out[3] = 0x03;
        out[4] = 0x0b;
        out[5] = static_cast<uint8_t>(value >> 8);
        out[6] = static_cast<uint8_t>(value & 0xff);
        return 7;
    case 2:
        if (value < 1 || value > 30) return 0;
        out[0] = 0x8f; out[1] = 0x27; out[2] = 0x00; out[3] = 0x02;
        out[4] = 0x15; out[5] = static_cast<uint8_t>(value);
        return 6;
    case 3:
        if (value < 1 || value > 120) return 0;
        out[0] = 0x8f; out[1] = 0x27; out[2] = 0x00; out[3] = 0x02;
        out[4] = 0x17; out[5] = static_cast<uint8_t>(value);
        return 6;
    case 4:
        if (value < 1 || value > 120) return 0;
        out[0] = 0x8f; out[1] = 0x27; out[2] = 0x00; out[3] = 0x02;
        out[4] = 0x0c; out[5] = static_cast<uint8_t>(value);
        return 6;
    default:
        return 0;
    }
}

// 0x002448d8 VETMPowerSpellerPage::OnBtnEnterClicked (0x8f:0x27 timer get)
int EtmBuildPowerTimerGetFrame(uint8_t type, uint8_t out[5]) {
    if (!out) return 0;
    uint8_t op = 0;
    switch (type) {
    case 1: op = 0x0e; break;
    case 2: op = 0x16; break;
    case 3: op = 0x18; break;
    case 4: op = 0x0f; break;
    default: return 0;
    }
    out[0] = 0x8f; out[1] = 0x27; out[2] = 0x00; out[3] = 0x01; out[4] = op;
    return 5;
}

// 0x003a2714 VETMDriveLevelSpellerPage::OnBtnEnterClicked
bool EtmValidateDriveLevel(const char* text, uint8_t* out) {
    if (!text || !out) return false;
    static const char* const kAllowed[6] = {"0", "1", "2", "4", "8", "16"};
    static const uint8_t kValues[6] = {0, 1, 2, 4, 8, 16};
    for (int i = 0; i < 6; ++i) {
        if (strcmp(text, kAllowed[i]) == 0) {
            *out = kValues[i];
            return true;
        }
    }
    return false;
}

// 0x001c54c0 VPSSProxy::OnSendPSSWriteETMAAOption
int EtmBuildAaOptionFrame(uint8_t opt1, uint8_t opt2, uint8_t drive_level, uint8_t out[14]) {
    if (!out) return 0;
    out[0] = 0x8c; out[1] = 0x01; out[2] = 0x00; out[3] = 0x0a;
    out[4] = 0x72; out[5] = 0x61; out[6] = 0x00; out[7] = 0x00;
    out[8] = 0x00; out[9] = 0x00; out[10] = 0x03;
    out[11] = opt1;
    out[12] = opt2;
    out[13] = drive_level;
    return 14;
}

// 0x00245c40 VETMHardwareMainPage::updateDisplayInfo (Gateway Time/Date)
void EtmFormatHardwareTime(uint8_t f0, uint8_t f1, int year, int mon, int mday,
                           int hour, int min, int sec, char out[32]) {
    if (!out) return;
    if (f0 == 0 && f1 == 1) {
        snprintf(out, 32, "%02d:%02d:%02d", hour, min, sec);
    } else if (f0 == 0 && f1 == 0) {
        out[0] = '\0';
    } else if (f0 == 1 && f1 == 0) {
        snprintf(out, 32, "%d/%02d/%02d", year, mon, mday);
    } else {
        snprintf(out, 32, "%02d:%02d /%02d.%02d.%d", hour, min, mday, mon, year);
    }
}

// 0x00228b34 VETMHmiLookFeelPage::isPictureFile
bool EtmIsPictureFilename(const char* name) {
    if (!name || !name[0]) return false;
    const size_t n = strlen(name);
    static const char* const kExts[8] = {
        ".bmp", ".BMP", ".png", ".PNG", ".jpg", ".JPG", ".jpeg", ".JPEG",
    };
    for (int i = 0; i < 8; ++i) {
        const size_t el = strlen(kExts[i]);
        if (n >= el && strcmp(name + (n - el), kExts[i]) == 0) return true;
    }
    return false;
}

// 0x0022b9cc VETMTouchScreenTestPage::IgdtTouchScreenHandler
void EtmFormatTouchCoord(char axis, int32_t coord, char out[24]) {
    if (!out) return;
    snprintf(out, 24, "%c: %d", axis, static_cast<int>(coord));
}

// 0x00232b3c VETMBtDevicesPage::BindDataToItem (also 0x002355d4)
void EtmFormatBtMac(const uint8_t entry[0x90], char out[20]) {
    if (!out) return;
    out[0] = '\0';
    if (!entry) return;
    const uint16_t w4 = static_cast<uint16_t>(entry[4] | (static_cast<uint16_t>(entry[5]) << 8));
    const uint8_t b6 = entry[6];
    const uint32_t w8 = static_cast<uint32_t>(entry[8]) |
                        (static_cast<uint32_t>(entry[9]) << 8) |
                        (static_cast<uint32_t>(entry[10]) << 16) |
                        (static_cast<uint32_t>(entry[11]) << 24);
    char hex[16] = {};
    snprintf(hex, 13, "%04X%02X%06X", static_cast<unsigned>(w4), static_cast<unsigned>(b6),
             static_cast<unsigned>(w8 & 0xffffffu));
    size_t dst = 0;
    for (size_t i = 0; i < 12 && hex[i] != '\0' && dst + 1 < 20; ++i) {
        if (i == 2 || i == 4 || i == 6 || i == 8 || i == 10) {
            out[dst++] = ':';
        }
        out[dst++] = hex[i];
    }
    out[dst] = '\0';
}

// 0x00232b3c VETMBtDevicesPage::BindDataToItem
void EtmFormatBtDeviceLabel(const uint8_t entry[0x90], char out[128]) {
    if (!out) return;
    out[0] = '\0';
    if (!entry) return;
    if (entry[0x10] != '\0') {
        size_t i = 0;
        while (i < 127 && (0x10 + i) < 0x90 && entry[0x10 + i] != '\0') {
            out[i] = static_cast<char>(entry[0x10 + i]);
            ++i;
        }
        out[i] = '\0';
        return;
    }
    EtmFormatBtMac(entry, out);
}

// 0x00230e0c VETMBtErrorLogPage::BindDataToItem
const char* EtmBtErrorLabel(uint8_t is_cfm, uint8_t code) {
    if (is_cfm == 1) return "CFM ERROR";
    switch (code) {
    case 0: return "INIT ERROR";
    case 1: return "SET HFP FAILED";
    case 2: return "SET AVP FAILED";
    case 3: return "SET SPP FAILED";
    case 4: return "SET DUN FAILED";
    case 5: return "SET MODE FAILED";
    default: return "";
    }
}

// 0x00230e0c VETMBtErrorLogPage::BindDataToItem
void EtmFormatBtErrorTimestamp(const uint8_t today_ymd[3], const char* raw_ts, char out[24]) {
    if (!out) return;
    out[0] = '\0';
    if (!raw_ts || !raw_ts[0]) return;
    char today[16] = {};
    if (today_ymd) {
        snprintf(today, sizeof(today), "%04u%02u%02u",
                 static_cast<unsigned>(today_ymd[0]) + 2000u,
                 static_cast<unsigned>(today_ymd[1]),
                 static_cast<unsigned>(today_ymd[2]));
    }
    const size_t n = strlen(raw_ts);
    if (today_ymd && n >= 8 && strncmp(raw_ts, today, 8) == 0) {
        const char* tail = (n >= 6) ? (raw_ts + n - 6) : raw_ts;
        const size_t tn = strlen(tail);
        size_t dst = 0;
        for (size_t i = 0; i < tn && dst + 1 < 24; ++i) {
            if (i == 2 || i == 4) {
                out[dst++] = ':';
            }
            if (dst + 1 < 24) out[dst++] = tail[i];
        }
        out[dst] = '\0';
    } else {
        const size_t dn = n < 8 ? n : 8;
        size_t dst = 0;
        for (size_t i = 0; i < dn && dst + 1 < 24; ++i) {
            if (i == 4 || i == 6) {
                out[dst++] = '/';
            }
            if (dst + 1 < 24) out[dst++] = raw_ts[i];
        }
        out[dst] = '\0';
    }
}

// 0x0022ce84 VETMSwTelMainPage::updateDisplayInfo
// STOCK-QUIRK: preserves stock typo "Not Connnected" (3 n's).
const char* EtmBtTelStatus(bool powered, bool has_paired, bool hfp_connected) {
    if (!powered) return "Not Activated";
    if (!has_paired) return "Activated";
    if (!hfp_connected) return "Not Connnected";
    return "Connected";
}

// 0x0022ce84 VETMSwTelMainPage::updateDisplayInfo
void EtmFormatBtCall1(const uint8_t raw_call[0xf8], char out[128]) {
    if (!out) return;
    out[0] = '\0';
    if (!raw_call) return;
    const char* dir = "Unknown ";
    if (raw_call[0] == 1) dir = "Outgoing ";
    else if (raw_call[0] == 2) dir = "Incoming ";
    const char* st = "";
    switch (raw_call[1]) {
    case 0: st = "Idle"; break;
    case 1: st = "Active"; break;
    case 2: st = "Hold"; break;
    case 3: st = "Dialing"; break;
    case 4: st = "Alerting"; break;
    case 5: st = "Incoming"; break;
    case 6: st = "Waiting"; break;
    case 7: st = "Hold"; break;
    case 8: st = "Unknown"; break;
    default: break;
    }
    char number[64] = {};
    size_t i = 0;
    while (i < sizeof(number) - 1 && (5 + i) < 0xf8 && raw_call[5 + i] != '\0') {
        number[i] = static_cast<char>(raw_call[5 + i]);
        ++i;
    }
    number[i] = '\0';
    snprintf(out, 128, "Call 1:%s%s%s", dir, st, number);
}

// 0x000c5e1c VBTProxy::GetOperatorString
const char* EtmBtOperatorString(bool roaming, uint8_t service, const char* op_name) {
    if (roaming) return "Roaming";
    if (service == 1) return op_name ? op_name : "";
    return "Searching";
}

// 0x0023cc20 VETMSwCarMainPage::updateDisplayInfo
void EtmFormatCarSpeed(uint16_t raw_speed, char out[24]) {
    if (!out) return;
    snprintf(out, 24, "%u km/h", static_cast<unsigned>(raw_speed / 100u));
}

// 0x0023cc20 VETMSwCarMainPage::updateDisplayInfo
void EtmFormatCarBattery(uint16_t tenths_v, char out[24]) {
    if (!out) return;
    snprintf(out, 24, "%u.%u V", static_cast<unsigned>(tenths_v / 10u),
             static_cast<unsigned>(tenths_v % 10u));
}

// 0x0023edb8 VETMMediaMonitorPage::updateDisplayInfo
// STOCK-QUIRK: preserves stock typo "Unreadble" for code 6.
const char* EtmMediaTypeName(uint8_t code) {
    switch (code) {
    case 1: return "CDDA";
    case 2: return "CD ROM";
    case 3: return "File System";
    case 4: return "RCP";
    case 5: return "Empty";
    case 6: return "Unreadble";
    case 7: return "Loading";
    case 8: return "Reloading";
    case 9: return "Unsupport";
    default: return "Unknown";
    }
}

// 0x0023edb8 VETMMediaMonitorPage::updateDisplayInfo
const char* EtmMediaCategoryName(uint8_t code) {
    return code == 1 ? "Audio" : "Unknown";
}

// 0x0023edb8 VETMMediaMonitorPage::updateDisplayInfo
const char* EtmMediaErrorName(uint8_t code) {
    switch (code) {
    case 1: return "No playable files";
    case 2: return "Busy";
    case 3: return "Error";
    case 4: return "Playing";
    case 5: return "Empty";
    case 6: return "Unreadable";
    case 7: return "Copy protected";
    default: return "Unknown";
    }
}

// 0x00240c90 VETMMediaFileInfoPage::updateDisplayInfo
const char* EtmMediaCodecName(uint8_t code) {
    switch (code) {
    case 0: return "CDDA";
    case 1: return "MP3";
    case 2: return "WMA";
    case 3: return "AAC";
    case 4: return "WAVE";
    case 5: return "OGG";
    default: return "Unknown";
    }
}

// 0x00240c90 VETMMediaFileInfoPage::updateDisplayInfo
const char* EtmMediaChannelName(uint8_t code) {
    if (code == 0) return "MONO";
    if (code == 1) return "STEREO";
    return "Unknown";
}

// 0x000d9360 VMediaProxy::RecieveVmfMsg (item 0x21 big-endian fields)
void EtmDecodeMediaRecord(const uint8_t raw[7], uint8_t* dev, uint8_t* codec,
                          uint16_t* samplerate, uint16_t* bitrate, uint8_t* channel) {
    if (!raw) return;
    if (dev) *dev = raw[0];
    if (codec) *codec = raw[1];
    if (samplerate) *samplerate = static_cast<uint16_t>((static_cast<uint16_t>(raw[2]) << 8) | raw[3]);
    if (bitrate) *bitrate = static_cast<uint16_t>((static_cast<uint16_t>(raw[4]) << 8) | raw[5]);
    if (channel) *channel = raw[6];
}

// 0x0039fec0 VETMAndroidAutoMain::GetDriveLevelText
void EtmFormatAaDriveLevelBits(uint8_t mask, char out[6]) {
    if (!out) return;
    out[0] = (mask & 0x10) ? '1' : '0';
    out[1] = (mask & 0x08) ? '1' : '0';
    out[2] = (mask & 0x04) ? '1' : '0';
    out[3] = (mask & 0x02) ? '1' : '0';
    out[4] = (mask & 0x01) ? '1' : '0';
    out[5] = '\0';
}

// VETMMirrorLink_Main::Start (stock 0x0036ea34, outside Ghidra export)
const char* EtmMirrorLinkCertName(uint32_t cert) {
    if (cert == 0) return "CCC_DAP";
    if (cert == 1) return "CTS_DAB";
    return "";
}

// 0x0036ed20 VETMMirrorLink_Main::VETMMirrorLink_Main
bool EtmMirrorLinkShowOptions(int region_mode) {
    return region_mode == 1 || region_mode == 2;
}

// Theme tint selection shared by 0x003a09e8, 0x00388c30, 0x003a3bb4, 0x0036ed20
uint32_t EtmProjectionThemeColor(int region_mode, int platform_type) {
    if (region_mode == 2) {
        return platform_type == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}
