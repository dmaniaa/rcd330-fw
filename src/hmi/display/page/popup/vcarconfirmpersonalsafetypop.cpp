// Stock source: display/page/popup/vcarconfirmpersonalsafetypop.cpp
#include "display/page/popup/vcarconfirmpersonalsafetypop.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xb6;
const unsigned kLineTextIds[6] = {0x973, 0x974, 0x975, 0x976, 0x977, 0x978};

} // namespace

// Stock hmi_popup_confirm_personal_safety_event_handler (returns 0).
unsigned VConfirmPersonalSafetyPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x003abdf8 VConfirmPersonalSafetyPop::VConfirmPersonalSafetyPop
VConfirmPersonalSafetyPop::VConfirmPersonalSafetyPop()
    : m_background(0), m_backgroundline(0), m_DImgWaiting(0), m_btnStop(0) {
    uint32_t color = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        color = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xff309048u : 0xff1e5affu;
    }
    for (uint32_t tag = 0x421053f7; tag <= 0x42105402; ++tag) {
        hmi_wrapper_igdt_set_color(tag, color);
    }
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102498, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102499, 0x4e, 0x3c, 0x283, 3, 0);
    m_DImgWaiting = new VLoadingCtrl(12, 1000, 0x10078e, 0x3001460);
    if (m_DImgWaiting) {
        m_DImgWaiting->SetActive(true);
        AddChild(m_DImgWaiting);
    }
    m_btnStop = ControlCreator::CreateButton(this, kScreen, 0x4010249b, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnStop) {
        if (!m_btnStop->GetTextItemCount()) m_btnStop->AddTextItem(new IgdtTextItem(0x979));
        m_btnStop->SetY(0x39);
        if (IgdtTextItem* t = m_btnStop->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnStop, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnStopClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x003ac740 VConfirmPersonalSafetyPop::~VConfirmPersonalSafetyPop
VConfirmPersonalSafetyPop::~VConfirmPersonalSafetyPop() {}

// 0x003ac7c4 VConfirmPersonalSafetyPop::Start
void VConfirmPersonalSafetyPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// 0x003ac7ec VConfirmPersonalSafetyPop::End
void VConfirmPersonalSafetyPop::Stop() {
    VBasePage::Stop();
    if (m_DImgWaiting) m_DImgWaiting->SetActive(false);
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x003abc74 VConfirmPersonalSafetyPop::InitDataToDynamicWare
void VConfirmPersonalSafetyPop::InitDataToDynamicWare() {
    if (m_btnStop) {
        m_btnStop->SetX(0x47);
        m_btnStop->SetText(0, 0x20072u);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x20081u);
}

// 0x003ac8a8 VConfirmPersonalSafetyPop::ReceiveMsg
void VConfirmPersonalSafetyPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && msg.grp == 0x0c && msg.sub == 0x04 &&
        VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->ClosePage(0xb2);
    }
}

// 0x003ac968 VConfirmPersonalSafetyPop::OnStopClicked
void VConfirmPersonalSafetyPop::OnStopClicked() {
    VDisplayProxy::Instance()->ForceClosePage(0xb2);
    VBAPProxy* bap = VBAPProxy::Instance();
    bap->OnSetBAPUserProfileAction(2, 4, bap->GetCarStatus().persActiveUser);
}
