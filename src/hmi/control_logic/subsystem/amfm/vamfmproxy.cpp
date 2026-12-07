// Stock source: control_logic/subsystem/amfm/vamfmproxy.cpp
#include "control_logic/subsystem/amfm/vamfmproxy.h"

#include <string.h>
#include <unistd.h>

#include <QtCore/QtGlobal>

#include "control_logic/subsystem/amfm/amfm_cmd.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/vcontroltask.h"
#include "display/page/base/pagemanager.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/tuner/vtunermainpage.h"
#include "display/page/tuner/vtunerdata.h"
#include "display/vdisplaytask.h"
#include "service/osal/osal_api.h"

#define AMFM_LOG(func, line, ...)                                                                   \
    do {                                                                                            \
        log_simple("INFO", __VA_ARGS__);                                                            \
        printlog(3, "INFO", "control_logic/subsystem/amfm/vamfmproxy.cpp", func, line, __VA_ARGS__); \
    } while (0)

namespace {

// 0x00969978 kGroups
const uint8_t kGroups[1] = {0x6f};
const uint8_t kGrpAmfm = 0x6f;

// Group 0x6f sub 0 items handled by 0x000ae28c.
const uint8_t kItemMonitor = 0x3b;
const uint8_t kItemStationListInfo = 0x3c;
const uint8_t kItemStatus = 0x3d;
const uint8_t kItemBandChanged = 0x3e;
const uint8_t kItemPresets = 0x3f;
const uint8_t kItemStationList = 0x40;
const uint8_t kItem41 = 0x41;
const uint8_t kItemParams = 0x42;
const uint8_t kItemSeekMode = 0x43;
const uint8_t kItemBandLimits = 0x44;

const uint8_t kScrTuner = 0xf9;
const uint8_t kFirstAmBand = 3;   // status band 0..2 FM, 3..5 AM
const uint8_t kLastBand = 6;
const uint8_t kCurrBandFm = 1;
const uint8_t kCurrBandAm = 2;
// Tuner states that keep the previous band: 9 and the auto-store states.
const uint8_t kStateKeepBand9 = 0x09;
const uint8_t kStateAutoStoreFm = 0x0c;
const uint8_t kStateAutoStoreAm = 0x0d;
const uint8_t kAudioModeFm = 1;
const uint8_t kAudioModeAm = 2;
const int kEtmPsTrim = 1;

// 0x000aef94: 8f 22 00 0x21, item 0x64, then the 0x20-byte parameter block.
const uint8_t kItemParaSettedData = 0x64;
// 0x000af200: 8f 22 00 n+1, item 0x32, then at most 0x2d data bytes.
const uint8_t kItem32 = 0x32;
const int kItem32MaxData = 0x2d;

VAMFMProxy* g_aMFMProxy = 0;  // 0x00976ca8

void PutLe16(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v & 0xff);
    p[1] = static_cast<uint8_t>(v >> 8);
}

bool IsFmBand(uint8_t band) {
    return band < kFirstAmBand;
}

} // namespace

// 0x000acfcc VAMFMProxy::VAMFMProxy
VAMFMProxy::VAMFMProxy()
    : m_station_list_flag(1),
      m_prev_tuner_state(1),
      m_store_preset_band(0),
      m_setting_freq(0),
      m_seek_mode_type(0),
      m_tuner_page_active(1),
      m_flag3d(0),
      m_freq_changed(0),
      m_curr_band(0) {
    memset(m_station_info, 0, sizeof(m_station_info));
    memset(m_para, 0, sizeof(m_para));
    // Band limits: FM 87.00..108.00 MHz, AM 531..1602 kHz, FM step 10, AM step 9.
    PutLe16(m_band_limits + 0, 0x21fc);
    PutLe16(m_band_limits + 2, 0x2a30);
    PutLe16(m_band_limits + 4, 0x0213);
    PutLe16(m_band_limits + 6, 0x0642);
    m_band_limits[8] = 10;
    m_band_limits[9] = 9;
    // DEVIATION: stock creates these lazily on first use, on the VMF thread;
    // ours creates them here (main thread, before VmfThread::start) because
    // their Instance() is an unsynchronised lazy new.
    VTunerData::Instance();
    VETMData::Instance();
}

