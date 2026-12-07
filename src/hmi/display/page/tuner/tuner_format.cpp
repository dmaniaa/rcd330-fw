// File name is ours; stock name unknown.
#include "display/page/tuner/tuner_format.h"

#include <stdio.h>
#include <string.h>

namespace {

const int kOutLen = 16;
const char kFmUnit[] = "\xef\xa1\x88";              // QChar(0xf848)
const char kAmUnit[] = "\xef\xa1\x89";              // QChar(0xf849)
const char kFmUnitRu[] = "\xd0\x9c\xd0\x93\xd1\x86";  // 0x00414414
const char kAmUnitRu[] = "\xd0\xba\xd0\x93\xd1\x86";  // 0x00414420
const int kAmPresetWordOffset = 0x12;
const int kPresetsPerBank = 5;

} // namespace

bool TunerBandIsFm(uint8_t band) {
    return band < kTunerFirstAmBand;
}

// From UpdateStationInfo (0x0012226c): it clamps and writes back the page's
// copy of the frequency before formatting it.
uint16_t ClampTunerFreq(uint8_t band, uint16_t freq) {
    if (band == 0 && freq > kTunerFmMaxFreq) {
        return kTunerFmMaxFreq;
    }
    if (band == kTunerFirstAmBand && freq > kTunerAmMaxFreq) {
        return kTunerAmMaxFreq;
    }
    return freq;
}

void FormatTunerFreq(uint8_t band, uint16_t freq, char out[16]) {
    FormatTunerFreqForLanguage(band, freq, 0, out);
}

// From 0x0012226c / 0x001232e4: FM QString::sprintf("%.1f ", freq / 100.0),
// AM QString("%1 ").arg(freq) (width 0, base 10), then the unit.
void FormatTunerFreqForLanguage(uint8_t band, uint16_t freq, int language, char out[16]) {
    const bool ru = language == kTunerLangRussian;
    if (TunerBandIsFm(band)) {
        snprintf(out, kOutLen, "%.1f %s", freq / 100.0, ru ? kFmUnitRu : kFmUnit);
    } else {
        snprintf(out, kOutLen, "%u %s", (unsigned)freq, ru ? kAmUnitRu : kAmUnit);
    }
}

// From UpdatePresetsInfo (0x001232e4): freq < limit and freq == limit both
// format the frequency; above it the text stays empty.
bool FormatTunerPresetText(uint8_t band, uint16_t freq, int language, char out[16]) {
    const uint16_t limit = TunerBandIsFm(band) ? kTunerFmMaxFreq : kTunerAmPresetMax;
    if (freq > limit) {
        out[0] = '\0';
        return false;
    }
    FormatTunerFreqForLanguage(band, freq, language, out);
    return true;
}

// From UpdatePresetsInfo (0x001232e4): word 0 of each 6-word bank is unused.
uint16_t TunerPresetFreq(const uint8_t presets[0x48], uint8_t band, int slot) {
    const int word = TunerPresetWord(band, slot);
    if (word < 0) {
        return 0;
    }
    return (uint16_t)(presets[2 * word] | (presets[2 * word + 1] << 8));
}

int TunerPresetWord(uint8_t band, int slot) {
    if (slot < 0 || slot >= kTunerPresetSlots) {
        return -1;
    }
    int word = slot + 1 + slot / kPresetsPerBank;
    if (!TunerBandIsFm(band)) {
        word += kAmPresetWordOffset;
    }
    return word;
}

// 0x0011db6c FreqToSliderPos
int FreqToSliderPos(int min, int max, int freq, int len) {
    if (max == min) return 0;
    const int pos = len * (freq - min) / (max - min);
    return pos != 0 ? pos + 1 : 0;
}

// From 0x0012226c: the 8 PS bytes plus a NUL byte.
void TunerPsText(const uint8_t ps[8], char out[9]) {
    memcpy(out, ps, 8);
    out[8] = '\0';
}
