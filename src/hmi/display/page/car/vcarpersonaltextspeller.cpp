// Stock source: display/page/car/vcarpersonaltextspeller.cpp
#include "display/page/car/vcarpersonaltextspeller.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/igdt/extend/igdt_wrapper.h"

// 0x003924e4 VCarPersonalTextSpeller::VCarPersonalTextSpeller
VCarPersonalTextSpeller::VCarPersonalTextSpeller() {
    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    hmi_wrapper_igdt_set_color(0x4210129a, accent);
    hmi_wrapper_igdt_set_color(0x4210129b, accent);
    hmi_wrapper_igdt_set_color(0x4210129c, accent);
}

// 0x00392604 VCarPersonalTextSpeller::~VCarPersonalTextSpeller
VCarPersonalTextSpeller::~VCarPersonalTextSpeller() {}
