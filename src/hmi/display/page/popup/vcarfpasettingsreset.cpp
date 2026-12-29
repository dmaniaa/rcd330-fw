// Stock source: display/page/popup/vcarfpasettingsreset.cpp
#include "display/page/popup/vcarfpasettingsreset.h"

#include "control_logic/subsystem/bap/vbapproxy.h"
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

const uint8_t kScreen = 0xb4;
const unsigned kLineTextIds[6] = {0x965, 0x966, 0x967, 0x968, 0x969, 0x96a};

} // namespace

// 0x003ab074 hmi_popup_confirm_fpa_settings_reset_event_handler
unsigned VConfirmFpaSettingsResetPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint16_t key = ev->code >> 8;
    const uint16_t act = ev->code & 0x0f;
    if ((act == 4 || act == 5) &&
        (key == 1 || key == 2 || key == 4 || key == 5 ||
         (key == 3 && VPowerProxy::Instance()->GetPlatformType() == 2))) {
        VDisplayProxy::Instance()->ForceClosePage(0xb1);
    }
    return VDisplayProxy::Instance()->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x003ab3f0 VConfirmFpaSettingsResetPop::VConfirmFpaSettingsResetPop
VConfirmFpaSettingsResetPop::VConfirmFpaSettingsResetPop()
    : m_backgroundline(0), m_background(0), m_btnConfirm(0), m_btnCancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102471, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102472, 0x4e, 0x3c, 0x283, 3, 0);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x40102474, 0x47, 0x39, 0x149, 0x45, 1);
    m_btnConfirm = ControlCreator::CreateButton(this, kScreen, 0x4010247a, 400, 0x39, 0x149, 0x45, 1);
    if (m_background) m_background->SetSize(800, 0x10c);
    if (m_btnCancel) {
        if (!m_btnCancel->GetTextItemCount()) m_btnCancel->AddTextItem(new IgdtTextItem(0x96b));
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    if (m_btnConfirm) {
        if (!m_btnConfirm->GetTextItemCount()) m_btnConfirm->AddTextItem(new IgdtTextItem(0x96c));
        if (IgdtTextItem* t = m_btnConfirm->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnConfirm, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnConfirmClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x003ab8f0 VConfirmFpaSettingsResetPop::~VConfirmFpaSettingsResetPop
VConfirmFpaSettingsResetPop::~VConfirmFpaSettingsResetPop() {}

// 0x003ab974 VConfirmFpaSettingsResetPop::Start
void VConfirmFpaSettingsResetPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VConfirmFpaSettingsResetPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x003ab0f0 VConfirmFpaSettingsResetPop::InitDataToDynamicWare
void VConfirmFpaSettingsResetPop::InitDataToDynamicWare() {
    if (!m_lines[0] || !m_lines[1] || !m_lines[2] || !m_btnConfirm || !m_btnCancel ||
        !m_background || !m_backgroundline) {
        return;
    }
    m_btnCancel->SetVisibility(true);
    m_btnConfirm->SetVisibility(true);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1 || lang == 3) {
        m_lines[0]->SetText(0x3f80u);
        m_lines[1]->SetText("", 0);
        m_lines[2]->SetText("", 0);
        m_background->SetSize(800, 0xbc);
        m_backgroundline->SetRelY(0x3c);
        m_btnCancel->SetRelY(0x39);
        m_btnConfirm->SetRelY(0x39);
    } else if (lang == 0 || lang == 4) {
        m_lines[0]->SetText(0x3f80u);
        m_lines[1]->SetText(0x3ff5u);
        m_lines[2]->SetText("", 0);
        m_background->SetSize(800, 0xe4);
        m_backgroundline->SetRelY(100);
        m_btnCancel->SetRelY(0x61);
        m_btnConfirm->SetRelY(0x61);
    } else if (lang == 2) {
        m_lines[0]->SetText(0x3f80u);
        m_lines[1]->SetText(0x3ff5u);
        m_lines[2]->SetText(0x4036u);
        m_background->SetSize(800, 0x10c);
        m_backgroundline->SetRelY(0x8c);
        m_btnCancel->SetRelY(0x89);
        m_btnConfirm->SetRelY(0x89);
    }
    m_btnCancel->SetText(0, 0xa1a5u);
    m_btnConfirm->SetText(0, 0xa1b4u);
}

// 0x003ab9c0 VConfirmFpaSettingsResetPop::OnCancelClicked
void VConfirmFpaSettingsResetPop::OnCancelClicked() {
    VDisplayProxy::Instance()->ForceClosePage(0xb1);
}

// 0x003ab9d4 VConfirmFpaSettingsResetPop::OnConfirmClicked
void VConfirmFpaSettingsResetPop::OnConfirmClicked() {
    VBAPProxy::Instance()->OnSetBAPResetIndividualProfile();
    VDisplayProxy::Instance()->ForceClosePage(0xb1);
}
