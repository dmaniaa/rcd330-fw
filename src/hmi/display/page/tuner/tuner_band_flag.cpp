// File name is ours; stock name unknown.
#include "display/page/tuner/tuner_band_flag.h"

namespace {

// Plain volatile bytes / ints, as stock writes impl +0x14f from the VMF
// thread with a plain store. Each is a single aligned word or byte (atomic
// on ARMv7) and no other data is published through them, so no barrier is
// needed: a reader sees either the old or the new value.
volatile uint8_t g_bandChanging = 0;
// Only the display thread changes it; the VMF thread only reads it.
volatile int g_livePages = 0;

} // namespace

void TunerBandFlagPageCreated() {
    g_livePages = g_livePages + 1;
}

void TunerBandFlagPageDestroyed() {
    if (g_livePages > 0) g_livePages = g_livePages - 1;
}

void TunerBandFlagReset() {
    g_bandChanging = 0;
}

void TunerBandFlagSet(uint8_t on) {
    g_bandChanging = on;
}

void TunerBandFlagSetFromVmf(uint8_t on) {
    if (g_livePages > 0) g_bandChanging = on;
}

uint8_t TunerBandFlagGet() {
    return g_bandChanging;
}

int TunerBandFlagLivePages() {
    return g_livePages;
}
