// File name is ours; stock name unknown.
//
// The frequency, preset and PS text VTunerMainPage builds in
// UpdateStationInfo (0x0012226c) and UpdatePresetsInfo (0x001232e4), lifted
// as pure functions. Text is UTF-8: outside Russian the unit is one glyph of
// the stock font (U+F848 "MHz" for FM, U+F849 "kHz" for AM); Russian
// (VDisplayProxy::GetLanguage 0x00050ad0 == 3) spells it out.
#ifndef RCD330_HMI_DISPLAY_PAGE_TUNER_TUNER_FORMAT_H
#define RCD330_HMI_DISPLAY_PAGE_TUNER_TUNER_FORMAT_H

#include <stdint.h>

enum {
    kTunerFirstAmBand = 3,      // status band 0..2 FM, 3..5 AM
    kTunerFmMaxFreq = 0x2a30,   // 10800 (10 kHz units)
    kTunerAmMaxFreq = 0x642,    // 1602 kHz
    kTunerAmPresetMax = 20000,  // UpdatePresetsInfo's AM limit
    kTunerLangRussian = 3,
    kTunerPresetSlots = 15      // 3 banks x 5 presets per band
};

bool TunerBandIsFm(uint8_t band);
// UpdateStationInfo's clamp: band 0 to 10800, band 3 to 1602, others as is.
uint16_t ClampTunerFreq(uint8_t band, uint16_t freq);
// FM: "%.1f " of freq / 100.0 + unit; AM: "%u " of freq + unit. Non-Russian unit.
void FormatTunerFreq(uint8_t band, uint16_t freq, char out[16]);
void FormatTunerFreqForLanguage(uint8_t band, uint16_t freq, int language, char out[16]);
// Preset button text: the frequency while freq <= 10800 (FM) / 20000 (AM);
// otherwise out = "" and false (stock shows text id 0x1aa5c "Empty").
// STOCK-QUIRK: a 0 word is formatted ("0.0 MHz").
bool FormatTunerPresetText(uint8_t band, uint16_t freq, int language, char out[16]);
// Preset `slot` (0..14) of the band's matrix half: word (slot + 1) +
// slot / 5, plus 18 for AM; 0 for a slot out of range.
uint16_t TunerPresetFreq(const uint8_t presets[0x48], uint8_t band, int slot);
// Matrix word (0..35) of preset `slot` (0..14) for the band side: the
// word TunerPresetFreq reads; -1 for a slot out of range. Name is ours.
int TunerPresetWord(uint8_t band, int slot);
// Frequency in [min, max] onto a slider of len pixels: 0 stays 0, other
// positions are one past (stock 0x0011db6c). Name is ours.
int FreqToSliderPos(int min, int max, int freq, int len);
// The 8 PS bytes of a status record as a NUL-terminated string.
void TunerPsText(const uint8_t ps[8], char out[9]);

#endif // RCD330_HMI_DISPLAY_PAGE_TUNER_TUNER_FORMAT_H
