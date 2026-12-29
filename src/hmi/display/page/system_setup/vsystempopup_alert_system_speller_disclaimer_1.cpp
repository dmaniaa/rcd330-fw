// Stock source: display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_1.cpp
#include "display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_1.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x96;
const unsigned kLineTextIds[6] = {0x867, 0x868, 0x869, 0x86a, 0x86b, 0x86c};

} // namespace

// Stock 0x00165dc0 (no decompile export): hmi_popup_alert_system_speller_disclaimer_1_event_handler.
unsigned VSystemPopupAlertSystemSpellerDisclaimer1Page::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x00165f70 VSystemPopupAlertSystemSpellerDisclaimer1Page::VSystemPopupAlertSystemSpellerDisclaimer1Page
VSystemPopupAlertSystemSpellerDisclaimer1Page::VSystemPopupAlertSystemSpellerDisclaimer1Page()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102299, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010229a, 0x4e, 0x3c, 0x283, 3, 0);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x4010229b, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnOK) {
        if (IgdtTextItem* txt = m_btnOK->GetTextItem(0)) {
            txt->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
        m_btnOK->SetText(0, 0x1aad3);
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001665f4 VSystemPopupAlertSystemSpellerDisclaimer1Page::~VSystemPopupAlertSystemSpellerDisclaimer1Page
VSystemPopupAlertSystemSpellerDisclaimer1Page::~VSystemPopupAlertSystemSpellerDisclaimer1Page() {}

// 0x00166678 VSystemPopupAlertSystemSpellerDisclaimer1Page::Start
void VSystemPopupAlertSystemSpellerDisclaimer1Page::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

void VSystemPopupAlertSystemSpellerDisclaimer1Page::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001666c8 VSystemPopupAlertSystemSpellerDisclaimer1Page::OnOKClicked
void VSystemPopupAlertSystemSpellerDisclaimer1Page::OnOKClicked() {
    // TODO(phase3): VKeypadProxy::Instance()->SetIsTouchSpellerDisclaimerOKbtn(true) (0x0020128c).
    VDisplayProxy::Instance()->ClosePage(0x67);
}

// 0x00165dc8 VSystemPopupAlertSystemSpellerDisclaimer1Page::InitDataToDynamicWare
void VSystemPopupAlertSystemSpellerDisclaimer1Page::InitDataToDynamicWare() {
    if (m_lines[0]) m_lines[0]->SetText(0x12bb5);
    const int lang = hmi_wrapper_igdt_get_lang();
    if (lang == 0) {
        if (m_lines[1]) m_lines[1]->SetText(0x12c61);
        if (m_lines[3]) m_lines[3]->SetText("", 0);
    } else if (lang >= 1 && lang <= 4) {
        if (m_lines[1]) m_lines[1]->SetText(0x12c61);
        if (m_lines[2]) m_lines[2]->SetText("", 0);
        if (m_lines[3]) m_lines[3]->SetText("", 0);
    }
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x1aad3);
    }
    if (lang >= 0 && lang <= 4) {
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnOK) m_btnOK->SetY(0x61);
    }
}
