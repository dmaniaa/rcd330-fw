// Stock source: display/page/popup/vinfophoneuserconnectpop.cpp
#include "display/page/popup/vinfophoneuserconnectpop.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xc5;
const uint8_t kSlot = 0x30;
const unsigned kLineTextIds[6] = {0x9d4, 0x9d5, 0x9d6, 0x9d7, 0x9d8, 0x9d9};

} // namespace

// 0x0018afa8 scr_popup_info_phone_user_connect_event_handler
unsigned VInfoPhoneUserConnectPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0018b2bc VInfoPhoneUserConnectPop::VInfoPhoneUserConnectPop
VInfoPhoneUserConnectPop::VInfoPhoneUserConnectPop() : m_background(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010251a, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0x82);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x0018ae9c VInfoPhoneUserConnectPop::~VInfoPhoneUserConnectPop
VInfoPhoneUserConnectPop::~VInfoPhoneUserConnectPop() {}

// 0x0018b294 VInfoPhoneUserConnectPop::Start
void VInfoPhoneUserConnectPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VInfoPhoneUserConnectPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0018b05c VInfoPhoneUserConnectPop::InitDataToDynamicWare
void VInfoPhoneUserConnectPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    uint16_t prof = 0;
    QString name;
    VBTProxy::Instance()->GetAbortConnDev(&prof, &name);
    const QByteArray utf8 = name.toUtf8();
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1 || lang == 3) {
        if (m_lines[1]) m_lines[1]->SetText(utf8.constData(), 0);
        if (m_lines[0]) m_lines[0]->SetText(0x15407);
    } else if (lang == 0 || lang == 2 || lang == 4) {
        if (m_lines[0]) m_lines[0]->SetText(utf8.constData(), 0);
        if (m_lines[1]) m_lines[1]->SetText(0x15431);
    }
}