// 0x000ad0a8 VAMFMProxy::Instance
VAMFMProxy* VAMFMProxy::Instance() {
    if (g_aMFMProxy == 0) {
        g_aMFMProxy = new VAMFMProxy();
    }
    return g_aMFMProxy;
}

// 0x000ad0f0 VAMFMProxy::Init
void VAMFMProxy::Init() {
    RegisterVmfGroup(kGroups, sizeof(kGroups));
}

void VAMFMProxy::Send(const uint8_t* buf, uint8_t len) {
    if (len == 0) {
        return;
    }
    SendVmfMsg(buf, len);
}

// 0x000ad104 VAMFMProxy::OnGetCurrentInfoOpera
void VAMFMProxy::OnGetCurrentInfoOpera() {
    const AmfmCmd c = AmfmCmdGetCurrentInfo();
    AMFM_LOG("OnGetCurrentInfoOpera", 0x1b4, " ==== HMI ==== INFO: VAMFMProxy::OnGetCurrentInfoOpera", c.b[4]);
    Send(c.b, c.len);
}

// 0x000ad1a4 VAMFMProxy::OnGetTunerListOpera
// Name is ours.
void VAMFMProxy::OnGetTunerListOpera() {
    const AmfmCmd c = AmfmCmdTunerList();
    Send(c.b, c.len);
}

// 0x000ad1f0 VAMFMProxy::OnGetStaionListInfoOpera
void VAMFMProxy::OnGetStaionListInfoOpera() {
    const AmfmCmd c = AmfmCmdGetStaionListInfo(m_curr_band);
    AMFM_LOG("OnGetStaionListInfoOpera", 0x1e6, " ==== HMI ==== INFO: VAMFMProxy::OnGetStaionListInfoOpera", c.b[4]);
    Send(c.b, c.len);
}

// 0x000ad29c VAMFMProxy::OnManualSeekUpOpera
void VAMFMProxy::OnManualSeekUpOpera() {
    const AmfmCmd c = AmfmCmdManualSeekUp();
    Send(c.b, c.len);
    AMFM_LOG("OnManualSeekUpOpera", 0x201,
             " ==== HMI ==== INFO: VAMFMProxy::OnManualSeekUpOpera pData[4]=%d, pData[5]=%d", c.b[4], c.b[5]);
}

// 0x000ad34c VAMFMProxy::OnManualSeekDnOpera
void VAMFMProxy::OnManualSeekDnOpera() {
    const AmfmCmd c = AmfmCmdManualSeekDn();
    Send(c.b, c.len);
    AMFM_LOG("OnManualSeekDnOpera", 0x21b,
             " ==== HMI ==== INFO: VAMFMProxy::OnManualSeekDnOpera pData[4]=%d, pData[5]=%d", c.b[4], c.b[5]);
}

// 0x000ad400 VAMFMProxy::OnManualRepeatSeekUpOpera
void VAMFMProxy::OnManualRepeatSeekUpOpera() {
    const AmfmCmd c = AmfmCmdManualRepeatSeekUp();
    Send(c.b, c.len);
    AMFM_LOG("OnManualRepeatSeekUpOpera", 0x238,
             " ==== HMI ==== INFO: VAMFMProxy::OnManualRepeatSeekUpOpera pData[4]=%d, pData[5]=%d", c.b[4], c.b[5]);
}

// 0x000ad4ac VAMFMProxy::OnManualRepeatSeekDnOpera
void VAMFMProxy::OnManualRepeatSeekDnOpera() {
    const AmfmCmd c = AmfmCmdManualRepeatSeekDn();
    Send(c.b, c.len);
    AMFM_LOG("OnManualRepeatSeekDnOpera", 0x254,
             " ==== HMI ==== INFO: VAMFMProxy::OnManualRepeatSeekDnOpera pData[4]=%d, pData[5]=%d", c.b[4], c.b[5]);
}

// 0x000ad560 VAMFMProxy::OnStepOpera
// Name is ours. steps == 0 sends nothing.
void VAMFMProxy::OnStepOpera(int steps) {
    const AmfmCmd c = AmfmCmdStep(steps);
    Send(c.b, c.len);
}

