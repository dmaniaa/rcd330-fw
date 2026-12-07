// Stock source: control_logic/mode/amfm/vamfmcmdfilter.cpp
//
// Command filter behind VPrehandleFilter (after VDisplayCmdFilter): AM/FM
// tuner commands (para[0] 0x0c, para[1] the command, para[2] its argument)
// from the notify filters, sent through VAMFMProxy.
//
// Threading: runs where the filter chain runs (VControlTask).
#ifndef RCD330_HMI_CONTROL_LOGIC_MODE_AMFM_VAMFMCMDFILTER_H
#define RCD330_HMI_CONTROL_LOGIC_MODE_AMFM_VAMFMCMDFILTER_H

#include "control_logic/mode/vbasefilter.h"

class VAMFMCmdFilter : public VBaseFilter {
public:
    explicit VAMFMCmdFilter(IFilterActions* actions);

protected:
    virtual FILTER_MSG HandleCmdMsg(const FILTER_MSG& msg);
};

#endif // RCD330_HMI_CONTROL_LOGIC_MODE_AMFM_VAMFMCMDFILTER_H
