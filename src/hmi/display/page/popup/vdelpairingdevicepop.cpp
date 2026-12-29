// Stock source: display/page/popup/vdelpairingdevicepop.cpp
#include "display/page/popup/vdelpairingdevicepop.h"

#include <string.h>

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
#include "display/page/phone_setup/vpaireddevicespage.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xa7;
const uint8_t kSlot = 0x4a;
const unsigned kLineTextIds[6] = {0x900, 0x901, 0x902, 0x903, 0x904, 0x905};

} // namespace

unsigned VDelPairingDevicePop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001271ac VDelPairingDevicePop::VDelPairingDevicePop
VDelPairingDevicePop::VDelPairingDevicePop()
    : m_device_index(-1), m_backgroundline(0), m_background(0), m_btnDelete(0), m_btnCancel(0) {
    memset(m_device_addr, 0, sizeof(m_device_addr));
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401023cb, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401023cc, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x401023cd, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btnDelete = ControlCreator::CreateButton(this, kScreen, 0x401023d3, 400, 0x39, 0x149, 0x45, 1);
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

// 0x00127a80 VDelPairingDevicePop::~VDelPairingDevicePop
VDelPairingDevicePop::~VDelPairingDevicePop() {}

// 0x00127b04 VDelPairingDevicePop::Start
void VDelPairingDevicePop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VDelPairingDevicePop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00127b4c VDelPairingDevicePop::ReceiveMsg
void VDelPairingDevicePop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt || (msg.grp != 0x1f && msg.grp != 0x20) || msg.sub != 6) return;
    const BtState state = VBTProxy::Instance()->GetState();
    for (size_t i = 0; i < state.paired.size(); ++i) {
        if (memcmp(m_device_addr, state.paired[i].address, sizeof(m_device_addr)) == 0) {
            m_device_index = static_cast<int>(i);
            return;
        }
    }
}

// 0x00127bd0 VDelPairingDevicePop::OnCancelClicked
bool VDelPairingDevicePop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x00127be8 VDelPairingDevicePop::OnDeleteClicked
bool VDelPairingDevicePop::OnDeleteClicked() {
    const BtState state = VBTProxy::Instance()->GetState();
    if (m_device_index >= 0 && static_cast<size_t>(m_device_index) < state.paired.size()) {
        VDisplayProxy::Instance()->ShowPopPage(0x59);
        VBTProxy::Instance()->OnBTReqDeletedDeviceListCmd(state.paired[static_cast<size_t>(m_device_index)].id);
    }
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x00126e5c VDelPairingDevicePop::InitDataToDynamicWare
void VDelPairingDevicePop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x140c1);
    }
    if (m_btnDelete) {
        m_btnDelete->SetVisibility(true);
        m_btnDelete->SetText(0, 0x140d0);
    }
    if (VPairedDevicesPage* page = dynamic_cast<VPairedDevicesPage*>(VPageManager::Instance()->FindPage(0x67))) {
        m_device_index = page->GetDeleteDeviceIndex();
    }
    const BtState state = VBTProxy::Instance()->GetState();
    if (m_lines[0]) m_lines[0]->SetText(0x140e4);
    if (m_device_index >= 0 && static_cast<size_t>(m_device_index) < state.paired.size()) {
        const BtDevice& dev = state.paired[static_cast<size_t>(m_device_index)];
        memcpy(m_device_addr, dev.address, sizeof(m_device_addr));
        if (m_lines[1]) m_lines[1]->SetText(dev.name.c_str(), 0);
    }
    if (m_background) m_background->SetSize(800, 0xe4);
    if (m_backgroundline) m_backgroundline->SetY(100);
    if (m_btnDelete) m_btnDelete->SetY(0x61);
    if (m_btnCancel) m_btnCancel->SetY(0x61);
}
