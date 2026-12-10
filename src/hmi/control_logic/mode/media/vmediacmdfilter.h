// Stock source: control_logic/mode/media/vmediacmdfilter.cpp
//
// Command filter behind VPrehandleFilter (vtable 0x003fd0c0): media player
// commands {0x0b, op} from the pages, sent to opt/media through VMediaProxy.
#ifndef RCD330_HMI_CONTROL_LOGIC_MODE_MEDIA_VMEDIACMDFILTER_H
#define RCD330_HMI_CONTROL_LOGIC_MODE_MEDIA_VMEDIACMDFILTER_H

#include "control_logic/mode/vbasefilter.h"

class VMediaCmdFilter : public VBaseFilter {
public:
    explicit VMediaCmdFilter(IFilterActions* actions);
    virtual ~VMediaCmdFilter();

protected:
    virtual FILTER_MSG HandleCmdMsg(const FILTER_MSG& msg);

private:
    // Popup 0x5e (loading / ejecting) unless the car page or popup 0x96
    // keeps the screen; only in power states 3 / 6 or after a remote wake.
    void ShowDiscPopup(bool car_flag);
};

#endif // RCD330_HMI_CONTROL_LOGIC_MODE_MEDIA_VMEDIACMDFILTER_H