// 0x000ad5d4 VAMFMProxy::OnSeekUpOpera
void VAMFMProxy::OnSeekUpOpera() {
    const AmfmCmd c = AmfmCmdSeekUp();
    Send(c.b, c.len);
    AMFM_LOG("OnSeekUpOpera", 0x298, " ==== HMI ==== INFO: VAMFMProxy::OnSeekUpOpera pData[4]=%d, pData[5]=%d", c.b[4],
             c.b[5]);
}

// 0x000ad680 VAMFMProxy::OnSeekDnOpera
void VAMFMProxy::OnSeekDnOpera() {
    const AmfmCmd c = AmfmCmdSeekDn();
    Send(c.b, c.len);
    AMFM_LOG("OnSeekDnOpera", 0x2b1, " ==== HMI ==== INFO: VAMFMProxy::OnSeekDnOpera pData[4]=%d, pData[5]=%d", c.b[4],
             c.b[5]);
}

// 0x000ad738 VAMFMProxy::OnSeekStopOpera
void VAMFMProxy::OnSeekStopOpera() {
    const AmfmCmd c = AmfmCmdSeekStop();
    Send(c.b, c.len);
    AMFM_LOG("OnSeekStopOpera", 0x2cb, " ==== HMI ==== INFO: VAMFMProxy::OnSeekStopOpera pData[4]=%d, pData[5]=%d",
             c.b[4], c.b[5]);
}

// 0x000ad7e8 VAMFMProxy::OnSeekCancelOpera
void VAMFMProxy::OnSeekCancelOpera() {
    const AmfmCmd c = AmfmCmdSeekCancel();
    Send(c.b, c.len);
    AMFM_LOG("OnSeekCancelOpera", 0x2e4, " ==== HMI ==== INFO: VAMFMProxy::OnSeekCancelOpera pData[4]=%d, pData[5]=%d",
             c.b[4], c.b[5]);
}

// 0x000ad88c VAMFMProxy::OnStationListTypeOpera
// Name is ours. Also stores the list type at +0x4a (m_uCurrBand).
void VAMFMProxy::OnStationListTypeOpera(int mode) {
    const AmfmCmd c = AmfmCmdStationListType(mode);
    m_curr_band = c.b[5];
    Send(c.b, c.len);
}

// 0x000ad8f4 VAMFMProxy::OnBandModeOpera
// Name is ours.
void VAMFMProxy::OnBandModeOpera(int mode) {
    const AmfmCmd c = AmfmCmdBandMode(m_station_info[kAmfmStatusBand], mode);
    Send(c.b, c.len);
}

// 0x000ad9b0 VAMFMProxy::OnPrestSetOpera
void VAMFMProxy::OnPrestSetOpera(char index) {
    const AmfmCmd c = AmfmCmdPrestSet(static_cast<uint8_t>(index));
    Send(c.b, c.len);
    AMFM_LOG("OnPrestSetOpera", 0x361, " ==== HMI ==== INFO: VAMFMProxy::OnPrestSetOpera pData[4]=%d, pData[5]=%d",
             c.b[4], c.b[5]);
}

// 0x000ada68 VAMFMProxy::OnPrestCallOpera
void VAMFMProxy::OnPrestCallOpera(char index) {
    const AmfmCmd c = AmfmCmdPrestCall(static_cast<uint8_t>(index));
    AMFM_LOG("OnPrestCallOpera", 0x37a, " ==== HMI ==== INFO: VAMFMProxy::OnPrestCallOpera pData[4]=%d, pData[5]=%d",
             c.b[4], c.b[5]);
    Send(c.b, c.len);
}

// 0x000adb2c VAMFMProxy::OnScanOpera
void VAMFMProxy::OnScanOpera() {
    const AmfmCmd c = AmfmCmdScan();
    Send(c.b, c.len);
    AMFM_LOG("OnScanOpera", 0x394, " ==== HMI ==== INFO: VAMFMProxy::OnScanOpera pData[4]=%d, pData[5]=%d", c.b[4],
             c.b[5]);
}

// 0x000adbd0 VAMFMProxy::OnScanStopOpera
void VAMFMProxy::OnScanStopOpera() {
    const AmfmCmd c = AmfmCmdScanStop();
    Send(c.b, c.len);
    AMFM_LOG("OnScanStopOpera", 0x3ad, " ==== HMI ==== INFO: VAMFMProxy::OnScanStopOpera pData[4]=%d, pData[5]=%d",
             c.b[4], c.b[5]);
}

