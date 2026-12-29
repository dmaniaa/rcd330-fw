// Stock source: display/page/popup/vinfobatterywarningpop.cpp
#include "display/page/popup/vinfobatterywarningpop.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xc0;
const uint8_t kSlot = 0x4e;
const unsigned kLineTextIds[6] = {0x9b5, 0x9b6, 0x9b7, 0x9b8, 0x9b9, 0x9ba};

} // namespace

// 0x001ab700 scr_popup_info_bt_battery_warning_event_handler
unsigned VInfoBatteryWarnPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if ((state == 4 || state == 5) &&
        (key == 1 || key == 2 || key == 3 || key == 4 || key == 5 || key == 10)) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001ab8b0 VInfoBatteryWarnPop::VInfoBatteryWarnPop
VInfoBatteryWarnPop::VInfoBatteryWarnPop() : m_background(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010250e, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0x82);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001ab4ac VInfoBatteryWarnPop::~VInfoBatteryWarnPop
VInfoBatteryWarnPop::~VInfoBatteryWarnPop() {}

// 0x001ab888 VInfoBatteryWarnPop::Start
void VInfoBatteryWarnPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VInfoBatteryWarnPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001ab818 VInfoBatteryWarnPop::ReceiveMsg
void VInfoBatteryWarnPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt || (msg.grp != 0x1f && msg.grp != 0x20)) return;
    if (msg.sub == 7) {
        if (IsActive()) InitDataToDynamicWare();
    } else if (msg.sub == 8) {
        if (VBTProxy::Instance()->GetHfpConnectState() == 0) {
            VDisplayProxy::Instance()->ForceClosePage(kSlot);
        }
    }
}

// 0x001ab53c VInfoBatteryWarnPop::TouchScreenEvent
void VInfoBatteryWarnPop::TouchScreenHandler(int32_t x, int32_t y, int raw_type) {
    (void)x;
    (void)y;
    if (raw_type == 5 && IsActive()) {
        VDisplayProxy::Instance()->ForceClosePage(kSlot);
    }
}

// 0x001ab7cc VInfoBatteryWarnPop::InitDataToDynamicWare
void VInfoBatteryWarnPop::InitDataToDynamicWare() {
    for (int i = 1; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_lines[1]) m_lines[1]->SetText(0x14aac);
    const QByteArray name = VBTProxy::Instance()->GetHfpConnectedDevName().toUtf8();
    if (m_lines[0]) m_lines[0]->SetText(name.constData(), 0);
}
