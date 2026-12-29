// Stock source: display/page/popup/vprogresswaitingpop.cpp
#include "display/page/popup/vprogresswaitingpop.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xd7;
const unsigned kLineTextIds[6] = {0xa2e, 0xa2f, 0xa30, 0xa31, 0xa32, 0xa33};

} // namespace

unsigned VProgressWaitingPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x0017ce6c VProgressWaitingPop::VProgressWaitingPop
VProgressWaitingPop::VProgressWaitingPop() : m_background(0), m_DImgWaiting(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010256b, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0x5a);
    m_DImgWaiting = new VLoadingCtrl(12, 1000, 0x10075e, 0x30014b6);
    if (m_DImgWaiting) {
        m_DImgWaiting->SetActive(true);
        AddChild(m_DImgWaiting);
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x0017c7a8 VProgressWaitingPop::~VProgressWaitingPop
VProgressWaitingPop::~VProgressWaitingPop() {}

// 0x0017ce44 VProgressWaitingPop::Start
void VProgressWaitingPop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// 0x0017d60c VProgressWaitingPop::End
void VProgressWaitingPop::Stop() {
    VBasePage::Stop();
    if (m_DImgWaiting) m_DImgWaiting->SetActive(false);
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0017c8c0 VProgressWaitingPop::InitDataToDynamicWare
void VProgressWaitingPop::InitDataToDynamicWare() {
    uint32_t color = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        color = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xff309048u : 0xff1e5affu;
    }
    for (uint32_t tag = 0x4210561a; tag <= 0x42105625; ++tag) hmi_wrapper_igdt_set_color(tag, color);
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x167ea);
}
