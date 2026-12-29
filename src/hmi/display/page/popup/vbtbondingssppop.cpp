// Stock source: display/page/popup/vbtbondingssppop.cpp
#include "display/page/popup/vbtbondingssppop.h"

#include <string>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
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

const uint8_t kScreen = 0x75;
const uint8_t kSlot = 0x43;
const unsigned kLineTextIds[6] = {0x781, 0x782, 0x783, 0x784, 0x785, 0x786};

} // namespace

// Stock scr_popup_confirm_bt_bonding_ssp_event_handler.
unsigned VBTBondingSSPPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        VBTProxy::Instance()->ConfirmPair(false);
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0012a7fc VBTBondingSSPPop::VBTBondingSSPPop
VBTBondingSSPPop::VBTBondingSSPPop()
    : m_backgroundline(0), m_background(0), m_btnConfirm(0), m_btnCancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102188, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102189, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x4010218a, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btnConfirm = ControlCreator::CreateButton(this, kScreen, 0x40102190, 400, 0x39, 0x149, 0x45, 1);
    if (m_btnConfirm) {
        if (IgdtTextItem* t = m_btnConfirm->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnConfirm, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnConfirmClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x0012b0b8 VBTBondingSSPPop::~VBTBondingSSPPop
VBTBondingSSPPop::~VBTBondingSSPPop() {}

// 0x0012b13c VBTBondingSSPPop::Start
void VBTBondingSSPPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VBTBondingSSPPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0012b18c VBTBondingSSPPop::OnCancelClicked
bool VBTBondingSSPPop::OnCancelClicked() {
    VBTProxy::Instance()->ConfirmPair(false);
    VDisplayProxy* disp = VDisplayProxy::Instance();
    disp->ClosePage(kSlot);
    disp->ShowPopPage(0x3a);
    return true;
}

// 0x0012b1b8 VBTBondingSSPPop::OnConfirmClicked
bool VBTBondingSSPPop::OnConfirmClicked() {
    VDisplayProxy* disp = VDisplayProxy::Instance();
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2 &&
        VPowerProxy::Instance()->GetPlatformType() == 1 &&
        VPowerProxy::Instance()->GetECallMuteStatus()) {
        VBTProxy::Instance()->ConfirmPair(false);
        disp->ClosePage(kSlot);
        disp->ShowPopPage(0xa4);
        return true;
    }
    VBTProxy::Instance()->ConfirmPair(true);
    disp->ClosePage(kSlot);
    disp->ShowPopPage(0x54);
    return true;
}

// 0x0012a00c VBTBondingSSPPop::InitDataToDynamicWare
void VBTBondingSSPPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x1618d);
    }
    if (m_btnConfirm) {
        m_btnConfirm->SetVisibility(true);
        m_btnConfirm->SetText(0, 0x1619c);
    }
    if (m_background) m_background->SetSize(800, 0x134);
    if (m_backgroundline) m_backgroundline->SetY(0xb4);
    if (m_btnConfirm) m_btnConfirm->SetY(0xb1);
    if (m_btnCancel) m_btnCancel->SetY(0xb1);

    const QByteArray name = VBTProxy::Instance()->GetRemoteDeviceName().toUtf8();
    const std::string name_q = std::string(name.constData()) + "?";
    const QByteArray pin = VBTProxy::Instance()->GetPasskeyString().toUtf8();
    if (VDisplayProxy::Instance()->GetLanguage() == 1) {
        if (m_lines[0]) m_lines[0]->SetText(pin.constData(), 0);
        if (m_lines[1]) m_lines[1]->SetText(0x12fd5);
        if (m_lines[2]) m_lines[2]->SetText(name.constData(), 0);
        if (m_lines[3]) m_lines[3]->SetText(0x13056);
    } else {
        if (m_lines[0]) m_lines[0]->SetText(0x12f7b);
        if (m_lines[1]) m_lines[1]->SetText(pin.constData(), 0);
        if (m_lines[2]) m_lines[2]->SetText(0x12ff3);
        if (m_lines[3]) m_lines[3]->SetText(name_q.c_str(), 0);
    }
}
