// Stock source: display/page/popup/vclimatefunctionfailure.cpp
#include "display/page/popup/vclimatefunctionfailure.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xa4;
const unsigned kLineTextIds[6] = {0x8e1, 0x8e2, 0x8e3, 0x8e4, 0x8e5, 0x8e6};

} // namespace

// 0x00386f54 hmi_popup_climate_function_failure_event_handler
unsigned vClimateFunctionfailure::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint16_t key = ev->code >> 8;
    const uint16_t act = ev->code & 0x0f;
    if ((act == 4 || act == 5) &&
        (key == 1 || key == 2 || key == 4 || key == 5 || key == 10 ||
         (key == 3 && VPowerProxy::Instance()->GetPlatformType() == 2))) {
        VDisplayProxy::Instance()->ForceClosePage(0xa2);
    }
    return VDisplayProxy::Instance()->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00387150 vClimateFunctionfailure::vClimateFunctionfailure
vClimateFunctionfailure::vClimateFunctionfailure()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102341, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102342, 0x4e, 0x3c, 0x283, 3, 0);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x40102343, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_background) m_background->SetSize(800, 0xe4);
    if (m_backgroundline) m_backgroundline->SetY(100);
    if (m_btnOK) {
        m_btnOK->SetY(0x61);
        if (IgdtTextItem* t = m_btnOK->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x003878dc vClimateFunctionfailure::~vClimateFunctionfailure
vClimateFunctionfailure::~vClimateFunctionfailure() {}

// 0x00387960 vClimateFunctionfailure::Start
void vClimateFunctionfailure::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

void vClimateFunctionfailure::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00386fd4 vClimateFunctionfailure::InitDataToDynamicWare
void vClimateFunctionfailure::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (!m_lines[i]) return;
    }
    if (!m_btnOK || !m_background || !m_backgroundline) return;
    m_lines[0]->SetText(0x657u);
    for (int i = 1; i < 6; ++i) m_lines[i]->SetText("", 0);
    m_background->SetSize(800, 0xbc);
    m_backgroundline->SetY(0x3c);
    m_btnOK->SetY(0x39);
    m_btnOK->SetVisibility(true);
    m_btnOK->SetText(0, 0x645u);
}

// 0x003879b0 vClimateFunctionfailure::OnOKClicked
void vClimateFunctionfailure::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(0xa2);
}
