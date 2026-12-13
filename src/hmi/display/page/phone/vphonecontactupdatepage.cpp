// Stock source: display/page/phone/vphonecontactupdatepage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneContactUpdatePage : public PhonePage {
public:
    VPhoneContactUpdatePage();

private:
    virtual void Build(const BtState& state);
};

// 0x002139a8 VPhoneContactUpdatePage::VPhoneContactUpdatePage
VPhoneContactUpdatePage::VPhoneContactUpdatePage() : PhonePage(kContactsLoading) {}

void VPhoneContactUpdatePage::Build(const BtState& state) {
    (void)state;
    AddText(28, 22, 700, 58, "Contacts", true);
    AddText(28, 110, 700, 48, "Loading contacts");
}

VBasePage* CreateVPhoneContactUpdatePage() { return new VPhoneContactUpdatePage(); }

} // namespace phone
