// Stock source: display/page/popup/vinfocontactavailablepop.cpp
#include "display/page/popup/vinfocontactavailablepop.h"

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

const uint8_t kScreen = 0xc1;
const uint8_t kSlot = 0x50;
const unsigned kLineTextIds[6] = {0x9bb, 0x9bc, 0x9bd, 0x9be, 0x9bf, 0x9c0};

} // namespace

// 0x001abfac scr_popup_info_bt_contact_available_event_handler
unsigned VInfoContactAvailablePop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001ac1a0 VInfoContactAvailablePop::VInfoContactAvailablePop
VInfoContactAvailablePop::VInfoContactAvailablePop() : m_background(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010250f, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0x5a);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001abe78 VInfoContactAvailablePop::~VInfoContactAvailablePop
VInfoContactAvailablePop::~VInfoContactAvailablePop() {}

// 0x001ac178 VInfoContactAvailablePop::Start
void VInfoContactAvailablePop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

void VInfoContactAvailablePop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001abf08 VInfoContactAvailablePop::TouchScreenEvent
void VInfoContactAvailablePop::TouchScreenHandler(int32_t x, int32_t y, int raw_type) {
    (void)x;
    (void)y;
    if (raw_type == 5 && IsActive()) {
        VDisplayProxy::Instance()->ForceClosePage(kSlot);
    }
}

// 0x001ac060 VInfoContactAvailablePop::InitDataToDynamicWare
void VInfoContactAvailablePop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x14ba0);
}
