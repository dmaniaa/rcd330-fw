// Stock source: display/page/service/vservice_data.cpp
#include "display/page/service/vservice_data.h"

#include <string.h>

namespace {

VServiceData* g_serviceData = 0;  // 0x00a0d3c0

} // namespace

// 0x001e3ed8 VServiceData::VServiceData
VServiceData::VServiceData() {
    ServiceDataInit(&m_state);
}

VServiceData::~VServiceData() {
    if (g_serviceData == this) g_serviceData = 0;
}

// 0x001e4004 VServiceData::Instance
VServiceData* VServiceData::Instance() {
    if (g_serviceData == 0) {
        g_serviceData = new VServiceData();
    }
    return g_serviceData;
}

// 0x001e404c VServiceData::SetShowPageMode
void VServiceData::SetShowPageMode(uint8_t mode) {
    QMutexLocker lock(&m_lock);
    m_state.show_page_mode = mode;
}

// 0x001e4054 VServiceData::GetShowPageMode
uint8_t VServiceData::GetShowPageMode() const {
    QMutexLocker lock(&m_lock);
    return m_state.show_page_mode;
}

// 0x001e405c VServiceData::SetFMAMInputRre
void VServiceData::SetFMAMInputRre(uint8_t v) {
    QMutexLocker lock(&m_lock);
    m_state.fm_am_input_rre = v;
}

// 0x001e4064 VServiceData::GetFMAMInputRre
uint8_t VServiceData::GetFMAMInputRre() const {
    QMutexLocker lock(&m_lock);
    return m_state.fm_am_input_rre;
}

// 0x001e406c VServiceData::SetFMAMShowType
void VServiceData::SetFMAMShowType(uint8_t v) {
    QMutexLocker lock(&m_lock);
    m_state.fm_am_show_type = v;
}

// 0x001e4074 VServiceData::GetFMAMShowType
uint8_t VServiceData::GetFMAMShowType() const {
    QMutexLocker lock(&m_lock);
    return m_state.fm_am_show_type;
}

// 0x001e407c VServiceData::SetAudioChannelBackup
void VServiceData::SetAudioChannelBackup(uint8_t ch) {
    QMutexLocker lock(&m_lock);
    m_state.audio_channel_backup = ch;
}

// Leaf stub at 0x001e4084 (outside Ghidra export): VServiceData::GetAudioChannelBackup
uint8_t VServiceData::GetAudioChannelBackup() const {
    QMutexLocker lock(&m_lock);
    return m_state.audio_channel_backup;
}

// 0x001e408c VServiceData::SetDownloadTextType
void VServiceData::SetDownloadTextType(uint8_t type) {
    QMutexLocker lock(&m_lock);
    m_state.download_text_type = type;
}

// 0x001e4094 VServiceData::GetDownloadTextType
uint8_t VServiceData::GetDownloadTextType() const {
    QMutexLocker lock(&m_lock);
    return m_state.download_text_type;
}

// 0x001e409c VServiceData::SetReleaseNumber
void VServiceData::SetReleaseNumber(uint8_t n) {
    QMutexLocker lock(&m_lock);
    m_state.release_number = n;
}

// 0x001e40a4 VServiceData::GetReleaseNumber
uint8_t VServiceData::GetReleaseNumber() const {
    QMutexLocker lock(&m_lock);
    return m_state.release_number;
}

// 0x001e40ac VServiceData::SetEngFrequency
void VServiceData::SetEngFrequency(uint16_t freq) {
    QMutexLocker lock(&m_lock);
    m_state.eng_frequency = freq;
}

// 0x001e40b8 VServiceData::GetEngFrequency
uint16_t VServiceData::GetEngFrequency() const {
    QMutexLocker lock(&m_lock);
    return m_state.eng_frequency;
}

// 0x001e40c4 VServiceData::SetSignalQuality
void VServiceData::SetSignalQuality(uint16_t qual) {
    QMutexLocker lock(&m_lock);
    m_state.signal_quality = qual;
}

// 0x001e40d4 VServiceData::GetSignalQuality
uint16_t VServiceData::GetSignalQuality() const {
    QMutexLocker lock(&m_lock);
    return m_state.signal_quality;
}

// 0x001e40e4 VServiceData::SetMultipath
void VServiceData::SetMultipath(uint8_t v) {
    QMutexLocker lock(&m_lock);
    m_state.multipath = v;
}

// 0x001e40ec VServiceData::GetMultipath
uint8_t VServiceData::GetMultipath() const {
    QMutexLocker lock(&m_lock);
    return m_state.multipath;
}

// 0x001e40f4 VServiceData::SetNK
void VServiceData::SetNK(uint8_t v) {
    QMutexLocker lock(&m_lock);
    m_state.nk = v;
}

