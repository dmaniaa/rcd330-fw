// Stock source: display/page/etm/vetmdata.cpp
#include "display/page/etm/vetmdata.h"

namespace {

VETMData* g_etmData = 0;  // 0x00a0d428

} // namespace

// 0x00207bfc VETMData::VETMData
VETMData::VETMData()
    : m_radio_monitor_freq(),
      m_hmi_picture_path(QString::fromAscii(":")),
      m_hmi_picture_count(0) {
    EtmDataInit(&m_state);
}

// 0x00207e20 VETMData::~VETMData
VETMData::~VETMData() {
    if (g_etmData == this) g_etmData = 0;
}

// 0x00207dd4 VETMData::Instance
VETMData* VETMData::Instance() {
    if (g_etmData == 0) {
        g_etmData = new VETMData();
    }
    return g_etmData;
}

// 0x00207eac VETMData::SetRadioMonitorType
void VETMData::SetRadioMonitorType(int type) {
    QMutexLocker lock(&m_lock);
    m_state.radio_monitor_type = type;
}

// 0x00207eb4 VETMData::GetRadioMonitorType
int VETMData::GetRadioMonitorType() const {
    QMutexLocker lock(&m_lock);
    return m_state.radio_monitor_type;
}

// 0x00207ebc VETMData::SetAdjustValueType
void VETMData::SetAdjustValueType(int type) {
    QMutexLocker lock(&m_lock);
    m_state.adjust_value_type = type;
}

// 0x00207ec4 VETMData::GetAdjustValueType
int VETMData::GetAdjustValueType() const {
    QMutexLocker lock(&m_lock);
    return m_state.adjust_value_type;
}

// 0x00207ecc VETMData::SetRadioMonitorFreq
void VETMData::SetRadioMonitorFreq(const QString& freq) {
    QMutexLocker lock(&m_lock);
    m_radio_monitor_freq = freq;
}

// 0x00207f74 VETMData::GetRadioMonitorFreq
QString VETMData::GetRadioMonitorFreq() const {
    QMutexLocker lock(&m_lock);
    return m_radio_monitor_freq;
}

// 0x00207fac VETMData::SetEtmSettingData
void VETMData::SetEtmSettingData(const EtmSettingData* data) {
    QMutexLocker lock(&m_lock);
    EtmDataSetSetting(&m_state, data);
}

// 0x00207fc0 VETMData::GetEtmSettingData
void VETMData::GetEtmSettingData(EtmSettingData* out) const {
    QMutexLocker lock(&m_lock);
    EtmDataGetSetting(&m_state, out);
}

// 0x00207fd4 VETMData::SetEtmHmiPicturePath
void VETMData::SetEtmHmiPicturePath(const QString& path) {
    QMutexLocker lock(&m_lock);
    if (path.isEmpty()) {
        m_hmi_picture_path = QString::fromAscii(":");
        m_hmi_picture_count = 0;
    } else {
        ++m_hmi_picture_count;
        m_hmi_picture_path.append(path);
        m_hmi_picture_path.append(QString::fromAscii(":"));
    }
}

// 0x00208164 VETMData::GetEtmHmiPicturePath
int VETMData::GetEtmHmiPicturePath(QString* out) const {
    if (!out) return 0;
    QMutexLocker lock(&m_lock);
    *out = m_hmi_picture_path;
    return m_hmi_picture_count;
}

// 0x0020818c VETMData::SetEtmBtInquiryData
bool VETMData::SetEtmBtInquiryData(const EtmBtInquiryEntry* entry) {
    QMutexLocker lock(&m_lock);
    return EtmDataSetBtInquiry(&m_state, entry);
}

// 0x002081d4 VETMData::GetEtmBtInquiryData
int VETMData::GetEtmBtInquiryData(EtmBtInquiryEntry out[30]) const {
    QMutexLocker lock(&m_lock);
    return EtmDataGetBtInquiry(&m_state, out);
}

// 0x0020820c VETMData::GetEtmBtInquiryDataNum
int VETMData::GetEtmBtInquiryDataNum() const {
    QMutexLocker lock(&m_lock);
    return m_state.bt_inquiry_count;
}

// 0x0020821c VETMData::SetEtmBtDevicesSelectedIndex
void VETMData::SetEtmBtDevicesSelectedIndex(uint32_t idx) {
    QMutexLocker lock(&m_lock);
    m_state.bt_devices_selected_index = idx;
}

// 0x0020822c VETMData::GetEtmBtDevicesSelectedIndex
uint32_t VETMData::GetEtmBtDevicesSelectedIndex() const {
    QMutexLocker lock(&m_lock);
    return m_state.bt_devices_selected_index;
}

// 0x0020823c VETMData::SetEtmPowerSpellerType
void VETMData::SetEtmPowerSpellerType(uint8_t type) {
    QMutexLocker lock(&m_lock);
    m_state.power_speller_type = type;
}

// 0x0020824c VETMData::GetEtmPowerSpellerType
uint8_t VETMData::GetEtmPowerSpellerType() const {
    QMutexLocker lock(&m_lock);
    return m_state.power_speller_type;
}
