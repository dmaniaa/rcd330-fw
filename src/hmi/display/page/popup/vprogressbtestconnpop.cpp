// Stock source: display/page/popup/vprogressbtestconnpop.cpp
#include "display/page/popup/vprogressbtestconnpop.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xd3;
const uint8_t kSlot = 0x57;
const unsigned kLineTextIds[6] = {0xa14, 0xa15, 0xa16, 0xa17, 0xa18, 0xa19};

} // namespace

unsigned VProgressBTEstConnPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0017e434 VProgressBTEstConnPop::VProgressBTEstConnPop
VProgressBTEstConnPop::VProgressBTEstConnPop()
    : m_backgroundline(0), m_background(0), m_btnCancel(0), m_DImgWaiting(0) {
    uint32_t color = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        color = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xff309048u : 0xff1e5affu;
    }
    for (uint32_t tag = 0x421055e3; tag <= 0x421055ee; ++tag) hmi_wrapper_igdt_set_color(tag, color);
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102559, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010255a, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x4010255b, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_DImgWaiting = new VLoadingCtrl(12, 1000, 0x10078e, 0x30014ac);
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

// 0x0017eeb0 VProgressBTEstConnPop::~VProgressBTEstConnPop
VProgressBTEstConnPop::~VProgressBTEstConnPop() {}

// 0x0017ef34 VProgressBTEstConnPop::Start
void VProgressBTEstConnPop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    UpdatePop();
}

// 0x0017ef5c VProgressBTEstConnPop::End
void VProgressBTEstConnPop::Stop() {
    VBasePage::Stop();
    if (m_DImgWaiting) m_DImgWaiting->SetActive(false);
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0017f144 VProgressBTEstConnPop::OnCancelClicked
bool VProgressBTEstConnPop::OnCancelClicked() {
    VBTProxy* bt = VBTProxy::Instance();
    if (bt->GetConnUserAbort()) return false;
    const uint8_t from = bt->GetConnectFrom();
    if (from == 0x67 || from == 0x50 || from == 0x6a || from == 7) {
        uint8_t addr[8];
        if (!bt->GetConnectCancelAddr(from, addr)) return true;
        bt->OnBTConnectCancelCmd(addr);
        bt->SetConnUserAbort(true);
    }
    return true;
}

// 0x0017e0ac VProgressBTEstConnPop::UpdatePop
void VProgressBTEstConnPop::UpdatePop() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x162f8);
    }
    const QByteArray name = VBTProxy::Instance()->GetRemoteDeviceName().toUtf8();
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 2) {
        if (m_lines[0]) m_lines[0]->SetText(0x16307);
        if (m_lines[1]) m_lines[1]->SetText(name.constData(), 0);
    } else {
        if (m_lines[0]) m_lines[0]->SetText(name.constData(), 0);
        if (m_lines[1]) m_lines[1]->SetText(0x16317);
    }
    if (m_lines[2]) m_lines[2]->SetText(0x16337);
    if (m_lines[3]) m_lines[3]->SetText(0x1634b);
    if (lang == 3) {
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnCancel) m_btnCancel->SetY(0x89);
    } else {
        if (m_background) m_background->SetSize(800, 0x134);
        if (m_backgroundline) m_backgroundline->SetY(0xb4);
        if (m_btnCancel) m_btnCancel->SetY(0xb1);
    }
}
