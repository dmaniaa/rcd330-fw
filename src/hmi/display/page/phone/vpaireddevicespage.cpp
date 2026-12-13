// Stock source: display/page/phone/vpaireddevicespage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPairedDevicesPage : public PhonePage {
public:
    VPairedDevicesPage();

private:
    virtual void Build(const BtState& state);
};

// 0x0012e76c VPairedDevicesPage::VPairedDevicesPage
VPairedDevicesPage::VPairedDevicesPage() : PhonePage(kPaired) {}

void VPairedDevicesPage::Build(const BtState& state) {
    AddText(28, 22, 700, 58, "Paired devices", true);
    BuildDevices(state);
}

VBasePage* CreateVPairedDevicesPage() { return new VPairedDevicesPage(); }

} // namespace phone
