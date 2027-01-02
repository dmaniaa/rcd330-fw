// Stock source: display/page/etm/vetmtouchscreentest.cpp
#include "display/page/etm/vetmtouchscreentest.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmTouchTest = 0x46;
const uint32_t kTagTouchCanvas = 0x100002u;
const uint32_t kTagTouchCrosshair = 0x4010119bu;

} // namespace

// 0x0022be94 VETMTouchScreenTestPage::VETMTouchScreenTestPage
VETMTouchScreenTestPage::VETMTouchScreenTestPage()
    : m_text_x(0),
      m_text_y(0) {
    SetScreenId(kScrEtmTouchTest);

    m_text_x = new IgdtTextItem(0x3bf);
    m_text_x->SetText("X: 0", 0);
    AddChild(m_text_x);

    m_text_y = new IgdtTextItem(0x3c0);
    m_text_y->SetText("Y: 0", 0);
    AddChild(m_text_y);
}

// 0x0022b8d8 VETMTouchScreenTestPage::~VETMTouchScreenTestPage
VETMTouchScreenTestPage::~VETMTouchScreenTestPage() {}

// 0x0022c088 VETMTouchScreenTestPage::init_screen
void VETMTouchScreenTestPage::Start() {
    SetActive(true);
    hmi_wrapper_igdt_set_xy(kTagTouchCrosshair, -4, -4);
    VBasePage::Start();
}

// 0x0022b9cc VETMTouchScreenTestPage::IgdtTouchScreenHandler
bool VETMTouchScreenTestPage::DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev) {
    if (tag != kTagTouchCanvas) return false;
    if (ev.type == IGDT_TOUCH_PRESS) {
        hmi_wrapper_igdt_set_xy(kTagTouchCrosshair,
                                static_cast<int16_t>(ev.x - 4),
                                static_cast<int16_t>(ev.y - 4));
        char buf[24];
        if (m_text_x) {
            EtmFormatTouchCoord('X', ev.x, buf);
            m_text_x->SetText(buf, 0);
        }
        if (m_text_y) {
            EtmFormatTouchCoord('Y', ev.y, buf);
            m_text_y->SetText(buf, 0);
        }
    }
    return true;
}

// 0x0022b960 VETMTouchScreenTestPage::RREPushHandler
void VETMTouchScreenTestPage::RREPushHandler(int state) {
    (void)state;
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScrEtmTouchTest) ||
            !VDisplayProxy::Instance()->IsPopupStackClear()) {
            return;
        }
    }
    VDisplayProxy::Instance()->RemovePage(kScrEtmTouchTest);
}

// 0x0022be18 VETMTouchScreenTestPage::IgdtKeyHandler
unsigned VETMTouchScreenTestPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    if (key == 2) {
        if (state == 4) {
            VDisplayProxy::Instance()->RemovePage(kScrEtmTouchTest);
        }
        return hmi_wrapper_igdt_release_key(2) ? 1 : 0;
    }
    if (key == 6) {
        if (VBasePage* page = VPageManager::Instance()->FindPage(kScrEtmTouchTest)) {
            page->RREPushHandler(state);
        }
        return hmi_wrapper_igdt_release_key(6) ? 1 : 0;
    }
    return 0;
}
