// Stock source: display/page/phone/vphonecontactpage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneContactPage : public PhonePage {
public:
    VPhoneContactPage();

private:
    virtual void Build(const BtState& state);
};

// 0x000fa0e8 VPhoneContactPage::VPhoneContactPage
VPhoneContactPage::VPhoneContactPage() : PhonePage(kContacts) {}

void VPhoneContactPage::Build(const BtState& state) {
    AddText(28, 22, 700, 58, "Contacts", true);
    BuildList(state.contacts, "No contacts available");
}

VBasePage* CreateVPhoneContactPage() { return new VPhoneContactPage(); }

} // namespace phone
