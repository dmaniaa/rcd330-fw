// Stock source: display/page/popup/vbtenablea2dppop.cpp
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/page/phone/phonepanel.h"

namespace phone {
namespace {

const uint8_t kSlot = 0x46;

class VBTEnableA2dpPop : public PhonePage {
public:
    VBTEnableA2dpPop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private:
    virtual void Build(const BtState& state);
    virtual void OnPageAction(int argument);

    bool m_enable_pending;
};

// 0x00191b08 VBTEnableA2dpPop::VBTEnableA2dpPop
VBTEnableA2dpPop::VBTEnableA2dpPop() : PhonePage(kBtEnableAudio, true), m_enable_pending(false) {}

void VBTEnableA2dpPop::Build(const BtState& state) {
    (void)state;
    AddText(150, 148, 500, 48, "Bluetooth audio", true);
    AddText(150, 214, 500, 48, m_enable_pending ? "Enabling Bluetooth audio..." :
                                                "Enable Bluetooth audio to connect.");
    AddButton(160, 290, 224, "Cancel", kPageAction);
    if (!m_enable_pending) AddButton(416, 290, 224, "Enable", kPageAction, 1);
}

void VBTEnableA2dpPop::OnPageAction(int argument) {
    if (!argument) {
        VDisplayProxy::Instance()->ForceClosePage(kSlot);
        return;
    }
    // OnSwitchOnClicked (0x00192498) sends A2DP enable via 0x000c5710.
    const uint8_t enable = 1;
    if (!m_enable_pending && VBTProxy::Instance()->SendCommand(BtMakeCommand(0x3c, &enable, 1))) {
        m_enable_pending = true;
        Refresh();
    }
}

void VBTEnableA2dpPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (m_enable_pending && msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) &&
        msg.sub == 0x3e && msg.len >= 4 && msg.data[0] <= 1 && msg.data[1] == 0) {
        VDisplayProxy::Instance()->ForceClosePage(kSlot);
        return;
    }
    PhonePage::OnReceiveMsg(msg);
}

} // namespace

VBasePage* CreateVBTEnableA2dpPop() { return new VBTEnableA2dpPop(); }

} // namespace phone
