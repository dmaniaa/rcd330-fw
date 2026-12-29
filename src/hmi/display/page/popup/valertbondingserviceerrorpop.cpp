// Stock source: display/page/popup/valertbondingserviceerrorpop.cpp
#include "display/page/popup/valertbondingserviceerrorpop.h"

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

const uint8_t kScreen = 0x86;
const uint8_t kSlot = 0x36;
const unsigned kLineTextIds[6] = {0x7ee, 0x7ef, 0x7f0, 0x7f1, 0x7f2, 0x7f3};

} // namespace

unsigned VAlertBondingServiceErrorPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0019ef7c VAlertBondingServiceErrorPop::VAlertBondingServiceErrorPop
VAlertBondingServiceErrorPop::VAlertBondingServiceErrorPop()
    : m_backgroundline(0), m_background(0), m_btnHelp(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401021fd, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401021fe, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x401021ff, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btnOK) {
        if (IgdtTextItem* t = m_btnOK->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    m_btnHelp = ControlCreator::CreateButton(this, kScreen, 0x40102205, 400, 0x39, 0x149, 0x45, 1);
    if (m_btnHelp) {
        if (IgdtTextItem* t = m_btnHelp->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnHelp, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnHelpClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x0019f818 VAlertBondingServiceErrorPop::~VAlertBondingServiceErrorPop
VAlertBondingServiceErrorPop::~VAlertBondingServiceErrorPop() {}

void VAlertBondingServiceErrorPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VAlertBondingServiceErrorPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0019f8f4 VAlertBondingServiceErrorPop::OnOKClicked
bool VAlertBondingServiceErrorPop::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x0019f90c VAlertBondingServiceErrorPop::OnHelpClicked
bool VAlertBondingServiceErrorPop::OnHelpClicked() {
    VDisplayProxy* display = VDisplayProxy::Instance();
    display->ClosePage(kSlot);
    display->ShowPopPage(0x48);
    return true;
}

// 0x0019ecb4 VAlertBondingServiceErrorPop::InitDataToDynamicWare
void VAlertBondingServiceErrorPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x116ee);
    }
    if (m_btnHelp) {
        m_btnHelp->SetVisibility(true);
        m_btnHelp->SetText(0, 0x116df);
    }
    const QByteArray name = VBTProxy::Instance()->GetBTRemoteDevName().toUtf8();
    if (m_lines[0]) m_lines[0]->SetText(name.constData(), 0);
    if (m_lines[1]) m_lines[1]->SetText(0x116fd);
    if (m_lines[2]) m_lines[2]->SetText(0x11791);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 1) {
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnHelp) m_btnHelp->SetY(0x89);
        if (m_btnOK) m_btnOK->SetY(0x89);
    } else {
        if (m_lines[3]) m_lines[3]->SetText(0x1184c);
        if (m_background) m_background->SetSize(800, 0x134);
        if (m_backgroundline) m_backgroundline->SetY(0xb4);
        if (m_btnHelp) m_btnHelp->SetY(0xb1);
        if (m_btnOK) m_btnOK->SetY(0xb1);
    }
}
