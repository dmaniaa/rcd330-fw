// File name is ours; stock name unknown.
//
// Portable (no Qt, no VMF) part of VMediaProxy: the cached opt/media state the
// stock proxy keeps in its object (offsets below are the stock VMediaProxy
// members) and the state transitions of RecieveVmfMsg (0x000d9360),
// clearMediaData (0x000d7dd8), the availability-mask setter (0x000d70a0) and
// the mode / ballache arithmetic of the TX methods. VMediaProxy performs the
// side effects (forwarding, sending) around these, so host tests can pin the
// state machine.
//
// Daemon device IDs (pData device fields) map to audio channels as in
// VAudioProxy::IsCurrentMediaSource (0x0004ae04): 0 <-> 3, 1 <-> 5, 2 <-> 7,
// 3 <-> 6.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_MEDIA_MEDIA_PROXY_STATE_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_MEDIA_MEDIA_PROXY_STATE_H

#include <stdint.h>

#include "control_logic/subsystem/proxy_decoders.h"

struct MediaDeviceName {
    uint8_t type;
    uint16_t length;
    char bytes[128];                 // up to 127 bytes plus NUL
};

struct MediaProxyState {
    uint8_t version[16];             // +0x13 item 0x15
    uint8_t play_event[14];          // +0xe1c..+0xe39 item 0x19, wire order
    uint8_t media_status[5];         // +0x2074 item 0x20
    uint8_t media_record[7];         // +0x207a item 0x21, wire order
    uint16_t media_value;            // +0x2082 item 0x22
    MediaDeviceName device_names[3]; // CD, USB/iPod (shared), SD
    char ipod_name[128];             // +0x275c, retained across device removal
    uint8_t device_ready[4];         // +0x04..+0x07 by device id: set by HandleMediaDevice
                                     // (0x00044854), cleared when the mask bit goes (0x00033f20)
    uint8_t device_state;            // +0x08 availability mask (GetDeviceState 0x000d7088)
    uint8_t play_mode;               // +0x10 item 0x0d pData[1]
    uint8_t hmi_play_mode;           // +0x11 HMIPlayModeStatusNotifyCmd payload, 1 at boot
    uint8_t auto_mode;               // +0x12 item 0x0e pData[1]
    uint8_t error_code;              // +0x23 popup error code (0x000d8624)
    uint8_t error_type[4];           // +0x24..+0x27 item 0x1a, by device id
    uint8_t mount_device;            // +0x28 item 0x1b pData[1], 0xff at boot
    uint8_t mount_status;            // +0x29 item 0x1b pData[2], 0xff at boot
    uint8_t browse_path[0xa8];       // +0x2c item 0x11
    uint8_t browse_header[0x28];     // +0xd4 item 0x12
    uint8_t browse_entries[0xd20];   // +0xfc item 0x12, 20 entries of 0xa8
    uint8_t mount_path_valid;        // +0xe3c item 0x23 (device 2 only)
    uint8_t mount_path_len;          // +0xe3d
    uint8_t mount_path[0x80];        // +0xe3e
    uint32_t device_mount_status[4]; // by device id: +0x1088, +0x108c, +0x1094, +0x1090
    uint8_t same_file_check;         // +0x1098 item 0x36
    uint8_t playtime_seen;           // +0x1099
    uint8_t removed_after_playtime;  // +0x109a
    uint8_t subfolder_scope;         // +0x109b item 0x1f (m_isSubfolder), 1 at boot
    uint8_t play_started;            // +0x109c gates the m_ballacheIndex increments
    uint8_t ballache;                // +0x109d m_ballacheIndex
    uint8_t error_flag;              // +0x109e the iPod "no files" OK popup is up (0x000d8604 / 0x000d8614)
    uint8_t error_code_ipod;         // +0x109f copy of +0x23 while mount_device is 3
    uint32_t mount_popup_device;     // +0x2084 (0x000d8814 / 0x000d8824)
    uint8_t iap_active;              // +0x2089
    uint8_t source_changed;          // +0x2088 browse source switch
    uint32_t play_mode_button;       // +0x208c last browse play-mode button: 2 Mix, 3 Repeat (0x000d8bdc / 0x000d8bec)
    uint8_t ipod_seek_lock;           // +0x2754 item 0x31 byte 2
    uint8_t ipod_browse_lock;         // +0x2758 item 0x31 byte 1
    uint8_t ipod_loading;            // +0x2761 iPod mount popup up (0x000dc43c / 0x000dc44c)
    // The +0x10a0 block (0xfd4 bytes) that clearMediaData modes 0 / 2 zero.
    uint8_t playing;                 // +0x10a0 item 0x0b pData[7] == 1
    uint8_t position_valid;          // +0x10a1 item 0x0b pData[1..3] != 0
    uint32_t track_number;           // +0x10a8 item 0x05
    MediaTagInfo tags;               // +0x10ac..+0x156b
    MediaNameInfo names;             // +0x1d54 file name, +0x1ee4 folder name
    MediaPlayTime play_time;         // +0x1a1c..+0x1a33 and the two time strings
    // Ours: which caches hold a received reply.
    bool has_tags;
    bool has_names;
    bool has_play_time;
    bool has_browse_path;
    bool has_browse_entries;
};

