// Stock source: display/page/system_setup/vsystempopup_alert_system_climate_error.cpp
#include "display/page/system_setup/vsystempopup_alert_system_climate_error.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x94;
const unsigned kLineTextIds[6] = {0x859, 0x85a, 0x85b, 0x85c, 0x85d, 0x85e};

} // namespace

// Stock 0x00163b54 (no decompile export): hmi_popup_alert_system_climate_error_event_handler.
unsigned VSystemPopupAlertSystemClimateErrorPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x00163d78 VSystemPopupAlertSystemClimateErrorPage::VSystemPopupAlertSystemClimateErrorPage
VSystemPopupAlertSystemClimateErrorPage::VSystemPopupAlertSystemClimateErrorPage()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102289, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010228a, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_background) m_background->SetSize(800, 0xbc);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x4010228b, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnOK) {
        if (IgdtTextItem* txt = m_btnOK->GetTextItem(0)) {
            txt->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
    InitDataToDynamicWare();
}

// 0x00164518 VSystemPopupAlertSystemClimateErrorPage::~VSystemPopupAlertSystemClimateErrorPage
VSystemPopupAlertSystemClimateErrorPage::~VSystemPopupAlertSystemClimateErrorPage() {}

// 0x0016459c VSystemPopupAlertSystemClimateErrorPage::Start
void VSystemPopupAlertSystemClimateErrorPage::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

void VSystemPopupAlertSystemClimateErrorPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001645ec VSystemPopupAlertSystemClimateErrorPage::OnOKClicked
void VSystemPopupAlertSystemClimateErrorPage::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(0x65);
}

// 0x00163b5c VSystemPopupAlertSystemClimateErrorPage::InitDataToDynamicWare
void VSystemPopupAlertSystemClimateErrorPage::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x1aad3);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x1aae2);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1) {
        if (m_background) m_background->SetSize(800, 0xbc);
        if (m_backgroundline) m_backgroundline->SetY(0x3c);
        if (m_btnOK) m_btnOK->SetY(0x39);
        return;
    }
    if (m_lines[1]) m_lines[1]->SetText(0x1ab77);
    if (lang == 4) {
        if (m_lines[2]) m_lines[2]->SetText(0x1abdb);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnOK) m_btnOK->SetY(0x89);
        return;
    }
    if (m_background) m_background->SetSize(800, 0xe4);
    if (m_backgroundline) m_backgroundline->SetY(100);
    if (m_btnOK) m_btnOK->SetY(0x61);
}
