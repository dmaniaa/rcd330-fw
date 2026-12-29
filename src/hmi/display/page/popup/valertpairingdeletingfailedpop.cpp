// Stock source: display/page/popup/valertpairingdeletingfailedpop.cpp
#include "display/page/popup/valertpairingdeletingfailedpop.h"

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

const uint8_t kScreen = 0x8b;
const uint8_t kSlot = 0x3f;
const unsigned kLineTextIds[6] = {0x812, 0x813, 0x814, 0x815, 0x816, 0x817};

} // namespace

// 0x001a670c scr_popup_alert_bt_pairing_deleting_failed_present_handler
unsigned VAlertPairingDeletingFailedPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001a6c08 VAlertPairingDeletingFailedPop::VAlertPairingDeletingFailedPop
VAlertPairingDeletingFailedPop::VAlertPairingDeletingFailedPop()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010222b, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010222c, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x4010222d, 0x47, 0x39, 0x292, 0x45, 1);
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

// 0x001a73a8 VAlertPairingDeletingFailedPop::~VAlertPairingDeletingFailedPop
VAlertPairingDeletingFailedPop::~VAlertPairingDeletingFailedPop() {}

// 0x001a742c VAlertPairingDeletingFailedPop::Start
void VAlertPairingDeletingFailedPop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

void VAlertPairingDeletingFailedPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001a747c VAlertPairingDeletingFailedPop::OnOKClicked
bool VAlertPairingDeletingFailedPop::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

void VAlertPairingDeletingFailedPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x11e0a);
    }
    const QByteArray name = VBTProxy::Instance()->GetRemoteDeviceName().toUtf8();
    if (m_lines[0]) m_lines[0]->SetText(name.constData(), 0);
    if (m_lines[1]) m_lines[1]->SetText(0x11e19);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 1) {
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnOK) m_btnOK->SetY(0x61);
    } else {
        if (m_lines[2]) m_lines[2]->SetText(0x11e73);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnOK) m_btnOK->SetY(0x89);
    }
}
