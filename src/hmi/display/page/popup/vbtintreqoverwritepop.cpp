// Stock source: display/page/popup/vbtintreqoverwritepop.cpp
#include "display/page/popup/vbtintreqoverwritepop.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xae;
const uint8_t kSlot = 0x49;
const unsigned kLineTextIds[6] = {0x937, 0x938, 0x939, 0x93a, 0x93b, 0x93c};

} // namespace

unsigned VBTIntReqOverwritePop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0018ec18 VBTIntReqOverwritePop::VBTIntReqOverwritePop
VBTIntReqOverwritePop::VBTIntReqOverwritePop()
    : m_backgroundline(0), m_background(0), m_btnConnect(0), m_btnCancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102427, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102428, 0x4e, 0x3c, 0x283, 3, 0);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x40102429, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btnConnect = ControlCreator::CreateButton(this, kScreen, 0x4010242f, 400, 0x39, 0x149, 0x45, 1);
    if (m_btnConnect) {
        if (IgdtTextItem* t = m_btnConnect->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnConnect, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnConnectClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x0018f19c VBTIntReqOverwritePop::~VBTIntReqOverwritePop
VBTIntReqOverwritePop::~VBTIntReqOverwritePop() {}

// 0x0018f220 VBTIntReqOverwritePop::Start
void VBTIntReqOverwritePop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VBTIntReqOverwritePop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0018f268 VBTIntReqOverwritePop::ReceiveMsg
void VBTIntReqOverwritePop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) && msg.sub == 8) {
        VDisplayProxy::Instance()->ClosePage(kSlot);
    }
}

// 0x0018f2f0 VBTIntReqOverwritePop::OnCancelClicked
bool VBTIntReqOverwritePop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x0018f308 VBTIntReqOverwritePop::OnConnectClicked
bool VBTIntReqOverwritePop::OnConnectClicked() {
    VBTProxy* bt = VBTProxy::Instance();
    const uint16_t sel = bt->GetProfileSelNo();
    const uint16_t mask = (sel == 2) ? 2u : (sel == 4 ? 8u : (sel == 6 ? 10u : 0u));
    if (mask != 0) {
        const BtState state = bt->GetState();
        for (int i = 0; i < 2; ++i) {
            if (state.connected[i].id != 0 && (state.connected[i].services & mask & 10u) != 0) {
                bt->CommitOverwriteReq();
                bt->OnBTDisConnectCmd(state.connected[i].id, state.connected[i].services & mask & 10u, 0);
                break;
            }
        }
    }
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x0018e03c VBTIntReqOverwritePop::InitDataToDynamicWare
void VBTIntReqOverwritePop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x13ea1);
    }
    if (m_btnConnect) {
        m_btnConnect->SetVisibility(true);
        m_btnConnect->SetText(0, 0x13eb0);
    }
    VBTProxy* bt = VBTProxy::Instance();
    const uint16_t sel = bt->GetProfileSelNo();
    const BtState state = bt->GetState();
    const BtDevice* active = state.Connected(sel == 4 ? kBtProfileA2dp : kBtProfileHfp);
    if (m_lines[0] && active) m_lines[0]->SetText(active->name.c_str(), 0);
    if (m_lines[1]) m_lines[1]->SetText(0x13ee4);
    if (m_background) m_background->SetSize(800, 0xe4);
    if (m_backgroundline) m_backgroundline->SetY(100);
    if (m_btnConnect) m_btnConnect->SetY(0x61);
    if (m_btnCancel) m_btnCancel->SetY(0x61);
}
