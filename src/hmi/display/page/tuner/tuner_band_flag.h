// File name is ours; stock name unknown.
// The tuner page's band-changing flag (stock VTunerMainPageImpl_ +0x14f) and
// the count of live VTunerMainPage objects, kept outside the page so that
// VAMFMProxy's VMF thread never touches a page object. Portable (no Qt) so
// the host tests cover it.
#ifndef RCD330_HMI_DISPLAY_PAGE_TUNER_TUNER_BAND_FLAG_H
#define RCD330_HMI_DISPLAY_PAGE_TUNER_TUNER_BAND_FLAG_H

#include <stdint.h>

// Display thread: VTunerMainPage ctor / dtor. VPageManager::RemovePage
// deletes a removed page one removal later, so an old page's dtor can run
// after a new page's ctor; hence a count, not a bool.
void TunerBandFlagPageCreated();
void TunerBandFlagPageDestroyed();
// VTunerMainPageImpl_ ctor (stock zeroes +0x14f there).
void TunerBandFlagReset();
// Display thread (SetTunerBandChangingFlag).
void TunerBandFlagSet(uint8_t on);
// VMF thread: lands only while a tuner page is live. No lock, no wait.
void TunerBandFlagSetFromVmf(uint8_t on);
uint8_t TunerBandFlagGet();
int TunerBandFlagLivePages();

#endif
