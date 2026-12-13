// Stock source: display/page/popup/vphonecallextpop.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class vPhoneCallExt : public PhonePage {
public:
    vPhoneCallExt();

private:
    virtual void Build(const BtState& state);
};

// 0x001aed4c vPhoneCallExt::vPhoneCallExt
vPhoneCallExt::vPhoneCallExt() : PhonePage(kEmergency, true) {}

void vPhoneCallExt::Build(const BtState& state) {
    (void)state;
    AddText(150, 148, 500, 56, "Emergency call", true);
    AddText(150, 220, 500, 48, "Bluetooth is paused during the call");
}

VBasePage* CreatevPhoneCallExt() { return new vPhoneCallExt(); }

} // namespace phone
