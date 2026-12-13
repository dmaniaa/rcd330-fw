// Stock source: display/page/phone/vphonesetupselection.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneSetupSelection : public PhonePage {
public:
    VPhoneSetupSelection();

private:
    virtual void Build(const BtState& state);
};

// 0x00199e18 VPhoneSetupSelection::VPhoneSetupSelection
VPhoneSetupSelection::VPhoneSetupSelection() : PhonePage(kSelectPhone) {}

void VPhoneSetupSelection::Build(const BtState& state) {
    AddText(28, 22, 700, 58, "Choose phone", true);
    BuildDevices(state);
}

VBasePage* CreateVPhoneSetupSelection() { return new VPhoneSetupSelection(); }

} // namespace phone
