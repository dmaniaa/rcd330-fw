#include "display/page/system_setup/vsystemsetup_systeminforpage.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/igdt/igdt_strings.h"
#include "display/page/sound/vsoundsetupdata.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/phase3_stubs.h"
#include <stdio.h>

using namespace STDPlusLogicalControlLibrary;

// 0x0014cca4 VSystemSetupSystemInforPage::VSystemSetupSystemInforPage
VSystemSetupSystemInforPage::VSystemSetupSystemInforPage() {
    ControlCreator::CreateComposite(this, 0xf0, 0x4010283d, 0, 61, 800, 12, 1);
    TintSoundItems(0x42105bdb, 3, 0xffd88000);
    IgdtButton* back = ControlCreator::CreateButton(this, 0xf0, 0x40102837, 719, 1, 61, 61, 1);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBackClicked()));
    ControlCreator::CreateComposite(this, 0xf0, 0x4010283e, 2, 131, 798, 347, 3);
    IgdtButton* update = ControlCreator::CreateButton(this, 0xf0, 0x40102849, 22, 403, 758, 71, 1);
    if (update) {
        update->SetText(0, 0x19a46);
        update->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* text = update->GetTextItem(0)) text->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        // TODO(phase3h): OnUpdateBtnClicked (0x0014f60c) triggers VSysUpdateProxy (0x00201744)
        // and 0xbe:0x01 update screens 0xe1/0xe2/0xe4 (0x0014f384); owned by Phase 3h.
    }
    for (int i = 0; i < 9; ++i) {
        m_text[i] = ControlCreator::CreateTextItem(this, 0xf0, 0x40102840 + i);
        if (m_text[i]) m_text[i]->SetColor(0xff1a1a1a);
    }
}

// 0x0014f31c VSystemSetupSystemInforPage::Start
void VSystemSetupSystemInforPage::Start() {
    VBasePage::Start();
    SystemsetupSysteminforUpdateData();
}

// 0x0014d8f8 VSystemSetupSystemInforPage::SystemsetupSysteminforUpdateData
void VSystemSetupSystemInforPage::SystemsetupSysteminforUpdateData() {
    VPowerProxy* power = VPowerProxy::Instance();
    const VPowerProxy::Versions versions = power->GetVersions();
    const int bt = versions.bluetooth[0] * 256 + versions.bluetooth[1];
    char bluetooth[5] = {};
    if (bt) snprintf(bluetooth, sizeof(bluetooth), "%04X", bt);
    char carplay[7], android[12];
    VCarPlayProxy::Instance()->GetVersion(carplay, sizeof(carplay));
    VAndroidAutoProxy::Instance()->GetVersion(android, sizeof(android));
    uint8_t aa = 0, cp = 0, ml = 0;
    VAppConnectProxy* app = VAppConnectProxy::Instance();
    app->GetFMAvailableAppRow(&aa, &cp, &ml);
    const QString values[] = {QString::fromUtf8(versions.part), QString::fromUtf8(versions.hardware),
                              QString::fromUtf8(versions.software[power->GetPlatformType() == 2]),
                              QString::fromUtf8(bluetooth), QString::fromUtf8(carplay), QString::fromUtf8(android)};
    const uint32_t labels[] = {0x1998a, 0x199fe, 0x19a1e, 0x19976, 0x1f38f, 0x1f365};
    hmi_wrapper_igdt_set_text_id(0xb5a, 0x19a32);
    int y = 79;
    for (int i = 0; i < 6; ++i) {
        if ((i == 4 && !cp) || (i == 5 && (!aa || app->GetRegionMode() != 2))) continue;
        if (!m_text[i]) continue;
        const char* label = IgdtGetString(labels[i], hmi_wrapper_igdt_get_lang());
        m_text[i]->SetText(QString::fromUtf8(label) + values[i], 0);
        m_text[i]->SetY(y);
        y += 40;
    }
}

// 0x0014f384 VSystemSetupSystemInforPage::ReceiveMsg
void VSystemSetupSystemInforPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == 0xe || msg.sub == 0xa) SystemsetupSysteminforUpdateData();
}

void VSystemSetupSystemInforPage::OnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(0xf0);
}
