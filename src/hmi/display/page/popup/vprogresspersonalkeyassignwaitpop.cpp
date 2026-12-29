// Stock source: display/page/popup/vprogresspersonalkeyassignwaitpop.cpp
#include "display/page/popup/vprogresspersonalkeyassignwaitpop.h"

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

const uint8_t kScreen = 0xd6;
const unsigned kLineTextIds[6] = {0xa28, 0xa29, 0xa2a, 0xa2b, 0xa2c, 0xa2d};

} // namespace

// Stock hmi_popup_progress_personal_key_assign_wait_event_handler (returns 0).
unsigned VProgressPersonalKeyAssignWaitPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x003a6a50 VProgressPersonalKeyAssignWaitPop::VProgressPersonalKeyAssignWaitPop
VProgressPersonalKeyAssignWaitPop::VProgressPersonalKeyAssignWaitPop()
    : m_background(0), m_DImgWaiting(0) {
    uint32_t color = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        color = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xff309048u : 0xff1e5affu;
    }
    for (uint32_t tag = 0x42105630; tag <= 0x4210563b; ++tag) {
        hmi_wrapper_igdt_set_color(tag, color);
    }
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010256a, 0, -3, 800, 0x5a, 3);
    m_DImgWaiting = new VLoadingCtrl(12, 1000, 0x10075e, 0x30014b5);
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

// 0x003a7248 VProgressPersonalKeyAssignWaitPop::~VProgressPersonalKeyAssignWaitPop
VProgressPersonalKeyAssignWaitPop::~VProgressPersonalKeyAssignWaitPop() {}

// 0x003a72cc VProgressPersonalKeyAssignWaitPop::Start
void VProgressPersonalKeyAssignWaitPop::Start() {
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    VBasePage::Start();
}

// 0x003a72f4 VProgressPersonalKeyAssignWaitPop::End
void VProgressPersonalKeyAssignWaitPop::Stop() {
    VBasePage::Stop();
    if (m_DImgWaiting) m_DImgWaiting->SetActive(false);
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x003a61d0 VProgressPersonalKeyAssignWaitPop::InitDataToDynamicWare
void VProgressPersonalKeyAssignWaitPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    const uint8_t action = VBAPProxy::Instance()->GetPersAction();
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (action == 6) {
        if (lang == 1 || lang == 3) {
            if (m_background) m_background->SetSize(800, 0x5a);
            if (m_lines[0]) m_lines[0]->SetText(0x1f09eu);
        } else {
            if (m_background) m_background->SetSize(800, 0x82);
            if (m_lines[0]) m_lines[0]->SetText(0x1f09eu);
            if (m_lines[1]) m_lines[1]->SetText(0x1f155u);
        }
    } else if (action == 7) {
        if (lang == 1 || lang == 0 || lang == 3) {
            if (m_background) m_background->SetSize(800, 0x5a);
            if (m_lines[0]) m_lines[0]->SetText(0x1f19au);
        } else {
            if (m_background) m_background->SetSize(800, 0x82);
            if (m_lines[0]) m_lines[0]->SetText(0x1f19au);
            if (m_lines[1]) m_lines[1]->SetText(0x1f26fu);
        }
    }
}

// 0x003a73a8 VProgressPersonalKeyAssignWaitPop::ReceiveMsg
void VProgressPersonalKeyAssignWaitPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && msg.grp == 0x0c && msg.sub == 0x04 &&
        VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->ClosePage(0xae);
    }
}
