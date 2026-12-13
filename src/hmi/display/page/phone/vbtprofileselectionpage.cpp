// Stock source: display/page/phone/vbtprofileselectionpage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VBtProfileSelectionPage : public PhonePage {
public:
    VBtProfileSelectionPage();

private:
    virtual void Build(const BtState& state);
};

// 0x00197d90 VBtProfileSelectionPage::VBtProfileSelectionPage
VBtProfileSelectionPage::VBtProfileSelectionPage() : PhonePage(kProfileSelect) {}

void VBtProfileSelectionPage::Build(const BtState& state) {
    AddText(28, 22, 700, 58, "Connect device", true);
    if (state.remote_device.services & 2) AddButton(40, 104, 720, "Phone", kConnectProfile, 2);
    if (state.remote_device.services & (kBtProfileAvrcp | kBtProfileA2dp)) {
        AddButton(40, 174, 720, "Bluetooth audio", kConnectProfile, kBtProfileAvrcp);
    }
}

VBasePage* CreateVBtProfileSelectionPage() { return new VBtProfileSelectionPage(); }

} // namespace phone
