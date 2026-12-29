// Stock source: display/page/popup/vclimatesetupnotavailable.cpp
#include "display/page/popup/vclimatesetupnotavailable.h"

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

const uint8_t kScreen = 0xa6;
const unsigned kLineTextIds[6] = {0x8f9, 0x8fa, 0x8fb, 0x8fc, 0x8fd, 0x8fe};

} // namespace

// 0x003879fc hmi_popup_climate_setup_not_available_event_handler
unsigned vClimateSetUpNotAvailable::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint16_t key = ev->code >> 8;
    const uint16_t act = ev->code & 0x0f;
    if ((act == 4 || act == 5) &&
        (key == 1 || key == 2 || key == 4 || key == 5 ||
         (key == 3 && VPowerProxy::Instance()->GetPlatformType() == 2))) {
        VDisplayProxy::Instance()->ForceClosePage(0xa3);
    }
    return VDisplayProxy::Instance()->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00387ce4 vClimateSetUpNotAvailable::vClimateSetUpNotAvailable
vClimateSetUpNotAvailable::vClimateSetUpNotAvailable()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401023c3, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401023c4, 0x4e, 0x3c, 0x283, 3, 0);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x401023c5, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_background) m_background->SetSize(800, 0xbc);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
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

// 0x0038845c vClimateSetUpNotAvailable::~vClimateSetUpNotAvailable
vClimateSetUpNotAvailable::~vClimateSetUpNotAvailable() {}

// 0x003884e0 vClimateSetUpNotAvailable::Start
void vClimateSetUpNotAvailable::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

void vClimateSetUpNotAvailable::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00387a78 vClimateSetUpNotAvailable::InitDataToDynamicWare
void vClimateSetUpNotAvailable::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (!m_lines[i]) return;
        m_lines[i]->SetText("", 0);
    }
    if (!m_btnOK || !m_background || !m_backgroundline) return;
    m_lines[0]->SetText(0x1dc6fu);
    m_btnOK->SetVisibility(true);
    m_btnOK->SetText(0, 0x645u);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1) {
        m_background->SetSize(800, 0xbc);
        m_backgroundline->SetY(0x3c);
        m_btnOK->SetY(0x39);
    } else if (lang == 3) {
        m_lines[1]->SetText(0x1dca2u);
        m_background->SetSize(800, 0xe4);
        m_backgroundline->SetY(100);
        m_btnOK->SetY(0x61);
    } else {
        m_lines[1]->SetText(0x1dca2u);
        m_lines[2]->SetText(0x1dcd3u);
        m_background->SetSize(800, 0x10c);
        m_backgroundline->SetY(0x8c);
        m_btnOK->SetY(0x89);
    }
}

// 0x00388530 vClimateSetUpNotAvailable::OnOKClicked
void vClimateSetUpNotAvailable::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(0xa3);
}
