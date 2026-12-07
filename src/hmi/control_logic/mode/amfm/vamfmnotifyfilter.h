// Stock source: control_logic/mode/amfm/vamfmnotifyfilter.cpp (name inferred
// from 0x000aac60 / 0x000aaad8).
//
// Translates AM/FM 0x3d auto-store state transitions into popup 0x78
// (VTunerAutoStorePage, screen 0xdd) open and close actions.
// Portable: no Qt, VMF or OSAL.
#ifndef RCD330_HMI_CONTROL_LOGIC_MODE_AMFM_VAMFMNOTIFYFILTER_H
#define RCD330_HMI_CONTROL_LOGIC_MODE_AMFM_VAMFMNOTIFYFILTER_H

#include "control_logic/mode/vbasefilter.h"

class VAMFMNotifyFilter : public VBaseFilter {
public:
    explicit VAMFMNotifyFilter(IFilterActions* actions);

protected:
    virtual FILTER_MSG HandleNotifyMsg(const FILTER_MSG& msg);

private:
    uint8_t m_prev_msg_state;  // +0x10: msg.para[14] from the previous notify
};

#endif // RCD330_HMI_CONTROL_LOGIC_MODE_AMFM_VAMFMNOTIFYFILTER_H
