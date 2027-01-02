// Stock source: display/page/etm/vetmhwpartspage.cpp
#include "display/page/etm/vetmhwpartspage.h"

namespace {

const uint8_t kScrEtmHwParts = 0x36;

} // namespace

// 0x00247578 VETMHardwarePartsPage::VETMHardwarePartsPage
VETMHardwarePartsPage::VETMHardwarePartsPage()
    : m_dirty(0) {
    SetScreenId(kScrEtmHwParts);
}

// 0x002471c8 VETMHardwarePartsPage::~VETMHardwarePartsPage
VETMHardwarePartsPage::~VETMHardwarePartsPage() {}

// Vtable slot 0x9c at 0x00247164 (outside Ghidra export): VETMHardwarePartsPage::Start
void VETMHardwarePartsPage::Start() {
    SetActive(true);
    VBasePage::Start();
}

void VETMHardwarePartsPage::Stop() {
    VBasePage::Stop();
}

// Vtable slot 0x100 at 0x00247170 (outside Ghidra export): VETMHardwarePartsPage::ReceiveMsg
void VETMHardwarePartsPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// VETMHardwarePartsPage::IgdtKeyHandler (stock 0x00247570, outside Ghidra export)
unsigned VETMHardwarePartsPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}
