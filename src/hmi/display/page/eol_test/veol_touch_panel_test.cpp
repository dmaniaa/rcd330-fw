// Stock source: display/page/eol_test/veol_touch_panel_test.cpp
#include "display/page/eol_test/veol_touch_panel_test.h"

#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/igdt/extend/igdt_wrapper.h"

namespace {

const uint8_t kScrEolTouchPanelTest = 0x28;

} // namespace

// 0x003a51dc VEolTouchPanelTestPage::VEolTouchPanelTestPage
VEolTouchPanelTestPage::VEolTouchPanelTestPage()
    : m_touch_mask(0) {
    SetScreenId(kScrEolTouchPanelTest);
}

// 0x003a524c VEolTouchPanelTestPage::~VEolTouchPanelTestPage
VEolTouchPanelTestPage::~VEolTouchPanelTestPage() {}

// 0x003a52d0 VEolTouchPanelTestPage::Start
void VEolTouchPanelTestPage::Start() {
    VBasePage::Start();
    m_touch_mask = 0;
    hmi_wrapper_igdt_insert_page(kScrEolTouchPanelTest, 0, this);
}

// Outside Ghidra export (0x003a52f0): VEolTouchPanelTestPage::End
void VEolTouchPanelTestPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScrEolTouchPanelTest, 0);
}

// 0x003a5314 VEolTouchPanelTestPage::updateTouchCount
void VEolTouchPanelTestPage::updateTouchCount() {
    if (m_touch_mask == 0x1f) {
        VBAPProxy::Instance()->OnSetBAPEolResponse(0x0c, 1);
        VDisplayProxy::Instance()->RemovePage(kScrEolTouchPanelTest);
    }
}

// 0x003a534c VEolTouchPanelTestPage::IgdtTouchScreenHandler
bool VEolTouchPanelTestPage::DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev) {
    if (VBasePage::DispatchIgdtTouch(tag, ev)) return true;
    if ((ev.type & 0xffu) != IGDT_TOUCH_RELEASE) return true;
    const uint8_t bit = EolTouchPanelTagBit(tag);
    if (bit == 0) return false;
    m_touch_mask |= bit;
    updateTouchCount();
    return true;
}

// Outside Ghidra export (0x003a51d0): hmi_eol_touch_panel_test_event_handler
unsigned VEolTouchPanelTestPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    hmi_wrapper_igdt_release_key(key);
    return 1;
}
