// Stock source: display/page/etm/vetmdata.cpp
//
// ETM (engineering test mode) setup store, stock singleton 0x00207dd4
// (0x111c bytes, ctor 0x00207bfc). Mutex-guarded across threads.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMDATA_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMDATA_H

#include <stdint.h>
#include <QtCore/QMutex>
#include <QtCore/QString>

#include "control_logic/subsystem/proxy_decoders.h"

class VETMData {
public:
    static VETMData* Instance();

    // +0x00: radio monitor type (alias GetTunerPsMode kept for VAMFMProxy).
    void SetRadioMonitorType(int type);
    int GetRadioMonitorType() const;
    int GetTunerPsMode() const { return GetRadioMonitorType(); }

    // +0x04: adjust value type (default 6).
    void SetAdjustValueType(int type);
    int GetAdjustValueType() const;

    // +0x08..+0x21: 0x1a-byte ST_ETM_SETTING_DATA block.
    void SetEtmSettingData(const EtmSettingData* data);
    void GetEtmSettingData(EtmSettingData* out) const;

    // +0x24: radio monitor frequency string.
    void SetRadioMonitorFreq(const QString& freq);
    QString GetRadioMonitorFreq() const;

    // +0x28/+0x2c: ':'-separated HMI picture path accumulator & count.
    void SetEtmHmiPicturePath(const QString& path);
    int GetEtmHmiPicturePath(QString* out) const;

    // +0x30..+0x1110: up to 30 x 0x90-byte BT inquiry entries.
    bool SetEtmBtInquiryData(const EtmBtInquiryEntry* entry);
    int GetEtmBtInquiryData(EtmBtInquiryEntry out[30]) const;
    int GetEtmBtInquiryDataNum() const;

    // +0x1114: selected BT device index.
    void SetEtmBtDevicesSelectedIndex(uint32_t idx);
    uint32_t GetEtmBtDevicesSelectedIndex() const;

    // +0x1118: power speller type.
    void SetEtmPowerSpellerType(uint8_t type);
    uint8_t GetEtmPowerSpellerType() const;

private:
    VETMData();
    ~VETMData();

    mutable QMutex m_lock;
    EtmDataState m_state;
    QString m_radio_monitor_freq;  // +0x24
    QString m_hmi_picture_path;    // +0x28
    int32_t m_hmi_picture_count;   // +0x2c
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMDATA_H
