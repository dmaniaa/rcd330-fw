// Stock source: display/page/popup/valertdenyrolechangepop.cpp
#include "display/page/popup/valertdenyrolechangepop.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x89;
const uint8_t kSlot = 0x3c;
const unsigned kLineTextIds[6] = {0x804, 0x805, 0x806, 0x807, 0x808, 0x809};

} // namespace

// 0x001ad0cc scr_popup_alert_bt_deny_role_change_present_handler
unsigned VAlertDenyRoleChangePop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001ad644 VAlertDenyRoleChangePop::VAlertDenyRoleChangePop
VAlertDenyRoleChangePop::VAlertDenyRoleChangePop()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010221b, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010221c, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x8c);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x4010221d, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnOK) {
        if (IgdtTextItem* t = m_btnOK->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001addd8 VAlertDenyRoleChangePop::~VAlertDenyRoleChangePop
VAlertDenyRoleChangePop::~VAlertDenyRoleChangePop() {}

// 0x001ade5c VAlertDenyRoleChangePop::Start
void VAlertDenyRoleChangePop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

void VAlertDenyRoleChangePop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001adeac VAlertDenyRoleChangePop::OnOKClicked
bool VAlertDenyRoleChangePop::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

void VAlertDenyRoleChangePop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x11a89);
    }
    const QByteArray name = VBTProxy::Instance()->GetRemoteDeviceName().toUtf8();
    if (m_lines[0]) m_lines[0]->SetText(0x11a98);
    if (m_lines[1]) m_lines[1]->SetText(0x11ab4);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0) {
        if (m_lines[0]) m_lines[0]->SetText(name.constData(), 0);
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnOK) m_btnOK->SetY(0x61);
    } else if (lang == 1 || lang == 2 || lang == 4) {
        if (m_lines[0]) m_lines[0]->SetText(name.constData(), 0);
        if (m_lines[2]) m_lines[2]->SetText(0x11b18);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnOK) m_btnOK->SetY(0x89);
    } else {
        if (m_lines[1]) m_lines[1]->SetText(name.constData(), 0);
        if (m_lines[2]) m_lines[2]->SetText(0x11b18);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnOK) m_btnOK->SetY(0x89);
    }
}
