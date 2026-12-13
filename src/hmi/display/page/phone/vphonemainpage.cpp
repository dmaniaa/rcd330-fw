// Stock source: display/page/phone/vphonemainpage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneMainPage : public PhonePage {
public:
    VPhoneMainPage();

private:
    virtual void Build(const BtState& state);
};

// 0x000824e0 VPhoneMainPage::VPhoneMainPage
VPhoneMainPage::VPhoneMainPage() : PhonePage(kPhone) {}

void VPhoneMainPage::Build(const BtState& state) {
    AddText(28, 26, 700, 58, "Phone", true);
    if (state.CurrentCall()) {
        BuildCall(state, false);
        return;
    }
    const BtDevice* device = state.Connected(kBtProfileHfp);
    if (!device) {
        AddText(28, 110, 630, 48, state.powered ? "No phone connected" : "Bluetooth is off");
        AddButton(40, 186, 330, state.powered ? "Find a phone" : "Bluetooth settings",
                  kOpen, state.powered ? (state.paired.empty() ? kSearch : kSelectPhone) : kBtSetup);
    } else {
        AddText(28, 110, 630, 48, DeviceText(device->name));
        AddButton(40, 186, 223, "Keypad", kOpen, kDial);
        AddButton(288, 186, 223, "Contacts", kOpen, state.contacts_received ? kContacts : kContactsLoading);
        AddButton(536, 186, 223, "Recent calls", kOpen, state.recent_received ? kRecent : kRecentLoading);
        AddCommandButton(40, 260, 223, "Voice dial", 0x25);
    }
    AddButton(556, 394, 204, "Phone settings", kOpen, kPhoneSetup);
}

VBasePage* CreateVPhoneMainPage() { return new VPhoneMainPage(); }

} // namespace phone
