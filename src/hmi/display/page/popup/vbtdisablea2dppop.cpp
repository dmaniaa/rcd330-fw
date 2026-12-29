// Stock source: display/page/popup/vbtdisablea2dppop.cpp
#include "display/page/popup/vbtdisablea2dppop.h"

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

const uint8_t kScreen = 0xaa;
const uint8_t kSlot = 0x45;
const unsigned kLineTextIds[6] = {0x918, 0x919, 0x91a, 0x91b, 0x91c, 0x91d};

} // namespace

unsigned VBTDisableA2dpPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00193494 VBTDisableA2dpPop::VBTDisableA2dpPop
VBTDisableA2dpPop::VBTDisableA2dpPop()
    : m_sent_disable(false), m_backgroundline(0), m_background(0), m_btnSwitchOff(0), m_btnCancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401023f5, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401023f6, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x401023f7, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btnSwitchOff = ControlCreator::CreateButton(this, kScreen, 0x401023fd, 400, 0x39, 0x149, 0x45, 1);
    if (m_btnSwitchOff) {
        if (IgdtTextItem* t = m_btnSwitchOff->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnSwitchOff, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnSwitchOffClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x00193d3c VBTDisableA2dpPop::~VBTDisableA2dpPop
VBTDisableA2dpPop::~VBTDisableA2dpPop() {}

// 0x00193dc0 VBTDisableA2dpPop::Start
void VBTDisableA2dpPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VBTDisableA2dpPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

void VBTDisableA2dpPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (m_sent_disable && msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) &&
        msg.sub == 0x3e && msg.len >= 4 && msg.data[0] <= 1 && msg.data[1] == 0) {
        VDisplayProxy::Instance()->ForceClosePage(kSlot);
    }
}

// 0x00193e10 VBTDisableA2dpPop::OnCancelClicked
bool VBTDisableA2dpPop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x00193e28 VBTDisableA2dpPop::OnSwitchOffClicked
bool VBTDisableA2dpPop::OnSwitchOffClicked() {
    if (!m_sent_disable) {
        VBTProxy::Instance()->SetBTAudioEnabled(0);
        m_sent_disable = true;
    }
    return true;
}

// 0x00193198 VBTDisableA2dpPop::InitDataToDynamicWare
void VBTDisableA2dpPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x13283);
    }
    if (m_btnSwitchOff) {
        m_btnSwitchOff->SetVisibility(true);
        m_btnSwitchOff->SetText(0, 0x13292);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x132b6);
    if (m_lines[1]) m_lines[1]->SetText(0x13356);
    if (VDisplayProxy::Instance()->GetLanguage() == 1) {
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnSwitchOff) m_btnSwitchOff->SetY(0x61);
        if (m_btnCancel) m_btnCancel->SetY(0x61);
    } else {
        if (m_lines[2]) m_lines[2]->SetText(0x133f3);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnSwitchOff) m_btnSwitchOff->SetY(0x89);
        if (m_btnCancel) m_btnCancel->SetY(0x89);
    }
}
