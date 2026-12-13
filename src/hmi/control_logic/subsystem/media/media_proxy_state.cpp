// File name is ours; stock name unknown.
#include "control_logic/subsystem/media/media_proxy_state.h"

#include <string.h>

namespace {

const uint8_t kGrpMedia = 0x2a;
const uint8_t kGrpHmiPlayMode = 0x70;
const uint8_t kChannelCd = 3;
const uint8_t kChannelUsb = 5;
const uint8_t kChannelIpod = 6;
const uint8_t kChannelSd = 7;

MediaRxResult Result(bool control, bool display) {
    MediaRxResult r;
    r.forward_control = control;
    r.forward_display = display;
    r.notify_play_mode = false;
    return r;
}

// The +0x10a0 block (0xfd4 bytes): playing / total flags, track number, tags,
// times and names.
void ClearMediaBlock(MediaProxyState* s) {
    s->playing = 0;
    s->position_valid = 0;
    s->track_number = 0;
    memset(&s->tags, 0, sizeof(s->tags));
    memset(&s->names, 0, sizeof(s->names));
    memset(&s->play_time, 0, sizeof(s->play_time));
    s->has_tags = false;
    s->has_names = false;
    s->has_play_time = false;
}

// Mode 1 / 4 part: the two time triples (+0x1a1c, +0x1a28) and strings.
void ClearPlayTime(MediaProxyState* s) {
    memset(&s->play_time, 0, sizeof(s->play_time));
    s->has_play_time = false;
}

// Play states the stock 0x0d branch treats as "playback started".
bool IsStartedPlayMode(uint8_t mode) {
    return mode == 0x40 || mode == 0x41 || mode == 0x50 || mode == 0x51 || mode == 0x60 || mode == 0x70;
}

// Browse screen device (VMediaBrwPage +0x70) -> daemon device id.
int BrowseScreenDevice(uint8_t screen_device) {
    switch (screen_device) {
    case 1: return 1;
    case 2: return 2;
    case 3: return 0;
    case 4: return 3;
    default: return -1;
    }
}

// RecieveVmfMsg (0x000d9360) case 0x17.
void ApplyDeviceRemoved(MediaProxyState* s, const MediaRxContext& ctx, uint8_t device) {
    s->mount_status = 0;
    if (s->playtime_seen && !s->removed_after_playtime) {
        s->removed_after_playtime = 1;
    }
    if (device <= 3) {
        MediaDeviceName& name = s->device_names[device == 3 ? 1 : device];
        memset(&name, 0, sizeof(name));
        memset(s->media_record, 0, sizeof(s->media_record));
    }
    switch (device) {
    case 0:
        s->device_mount_status[0] = 0;
        if (ctx.actual_channel == kChannelCd) MediaProxyClearMediaData(s, 0);
        break;
    case 1:
        // DEVIATION: stock force-closes popup 0x17 here for devices 1 and 3;
        // ours does it on the control thread in
        // VMediaNotifyFilter::HandleMediaReDevice.
        s->device_mount_status[1] = 0;
        // STOCK-QUIRK: stock passes a stale register as the mode; mode 0 is
        // the one that clears this medium's data.
        if (ctx.actual_channel == kChannelUsb) MediaProxyClearMediaData(s, 0);
        break;
    case 2:
        s->mount_path_valid = 0;
        s->mount_path_len = 0;
        memset(s->mount_path, 0, sizeof(s->mount_path));
        s->device_mount_status[2] = 0;
        if (ctx.actual_channel == kChannelSd) MediaProxyClearMediaData(s, 0);
        break;
    case 3:
        s->device_mount_status[3] = 0;
        if (ctx.actual_channel == kChannelIpod) MediaProxyClearMediaData(s, 0);  // STOCK-QUIRK as above
        s->iap_active = 0;
        s->same_file_check = 0;
        break;
    default:
        break;
    }
}

// RecieveVmfMsg (0x000d9360) case 0x0d. Stock also drives VAudioProxy mute / unmute and, on
// the iPod, SetHmiPlayMode here. TODO(phase3d): those audio side effects.
MediaRxResult ApplyPlayMode(MediaProxyState* s, const MediaRxContext& ctx, bool current, const uint8_t* d) {
    if ((d[2] == 1 || d[2] == 2) && d[1] == 0x30) {
        // STOCK-QUIRK: a stop on USB / SD keeps the cached play mode.
        if (current) s->play_started = 0;
        return Result(true, current);
    }
    if (!current) return Result(true, false);
    s->play_mode = d[1];
    if (ctx.ecall_muted) return Result(true, false);
    s->play_started = IsStartedPlayMode(s->play_mode) ? 1 : 0;
    return Result(true, true);
}

// RecieveVmfMsg (0x000d9360) case 0x0b.
MediaRxResult ApplyPlayTime(MediaProxyState* s, const MediaRxContext& ctx, bool current, const uint8_t* d,
                            uint16_t len) {
    s->playtime_seen = s->removed_after_playtime == 0 ? 1 : 0;
    if (!current) return Result(true, false);
    MediaPlayTime pt;
    if (!DecodeMediaPlayTime(d, len, &pt) || !ShouldAcceptMediaPlayTime(&s->ballache, pt)) {
        return Result(false, false);
    }
    const bool ecall_pause = ctx.ecall_muted && s->play_mode == 0x50 &&
                             (!s->ballache || s->ballache == pt.ballache);
    s->play_time = pt;
    s->has_play_time = true;
    s->position_valid = pt.elapsed_seconds != 0 ? 1 : 0;
    s->playing = d[7] == 1 ? 1 : 0;
    if (pt.total_seconds != 0 && ctx.actual_channel == kChannelIpod) s->play_started = 1;
    if (ctx.actual_channel == kChannelCd || ctx.actual_channel == kChannelUsb ||
        ctx.actual_channel == kChannelSd) {
        s->play_started = 1;
    }
    MediaRxResult result = Result(true, true);
    result.pause_for_ecall = ecall_pause;
    return result;
}

// RecieveVmfMsg (0x000d9360) case 0x10.
MediaRxResult ApplyNames(MediaProxyState* s, const MediaRxContext& ctx, bool current, const uint8_t* d,
                         uint16_t len) {
    if (!current) return Result(true, false);
    MediaNameInfo names;
    if (!DecodeMediaNameInfo(d, len, &names)) return Result(false, false);
    // A new iPod track (same-file check armed by item 0x36) resets the tags.
    if (ctx.actual_channel == kChannelIpod && s->same_file_check &&
        (names.file_len != s->names.file_len || memcmp(names.file, s->names.file, names.file_len) != 0)) {
        memset(&s->tags, 0, sizeof(s->tags));
        s->tags.title_len = 1;
        s->tags.album_len = 1;
        s->tags.artist_len = 1;
    }
    s->names = names;
    s->has_names = true;
    return Result(true, true);
}

} // namespace

