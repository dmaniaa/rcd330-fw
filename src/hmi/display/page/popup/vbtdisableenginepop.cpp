// Stock source: display/page/popup/vbtdisableenginepop.cpp
#include "display/page/popup/vbtdisableenginepop.h"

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

const uint8_t kScreen = 0xab;
const uint8_t kSlot = 0x5d;
const unsigned kLineTextIds[6] = {0x920, 0x921, 0x922, 0x923, 0x924, 0x925};

} // namespace

unsigned VBTDisableEnginePop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001927c8 VBTDisableEnginePop::VBTDisableEnginePop
VBTDisableEnginePop::VBTDisableEnginePop()
    : m_backgroundline(0), m_background(0), m_btnSwitchOFF(0), m_btnCancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102403, 0, 0, 800, 0xe4, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102404, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x40102405, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btnSwitchOFF = ControlCreator::CreateButton(this, kScreen, 0x4010240b, 400, 0x39, 0x149, 0x45, 1);
    if (m_btnSwitchOFF) {
        if (IgdtTextItem* t = m_btnSwitchOFF->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnSwitchOFF, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnSwitchOFFClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x00192fcc VBTDisableEnginePop::~VBTDisableEnginePop
VBTDisableEnginePop::~VBTDisableEnginePop() {}

// 0x00193050 VBTDisableEnginePop::Start
void VBTDisableEnginePop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VBTDisableEnginePop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001930a0 VBTDisableEnginePop::OnCancelClicked
bool VBTDisableEnginePop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x001930b8 VBTDisableEnginePop::OnSwitchOFFClicked
bool VBTDisableEnginePop::OnSwitchOFFClicked() {
    VDisplayProxy* disp = VDisplayProxy::Instance();
    disp->ClosePage(kSlot);
    disp->ShowPopPage(0x59);
    VBTProxy::Instance()->OnSetBTOffCmd();
    return true;
}

// 0x00192520 VBTDisableEnginePop::InitDataToDynamicWare
void VBTDisableEnginePop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x13461);
    }
    if (m_btnSwitchOFF) {
        m_btnSwitchOFF->SetVisibility(true);
        m_btnSwitchOFF->SetText(0, 0x13470);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x13482);
    if (m_lines[1]) m_lines[1]->SetText(0x134e1);
    if (VDisplayProxy::Instance()->GetLanguage() == 1) {
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnSwitchOFF) m_btnSwitchOFF->SetY(0x61);
        if (m_btnCancel) m_btnCancel->SetY(0x61);
    } else {
        if (m_lines[2]) m_lines[2]->SetText(0x1354c);
        if (m_lines[3]) m_lines[3]->SetText(0x1359a);
        if (m_background) m_background->SetSize(800, 0x134);
        if (m_backgroundline) m_backgroundline->SetY(0xb4);
        if (m_btnSwitchOFF) m_btnSwitchOFF->SetY(0xb1);
        if (m_btnCancel) m_btnCancel->SetY(0xb1);
    }
}
