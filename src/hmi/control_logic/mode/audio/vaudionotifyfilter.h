// Stock source: control_logic/mode/audio/vaudionotifyfilter.cpp
#ifndef RCD330_HMI_CONTROL_LOGIC_MODE_AUDIO_VAUDIONOTIFYFILTER_H
#define RCD330_HMI_CONTROL_LOGIC_MODE_AUDIO_VAUDIONOTIFYFILTER_H

#include "control_logic/mode/vbasefilter.h"

class VAudioNotifyFilter : public VBaseFilter {
public:
    explicit VAudioNotifyFilter(IFilterActions* actions);

protected:
    virtual FILTER_MSG HandleNotifyMsg(const FILTER_MSG& msg);

private:
    FILTER_MSG HandleDisplaySystem(const FILTER_MSG& msg);
    FILTER_MSG HandleAudioChannel(const FILTER_MSG& msg);
};

#endif // RCD330_HMI_CONTROL_LOGIC_MODE_AUDIO_VAUDIONOTIFYFILTER_H
