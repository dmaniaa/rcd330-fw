// Stock source: control_logic/mode/audio/vaudionotifyfilter.cpp
#include "control_logic/mode/audio/vaudionotifyfilter.h"

// 0x00040e18 VAudioNotifyFilter::VAudioNotifyFilter
VAudioNotifyFilter::VAudioNotifyFilter(IFilterActions* actions) : VBaseFilter(actions) {}

FILTER_MSG VAudioNotifyFilter::HandleNotifyMsg(const FILTER_MSG& msg) {
    // Slots 21 and 48 of vtable 0x003ee0e0.
    if (msg.para[1] == 1) {
        if (msg.para[0] == 3) return HandleDisplaySystem(msg);
        if (msg.para[0] == 9) return HandleAudioChannel(msg);
    }
    return VBaseFilter::HandleNotifyMsg(msg);
}

// 0x00040d4c VAudioNotifyFilter::HandleDisplaySystem
FILTER_MSG VAudioNotifyFilter::HandleDisplaySystem(const FILTER_MSG& msg) {
    FilterLog("control_logic/mode/audio/vaudionotifyfilter.cpp", "HandleDisplaySystem", 0x45,
              " ==== HMI ==== INFO: VAudioNotifyFilter::HandleDisplaySystem::DISPLAY_SYSTEM_BOOT");
    return msg;
}

// 0x00040d04 VAudioNotifyFilter::HandleAudioChannel
FILTER_MSG VAudioNotifyFilter::HandleAudioChannel(const FILTER_MSG& msg) {
    // Stock discards the results of both pure getters (+7 current, +8 target).
    return msg;
}
