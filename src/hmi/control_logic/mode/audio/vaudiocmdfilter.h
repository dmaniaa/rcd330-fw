// Stock source: control_logic/mode/audio/vaudiocmdfilter.cpp
//
// First command filter behind VPrehandleFilter (vtable 0x003edf50): source
// requests from the notify filters. para[0] is the request (1 source build
// after a device is ready, 2 user selection, 3 primary channel only, 4 source
// removed), para[1] the source code (3 CD, 4 USB, 5 SD, 6 iPod, 0x0b BT,
// 0x0c AUX, 0x11 No-Media; 1 / 2 tuner).
//
// Phase 3b ports the media source codes only. TODO(phase3d): tuner, phone,
// projection and camera codes (para[0] 2 codes 1 / 2 still go through the
// VDisplayCmdFilter stopgap), para[0] 5, the audio priority queue.
#ifndef RCD330_HMI_CONTROL_LOGIC_MODE_AUDIO_VAUDIOCMDFILTER_H
#define RCD330_HMI_CONTROL_LOGIC_MODE_AUDIO_VAUDIOCMDFILTER_H

#include "control_logic/mode/vbasefilter.h"

class VAudioCmdFilter : public VBaseFilter {
public:
    explicit VAudioCmdFilter(IFilterActions* actions);

protected:
    virtual FILTER_MSG HandleCmdMsg(const FILTER_MSG& msg);

private:
    void SelectMediaSource(uint8_t code, uint8_t channel, int actual);
    void BuildMediaSource(uint8_t code, uint8_t channel, int old_mode);
    void RemoveMediaSource(uint8_t code, uint8_t channel, int old_mode, int secondary);
};

// Audio channel of a media source code, 0 for other codes.
uint8_t AudioCmdMediaChannel(uint8_t code);

#endif // RCD330_HMI_CONTROL_LOGIC_MODE_AUDIO_VAUDIOCMDFILTER_H
