// Stock source: display/page/popup/vphonecallextpop.cpp
#include "display/page/popup/vphonecallextpop.h"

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

const uint8_t kScreen = 0x7a;
const uint8_t kSlot = 0xa4;
const unsigned kLineTextIds[4] = {0x7a5, 0x7a6, 0x7a7, 0x7a8};

} // namespace

// 0x001aecd0 vPhoneCallExt::IgdtKeyHandler
unsigned vPhoneCallExt::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001aed4c vPhoneCallExt::vPhoneCallExt
vPhoneCallExt::vPhoneCallExt() : m_pop_bg(0) {
    m_pop_bg = ControlCreator::CreateComposite(this, kScreen, 0x401021b5, 0, -3, 800, 0xbc, 3);
    for (int i = 0; i < 4; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        AddChild(m_lines[i]);
    }
}

// 0x001aeed4 vPhoneCallExt::~vPhoneCallExt
vPhoneCallExt::~vPhoneCallExt() {}

// 0x001aef58 vPhoneCallExt::Start
void vPhoneCallExt::Start() {
    VBasePage::Start();
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 3) {
        if (m_lines[0]) m_lines[0]->SetText(0x1b673);
        if (m_lines[1]) m_lines[1]->SetText(0x1b71e);
        if (m_lines[2]) m_lines[2]->SetText(0x1b819);
        if (m_lines[3]) m_lines[3]->SetText("", 0);
        if (m_pop_bg) m_pop_bg->SetSize(800, 0xaa);
    } else if (lang == 2 || lang == 4) {
        if (m_lines[0]) m_lines[0]->SetText(0x1b673);
        if (m_lines[1]) m_lines[1]->SetText(0x1b71e);
        if (m_lines[2]) m_lines[2]->SetText(0x1b819);
        if (m_lines[3]) m_lines[3]->SetText(0x1b8cf);
        if (m_pop_bg) m_pop_bg->SetSize(800, 0xd2);
    } else {
        if (m_lines[0]) m_lines[0]->SetText(0x1b673);
        if (m_lines[1]) m_lines[1]->SetText(0x1b71e);
        if (m_lines[2]) m_lines[2]->SetText("", 0);
        if (m_lines[3]) m_lines[3]->SetText("", 0);
        if (m_pop_bg) m_pop_bg->SetSize(800, 0x82);
    }
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// Stock 0x001af5e0 (vPhoneCallExt::Stop; no decompile export)
void vPhoneCallExt::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

void vPhoneCallExt::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}
