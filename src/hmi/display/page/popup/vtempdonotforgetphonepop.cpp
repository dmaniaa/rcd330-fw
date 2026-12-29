// Stock source: display/page/popup/vtempdonotforgetphonepop.cpp
#include "display/page/popup/vtempdonotforgetphonepop.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xdc;
const uint8_t kSlot = 0x2a;
const unsigned kLineTextIds[6] = {0xa4d, 0xa4e, 0xa4f, 0xa50, 0xa51, 0xa52};

} // namespace

// 0x0017b394 scr_popup_temp_donot_forget_phone_event_handler
unsigned VTempDoNotForgetPhonePop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if ((state == 4 || state == 5) &&
        (key == 1 || key == 2 || key == 3 || key == 4 || key == 5 || key == 10)) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0017be88 VTempDoNotForgetPhonePop::VTempDoNotForgetPhonePop
VTempDoNotForgetPhonePop::VTempDoNotForgetPhonePop()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010257a, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010257b, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x4010257c, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnOK) {
        m_btnOK->SetY(0x39);
        if (IgdtTextItem* t = m_btnOK->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x0017c628 VTempDoNotForgetPhonePop::~VTempDoNotForgetPhonePop
VTempDoNotForgetPhonePop::~VTempDoNotForgetPhonePop() {}

// 0x0017c6ac VTempDoNotForgetPhonePop::Start
void VTempDoNotForgetPhonePop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
    hmi_wrapper_igdt_set_state(0x3001342, 1);
}

void VTempDoNotForgetPhonePop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0017c758 VTempDoNotForgetPhonePop::OnOKClicked
bool VTempDoNotForgetPhonePop::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    VPowerProxy::Instance()->ClearShutdownTimerAndOff();
    return true;
}

// 0x0017b460 VTempDoNotForgetPhonePop::InitDataToDynamicWare
void VTempDoNotForgetPhonePop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x12690);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x1269f);
    hmi_wrapper_igdt_set_text_id(0xa4d, 0x1269f);
    hmi_wrapper_igdt_set_text_id(0xa53, 0x12690);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 3) {
        if (m_lines[1]) m_lines[1]->SetText(0x1271b);
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnOK) m_btnOK->SetY(0x61);
    } else {
        if (m_background) m_background->SetSize(800, 0xbc);
        if (m_backgroundline) m_backgroundline->SetY(0x3c);
        if (m_btnOK) m_btnOK->SetY(0x39);
    }
}
