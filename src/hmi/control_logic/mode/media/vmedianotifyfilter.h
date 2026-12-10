// Stock source: control_logic/mode/media/vmedianotifyfilter.cpp
//
// Media device lifecycle (vtable 0x003ef040): VControlTask::
// MediasubsystemNotifyMsg (0x00033fc0) turns opt/media items into
// subsystem 7 notifications. This filter shows / closes the mount and error
// popups and turns device events into source commands for VAudioCmdFilter:
// {1, code} build after a device is ready, {5, code} the same during a call
// or projection, {4, code} remove. Source codes: 3 CD, 4 USB, 5 SD, 6 iPod.
#ifndef RCD330_HMI_CONTROL_LOGIC_MODE_MEDIA_VMEDIANOTIFYFILTER_H
#define RCD330_HMI_CONTROL_LOGIC_MODE_MEDIA_VMEDIANOTIFYFILTER_H

#include "control_logic/mode/vbasefilter.h"

class VMediaNotifyFilter : public VBaseFilter {
public:
    explicit VMediaNotifyFilter(IFilterActions* actions);
    virtual ~VMediaNotifyFilter();

protected:
    virtual FILTER_MSG HandleMediaDevice(const FILTER_MSG& msg);
    virtual FILTER_MSG HandleMediaError(const FILTER_MSG& msg);
    virtual FILTER_MSG HandleMediaReDevice(const FILTER_MSG& msg);
    virtual FILTER_MSG HandleMediaMount(const FILTER_MSG& msg);

private:
    bool IsMirrorLinkShown() const;
    bool IsCarPageUp() const;
    // Source build allowed by the App-Connect region (0x00347498) outside
    // (phone == false) or during a call / projection (phone == true).
    bool SourceBuildAllowed(bool phone, int mode, uint8_t channel) const;
    bool AppleSessionIdle() const;
};

#endif // RCD330_HMI_CONTROL_LOGIC_MODE_MEDIA_VMEDIANOTIFYFILTER_H
