// Stock source: display/page/popup/vconfirmbtunableconnecta2dp.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VConfirmBTUnableConnectA2dp : public PhonePage {
public:
    VConfirmBTUnableConnectA2dp();

private:
    virtual void Build(const BtState& state);
};

// 0x002be018 VConfirmBTUnableConnectA2dp::VConfirmBTUnableConnectA2dp
VConfirmBTUnableConnectA2dp::VConfirmBTUnableConnectA2dp() : PhonePage(kUnableConnectA2dp, true) {}

void VConfirmBTUnableConnectA2dp::Build(const BtState& state) {
    (void)state;
    AddText(150, 148, 500, 48, "Bluetooth audio unavailable", true);
    AddText(150, 214, 500, 48, "Disconnect the iPod to use Bluetooth audio.");
    AddButton(160, 290, 224, "Dismiss", kBack);
}

VBasePage* CreateVConfirmBTUnableConnectA2dp() { return new VConfirmBTUnableConnectA2dp(); }

} // namespace phone
