// File name is ours; stock name unknown.
#include "control_logic/subsystem/amfm/amfm_cmd.h"

namespace {

AmfmCmd Make(uint8_t n, uint8_t item, uint8_t p1, uint8_t p2) {
    AmfmCmd c;
    c.len = (uint8_t)(4 + n);
    c.b[0] = 0x8f;
    c.b[1] = 0x22;
    c.b[2] = 0x00;
    c.b[3] = n;
    c.b[4] = item;
    c.b[5] = p1;
    c.b[6] = p2;
    return c;
}

AmfmCmd Nothing() {
    AmfmCmd c = Make(0, 0, 0, 0);
    c.len = 0;
    return c;
}

// Preset index 0..5 -> 1..6; 0 on out of range (DEVIATION: stock sends i+1 unchecked).
bool PresetOk(int index) {
    return index >= 0 && index <= 5;
}

} // namespace

// Bytes of 0x000ad104 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdGetCurrentInfo() {
    return Make(1, 0x3d, 0, 0);
}

// Bytes of 0x000ad1a4 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdTunerList() {
    return Make(3, 0x3b, 0x00, 0x00);
}

// Bytes of 0x000ad1f0 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdGetStaionListInfo(uint8_t listType) {
    return Make(3, 0x3c, listType, 0x00);
}

// Bytes of 0x000ad29c (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdManualSeekUp() {
    return Make(3, 0x37, 0x00, 0x01);
}

// Bytes of 0x000ad34c (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdManualSeekDn() {
    return Make(3, 0x37, 0x01, 0x01);
}

// Bytes of 0x000ad400 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdManualRepeatSeekUp() {
    return Make(3, 0x38, 0x00, 0x07);
}

// Bytes of 0x000ad4ac (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdManualRepeatSeekDn() {
    return Make(3, 0x38, 0x01, 0x07);
}

// Bytes of 0x000ad560 (sender in vamfmproxy.cpp). steps == 0: stock sends nothing.
AmfmCmd AmfmCmdStep(int steps) {
    if (steps == 0) {
        return Nothing();
    }
    uint8_t down = steps < 0 ? 1 : 0;
    uint32_t mag = steps < 0 ? (uint32_t)(-steps) : (uint32_t)steps;
    return Make(3, 0x37, (uint8_t)(down | (uint8_t)((mag & 0xff) << 1)), 0x01);
}

// Bytes of 0x000ad5d4 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdSeekUp() {
    return Make(3, 0x37, 0x00, 0x02);
}

// Bytes of 0x000ad680 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdSeekDn() {
    return Make(3, 0x37, 0x01, 0x02);
}

// Bytes of 0x000ad738 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdSeekStop() {
    return Make(3, 0x37, 0x02, 0x00);
}

// Bytes of 0x000ad7e8 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdSeekCancel() {
    return Make(3, 0x37, 0x03, 0x00);
}

// Bytes of 0x000ad88c (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdStationListType(int mode) {
    return Make(3, 0x33, mode == 1 ? 2 : 1, 0xff);
}

// Bytes of 0x000ad8f4 (sender in vamfmproxy.cpp). bandIdx < 3: p1 = 0x0b/0x0c/0x0a
// for mode 2/3/other; 3..5: 0x0e/0x0f/0x0d; >= 6: p1 = 0. p2 is always 0.
AmfmCmd AmfmCmdBandMode(uint8_t bandIdx, int mode) {
    uint8_t p1 = 0;
    if (bandIdx < 3) {
        p1 = mode == 2 ? 0x0b : (mode == 3 ? 0x0c : 0x0a);
    } else if (bandIdx < 6) {
        p1 = mode == 2 ? 0x0e : (mode == 3 ? 0x0f : 0x0d);
    }
    return Make(3, 0x34, p1, 0x00);
}

// Bytes of 0x000ad9b0 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdPrestSet(int index) {
    if (!PresetOk(index)) {
        return Nothing();
    }
    return Make(3, 0x35, (uint8_t)(index + 1), 0xff);
}

