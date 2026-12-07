// File name is ours; stock name unknown.
//
// Tuner data store (stock singleton 0x00199144, 0x68 bytes). VAMFMProxy::
// RecieveVmfMsg (0x000ae28c) keeps the last 0x3d status and 0x3f preset
// matrix here while the tuner page (screen 0xf9) is not on top, so the page
// draws the right station at first paint (VTunerMainPage PopFront 0x0011ffdc
// reads it back). Portable: no Qt.
//
// Stock fills it on the VMF thread and reads it on the display thread
// without a lock; ours keeps that (byte copies only).
#ifndef RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERDATA_H
#define RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERDATA_H

#include <stdint.h>

#include <string>

#include "control_logic/subsystem/proxy_decoders.h"

class VTunerData {
public:
    // Selected station carried into the store-preset page (stock: two QStrings
    // at +0x0 / +0x4 and an empty-list byte at +0x8). Portable: std::string.
    struct StoreStationInfo {
        std::string freq;
        std::string ps;
        uint8_t empty;
        StoreStationInfo() : empty(0) {}
    };

    static VTunerData* Instance();

    // Status record (kAmfmStatusLen bytes, layout in proxy_decoders.h) at
    // +0xc; storing one sets +0x62.
    void SetStationInfo(const uint8_t raw[kAmfmStatusLen]);
    void GetStationInfo(uint8_t out[kAmfmStatusLen]) const;
    const uint8_t* StationInfo() const;
    // +0x62: a status was stored since boot. Name is ours.
    bool HasStationInfo() const;
    // Zeroes the PS bytes of the status (status [2..9]). Name is ours.
    void ClearStationPs();

    // Preset matrix (kAmfmPresetsLen bytes) at +0x1a.
    void SetPresets(const uint8_t raw[kAmfmPresetsLen]);
    void GetPresets(uint8_t out[kAmfmPresetsLen]) const;
    const uint8_t* Presets() const;

    // +0x63, set to 1 by the tuner setup, auto-store and store-preset pages;
    // stock never reads it back. Name is ours.
    void SetSubPageFlag(uint8_t flag);
    // +0x64: the station list shows FM (1, the default) or AM (0); written by
    // VTunerStationList from VAMFMProxy +0x4a. Names are ours.
    void SetStationListFm(uint8_t fm);
    uint8_t StationListFm() const;

    // +0x00..+0x08: station selected by long-press on the station list (0x00199218 / 0x00199244).
    void SetStoreStation(const StoreStationInfo* info);
    void GetStoreStation(StoreStationInfo* out) const;

private:
    VTunerData();

    StoreStationInfo m_storeStation;        // +0x00..+0x08
    uint8_t m_stationInfo[kAmfmStatusLen];  // +0x0c
    uint8_t m_presets[kAmfmPresetsLen];     // +0x1a
    uint8_t m_hasStationInfo;               // +0x62
    uint8_t m_subPageFlag;                  // +0x63
    uint8_t m_stationListFm;                // +0x64
};

#endif // RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERDATA_H
