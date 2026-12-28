// Stock source: control_logic/mode/camera/vcameranotifyfilter.cpp
//
// Handles camera / OPS / RVC boundary notifications (subsystem 0x0b, kind 0x03).
// Phase 3f implements OPS popup (slot 0x0b -> screen 0x1a) and the RVC popup
// boundary (slot 0x0e -> screen 0xdf) without V4L2 video capture or camera
// process ownership (TODO(phase3j): VCameraProxy / VCameraTask video lock).
#ifndef RCD330_HMI_CONTROL_LOGIC_MODE_CAMERA_VCAMERANOTIFYFILTER_H
#define RCD330_HMI_CONTROL_LOGIC_MODE_CAMERA_VCAMERANOTIFYFILTER_H

#include "control_logic/mode/vbasefilter.h"

class VCameraNotifyFilter : public VBaseFilter {
public:
    explicit VCameraNotifyFilter(IFilterActions* actions);

    virtual FILTER_MSG HandleMsg(const FILTER_MSG& msg);

private:
    FILTER_MSG HandleCameraRvc(const FILTER_MSG& msg);
};

#endif // RCD330_HMI_CONTROL_LOGIC_MODE_CAMERA_VCAMERANOTIFYFILTER_H