// 0x000adc80 VAMFMProxy::OnScanCancleOpera
void VAMFMProxy::OnScanCancleOpera() {
    const AmfmCmd c = AmfmCmdScanCancle();
    Send(c.b, c.len);
    AMFM_LOG("OnScanCancleOpera", 0x3c7, " ==== HMI ==== INFO: VAMFMProxy::OnScanCancleOpera pData[4]=%d, pData[5]=%d",
             c.b[4], c.b[5]);
}

// 0x000add30 VAMFMProxy::OnAutoStoreOpera
// Name is ours.
void VAMFMProxy::OnAutoStoreOpera() {
    const AmfmCmd c = AmfmCmdAutoStore();
    Send(c.b, c.len);
}

// 0x000add84 VAMFMProxy::OnAutoStoreCancelOpera
void VAMFMProxy::OnAutoStoreCancelOpera() {
    const AmfmCmd c = AmfmCmdAutoStoreCancel();
    Send(c.b, c.len);
    AMFM_LOG("OnAutoStoreCancelOpera", 0x3f8,
             " ==== HMI ==== INFO: VAMFMProxy::OnAutoStoreCancelOpera pData[4]=%d, pData[5]=%d", c.b[4], c.b[5]);
}

// 0x000ade30 VAMFMProxy::OnInitAutoStoreOpera
// Name is ours.
void VAMFMProxy::OnInitAutoStoreOpera() {
    const AmfmCmd c = AmfmCmdInitAutoStore();
    Send(c.b, c.len);
}

// 0x000ade7c VAMFMProxy::OnInitAutoStoreCancelOpera
void VAMFMProxy::OnInitAutoStoreCancelOpera() {
    const AmfmCmd c = AmfmCmdInitAutoStoreCancel();
    Send(c.b, c.len);
    AMFM_LOG("OnInitAutoStoreCancelOpera", 0x428, " ==== HMI ==== INFO: VAMFMProxy::OnInitAutoStoreCancelOpera()");
}

// 0x000adf18 VAMFMProxy::OnSetFrequencyOpera
// Sends m_sSettingFreq only when SetSettingFreq changed it.
void VAMFMProxy::OnSetFrequencyOpera() {
    if (m_freq_changed == 0) {
        return;
    }
    const AmfmCmd c = AmfmCmdSetFrequency(m_setting_freq);
    Send(c.b, c.len);
    AMFM_LOG("OnSetFrequencyOpera", 0x447,
             " ==== HMI ==== INFO: VAMFMProxy::OnSetFrequencyOpera:m_sSettingFreq=%d, pData[5]=%d,pData[6]=%d",
             m_setting_freq, c.b[5], c.b[6]);
}

// 0x000adff0 VAMFMProxy::OnDeletePresetOpera
void VAMFMProxy::OnDeletePresetOpera(char index) {
    const AmfmCmd c = AmfmCmdDeletePreset(static_cast<uint8_t>(index));
    Send(c.b, c.len);
    AMFM_LOG("OnDeletePresetOpera", 0x461, " ==== HMI ==== INFO: VAMFMProxy::OnDeletePresetOpera:presetNo=%d", c.b[5]);
}

// 0x000ae094 VAMFMProxy::OnDeletePresetAllOpera
void VAMFMProxy::OnDeletePresetAllOpera() {
    const AmfmCmd c = AmfmCmdDeletePresetAll();
    Send(c.b, c.len);
    AMFM_LOG("OnDeletePresetAllOpera", 0x47a, " ==== HMI ==== INFO: VAMFMProxy::OnDeletePresetAllOpera:");
}

// 0x000ae128 VAMFMProxy::OnSetSeekmodeOpera
void VAMFMProxy::OnSetSeekmodeOpera(int mode) {
    const AmfmCmd c = AmfmCmdSetSeekmode(mode);
    Send(c.b, c.len);
    AMFM_LOG("OnSetSeekmodeOpera", 0x49c, " ==== HMI ==== INFO: VAMFMProxy::OnSetSeekmodeOpera:pData[5]=%d", c.b[5]);
}

