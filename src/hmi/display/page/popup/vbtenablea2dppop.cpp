// Stock source: display/page/popup/vbtenablea2dppop.cpp
#include "display/page/popup/vbtenablea2dppop.h"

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

const uint8_t kScreen = 0xac;
const uint8_t kSlot = 0x46;
const unsigned kLineTextIds[6] = {0x928, 0x929, 0x92a, 0x92b, 0x92c, 0x92d};

} // namespace

// 0x001916f4 VBTEnableA2dpPop::IgdtKeyHandler
unsigned VBTEnableA2dpPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00191b08 VBTEnableA2dpPop::VBTEnableA2dpPop
VBTEnableA2dpPop::VBTEnableA2dpPop()
    : m_sent_enable(false), m_backgroundline(0), m_background(0), m_btn_switch_on(0), m_btn_cancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102411, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102412, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btn_cancel = ControlCreator::CreateButton(this, kScreen, 0x40102413, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btn_cancel) {
        if (IgdtTextItem* t = m_btn_cancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_cancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btn_switch_on = ControlCreator::CreateButton(this, kScreen, 0x40102419, 400, 0x39, 0x149, 0x45, 1);
    if (m_btn_switch_on) {
        if (IgdtTextItem* t = m_btn_switch_on->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_switch_on, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnSwitchOnClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001923ac VBTEnableA2dpPop::~VBTEnableA2dpPop
VBTEnableA2dpPop::~VBTEnableA2dpPop() {}

// 0x00192430 VBTEnableA2dpPop::Start
void VBTEnableA2dpPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// Stock 0x00192458 (VBTEnableA2dpPop::Stop; no decompile export)
void VBTEnableA2dpPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

void VBTEnableA2dpPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (m_sent_enable && msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) &&
        msg.sub == 0x3e && msg.len >= 4 && msg.data[0] <= 1 && msg.data[1] == 0) {
        VDisplayProxy::Instance()->ForceClosePage(kSlot);
    }
}

// 0x00192480 VBTEnableA2dpPop::OnCancelClicked
bool VBTEnableA2dpPop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x00192498 VBTEnableA2dpPop::OnSwitchOnClicked
bool VBTEnableA2dpPop::OnSwitchOnClicked() {
    if (!m_sent_enable) {
        VBTProxy::Instance()->SetBTAudioEnabled(1);
        m_sent_enable = true;
    }
    return true;
}

// 0x001917a8 VBTEnableA2dpPop::InitDataToDynamicWare
void VBTEnableA2dpPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btn_cancel) {
        m_btn_cancel->SetVisibility(true);
        m_btn_cancel->SetText(0, 0x135f9);
    }
    if (m_btn_switch_on) {
        m_btn_switch_on->SetVisibility(true);
        m_btn_switch_on->SetText(0, 0x13608);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x13627);
    if (m_lines[1]) m_lines[1]->SetText(0x136a5);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1) {
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btn_switch_on) m_btn_switch_on->SetY(0x61);
        if (m_btn_cancel) m_btn_cancel->SetY(0x61);
    } else if (lang == 0 || lang == 2 || lang == 3) {
        if (m_lines[2]) m_lines[2]->SetText(0x1371b);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btn_switch_on) m_btn_switch_on->SetY(0x89);
        if (m_btn_cancel) m_btn_cancel->SetY(0x89);
    } else if (lang == 4) {
        if (m_lines[2]) m_lines[2]->SetText(0x1371b);
        if (m_lines[3]) m_lines[3]->SetText(0x13779);
        if (m_background) m_background->SetSize(800, 0x134);
        if (m_backgroundline) m_backgroundline->SetY(0xb4);
        if (m_btn_switch_on) m_btn_switch_on->SetY(0xb1);
        if (m_btn_cancel) m_btn_cancel->SetY(0xb1);
    }
}