// Defaults of the stock constructor (0x000d7f74) for the members kept here.
void MediaProxyStateInit(MediaProxyState* s) {
    memset(s, 0, sizeof(*s));
    s->hmi_play_mode = 1;
    s->subfolder_scope = 1;
    s->mount_device = 0xff;
    s->mount_status = 0xff;
}

void MediaProxySetErrorCode(MediaProxyState* s, uint8_t code) {
    s->error_code = code;
    if (s->mount_device == 3) s->error_code_ipod = code;
}

void MediaProxyClearRemovedReady(MediaProxyState* s, uint8_t new_mask) {
    const uint8_t changed = static_cast<uint8_t>(s->device_state ^ new_mask);
    for (int dev = 0; dev < 4; ++dev) {
        const uint8_t bit = static_cast<uint8_t>(1u << dev);
        if ((changed & bit) != 0 && (new_mask & bit) == 0) s->device_ready[dev] = 0;
    }
}

uint8_t MediaFirstAvailableChannel(uint8_t mask, const MediaChannelContext& ctx) {
    if (mask & 0x01) return 3;
    if ((mask & 0x04) && ctx.sd_slot_status != 0) return 7;
    if (mask & 0x02) return 5;
    if (mask & 0x08) return 6;
    if (mask & 0x10) return 4;
    if (mask & 0x20) return ctx.iap_active == 0 ? 8 : 0;
    return 0;
}

bool MediaChannelAvailable(uint8_t channel, uint8_t mask, const MediaChannelContext& ctx) {
    // Table 0x0040804c.
    static const uint8_t kTable[6][2] = {{3, 0x01}, {7, 0x04}, {5, 0x02}, {6, 0x08}, {4, 0x10}, {8, 0x20}};
    bool available = false;
    for (int i = 0; i < 6; ++i) {
        if (kTable[i][0] != channel) continue;
        available = (mask & kTable[i][1]) != 0;
        if (channel == 7) available = available && ctx.sd_slot_status != 0;
    }
    return available;
}

uint8_t MediaNextChannel(uint8_t channel, uint8_t mask, const MediaChannelContext& ctx) {
    uint8_t ch = channel;
    for (int tries = 5; tries > 0; --tries) {
        switch (ch) {
        case 3: ch = 7; break;
        case 4: ch = 3; break;
        case 5:
        case 6: ch = 8; break;
        case 7: ch = (mask & 0x02) ? 5 : 6; break;
        case 8: ch = 4; break;
        default: ch = 0; break;
        }
        if (!MediaChannelAvailable(ch, mask, ctx)) continue;
        // BT under an iAP session with an iPod needs a connected A2DP device.
        if (ch != 8 || ctx.iap_active == 0 || (mask & 0x08) == 0) return ch;
        if (ctx.bt_a2dp_connected != 0) return 8;
    }
    return 0;
}

