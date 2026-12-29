// Stock source: display/page/popup/vbtextreqpop.cpp
#include "display/page/popup/vbtextreqpop.h"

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

const uint8_t kScreen = 0x76;
const uint8_t kSlot = 0x47;
const unsigned kLineTextIds[6] = {0x789, 0x78a, 0x78b, 0x78c, 0x78d, 0x78e};

} // namespace

// Stock scr_popup_confirm_bt_ext_req_event_handler.
unsigned VBTExtReqPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        VBTProxy::Instance()->ConfirmPair(false);
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00128cdc VBTExtReqPop::VBTExtReqPop
VBTExtReqPop::VBTExtReqPop()
    : m_backgroundline(0), m_background(0), m_btnConnect(0), m_btnCancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102196, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102197, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x40102198, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btnConnect = ControlCreator::CreateButton(this, kScreen, 0x4010219e, 400, 0x39, 0x149, 0x45, 1);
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

// 0x00129578 VBTExtReqPop::~VBTExtReqPop
VBTExtReqPop::~VBTExtReqPop() {}

// 0x001295fc VBTExtReqPop::Start
void VBTExtReqPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VBTExtReqPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0012964c VBTExtReqPop::OnCancelClicked
bool VBTExtReqPop::OnCancelClicked() {
    VBTProxy::Instance()->ConfirmPair(false);
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x0012966c VBTExtReqPop::OnConnectClicked
bool VBTExtReqPop::OnConnectClicked() {
    VDisplayProxy* disp = VDisplayProxy::Instance();
    disp->ClosePage(kSlot);
    disp->ShowPopPage(0x43);
    return true;
}

// 0x0012898c VBTExtReqPop::InitDataToDynamicWare
void VBTExtReqPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x1378d);
    }
    if (m_btnConnect) {
        m_btnConnect->SetVisibility(true);
        m_btnConnect->SetText(0, 0x137ab);
    }
    const QByteArray name = VBTProxy::Instance()->GetRemoteDeviceName().toUtf8();
    if (m_lines[0]) m_lines[0]->SetText(name.constData(), 0);
    if (m_lines[1]) m_lines[1]->SetText(0x137e8);
    if (VDisplayProxy::Instance()->GetLanguage() == 4) {
        if (m_lines[2]) m_lines[2]->SetText(0x1385e);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnConnect) m_btnConnect->SetY(0x89);
        if (m_btnCancel) m_btnCancel->SetY(0x89);
    } else {
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnConnect) m_btnConnect->SetY(0x61);
        if (m_btnCancel) m_btnCancel->SetY(0x61);
    }
}