// 0x001e40fc VServiceData::GetNK
uint8_t VServiceData::GetNK() const {
    QMutexLocker lock(&m_lock);
    return m_state.nk;
}

// 0x001e4104 VServiceData::SetAntenna
void VServiceData::SetAntenna(uint8_t v) {
    QMutexLocker lock(&m_lock);
    m_state.antenna = v;
}

// 0x001e410c VServiceData::GetAntenna
uint8_t VServiceData::GetAntenna() const {
    QMutexLocker lock(&m_lock);
    return m_state.antenna;
}

// 0x001e4114 VServiceData::SetFieldstrength
void VServiceData::SetFieldstrength(uint8_t v) {
    QMutexLocker lock(&m_lock);
    m_state.field_strength = v;
}

// 0x001e411c VServiceData::GetFieldstrength
uint8_t VServiceData::GetFieldstrength() const {
    QMutexLocker lock(&m_lock);
    return m_state.field_strength;
}

// Leaf stub at 0x001e4124 (outside Ghidra export): VServiceData::GetInputSWDLProgress
void VServiceData::GetInputSWDLProgress(uint8_t progress) {
    QMutexLocker lock(&m_lock);
    ServiceDataSetProgress(&m_state, progress);
}

// 0x001e412c VServiceData::ReturnSWDLProgress
uint8_t VServiceData::ReturnSWDLProgress() const {
    QMutexLocker lock(&m_lock);
    return m_state.swdl_progress;
}

// Leaf stub at 0x001e4134 (outside Ghidra export): VServiceData::SetSWDLProgressFlag
void VServiceData::SetSWDLProgressFlag() {
    QMutexLocker lock(&m_lock);
    m_state.swdl_progress_flag = 1;
}

// Leaf stub at 0x001e4140 (outside Ghidra export): VServiceData::ClearSWDLProgressFlag
void VServiceData::ClearSWDLProgressFlag() {
    QMutexLocker lock(&m_lock);
    m_state.swdl_progress_flag = 0;
}

// 0x001e414c VServiceData::GetSWDLProgressFlag
uint8_t VServiceData::GetSWDLProgressFlag() const {
    QMutexLocker lock(&m_lock);
    return m_state.swdl_progress_flag;
}

// Leaf stub at 0x001e4154 (outside Ghidra export): VServiceData::SetFMAMInputTitleType
void VServiceData::SetFMAMInputTitleType(uint8_t v) {
    QMutexLocker lock(&m_lock);
    m_state.fm_am_input_title_type = v;
}

// Leaf stub at 0x001e415c (outside Ghidra export): VServiceData::GetFMAMInputTitleType
uint8_t VServiceData::GetFMAMInputTitleType() const {
    QMutexLocker lock(&m_lock);
    return m_state.fm_am_input_title_type;
}

// 0x001e4164 VServiceData::SetDownloadType
void VServiceData::SetDownloadType(uint8_t v) {
    QMutexLocker lock(&m_lock);
    m_state.download_type = v;
}

// Leaf stub at 0x001e416c (outside Ghidra export): VServiceData::GetDownloadType
uint8_t VServiceData::GetDownloadType() const {
    QMutexLocker lock(&m_lock);
    return m_state.download_type;
}

// 0x001e4174 VServiceData::SetCursorFlag
void VServiceData::SetCursorFlag(bool flag) {
    QMutexLocker lock(&m_lock);
    m_state.cursor_flag = flag ? 1 : 0;
}

// Leaf stub at 0x001e417c (outside Ghidra export): VServiceData::GetCursorFlag
bool VServiceData::GetCursorFlag() const {
    QMutexLocker lock(&m_lock);
    return m_state.cursor_flag != 0;
}

// 0x001e4184 VServiceData::SetServiceModeCursorPos
void VServiceData::SetServiceModeCursorPos(uint8_t pos) {
    QMutexLocker lock(&m_lock);
    m_state.service_mode_cursor_pos = pos;
}

// Leaf stub at 0x001e418c (outside Ghidra export): VServiceData::GetServiceModeCursorPos
uint8_t VServiceData::GetServiceModeCursorPos() const {
    QMutexLocker lock(&m_lock);
    return m_state.service_mode_cursor_pos;
}

// 0x001e4194 VServiceData::SetRadioMonitorCursorPos
void VServiceData::SetRadioMonitorCursorPos(uint8_t pos) {
    QMutexLocker lock(&m_lock);
    m_state.radio_monitor_cursor_pos = pos;
}

// Leaf stub at 0x001e419c (outside Ghidra export): VServiceData::GetRadioMonitorCursorPos
uint8_t VServiceData::GetRadioMonitorCursorPos() const {
    QMutexLocker lock(&m_lock);
    return m_state.radio_monitor_cursor_pos;
}

// 0x001e41a4 VServiceData::SetSelectReleaseCursorPos
void VServiceData::SetSelectReleaseCursorPos(uint8_t pos) {
    QMutexLocker lock(&m_lock);
    m_state.select_release_cursor_pos = pos;
}

