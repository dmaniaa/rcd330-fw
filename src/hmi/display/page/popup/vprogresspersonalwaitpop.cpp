// Stock source: display/page/popup/vprogresspersonalwaitpop.cpp
#include "display/page/popup/vprogresspersonalwaitpop.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xd5;
const unsigned kLineTextIds[6] = {0xa22, 0xa23, 0xa24, 0xa25, 0xa26, 0xa27};

} // namespace

// Stock hmi_popup_progress_personal_wait_event_handler (returns 0).
unsigned VProgressPersonalWaitPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x00392cf8 VProgressPersonalWaitPop::VProgressPersonalWaitPop
VProgressPersonalWaitPop::VProgressPersonalWaitPop()
    : m_background(0), m_DImgWaiting(0) {
    uint32_t color = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        color = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xff309048u : 0xff1e5affu;
    }
    for (uint32_t tag = 0x4210561a; tag <= 0x42105625; ++tag) {
        hmi_wrapper_igdt_set_color(tag, color);
    }
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102569, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0x5a);
    m_DImgWaiting = new VLoadingCtrl(12, 1000, 0x10075e, 0x30014b4);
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

// 0x0039266c VProgressPersonalWaitPop::~VProgressPersonalWaitPop
VProgressPersonalWaitPop::~VProgressPersonalWaitPop() {}

// 0x00392cd0 VProgressPersonalWaitPop::Start
void VProgressPersonalWaitPop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// 0x003926dc VProgressPersonalWaitPop::End
void VProgressPersonalWaitPop::Stop() {
    VBasePage::Stop();
    if (m_DImgWaiting) m_DImgWaiting->SetActive(false);
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x003928b4 VProgressPersonalWaitPop::InitDataToDynamicWare
void VProgressPersonalWaitPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (!m_lines[0]) return;
    const uint8_t action = VBAPProxy::Instance()->GetPersAction();
    if (action == 4) {
        m_lines[0]->SetText(0x1f351u);
    } else if (action == 5) {
        m_lines[0]->SetText(0x1f01du);
    } else {
        m_lines[0]->SetText(0x1f2afu);
    }
}

// 0x00392828 VProgressPersonalWaitPop::ReceiveMsg
void VProgressPersonalWaitPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && msg.grp == 0x0c && msg.sub == 0x04 &&
        VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->ClosePage(0xa5);
    }
}