// 0x000ae1f0 VAMFMProxy::OnGetSeekmodeOpera
void VAMFMProxy::OnGetSeekmodeOpera() {
    const AmfmCmd c = AmfmCmdGetSeekmode();
    Send(c.b, c.len);
    AMFM_LOG("OnGetSeekmodeOpera", 0x4b5, " ==== HMI ==== INFO: VAMFMProxy::OnGetSeekmodeOpera:pData[4]=%d", c.b[4]);
}

// 0x000aeaf4 VAMFMProxy::OnSetSortingSTLOpera
void VAMFMProxy::OnSetSortingSTLOpera(int mode) {
    const AmfmCmd c = AmfmCmdSetSortingSTL(mode);
    Send(c.b, c.len);
    AMFM_LOG("OnSetSortingSTLOpera", 0x4d7, " ==== HMI ==== INFO: VAMFMProxy::OnSetSortingSTLOpera:pData[5]=%d", c.b[5]);
}

// 0x000aebbc VAMFMProxy::OnStationListOpera
// Name is ours.
void VAMFMProxy::OnStationListOpera() {
    const AmfmCmd c = AmfmCmdStationList();
    Send(c.b, c.len);
}

// 0x000aec08 VAMFMProxy::OnStationOrPresetNextOpera
void VAMFMProxy::OnStationOrPresetNextOpera() {
    const AmfmCmd c = AmfmCmdStationOrPresetNext();
    Send(c.b, c.len);
    AMFM_LOG("OnStationOrPresetNextOpera", 0x509,
             " ==== HMI ==== INFO: VAMFMProxy::OnStationOrPresetNextOpera: pData[5]=%d,pData[6]=%d", c.b[5], c.b[6]);
}

// 0x000aecb0 VAMFMProxy::OnStationOrPresetPreviousOpera
void VAMFMProxy::OnStationOrPresetPreviousOpera() {
    const AmfmCmd c = AmfmCmdStationOrPresetPrevious();
    Send(c.b, c.len);
    AMFM_LOG("OnStationOrPresetPreviousOpera", 0x523,
             " ==== HMI ==== INFO: VAMFMProxy::OnStationOrPresetPreviousOpera: pData[5]=%d,pData[6]=%d", c.b[5], c.b[6]);
}

// 0x000aed60 VAMFMProxy::OnStationListParamOpera
// Name is ours.
void VAMFMProxy::OnStationListParamOpera(uint8_t p) {
    const AmfmCmd c = AmfmCmdStationListParam(p);
    Send(c.b, c.len);
}

// 0x000aedb0 VAMFMProxy::OnStationlistBackOpera
void VAMFMProxy::OnStationlistBackOpera() {
    const AmfmCmd c = AmfmCmdStationlistBack();
    Send(c.b, c.len);
    AMFM_LOG("OnStationlistBackOpera", 0x555, " ==== HMI ==== INFO: VAMFMProxy::OnStationlistBackOpera ");
}

// 0x000aee44 VAMFMProxy::OnStationlistStorePresetOpera
void VAMFMProxy::OnStationlistStorePresetOpera(char index) {
    const AmfmCmd c = AmfmCmdStationlistStorePreset(m_store_preset_band, static_cast<uint8_t>(index));
    Send(c.b, c.len);
    AMFM_LOG("OnStationlistStorePresetOpera", 0x570,
             " ==== HMI ==== INFO: VAMFMProxy::OnStationlistStorePresetOpera: pData[5]=%d,pData[6]=%d", c.b[5], c.b[6]);
}

// 0x000aeef8 VAMFMProxy::OnParaSetStartOpera
void VAMFMProxy::OnParaSetStartOpera() {
    const AmfmCmd c = AmfmCmdParaSetStart();
    Send(c.b, c.len);
    AMFM_LOG("OnParaSetStartOpera", 0x589, " ==== HMI ==== INFO: VAMFMProxy::OnParaSetStartOpera: pData[4]=%d", c.b[4]);
}

