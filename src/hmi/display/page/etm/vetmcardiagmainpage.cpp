// Stock source: display/page/etm/vetmcardiagmainpage.cpp
#include "display/page/etm/vetmcardiagmainpage.h"

namespace {

const uint8_t kScrEtmCarDiag = 0x30;

} // namespace

// 0x0023e4c0 VETMCarDiagMainPage::VETMCarDiagMainPage
VETMCarDiagMainPage::VETMCarDiagMainPage() {
    SetScreenId(kScrEtmCarDiag);
}

VETMCarDiagMainPage::~VETMCarDiagMainPage() {}

void VETMCarDiagMainPage::Start() {
    SetActive(true);
    VBasePage::Start();
}

void VETMCarDiagMainPage::Stop() {
    VBasePage::Stop();
}

unsigned VETMCarDiagMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}
