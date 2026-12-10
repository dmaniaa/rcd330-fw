// Stock source: control_logic/subsystem/media/vmedia_com_def.h
#ifndef RCD330_HMI_VMEDIA_COM_DEF_H
#define RCD330_HMI_VMEDIA_COM_DEF_H
#include <stdint.h>
// Availability bits, distinct from the device IDs carried by daemon replies
// (devices 0 = CD, 1 = USB, 2 = SD, 3 = iPod; see 0x00046ffc / 0x000d8af0).
enum MediaDevice { kMediaDevCd=1,kMediaDevUsb=2,kMediaDevSd=4,kMediaDevIpod=8,kMediaDevAux=16,kMediaDevBt=32 };
// Audio channels; device pairing per 0x0004ae04: 0<->3, 1<->5, 2<->7, 3<->6.
enum MediaAudioChannel { kMediaChannelCd=3,kMediaChannelAux=4,kMediaChannelUsb=5,kMediaChannelIpod=6,kMediaChannelSd=7,kMediaChannelBt=8,kMediaChannelNone=16 };
struct MediaBrowseEntry { uint8_t bytes[0xa8]; };
#endif