// STOCK-QUIRK: the log line reuses the OnParaSetStartOpera text.
// 0x000aef94 VAMFMProxy::OnParaSettedDataSendOpera
void VAMFMProxy::OnParaSettedDataSendOpera() {
    uint8_t msg[5 + kAmfmExtLen];
    msg[0] = 0x8f;
    msg[1] = 0x22;
    msg[2] = 0x00;
    msg[3] = 1 + kAmfmExtLen;
    msg[4] = kItemParaSettedData;
    memcpy(msg + 5, m_para, kAmfmExtLen);
    Send(msg, sizeof(msg));
    AMFM_LOG("OnParaSettedDataSendOpera", 0x5a3, " ==== HMI ==== INFO: VAMFMProxy::OnParaSetStartOpera: pData[5]=%d",
             msg[5]);
}

// Stock blocks its caller for 500 ms between the audio re-select and the
// reset (callers are page / filter threads, never the VMF thread).
// STOCK-QUIRK: the log line reuses the OnParaSetStartOpera text.
// 0x000af070 VAMFMProxy::OnFactroyResetOpera
void VAMFMProxy::OnFactroyResetOpera() {
    VAudioProxy* audio = VAudioProxy::Instance();
    if (audio->GetAudioMode() == kAudioModeAm) {
        audio->InsertAudioMode(kAudioModeFm);
    }
    usleep(500000);
    const AmfmCmd c = AmfmCmdFactroyReset();
    Send(c.b, c.len);
    AMFM_LOG("OnFactroyResetOpera", 0x5c3, " ==== HMI ==== INFO: VAMFMProxy::OnParaSetStartOpera: pData[4]=%d", c.b[4]);
    if (audio->GetAudioMode() == kAudioModeAm) {
        audio->InsertAudioMode(kAudioModeFm);
    }
    OnGetSeekmodeOpera();
}

// 0x000af164 VAMFMProxy::OnBandOpera
// Name is ours.
void VAMFMProxy::OnBandOpera(uint8_t band) {
    const AmfmCmd c = AmfmCmdBand(band);
    Send(c.b, c.len);
}

// 0x000af1b4 VAMFMProxy::OnBandQuery31Opera
// Name is ours.
void VAMFMProxy::OnBandQuery31Opera() {
    const AmfmCmd c = AmfmCmdBandQuery31();
    Send(c.b, c.len);
}

// DEVIATION: stock sends (len + 1) + 4 bytes whatever len is, reading past
// its 0x2d-byte copy for len > 0x2d; ours sends nothing then (and for a
// negative len).
// 0x000af200 VAMFMProxy::OnSendItem32Opera
// Name is ours.
void VAMFMProxy::OnSendItem32Opera(const uint8_t* data, int len) {
    if (data == 0 || len < 0 || len > kItem32MaxData) {
        return;
    }
    uint8_t msg[5 + kItem32MaxData];
    msg[0] = 0x8f;
    msg[1] = 0x22;
    msg[2] = 0x00;
    msg[3] = static_cast<uint8_t>(len + 1);
    msg[4] = kItem32;
    memcpy(msg + 5, data, len);
    Send(msg, static_cast<uint8_t>(len + 5));
}

// 0x000af298 VAMFMProxy::OnBandQuery4fOpera
// Name is ours.
void VAMFMProxy::OnBandQuery4fOpera() {
    const AmfmCmd c = AmfmCmdBandQuery4f();
    Send(c.b, c.len);
}

// 0x000af2f8 VAMFMProxy::OnNotifyMsg
// Name is ours; stock body is empty.
void VAMFMProxy::OnNotifyMsg(const uint8_t* msg) {
    (void)msg;
}

// 0x000af2fc VAMFMProxy::SetTunerState
// Name is ours.
void VAMFMProxy::SetTunerState(uint8_t state) {
    m_station_info[kAmfmStatusState] = state;
}

// 0x000af304 VAMFMProxy::GetTunerState
uint8_t VAMFMProxy::GetTunerState() const {
    return m_station_info[kAmfmStatusState];
}

// 0x000af30c VAMFMProxy::GetPrevTunerState
// Name is ours.
uint8_t VAMFMProxy::GetPrevTunerState() const {
    return m_prev_tuner_state;
}

// 0x000af314 VAMFMProxy::GetTunerBand
uint8_t VAMFMProxy::GetTunerBand() const {
    return m_station_info[kAmfmStatusBand];
}

// 0x000af31c VAMFMProxy::SetStorePresetBand
// Name is ours.
void VAMFMProxy::SetStorePresetBand(uint8_t band) {
    m_store_preset_band = band;
}

