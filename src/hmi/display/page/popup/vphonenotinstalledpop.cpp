// Stock source: display/page/popup/vphonenotinstalledpop.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneNotInstalledPop : public PhonePage {
public:
    VPhoneNotInstalledPop();

private:
    virtual void Build(const BtState& state);
};

// 0x00184ba4 VPhoneNotInstalledPop::VPhoneNotInstalledPop
VPhoneNotInstalledPop::VPhoneNotInstalledPop() : PhonePage(kUnavailable, true) {}

void VPhoneNotInstalledPop::Build(const BtState& state) {
    (void)state;
    AddText(150, 148, 500, 56, "Phone unavailable", true);
    AddText(150, 220, 500, 48, "Bluetooth phone is disabled");
    AddButton(160, 290, 224, "Dismiss", kBack);
}

VBasePage* CreateVPhoneNotInstalledPop() { return new VPhoneNotInstalledPop(); }

} // namespace phone
