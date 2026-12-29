// Stock source: display/page/popup/vinfofpaavailable.cpp
#include "display/page/popup/vinfofpaavailable.h"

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

const uint8_t kScreen = 0xc4;
const unsigned kLineTextIds[6] = {0x9cd, 0x9ce, 0x9cf, 0x9d0, 0x9d1, 0x9d2};

} // namespace

// 0x003a5480 hmi_popup_info_fpa_available_event_handler
unsigned vInfoFpaAvailable::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint16_t key = ev->code >> 8;
    const uint16_t act = ev->code & 0x0f;
    if ((act == 4 || act == 5) &&
        (key == 1 || key == 2 || key == 4 || key == 5 ||
         (key == 3 && VPowerProxy::Instance()->GetPlatformType() == 2))) {
        VDisplayProxy::Instance()->ForceClosePage(0xaa);
    }
    return VDisplayProxy::Instance()->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x003a5be4 vInfoFpaAvailable::vInfoFpaAvailable
vInfoFpaAvailable::vInfoFpaAvailable() : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102512, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102513, 0x4e, 0x3c, 0x283, 3, 0);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x40102514, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_background) m_background->SetSize(800, 0xbc);
    if (m_backgroundline) m_backgroundline->SetRelY(0x3c);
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

// 0x003a60a4 vInfoFpaAvailable::~vInfoFpaAvailable
vInfoFpaAvailable::~vInfoFpaAvailable() {}

// 0x003a6128 vInfoFpaAvailable::Start
void vInfoFpaAvailable::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void vInfoFpaAvailable::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x003a54fc vInfoFpaAvailable::InitDataToDynamicWare
void vInfoFpaAvailable::InitDataToDynamicWare() {
    if (m_lines[0]) m_lines[0]->SetText(0x152d4u);
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x152c5u);
    }
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1) {
        if (m_lines[1]) m_lines[1]->SetText("", 0);
        if (m_lines[2]) m_lines[2]->SetText("", 0);
        if (m_background) m_background->SetSize(800, 0xbc);
        if (m_backgroundline) m_backgroundline->SetRelY(0x3c);
        if (m_btnOK) m_btnOK->SetRelY(0x39);
    } else if (lang == 2 || lang == 3) {
        if (m_lines[1]) m_lines[1]->SetText(0x15377u);
        if (m_lines[2]) m_lines[2]->SetText("", 0);
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetRelY(100);
        if (m_btnOK) m_btnOK->SetRelY(0x61);
    } else {
        if (m_lines[1]) m_lines[1]->SetText(0x15377u);
        if (m_lines[2]) m_lines[2]->SetText(0x153d7u);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetRelY(0x8c);
        if (m_btnOK) m_btnOK->SetRelY(0x89);
    }
}

// 0x003a6174 vInfoFpaAvailable::OnOKClicked
void vInfoFpaAvailable::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(0xaa);
}
