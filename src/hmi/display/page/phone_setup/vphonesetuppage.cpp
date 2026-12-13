// Stock source: display/page/phone_setup/vphonesetuppage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneSetupPage : public PhonePage {
public:
    VPhoneSetupPage();

private:
    virtual void Build(const BtState& state);
};

// 0x0009ef9c VPhoneSetupPage::VPhoneSetupPage
VPhoneSetupPage::VPhoneSetupPage() : PhonePage(kPhoneSetup) {}

void VPhoneSetupPage::Build(const BtState& state) {
    AddText(28, 22, 700, 58, "Phone settings", true);
    AddButton(40, 104, 720, "Bluetooth settings", kOpen, kBtSetup);
    AddButton(40, 174, 720, "Choose phone", kOpen, kSelectPhone);
    if (state.Connected(kBtProfileHfp)) AddButton(40, 244, 720, "Phone profile", kOpen, kProfile);
}

VBasePage* CreateVPhoneSetupPage() { return new VPhoneSetupPage(); }

} // namespace phone