// Bytes of 0x000ada68 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdPrestCall(int index) {
    if (!PresetOk(index)) {
        return Nothing();
    }
    return Make(3, 0x36, (uint8_t)(index + 1), 0xff);
}

// Bytes of 0x000adb2c (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdScan() {
    return Make(3, 0x40, 0x00, 0x00);
}

// Bytes of 0x000adbd0 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdScanStop() {
    return Make(3, 0x40, 0x04, 0x00);
}

// Bytes of 0x000adc80 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdScanCancle() {
    return Make(3, 0x40, 0x06, 0x00);
}

// Bytes of 0x000add30 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdAutoStore() {
    return Make(3, 0x3e, 0x00, 0x04);
}

// Bytes of 0x000add84 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdAutoStoreCancel() {
    return Make(3, 0x3e, 0x02, 0x00);
}

// Bytes of 0x000ade30 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdInitAutoStore() {
    return Make(3, 0x3f, 0x00, 0x00);
}

// Bytes of 0x000ade7c (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdInitAutoStoreCancel() {
    return Make(3, 0x3f, 0x02, 0x00);
}

// Bytes of 0x000adf18 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdSetFrequency(uint16_t freq) {
    return Make(3, 0x65, (uint8_t)(freq >> 8), (uint8_t)(freq & 0xff));
}

// Bytes of 0x000adff0 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdDeletePreset(int index) {
    if (!PresetOk(index)) {
        return Nothing();
    }
    return Make(3, 0x4a, (uint8_t)(index + 1), 0x00);
}

// Bytes of 0x000ae094 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdDeletePresetAll() {
    return Make(3, 0x49, 0x00, 0x00);
}

// Bytes of 0x000ae128 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdSetSeekmode(int mode) {
    return Make(3, 0x48, mode == 1 ? 0x08 : (mode == 2 ? 0x07 : 0x00), 0x00);
}

// Bytes of 0x000ae1f0 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdGetSeekmode() {
    return Make(3, 0x4e, 0x00, 0x00);
}

// Bytes of 0x000aeaf4 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdSetSortingSTL(int mode) {
    return Make(3, 0x47, mode == 1 ? 0x09 : (mode == 2 ? 0x0a : 0x00), 0x00);
}

// Bytes of 0x000aebbc (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdStationList() {
    return Make(3, 0x39, 0x00, 0x00);
}

// Bytes of 0x000aec08 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdStationOrPresetNext() {
    return Make(3, 0x4b, 0x00, 0x00);
}

// Bytes of 0x000aecb0 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdStationOrPresetPrevious() {
    return Make(3, 0x4b, 0x01, 0x00);
}

// Bytes of 0x000aed60 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdStationListParam(uint8_t p) {
    return Make(3, 0x4c, p, 0x00);
}

// Bytes of 0x000aedb0 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdStationlistBack() {
    return Make(3, 0x3a, 0x00, 0x00);
}

// Bytes of 0x000aee44 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdStationlistStorePreset(uint8_t band, int index) {
    return Make(3, 0x4d, band, (uint8_t)(index + 1));
}

// Bytes of 0x000aeef8 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdParaSetStart() {
    return Make(3, 0x5f, 0x00, 0x00);
}

// Bytes of 0x000af070 (sender in vamfmproxy.cpp); the sender then sends GetSeekmode.
AmfmCmd AmfmCmdFactroyReset() {
    return Make(3, 0x50, 0x00, 0x00);
}

// Bytes of 0x000af164 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdBand(uint8_t band) {
    return Make(2, 0x30, band, 0x00);
}

// Bytes of 0x000af1b4 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdBandQuery31() {
    return Make(1, 0x31, 0x00, 0x00);
}

// Bytes of 0x000af298 (sender in vamfmproxy.cpp).
AmfmCmd AmfmCmdBandQuery4f() {
    return Make(1, 0x4f, 0x00, 0x00);
}