// 0x000af340 VAMFMProxy::SetSettingFreq
// Name is ours. +0x3e records whether the frequency changed.
void VAMFMProxy::SetSettingFreq(uint16_t freq) {
    m_freq_changed = m_setting_freq != freq ? 1 : 0;
    m_setting_freq = freq;
}

// 0x000af35c VAMFMProxy::GetSeekModeType
// Name is ours.
uint8_t VAMFMProxy::GetSeekModeType() const {
    return m_seek_mode_type;
}

// 0x000af364 VAMFMProxy::SetTunerPageActive
void VAMFMProxy::SetTunerPageActive(uint8_t on) {
    m_tuner_page_active = on;
}

// 0x000af36c VAMFMProxy::GetTunerPageActive
// Name is ours.
uint8_t VAMFMProxy::GetTunerPageActive() const {
    return m_tuner_page_active;
}

// The tuner page writes +0x3d (push-up shown; HidePushUp 0x0011e434 clears
// it); VDisplayProxy 0x000517a8 reads it.
// 0x000af38c VAMFMProxy::GetFlag3d
// Name is ours.
uint8_t VAMFMProxy::GetFlag3d() const {
    return m_flag3d;
}

// No stock function: VTunerMainPage stores the byte directly.
void VAMFMProxy::SetFlag3d(uint8_t v) {
    m_flag3d = v;
}

// 0x000af394 VAMFMProxy::ClearStationPs
// Name is ours.
void VAMFMProxy::ClearStationPs() {
    VTunerData::Instance()->ClearStationPs();
}

// 0x000af3a4 VAMFMProxy::GetStationListFlag
// Name is ours.
uint8_t VAMFMProxy::GetStationListFlag() const {
    return m_station_list_flag;
}

// 0x000af3ac VAMFMProxy::SetStationListFlag
// Name is ours.
void VAMFMProxy::SetStationListFlag(uint8_t on) {
    m_station_list_flag = on;
}

// 0x000af3b4 VAMFMProxy::GetBandLimits
// Name is ours.
void VAMFMProxy::GetBandLimits(uint8_t out[kAmfmBandLimitsLen]) const {
    memcpy(out, m_band_limits, kAmfmBandLimitsLen);
}

// 0x000af3d0 VAMFMProxy::SetCurrBand
// Name is ours. mode 1 -> 2 (AM), anything else -> 1 (FM).
void VAMFMProxy::SetCurrBand(int mode) {
    m_curr_band = mode == 1 ? kCurrBandAm : kCurrBandFm;
}

// 0x000af3e4 VAMFMProxy::GetCurrBand
// Name is ours.
uint8_t VAMFMProxy::GetCurrBand() const {
    return m_curr_band;
}

// The two forwards at the end of 0x000ae28c. VDisplayTask exists (and has
// registered DISPLAY_MSG) before VmfThread::start; the check is defensive.
void VAMFMProxy::Forward(uint8_t sub, const uint8_t* data, uint16_t len) {
    VControlTask::Instance()->AMFMsubsystemNotifyMsg(kGrpAmfm, sub, data, len);
    VDisplayTask* display = VDisplayTask::Instance();
    if (display != 0) {
        display->PostSubsystemMsg(kGrpAmfm, sub, data, len);
    }
}