// Context RecieveVmfMsg reads from VAudioProxy / the browse page.
struct MediaRxContext {
    uint8_t audio_mode;      // VAudioProxy +0x07 (GetAudioMode), for IsCurrentMediaSource
    uint8_t actual_channel;  // VAudioProxy +0x44 (GetActualAudioChannel)
    bool ecall_muted;         // VIP emergency-call mute bit
    uint8_t browse_device;   // VMediaBrwPage (0x4f) source type (+0x70), 0 when inactive
};

// What VMediaProxy does with the message after the state update.
struct MediaRxResult {
    bool forward_control;   // VControlTask::MediasubsystemNotifyMsg (0x00033fc0)
    bool forward_display;   // VDisplayTask media DISPLAY_MSG (0x00063e54)
    bool pause_for_ecall;   // current track was still playing during eCall
    bool notify_play_mode;  // group 0x70 sub 2: HMIPlayModeStatusNotifyCmd
};

// Member defaults of the stock constructor (0x000d7f74).
void MediaProxyStateInit(MediaProxyState* s);
// Body of VMediaProxy::clearMediaData (0x000d7dd8); mode 0..4.
void MediaProxyClearMediaData(MediaProxyState* s, int mode);
// Body of 0x000d70a0 (DEVICE_STATE_RET from VControlTask). TODO(phase3i):
// stock clears mask bit 0x08 for CarPlay / iAP sessions (0x003472b4,
// 0x00347d18).
void MediaProxySetDeviceState(MediaProxyState* s, uint8_t mask);
// State update and routing of RecieveVmfMsg (0x000d9360).
MediaRxResult MediaProxyApplyRx(MediaProxyState* s, const MediaRxContext& ctx, uint8_t grp, uint8_t sub,
                                const uint8_t* data, uint16_t len);

// 0x000d8624: stores the popup error code (+0x23, and +0x109f while the
// mounting device is the iPod).
void MediaProxySetErrorCode(MediaProxyState* s, uint8_t code);
// VControlTask 0x00033f20: clears device_ready for every device whose mask
// bit goes from set to clear.
void MediaProxyClearRemovedReady(MediaProxyState* s, uint8_t new_mask);

// Source selection helpers of the MEDIA hard key. Audio channels: 3 CD,
// 4 AUX, 5 USB, 6 iPod, 7 SD, 8 BT; mask bits 0x01 CD, 0x02 USB, 0x04 SD,
// 0x08 iPod, 0x10 AUX, 0x20 BT (VIPCLNotifyFilter::HandleLPCLHardKeyMedia).
struct MediaChannelContext {
    uint8_t sd_slot_status;     // VPowerProxy +0x17 (PA_OUT_DEV_STS data[1] bits 4..5)
    uint8_t iap_active;         // VMediaProxy +0x2089
    uint8_t bt_a2dp_connected;  // VBTProxy 0x000c2b90
    const uint8_t* error_type;  // VMediaProxy +0x24..+0x27 (4 bytes)
};
// 0x000d7328: first channel of the mask (CD, SD, USB, iPod, AUX, BT), 0 for none.
uint8_t MediaFirstAvailableChannel(uint8_t mask, const MediaChannelContext& ctx);
// 0x000d71b8: the channel's mask bit is set (SD also needs the slot status).
bool MediaChannelAvailable(uint8_t channel, uint8_t mask, const MediaChannelContext& ctx);
// 0x000d7234: next available channel in the cycle CD -> SD -> USB/iPod ->
// BT -> AUX -> CD, at most five steps; 0 for none.
uint8_t MediaNextChannel(uint8_t channel, uint8_t mask, const MediaChannelContext& ctx);
// 0x000d8640: the device of a media channel (3, 5, 7, 6) has an error.
bool MediaChannelErrorSet(uint8_t channel, const uint8_t* error_type);

// Stock TX methods advance m_ballacheIndex only once playback started.
uint8_t MediaProxyNextBallache(MediaProxyState* s);
// OnShuffleOpera / OnRepeatOpera also need hmi_play_mode == 0.
uint8_t MediaProxyNextModeBallache(MediaProxyState* s);
// Shuffle / repeat command mode from the current auto mode and audio mode
// (0x000d7750 / 0x000d78b4).
uint8_t MediaShuffleMode(uint8_t auto_mode, uint8_t audio_mode);
uint8_t MediaRepeatMode(uint8_t auto_mode, uint8_t audio_mode);
// Body of VMediaProxy::GetMediaMountStatus (0x000d8a28). index is the
// VAudioProxy device index (0 CD, 1 iPod, 2 USB, 3 SD; others 0): the
// device's mount status (+0x1088.. by device), 7 while its error type is 3,
// 0 (the mask bit) while the device is absent.
uint32_t MediaProxyGetMountStatus(const MediaProxyState* s, int index);
// OnUnmountOpera (0x000d66d4) device byte: 1 and 2 pass, 4 -> 3, else 0.
uint8_t MediaUnmountDevice(int device);
// VControlTask unmount wait (+0x74: 2 SD, 3 USB, 4 iPod, 0x11 none): the
// popup message (PageManager +0xfc) a device-state update ends it with, 5 /
// 6 / 7 once that device is no longer available, else 0 (keep waiting).
// Name ours; the inline branch of VControlTask::MediasubsystemNotifyMsg
// 0x00033fc0.
int MediaUnmountDoneMessage(int wait_code, bool sd_available, bool usb_available, bool ipod_available);
// Play / pause context byte (VDisplayProxy +0xd8): returns it and leaves
// *context 0, the value both commands store back after sending.
uint8_t MediaTakePlayContext(int* context);

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_MEDIA_MEDIA_PROXY_STATE_H
