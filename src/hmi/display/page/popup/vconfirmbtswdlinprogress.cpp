// Stock source: display/page/popup/vconfirmbtswdlinprogress.cpp
#include "display/page/popup/vconfirmbtswdlinprogress.h"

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

const uint8_t kScreen = 0xaf;
const uint8_t kSlot = 0x4d;
const unsigned kLineTextIds[6] = {0x93f, 0x940, 0x941, 0x942, 0x943, 0x944};

} // namespace

// 0x0023ac4c vconfirmbtswdlinprogress::IgdtKeyHandler
unsigned vconfirmbtswdlinprogress::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0023afa4 vconfirmbtswdlinprogress::vconfirmbtswdlinprogress
vconfirmbtswdlinprogress::vconfirmbtswdlinprogress() : m_backgroundline(0), m_background(0), m_btn_ok(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102435, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102436, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btn_ok = ControlCreator::CreateButton(this, kScreen, 0x40102437, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btn_ok) {
        if (IgdtTextItem* t = m_btn_ok->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_ok, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x0023b71c vconfirmbtswdlinprogress::~vconfirmbtswdlinprogress
vconfirmbtswdlinprogress::~vconfirmbtswdlinprogress() {}

// 0x0023b7a0 vconfirmbtswdlinprogress::Start
void vconfirmbtswdlinprogress::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// Stock 0x0023b7c8 (vconfirmbtswdlinprogress::Stop; no decompile export)
void vconfirmbtswdlinprogress::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

void vconfirmbtswdlinprogress::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x0023b7f0 vconfirmbtswdlinprogress::OnOKClicked
bool vconfirmbtswdlinprogress::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x0023acc8 vconfirmbtswdlinprogress::InitDataToDynamicWare
void vconfirmbtswdlinprogress::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btn_ok) {
        m_btn_ok->SetVisibility(true);
        m_btn_ok->SetText(0, 0x142ba);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x142c9);
    if (m_lines[1]) m_lines[1]->SetText(0x1435e);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 1) {
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btn_ok) m_btn_ok->SetY(0x61);
    } else if (lang == 2 || lang == 3) {
        if (m_lines[2]) m_lines[2]->SetText(0x14396);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btn_ok) m_btn_ok->SetY(0x89);
    } else if (lang == 4) {
        if (m_lines[2]) m_lines[2]->SetText(0x14396);
        if (m_lines[3]) m_lines[3]->SetText(0x143c9);
        if (m_background) m_background->SetSize(800, 0x134);
        if (m_backgroundline) m_backgroundline->SetY(0xb4);
        if (m_btn_ok) m_btn_ok->SetY(0xb1);
    }
}