// VMF thread, listener mutex held: never takes the page mutex (the base
// screen is read with the unlocked VPageManager::GetLayerScreen) and never
// blocks.
// DEVIATION: stock normalises the VMF buffer in place and reads fixed-size
// records whatever len is. Ours decodes into a local copy (DecodeAmfmMsg:
// the bytes that arrived, zero-filled to the record size) and forwards that
// copy with the received len, capped at 1 + kAmfmListMaxLen bytes.
// 0x000ae28c VAMFMProxy::RecieveVmfMsg
void VAMFMProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    if (data == 0 || grp != kGrpAmfm) {
        return;
    }
    if (sub != 0) {
        Forward(sub, data, len);
        return;
    }
    uint8_t msg[1 + kAmfmListMaxLen];
    uint8_t* const out = msg + 1;
    uint16_t out_len = 0;
    // False for an empty message, an item the stock switch does not handle
    // and the 0x3d auto-store drop rule: stock neither stores nor forwards.
    if (!DecodeAmfmMsg(data, len, m_station_info[kAmfmStatusState], out, &out_len)) {
        return;
    }
    const uint8_t item = data[0];
    msg[0] = item;
    const uint16_t fwd_len = len < sizeof(msg) ? len : static_cast<uint16_t>(sizeof(msg));
    if (fwd_len > 1 + out_len) {
        // Bytes past the decoded record (a partial 0x40 entry, an oversized
        // record) are forwarded as received, like stock.
        memcpy(msg + 1 + out_len, data + 1 + out_len, fwd_len - 1 - out_len);
    }

    switch (item) {
    case kItemMonitor:
        if (VETMData::Instance()->GetTunerPsMode() == kEtmPsTrim) {
            NormalizeTunerPs(out + kAmfmStatusPs);
        }
        break;
    case kItemStationListInfo:
    case kItem41:
    case kItemStationList:
        // 0x40: DecodeAmfmMsg trimmed the FM list's PS fields.
        break;
    case kItemStatus: {
        m_prev_tuner_state = m_station_info[kAmfmStatusState];
        const uint8_t old_band = m_station_info[kAmfmStatusBand];
        memcpy(m_station_info, out, kAmfmStatusLen);
        const uint8_t band = m_station_info[kAmfmStatusBand];
        if (m_curr_band == 0) {
            if (IsFmBand(band)) {
                m_curr_band = kCurrBandFm;
            } else if (band < kLastBand) {
                m_curr_band = kCurrBandAm;
            }
            // Stock: qDebug() << "=====...m_uCurrBand=" << m_uCurrBand (same text).
            qDebug("=====VAMFMProxy::RecieveVmfMsg:m_uCurrBand= %u ", static_cast<unsigned>(m_curr_band));
        }
        if (IsFmBand(old_band) != IsFmBand(band)) {
            OnGetSeekmodeOpera();
            // Stock: SetTunerBandChangingFlag(1) (0x0012168c) on the 0xf9
            // page (0x0002b8b8 + dynamic_cast), unlocked. Ours writes the
            // flag without touching the page or the page mutex.
            VTunerMainPage::SetTunerBandChangingFlagFromVmf(1);
        }
        const uint8_t state = out[kAmfmStatusState];
        if (state == kStateKeepBand9 || state == kStateAutoStoreFm || state == kStateAutoStoreAm) {
            m_station_info[kAmfmStatusBand] = old_band;
        }
        if (VPageManager::Instance()->GetLayerScreen(0) != kScrTuner) {
            VTunerData::Instance()->SetStationInfo(out);
        }
        break;
    }
    case kItemBandChanged:
        AMFM_LOG("RecieveVmfMsg", 0x108, " ==== HMI ==== INFO: VAMFMProxy::MSG_TUNER_BAND_CHANGED: %d", out[0]);
        if (m_curr_band == kCurrBandAm && IsFmBand(out[kAmfmStatusBand])) {
            m_curr_band = kCurrBandFm;
        }
        break;
    case kItemPresets: {
        if (VPageManager::Instance()->GetLayerScreen(0) != kScrTuner) {
            VTunerData::Instance()->SetPresets(out);
        }
        VAudioProxy* audio = VAudioProxy::Instance();
        if (audio->GetTunerMainPagePending() != 0) {
            const uint8_t mode = audio->GetAudioMode();
            if (mode == kAudioModeFm || mode == kAudioModeAm) {
                VDisplayProxy::Instance()->SetMainPage(mode, 0);
                VDisplayProxy::Instance()->NotifyHmiOn();
            }
        }
        audio->SetTunerMainPagePending(0);
        break;
    }
    case kItemParams:
        memcpy(m_para, out, kAmfmExtLen);
        break;
    case kItemSeekMode:
        m_seek_mode_type = out[0];
        AMFM_LOG("RecieveVmfMsg", 0x15e, " ==== HMI ==== INFO: VAMFMProxy::RecieveVmfMsg: m_uSeekModeType=%d",
                 m_seek_mode_type);
        break;
    case kItemBandLimits:
        memcpy(m_band_limits, out, kAmfmBandLimitsLen);
        break;
    default:
        return;
    }
    Forward(sub, msg, fwd_len);
}
