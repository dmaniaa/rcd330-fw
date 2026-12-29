// Stock source: display/page/popup/valerta2dpnotenabledpop.cpp
#include "display/page/popup/valerta2dpnotenabledpop.h"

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

const uint8_t kScreen = 0x80;
const uint8_t kSlot = 0x8c;
const unsigned kLineTextIds[6] = {0x7c4, 0x7c5, 0x7c6, 0x7c7, 0x7c8, 0x7c9};

} // namespace

unsigned VAlertBTA2DPNotEnabledPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00256ba8 VAlertBTA2DPNotEnabledPop::VAlertBTA2DPNotEnabledPop
VAlertBTA2DPNotEnabledPop::VAlertBTA2DPNotEnabledPop()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401021cd, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401021ce, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x401021cf, 0x47, 0x39, 0x292, 0x45, 1);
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

// 0x00257320 VAlertBTA2DPNotEnabledPop::~VAlertBTA2DPNotEnabledPop
VAlertBTA2DPNotEnabledPop::~VAlertBTA2DPNotEnabledPop() {}

// 0x002573a4 VAlertBTA2DPNotEnabledPop::Start
void VAlertBTA2DPNotEnabledPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VAlertBTA2DPNotEnabledPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x002573f4 VAlertBTA2DPNotEnabledPop::OnOKClicked
bool VAlertBTA2DPNotEnabledPop::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x00256b0c VAlertBTA2DPNotEnabledPop::InitDataToDynamicWare
void VAlertBTA2DPNotEnabledPop::InitDataToDynamicWare() {
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x111cc);
        m_btnOK->SetY(0x39);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x1111e);
    if (m_background) m_background->SetSize(800, 0xbc);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
}
