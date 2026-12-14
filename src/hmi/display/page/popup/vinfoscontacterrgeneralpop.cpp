// Stock source: display/page/popup/vinfoscontacterrgeneralpop.cpp
#include "display/page/popup/vinfoscontacterrgeneralpop.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x8d;
const uint8_t kSlot = 0x51;
const unsigned kLineTextIds[6] = {0x820, 0x821, 0x822, 0x823, 0x824, 0x825};

} // namespace

// 0x001aa2e4 VInfoScontactErrGeneralPop::IgdtKeyHandler
unsigned VInfoScontactErrGeneralPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001aa530 VInfoScontactErrGeneralPop::VInfoScontactErrGeneralPop
VInfoScontactErrGeneralPop::VInfoScontactErrGeneralPop()
    : m_auto_ticks(0), m_hold_ticks(0), m_timer_active(false), m_hold_active(false), m_background(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010223b, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0x5a);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001aa1c4 VInfoScontactErrGeneralPop::~VInfoScontactErrGeneralPop
VInfoScontactErrGeneralPop::~VInfoScontactErrGeneralPop() {}

// 0x001aa508 VInfoScontactErrGeneralPop::Start
void VInfoScontactErrGeneralPop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// Stock 0x001aa19c (VInfoScontactErrGeneralPop::Stop; no decompile export)
void VInfoScontactErrGeneralPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001aa254 VInfoScontactErrGeneralPop::TouchScreenHandler
void VInfoScontactErrGeneralPop::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    (void)x;
    (void)y;
    if (type == 5 && IsActive()) VDisplayProxy::Instance()->ForceClosePage(kSlot);
}

// 0x001aa27c VInfoScontactErrGeneralPop::UpdateHeadlineDisplay
void VInfoScontactErrGeneralPop::UpdateHeadlineDisplay() {
    if (!m_timer_active) return;
    if (m_auto_ticks > 0) --m_auto_ticks;
    if (m_hold_active && m_hold_ticks > 0) {
        --m_hold_ticks;
        if (m_hold_ticks == 0) m_hold_active = false;
    }
    if (m_auto_ticks == 0 && m_hold_ticks == 0) {
        VDisplayProxy::Instance()->ClosePage(kSlot);
        m_timer_active = false;
    }
}

void VInfoScontactErrGeneralPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x001aa398 VInfoScontactErrGeneralPop::InitDataToDynamicWare
void VInfoScontactErrGeneralPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x12070);
    m_auto_ticks = 0xfa;
    m_hold_ticks = 100;
    m_timer_active = true;
    m_hold_active = true;
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 1) {
        if (m_background) m_background->SetSize(800, 0x5a);
    } else if (lang == 2 || lang == 3 || lang == 4) {
        if (m_lines[1]) m_lines[1]->SetText(0x12131);
        if (m_background) m_background->SetSize(800, 0x82);
    }
}
