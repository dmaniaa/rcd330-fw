// Stock source: display/page/popup/vconfirmprofiledisconnpop.cpp
#include "display/page/popup/vconfirmprofiledisconnpop.h"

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
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xbc;
const uint8_t kSlot = 0x4c;
const unsigned kLineTextIds[6] = {0x99f, 0x9a0, 0x9a1, 0x9a2, 0x9a3, 0x9a4};

} // namespace

unsigned VConfirmProfileDisconnPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001a96b4 VConfirmProfileDisconnPop::VConfirmProfileDisconnPop
VConfirmProfileDisconnPop::VConfirmProfileDisconnPop()
    : m_device_id(0xff), m_profile_sel(0), m_backgroundline(0), m_background(0), m_btnDisconnect(0), m_btnCancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401024f0, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401024f1, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x401024f2, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btnDisconnect = ControlCreator::CreateButton(this, kScreen, 0x401024f8, 400, 0x39, 0x149, 0x45, 1);
    if (m_btnDisconnect) {
        if (IgdtTextItem* t = m_btnDisconnect->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnDisconnect, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnDisconnectClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001a9f74 VConfirmProfileDisconnPop::~VConfirmProfileDisconnPop
VConfirmProfileDisconnPop::~VConfirmProfileDisconnPop() {}

// 0x001a9ff8 VConfirmProfileDisconnPop::Start
void VConfirmProfileDisconnPop::Start() {
    InitDataToDynamicWare();
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VConfirmProfileDisconnPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001aa068 VConfirmProfileDisconnPop::OnCancelClicked
bool VConfirmProfileDisconnPop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x001aa080 VConfirmProfileDisconnPop::OnDisconnectClicked
bool VConfirmProfileDisconnPop::OnDisconnectClicked() {
    VBTProxy* bt = VBTProxy::Instance();
    VDisplayProxy* disp = VDisplayProxy::Instance();
    const uint16_t svc = (m_profile_sel == 2) ? 2u : (m_profile_sel == 4 ? 8u : (m_profile_sel == 6 ? 10u : 0u));
    if (svc != 0 && m_device_id != 0xff) {
        disp->ShowPopPage(0x59);
        bt->OnBTDisConnectCmd(m_device_id, svc, 0);
    }
    bt->SetProfileSelNo(0);
    disp->ClosePage(kSlot);
    return true;
}

// 0x001a8f18 VConfirmProfileDisconnPop::InitDataToDynamicWare
void VConfirmProfileDisconnPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x1412c);
    }
    if (m_btnDisconnect) {
        m_btnDisconnect->SetVisibility(true);
        m_btnDisconnect->SetText(0, 0x1413b);
    }
    m_device_id = VPhoneData::Instance()->GetSelectedDeviceId();
    m_profile_sel = VBTProxy::Instance()->GetProfileSelNo();
    const BtState state = VBTProxy::Instance()->GetState();
    for (size_t i = 0; i < state.paired.size(); ++i) {
        if (state.paired[i].id == m_device_id) {
            if (m_lines[0]) m_lines[0]->SetText(state.paired[i].name.c_str(), 0);
            break;
        }
    }
    if (m_lines[1]) m_lines[1]->SetText(0x14154);
    if (VDisplayProxy::Instance()->GetLanguage() == 4) {
        if (m_lines[2]) m_lines[2]->SetText(0x1420d);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnDisconnect) m_btnDisconnect->SetY(0x89);
        if (m_btnCancel) m_btnCancel->SetY(0x89);
    } else {
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnDisconnect) m_btnDisconnect->SetY(0x61);
        if (m_btnCancel) m_btnCancel->SetY(0x61);
    }
}
