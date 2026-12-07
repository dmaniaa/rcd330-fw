// File name is ours; stock name unknown.
#include "display/page/tuner/vtunerdata.h"

#include <string.h>

namespace {

VTunerData* g_tunerData = 0;

const int kStationPsOffset = 2;  // status [2..9], VTunerData +0xe..+0x15
const int kStationPsLen = 8;

} // namespace

// 0x00198ef4 VTunerData::VTunerData
VTunerData::VTunerData() : m_hasStationInfo(0), m_subPageFlag(0), m_stationListFm(1) {
    memset(m_stationInfo, 0, sizeof(m_stationInfo));
    memset(m_presets, 0, sizeof(m_presets));
}

// 0x00199144 VTunerData::Instance
VTunerData* VTunerData::Instance() {
    if (g_tunerData == 0) {
        g_tunerData = new VTunerData();
    }
    return g_tunerData;
}

// 0x001992c0 VTunerData::SetStationInfo
void VTunerData::SetStationInfo(const uint8_t raw[kAmfmStatusLen]) {
    memset(m_stationInfo, 0, sizeof(m_stationInfo));
    memcpy(m_stationInfo, raw, sizeof(m_stationInfo));
    m_hasStationInfo = 1;
}

// 0x0019931c VTunerData::GetStationInfo
void VTunerData::GetStationInfo(uint8_t out[kAmfmStatusLen]) const {
    memcpy(out, m_stationInfo, sizeof(m_stationInfo));
}

// Ours: in-place view of the status record.
const uint8_t* VTunerData::StationInfo() const {
    return m_stationInfo;
}

// 0x00199330 VTunerData::HasStationInfo
bool VTunerData::HasStationInfo() const {
    return m_hasStationInfo != 0;
}

// Stock 0x00199348 (no decompile export: Ghidra folds it into 0x00199338),
// called by VAMFMProxy 0x000af394 on an audio-source change.
void VTunerData::ClearStationPs() {
    memset(m_stationInfo + kStationPsOffset, 0, kStationPsLen);
}

// 0x00199278 VTunerData::SetPresets
void VTunerData::SetPresets(const uint8_t raw[kAmfmPresetsLen]) {
    memset(m_presets, 0, sizeof(m_presets));
    memcpy(m_presets, raw, sizeof(m_presets));
}

// 0x001992ac VTunerData::GetPresets
void VTunerData::GetPresets(uint8_t out[kAmfmPresetsLen]) const {
    memcpy(out, m_presets, sizeof(m_presets));
}

// Ours: in-place view of the preset matrix.
const uint8_t* VTunerData::Presets() const {
    return m_presets;
}

// 0x00199338 VTunerData::SetSubPageFlag
void VTunerData::SetSubPageFlag(uint8_t flag) {
    m_subPageFlag = flag;
}

// 0x00199370 VTunerData::SetStationListFm
void VTunerData::SetStationListFm(uint8_t fm) {
    m_stationListFm = fm;
}

// 0x00199378 VTunerData::StationListFm
uint8_t VTunerData::StationListFm() const {
    return m_stationListFm;
}

// 0x00199218 VTunerData::SetStoreStation
void VTunerData::SetStoreStation(const StoreStationInfo* info) {
    if (!info) return;
    m_storeStation = *info;
}

// 0x00199244 VTunerData::GetStoreStation
void VTunerData::GetStoreStation(StoreStationInfo* out) const {
    if (!out) return;
    *out = m_storeStation;
}
