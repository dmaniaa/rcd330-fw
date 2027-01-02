// Stock source: display/page/service/vservice_swdl_reboot.cpp
#include "display/page/service/vservice_swdl_reboot.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrSwdlReboot = 0xe5;

} // namespace

// 0x001ee5e0 VService_SWDLRebootPage::VService_SWDLRebootPage
VService_SWDLRebootPage::VService_SWDLRebootPage()
    : m_mode(0),
      m_waiting(0) {
    SetScreenId(kScrSwdlReboot);
    for (int i = 0; i < 7; ++i) m_text[i] = 0;

    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42105797, 12, tint);

    m_waiting = new VLoadingCtrl(0x0c, 1000, 0x1007bf, 0x30014e5);
    m_waiting->SetActive(true);
    AddChild(m_waiting);

    for (int i = 0; i < 7; ++i) {
        m_text[i] = ControlCreator::CreateText(this, kScrSwdlReboot, 0x40102642 + i);
        if (m_text[i]) m_text[i]->SetText("", 0);
    }
}

VService_SWDLRebootPage::~VService_SWDLRebootPage() {}

// 0x001eedd4 VService_SWDLRebootPage::Start
void VService_SWDLRebootPage::Start() {
    if (m_mode == 0) {
        const int lang = VDisplayProxy::Instance()->GetLanguage();
        if (lang == 0 || lang == 2 || lang == 3 || lang == 4) {
            if (m_text[0]) {
                m_text[0]->SetText(0x17dea);
                m_text[0]->SetY(0xd7);
            }
            if (m_text[1]) {
                m_text[1]->SetText(0x17e82);
                m_text[1]->SetY(0xff);
            }
        } else if (m_text[0]) {
            m_text[0]->SetText(0x17dea);
            m_text[0]->SetY(0xd7);
        }
    } else if (m_mode == 1) {
        if (m_text[0]) {
            m_text[0]->SetText(0x17eef);
            m_text[0]->SetY(0xd7);
        }
    }
    VBasePage::Start();
}

// 0x001eedfc VService_SWDLRebootPage::End
void VService_SWDLRebootPage::Stop() {
    if (m_waiting) m_waiting->SetActive(false);
    VBasePage::Stop();
}

// Leaf stub at 0x001ee4e4 (outside Ghidra export): VService_SWDLRebootPage::IgdtKeyHandler
unsigned VService_SWDLRebootPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}