// Leaf stub at 0x001e41ac (outside Ghidra export): VServiceData::GetSelectReleaseCursorPos
uint8_t VServiceData::GetSelectReleaseCursorPos() const {
    QMutexLocker lock(&m_lock);
    return m_state.select_release_cursor_pos;
}

// 0x001e41b4 VServiceData::SetAllShowInputTitleType
void VServiceData::SetAllShowInputTitleType(uint8_t v) {
    QMutexLocker lock(&m_lock);
    m_state.all_show_input_title_type = v;
}

// 0x001e41bc VServiceData::GetAllShowInputTitleType
uint8_t VServiceData::GetAllShowInputTitleType() const {
    QMutexLocker lock(&m_lock);
    return m_state.all_show_input_title_type;
}

// 0x001e4204 VServiceData::SetTunerEngineerInfoType
void VServiceData::SetTunerEngineerInfoType(uint8_t v) {
    QMutexLocker lock(&m_lock);
    m_state.tuner_engineer_info_type = v;
}

// 0x001e420c VServiceData::GetTunerEngineerInfoType
uint8_t VServiceData::GetTunerEngineerInfoType() const {
    QMutexLocker lock(&m_lock);
    return m_state.tuner_engineer_info_type;
}

// 0x001e4214 VServiceData::SetModeInputTitleType
void VServiceData::SetModeInputTitleType(uint8_t v) {
    QMutexLocker lock(&m_lock);
    m_state.mode_input_title_type = v;
}

// 0x001e421c VServiceData::GetModeInputTitleType
uint8_t VServiceData::GetModeInputTitleType() const {
    QMutexLocker lock(&m_lock);
    return m_state.mode_input_title_type;
}

// 0x001e4224 VServiceData::SetFMAMInputMode
void VServiceData::SetFMAMInputMode(int32_t mode) {
    QMutexLocker lock(&m_lock);
    m_state.fm_am_input_mode = mode;
}

// 0x001e422c VServiceData::GetFMAMInputMode
int32_t VServiceData::GetFMAMInputMode() const {
    QMutexLocker lock(&m_lock);
    return m_state.fm_am_input_mode;
}

void VServiceData::SetReleasePkg(uint8_t slot, const uint8_t* src, uint16_t len) {
    QMutexLocker lock(&m_lock);
    ServiceDataSetReleasePkg(&m_state, slot, src, len);
}

uint8_t VServiceData::GetReleasePkg(uint8_t slot, uint8_t out[101]) const {
    if (slot >= 2 || !out) return 0;
    QMutexLocker lock(&m_lock);
    const uint8_t n = m_state.release_pkg_len[slot];
    memcpy(out, m_state.release_pkg[slot], 101);
    return n;
}

void VServiceData::SetSwdlDetail(const uint8_t* src, uint16_t len) {
    QMutexLocker lock(&m_lock);
    ServiceDataSetDetail(&m_state, src, len);
}

uint8_t VServiceData::GetSwdlDetail(uint8_t out[100]) const {
    if (!out) return 0;
    QMutexLocker lock(&m_lock);
    const uint8_t n = m_state.swdl_detail_len;
    memcpy(out, m_state.swdl_detail, 100);
    return n;
}

void VServiceData::SetSwdlInfo(uint8_t slot, const uint8_t* src, uint16_t len) {
    QMutexLocker lock(&m_lock);
    ServiceDataSetInfo(&m_state, slot, src, len);
}

uint8_t VServiceData::GetSwdlInfo(uint8_t slot, uint8_t out[63]) const {
    if (slot >= 3 || !out) return 0;
    QMutexLocker lock(&m_lock);
    const uint8_t n = m_state.info_len[slot];
    memcpy(out, m_state.info[slot], 63);
    return n;
}

void VServiceData::GetEngPs(uint32_t out[8]) const {
    if (!out) return;
    QMutexLocker lock(&m_lock);
    memcpy(out, m_state.eng_ps, sizeof(m_state.eng_ps));
}

bool VServiceData::ApplyRadioMonitorMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len,
                                        bool update_field_strength, bool* is_full_status) {
    QMutexLocker lock(&m_lock);
    return DecodeServiceRadioMonitor(grp, sub, data, len, &m_state, update_field_strength, is_full_status);
}

// 0x001e41c4 VServiceData::Convert2MonoSpace
void VServiceData::Convert2MonoSpace(uint32_t* dst, const uint32_t* src) const {
    if (!dst || !src) return;
    for (int i = 0; i < 99; ++i) {
        uint32_t ch = src[i];
        if (ch == 0) return;
        if (ch >= 0x30u && ch < 0x3au) {
            ch += 0xf800u;
        }
        dst[i] = ch;
    }
}
