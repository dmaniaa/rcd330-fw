// Stock source: display/page/phone_setup/vphonesetupprofilepage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneSetupProfilePage : public PhonePage {
public:
    VPhoneSetupProfilePage();

private:
    virtual void Build(const BtState& state);
};

// 0x00099d1c VPhoneSetupProfilePage::VPhoneSetupProfilePage
VPhoneSetupProfilePage::VPhoneSetupProfilePage() : PhonePage(kProfile) {}

void VPhoneSetupProfilePage::Build(const BtState& state) {
    AddText(28, 22, 700, 58, "Phone profile", true);
    if (!state.Connected(kBtProfileHfp)) {
        AddText(28, 104, 720, 54, "No phone connected");
        return;
    }
    AddButton(40, 104, 720, "Ringtone", kOpen, kRingtone);
    AddCommandButton(40, 174, 720, "Change contact name order", 0x36, state.sort_method ? 0 : 1);
    AddCommandButton(40, 244, 720, "Sync contacts", 0x35, 1);
    AddButton(40, 314, 336, "Edit favorites", kOpen, kFavorites);
    AddButton(424, 314, 336, "Delete profiles", kOpen, kDeleteProfile);
}

VBasePage* CreateVPhoneSetupProfilePage() { return new VPhoneSetupProfilePage(); }

} // namespace phone
