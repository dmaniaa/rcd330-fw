// Stock source: display/page/popup/vdelallpairingdevicespop.cpp
#include "display/page/popup/vdelallpairingdevicespop.h"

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

const uint8_t kScreen = 0xa8;
const uint8_t kSlot = 0x4b;
const unsigned kLineTextIds[6] = {0x908, 0x909, 0x90a, 0x90b, 0x90c, 0x90d};

} // namespace

unsigned VDelAllPairingDevicePop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00127fa0 VDelAllPairingDevicePop::VDelAllPairingDevicePop
VDelAllPairingDevicePop::VDelAllPairingDevicePop()
    : m_backgroundline(0), m_background(0), m_btnDelete(0), m_btnCancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401023d9, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401023da, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x401023db, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btnDelete = ControlCreator::CreateButton(this, kScreen, 0x401023e1, 400, 0x39, 0x149, 0x45, 1);
    if (m_btnDelete) {
        if (IgdtTextItem* t = m_btnDelete->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnDelete, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnDeleteClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x00128830 VDelAllPairingDevicePop::~VDelAllPairingDevicePop
VDelAllPairingDevicePop::~VDelAllPairingDevicePop() {}

// 0x001288b4 VDelAllPairingDevicePop::Start
void VDelAllPairingDevicePop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VDelAllPairingDevicePop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00128904 VDelAllPairingDevicePop::OnCancelClicked
bool VDelAllPairingDevicePop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x0012891c VDelAllPairingDevicePop::OnDeleteClicked
bool VDelAllPairingDevicePop::OnDeleteClicked() {
    VDisplayProxy* disp = VDisplayProxy::Instance();
    disp->ClosePage(kSlot);
    disp->ShowPopPage(0x59);
    VBTProxy::Instance()->OnBTReqDeletedDeviceListCmd(0x55);
    return true;
}

// 0x00127d04 VDelAllPairingDevicePop::InitDataToDynamicWare
void VDelAllPairingDevicePop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x13f8e);
    }
    if (m_btnDelete) {
        m_btnDelete->SetVisibility(true);
        m_btnDelete->SetText(0, 0x13f9d);
    }
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1 || lang == 3) {
        if (m_lines[0]) m_lines[0]->SetText(0x13fc1);
        if (m_background) m_background->SetSize(800, 0xbc);
        if (m_backgroundline) m_backgroundline->SetY(0x3c);
        if (m_btnDelete) m_btnDelete->SetY(0x39);
        if (m_btnCancel) m_btnCancel->SetY(0x39);
    } else {
        if (m_lines[0]) m_lines[0]->SetText(0x13fc1);
        if (m_lines[1]) m_lines[1]->SetText(0x14073);
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnDelete) m_btnDelete->SetY(0x61);
        if (m_btnCancel) m_btnCancel->SetY(0x61);
    }
}
