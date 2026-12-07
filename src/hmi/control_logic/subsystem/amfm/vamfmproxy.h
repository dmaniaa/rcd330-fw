// Stock source: control_logic/subsystem/amfm/vamfmproxy.cpp
//
// AM/FM tuner on the VIP (via opt/vgw, group 0x6f). The On*Opera senders
// send the stock VAMFMProxy commands byte for byte (amfm_cmd.h);
// RecieveVmfMsg keeps the last tuner status, parameter block, seek mode and
// band limits, fills VTunerData while the tuner page is not the base page,
// and forwards every handled item to VControlTask and VDisplayTask.
//
// Threads: RecieveVmfMsg runs on the VMF thread with the VmfThread listener
// mutex held; it never takes the page mutex and never blocks. The senders
// and getters run on the VControlTask / VDisplayTask threads. As in stock,
// the byte members are shared between those threads without a lock.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_AMFM_VAMFMPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_AMFM_VAMFMPROXY_H

#include <stdint.h>

#include "control_logic/subsystem/proxy_decoders.h"
#include "service/utility/vbaseproxy.h"

class VAMFMProxy : public VBaseProxy {
public:
    static VAMFMProxy* Instance();

    void Init();

    // Senders (stock spelling; names marked "ours" have no stock log).
    void OnGetCurrentInfoOpera();
    void OnGetTunerListOpera();               // name is ours
    void OnGetStaionListInfoOpera();          // list type from +0x4a
    void OnManualSeekUpOpera();
    void OnManualSeekDnOpera();
    void OnManualRepeatSeekUpOpera();
    void OnManualRepeatSeekDnOpera();
    void OnStepOpera(int steps);              // name is ours
    void OnSeekUpOpera();
    void OnSeekDnOpera();
    void OnSeekStopOpera();
    void OnSeekCancelOpera();
    void OnStationListTypeOpera(int mode);    // name is ours; stores +0x4a
    void OnBandModeOpera(int mode);           // name is ours; band from +0x12
    void OnPrestSetOpera(char index);
    void OnPrestCallOpera(char index);
    void OnScanOpera();
    void OnScanStopOpera();
    void OnScanCancleOpera();
    void OnAutoStoreOpera();                  // name is ours
    void OnAutoStoreCancelOpera();
    void OnInitAutoStoreOpera();              // name is ours
    void OnInitAutoStoreCancelOpera();
    void OnSetFrequencyOpera();               // +0x38 when +0x3e is set
    void OnDeletePresetOpera(char index);
    void OnDeletePresetAllOpera();
    void OnSetSeekmodeOpera(int mode);
    void OnGetSeekmodeOpera();
    void OnSetSortingSTLOpera(int mode);
    void OnStationListOpera();                // name is ours
    void OnStationOrPresetNextOpera();
    void OnStationOrPresetPreviousOpera();
    void OnStationListParamOpera(uint8_t p);  // name is ours
    void OnStationlistBackOpera();
    void OnStationlistStorePresetOpera(char index);  // band from +0x16
    void OnParaSetStartOpera();
    void OnParaSettedDataSendOpera();         // +0x17 parameter block
    void OnFactroyResetOpera();
    void OnBandOpera(uint8_t band);           // name is ours
    void OnBandQuery31Opera();                // name is ours
    void OnSendItem32Opera(const uint8_t* data, int len);  // name is ours
    void OnBandQuery4fOpera();                // name is ours

    // Accessors (names are ours unless noted).
    void OnNotifyMsg(const uint8_t* msg);     // empty in stock
    void SetTunerState(uint8_t state);
    uint8_t GetTunerState() const;
    uint8_t GetPrevTunerState() const;
    uint8_t GetTunerBand() const;
    void SetStorePresetBand(uint8_t band);
    void SetSettingFreq(uint16_t freq);       // stock m_sSettingFreq
    uint8_t GetSeekModeType() const;          // stock m_uSeekModeType
    void SetTunerPageActive(uint8_t on);
    uint8_t GetTunerPageActive() const;
    uint8_t GetFlag3d() const;
    void SetFlag3d(uint8_t v);                // name is ours; stock pages write +0x3d
    void ClearStationPs();
    uint8_t GetStationListFlag() const;
    void SetStationListFlag(uint8_t on);
    void GetBandLimits(uint8_t out[kAmfmBandLimitsLen]) const;
    void SetCurrBand(int mode);               // stock m_uCurrBand
    uint8_t GetCurrBand() const;

    virtual void RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);

private:
    VAMFMProxy();
    void Send(const uint8_t* buf, uint8_t len);
    void Forward(uint8_t sub, const uint8_t* data, uint16_t len);

    uint8_t m_station_list_flag;               // +0x04 (1)
    // +0x05: the ctor sets 0, nothing reads it (not kept).
    uint8_t m_prev_tuner_state;                // +0x06 (1)
    uint8_t m_station_info[kAmfmStatusLen];    // +0x08: last 0x3d; band +0x12, state +0x14
    uint8_t m_store_preset_band;               // +0x16
    uint8_t m_para[kAmfmExtLen];               // +0x17: last 0x42
    uint16_t m_setting_freq;                   // +0x38 m_sSettingFreq
    uint8_t m_seek_mode_type;                  // +0x3a m_uSeekModeType
    uint8_t m_tuner_page_active;               // +0x3b (1)
    // +0x3c: the ctor sets 0, nothing reads it (not kept).
    uint8_t m_flag3d;                          // +0x3d: band push-up shown (tuner page)
    uint8_t m_freq_changed;                    // +0x3e
    uint8_t m_band_limits[kAmfmBandLimitsLen]; // +0x40: last 0x44
    uint8_t m_curr_band;                       // +0x4a m_uCurrBand: 1 FM, 2 AM, 0 unknown
};

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_AMFM_VAMFMPROXY_H
