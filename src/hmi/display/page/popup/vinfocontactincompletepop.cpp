// Stock source: display/page/popup/vinfocontactincompletepop.cpp
#include "display/page/popup/vinfocontactincompletepop.h"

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

const uint8_t kScreen = 0xc2;
const uint8_t kSlot = 0x5b;
const unsigned kLineTextIds[6] = {0x9c1, 0x9c2, 0x9c3, 0x9c4, 0x9c5, 0x9c6};

} // namespace

// 0x001ac898 scr_popup_info_bt_contact_incomplete_event_handler
unsigned VInfoContactIncompletePop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001acb04 VInfoContactIncompletePop::VInfoContactIncompletePop
VInfoContactIncompletePop::VInfoContactIncompletePop() : m_background(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102510, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0x5a);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001ac764 VInfoContactIncompletePop::~VInfoContactIncompletePop
VInfoContactIncompletePop::~VInfoContactIncompletePop() {}

// 0x001acadc VInfoContactIncompletePop::Start
void VInfoContactIncompletePop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

void VInfoContactIncompletePop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001ac7f4 VInfoContactIncompletePop::TouchScreenEvent
void VInfoContactIncompletePop::TouchScreenHandler(int32_t x, int32_t y, int raw_type) {
    (void)x;
    (void)y;
    if (raw_type == 5 && IsActive()) {
        VDisplayProxy::Instance()->ForceClosePage(kSlot);
    }
}

// 0x001ac94c VInfoContactIncompletePop::InitDataToDynamicWare
void VInfoContactIncompletePop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x14c2a);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 1) {
        if (m_background) m_background->SetSize(800, 0x5a);
    } else {
        if (m_lines[1]) m_lines[1]->SetText(0x14c94);
        if (m_background) m_background->SetSize(800, 0x82);
    }
}
