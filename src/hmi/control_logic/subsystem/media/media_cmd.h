// File name is ours; stock name unknown.
#ifndef RCD330_HMI_MEDIA_CMD_H
#define RCD330_HMI_MEDIA_CMD_H
#include <stdint.h>
struct MediaVmfMsg { uint8_t bytes[16]; uint16_t len; };
MediaVmfMsg BuildMediaPlay(uint8_t ballache, uint8_t context, uint8_t flag);
MediaVmfMsg BuildMediaPause(uint8_t ballache, uint8_t context);
MediaVmfMsg BuildMediaIpodPause(uint8_t ballache, uint8_t context, uint8_t release);
MediaVmfMsg BuildMediaFf();
MediaVmfMsg BuildMediaRw();
MediaVmfMsg BuildMediaNext(uint8_t ballache);
MediaVmfMsg BuildMediaPrev(uint8_t ballache);
MediaVmfMsg BuildMediaShuffle(uint8_t mode, uint8_t ballache);
MediaVmfMsg BuildMediaRepeat(uint8_t mode, uint8_t ballache);
MediaVmfMsg BuildMediaBrowsePlay(uint8_t dev, uint8_t ballache);
MediaVmfMsg BuildMediaBrowseShuffle(uint8_t p2,uint8_t p3,uint8_t p4,uint8_t ballache);
MediaVmfMsg BuildMediaBrowseRepeat(uint8_t p2,uint8_t p3,uint8_t p4,uint8_t ballache);
MediaVmfMsg BuildMediaBrowseStart(uint8_t dev,uint8_t p3,uint8_t p4);
MediaVmfMsg BuildMediaBrowseIn(uint8_t dev,uint16_t index,uint8_t type,uint8_t ballache,uint8_t p6);
MediaVmfMsg BuildMediaBrowseUpdate(uint8_t dev,uint16_t start,uint8_t count);
MediaVmfMsg BuildMediaBrowseBack(uint8_t dev,uint8_t p3,uint8_t p4);
MediaVmfMsg BuildMediaUnmount(uint8_t dev);
MediaVmfMsg BuildMediaDirectSeek(uint32_t seconds, uint8_t ballache);
MediaVmfMsg BuildMediaAutoModeScope(bool with_subfolder);
MediaVmfMsg BuildMediaNotifyLanguage(uint8_t lang);
MediaVmfMsg BuildMediaUsbReset();
MediaVmfMsg BuildMediaGetMsg(uint8_t item);
MediaVmfMsg BuildMediaPlayModeNotify(uint8_t mode);
MediaVmfMsg BuildMediaAppConnNotify(uint8_t status);
MediaVmfMsg BuildMediaLoadOrEject();
MediaVmfMsg BuildMediaForceEject();
// Item 1 {0, 0} (0x000d6638).
MediaVmfMsg BuildMediaEject();
// Group 0x2a sub 2 {0x16, 0x03}: the iPod mount popup 0xc9 went away
// (VSystemMediaLoadingPopupPage 0x0015f6a8).
MediaVmfMsg BuildMediaIpodLoadingEnd();
#endif