bool MediaChannelErrorSet(uint8_t channel, const uint8_t* error_type) {
    switch (channel) {
    case 3: return error_type[0] != 0;
    case 5: return error_type[1] != 0;
    case 7: return error_type[2] != 0;
    case 6: return error_type[3] != 0;
    default: return false;
    }
}

void MediaProxyClearMediaData(MediaProxyState* s, int mode) {
    switch (mode) {
    case 0:
        s->ballache = 0;
        s->play_started = 0;
        ClearMediaBlock(s);
        break;
    case 1:
        s->playing = 0;
        ClearPlayTime(s);
        break;
    case 2:
        ClearMediaBlock(s);
        break;
    case 3:
        s->ballache = 0;
        break;
    case 4:
        ClearPlayTime(s);
        break;
    default:
        break;
    }
}

void MediaProxySetDeviceState(MediaProxyState* s, uint8_t mask) {
    s->device_state = mask;
}

// DEVIATION: stock keeps formatted time strings and fixed tag buffers in the
// proxy; ours caches the decoded records and the pages format them.
// DEVIATION: stock forwards replies for a non-current source to the pages,
// which read the proxy's cache; our pages decode the forwarded payload, so
// those replies reach VControlTask only.
MediaRxResult MediaProxyApplyRx(MediaProxyState* s, const MediaRxContext& ctx, uint8_t grp, uint8_t sub,
                                const uint8_t* data, uint16_t len) {
    const MediaRxResult drop = Result(false, false);
    const MediaRxResult forward = Result(true, true);
    if (s == 0 || data == 0) return drop;
    if (grp != kGrpMedia) {
        if (grp == 0x1f || grp == 0x20) {
            if (len != 0 && sub == 8) s->iap_active = 0;
            return drop;
        }
        if (grp != kGrpHmiPlayMode) return drop;
        MediaRxResult r = forward;
        r.notify_play_mode = sub == 2;
        return r;
    }
    if (sub != 2) return (sub == 1 && len == 0) ? drop : forward;
    // Review Focus 1: DecodeMediaMsg enforces the per-item minimum lengths
    // and zero-fills short browse pages.
    MediaDecodedEvent ev;
    if (len == 0 || !DecodeMediaMsg(grp, sub, data, len, &ev)) return drop;
    const uint8_t* d = ev.data;
    const bool current = MediaEventMatchesAudioSource(ev.item, d, len, ctx.audio_mode);
    switch (ev.item) {
    case 0x05:
        if (!current) return Result(true, false);
        s->track_number = (static_cast<uint32_t>(d[1]) << 8) | d[2];
        break;
    case 0x0b:
        return ApplyPlayTime(s, ctx, current, d, len);
    case 0x0d:
        return ApplyPlayMode(s, ctx, current, d);
    case 0x0e:
        if (!current) return Result(true, false);
        s->auto_mode = d[1];
        break;
    case 0x0f:
        if (!current) return Result(true, false);
        if (!DecodeMediaTagInfo(d, len, &s->tags)) return drop;
        s->has_tags = true;
        break;
    case 0x10:
        return ApplyNames(s, ctx, current, d, len);
    case 0x11:
        memcpy(s->browse_path, d + 1, sizeof(s->browse_path));
        s->has_browse_path = true;
        break;
    case 0x12: {
        // DEVIATION: stock reads the browse page's device under no lock on
        // the VMF thread; ours gets the atomic copy (Review Focus 1).
        const int expected = BrowseScreenDevice(ctx.browse_device);
        if (expected >= 0 && (d[1] != expected || d[2] || d[3] || d[4])) return drop;
        memcpy(s->browse_header, d + 1, sizeof(s->browse_header));
        memcpy(s->browse_entries, d + 0x29, sizeof(s->browse_entries));
        s->has_browse_entries = true;
        break;
    }
    case 0x15:
        memcpy(s->version, d + 1, len - 1);
        break;
    case 0x16:
        // Stock drops it while its +0x208a gate (setter 0x000d5a04) is set;
        // nothing in Phase 3b sets the gate.
        break;
    case 0x17:
        ApplyDeviceRemoved(s, ctx, d[1]);
        break;
    case 0x19:
        memcpy(s->play_event, d + 1, sizeof(s->play_event));
        break;
    case 0x1a:
        if (d[1] < 4) s->error_type[d[1]] = d[2];
        break;
    case 0x1b:
        s->mount_device = d[1];
        s->mount_status = d[2];
        if (d[1] < 4) s->device_mount_status[d[1]] = d[2];
        break;
    case 0x1f:
        s->subfolder_scope = d[1] != 0 ? 1 : 0;
        break;
    case 0x20:
        if (AudioChannelMatchesMediaDevice(ctx.audio_mode, d[1]))
            memcpy(s->media_status, d + 1, sizeof(s->media_status));
        break;
    case 0x21:
        if (AudioChannelMatchesMediaDevice(ctx.audio_mode, d[1]))
            memcpy(s->media_record, d + 1, sizeof(s->media_record));
        break;
    case 0x22:
        s->media_value = (d[1] << 8) | d[2];
        break;
    case 0x23:
        if (d[1] == 2) {
            memset(s->mount_path, 0, sizeof(s->mount_path));
            s->mount_path_valid = 1;
            s->mount_path_len = d[2];
            memcpy(s->mount_path, d + 3, d[2]);
        }
        break;
    case 0x24:
        if (d[1] <= 3) {
            MediaDeviceName& name = s->device_names[d[1] == 3 ? 1 : d[1]];
            const unsigned declared = (d[2] << 8) | d[3];
            const unsigned count = declared > 127 ? 127 : declared;
            if (count + 5 > len) return drop;
            memset(&name, 0, sizeof(name));
            name.type = d[1];
            name.length = count < 2 ? 0 : count;
            memcpy(name.bytes, d + 5, count);
            if (d[1] == 3) memcpy(s->ipod_name, name.bytes, sizeof(s->ipod_name));
        }
        break;
    case 0x29:
        // TODO(phase3i): stock also routes the iAP / CarPlay session here
        // (0x0034860c, VBTProxy 0x000bf734).
        s->iap_active = 1;
        break;
    case 0x31:
        s->ipod_browse_lock = d[1];
        s->ipod_seek_lock = d[2];
        break;
    case 0x36:
        if (len < 2) return drop;
        s->same_file_check = d[1] != 0 ? 1 : 0;
        break;
    default:
        // TODO(phase3i): 0x2e, 0x2f, 0x30, 0x34 and 0x35 (CarPlay /
        // phone call state).
        break;
    }
    return forward;
}

