// Stock source: display/page/etm/vetmcarmucodepage.cpp
#include "display/page/etm/vetmcarmucodepage.h"

namespace {

const uint8_t kScrEtmCarMuCode = 0x31;

} // namespace

// 0x0023e64c VETMCarMuCodePage::VETMCarMuCodePage
VETMCarMuCodePage::VETMCarMuCodePage() {
    SetScreenId(kScrEtmCarMuCode);
}

VETMCarMuCodePage::~VETMCarMuCodePage() {}

void VETMCarMuCodePage::Start() {
    SetActive(true);
    VBasePage::Start();
}

void VETMCarMuCodePage::Stop() {
    VBasePage::Stop();
}

unsigned VETMCarMuCodePage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}