uint8_t MediaProxyNextBallache(MediaProxyState* s) {
    if (s->play_started) ++s->ballache;
    return s->ballache;
}

uint8_t MediaProxyNextModeBallache(MediaProxyState* s) {
    if (s->hmi_play_mode == 0 && s->play_started) ++s->ballache;
    return s->ballache;
}

// Mode byte of VMediaProxy::OnShuffleOpera (0x000d7750).
uint8_t MediaShuffleMode(uint8_t auto_mode, uint8_t audio_mode) {
    const bool shuffled = auto_mode == 3 || auto_mode == 4 || auto_mode == 10 || auto_mode == 11;
    if (shuffled) return audio_mode == kChannelIpod ? 9 : 0;
    return audio_mode == kChannelIpod ? 3 : 4;
}

// Mode byte of VMediaProxy::OnRepeatOpera (0x000d78b4).
uint8_t MediaRepeatMode(uint8_t auto_mode, uint8_t audio_mode) {
    if (audio_mode != kChannelIpod) {
        if (auto_mode == 8) return 7;
        if (auto_mode != 7) return 8;
    }
    return 0;
}

// Device byte of VMediaProxy::OnUnmountOpera (0x000d66d4).
uint8_t MediaUnmountDevice(int device) {
    if (device == 1 || device == 2) return static_cast<uint8_t>(device);
    if (device == 4) return 3;
    return 0;
}

int MediaUnmountDoneMessage(int wait_code, bool sd_available, bool usb_available, bool ipod_available) {
    if (wait_code == 2 && !sd_available) return 5;
    if (wait_code == 3 && !usb_available) return 6;
    if (wait_code == 4 && !ipod_available) return 7;
    return 0;
}

uint8_t MediaTakePlayContext(int* context) {
    const uint8_t value = static_cast<uint8_t>(*context);
    *context = 0;
    return value;
}

// Body of 0x000d8a28 (VMediaProxy::GetMediaMountStatus).
uint32_t MediaProxyGetMountStatus(const MediaProxyState* s, int index) {
    // Device index -> (mask bit, daemon device id).
    static const uint8_t kMask[4] = {0x01, 0x08, 0x02, 0x04};
    static const uint8_t kDevice[4] = {0, 3, 1, 2};
    if (index < 0 || index > 3) return 0;
    if ((s->device_state & kMask[index]) == 0) return 0;
    const uint8_t device = kDevice[index];
    return s->error_type[device] == 3 ? 7u : s->device_mount_status[device];
}
