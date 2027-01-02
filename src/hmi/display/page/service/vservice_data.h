// Stock source: display/page/service/vservice_data.cpp
//
// Mutex-guarded Service Mode / SWDL data store (0x23c bytes in stock,
// Instance 0x001e4004, ctor 0x001e3ed8). Wraps portable ServiceDataState.
#ifndef RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_DATA_H
#define RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_DATA_H

#include <stdint.h>
#include <QtCore/QMutex>

#include "control_logic/subsystem/proxy_decoders.h"

class VServiceData {
public:
    static VServiceData* Instance();

    void SetShowPageMode(uint8_t mode);
    uint8_t GetShowPageMode() const;
    void SetFMAMInputRre(uint8_t v);
    uint8_t GetFMAMInputRre() const;
    void SetFMAMShowType(uint8_t v);
    uint8_t GetFMAMShowType() const;
    void SetAudioChannelBackup(uint8_t ch);
    uint8_t GetAudioChannelBackup() const;
    void SetDownloadTextType(uint8_t type);
    uint8_t GetDownloadTextType() const;
    void SetReleaseNumber(uint8_t n);
    uint8_t GetReleaseNumber() const;
    void SetEngFrequency(uint16_t freq);
    uint16_t GetEngFrequency() const;
    void SetSignalQuality(uint16_t qual);
    uint16_t GetSignalQuality() const;
    void SetMultipath(uint8_t v);
    uint8_t GetMultipath() const;
    void SetNK(uint8_t v);
    uint8_t GetNK() const;
    void SetAntenna(uint8_t v);
    uint8_t GetAntenna() const;
    void SetFieldstrength(uint8_t v);
    uint8_t GetFieldstrength() const;
    void GetInputSWDLProgress(uint8_t progress);
    uint8_t ReturnSWDLProgress() const;
    void SetSWDLProgressFlag();
    void ClearSWDLProgressFlag();
    uint8_t GetSWDLProgressFlag() const;
    void SetFMAMInputTitleType(uint8_t v);
    uint8_t GetFMAMInputTitleType() const;
    void SetDownloadType(uint8_t v);
    uint8_t GetDownloadType() const;
    void SetCursorFlag(bool flag);
    bool GetCursorFlag() const;
    void SetServiceModeCursorPos(uint8_t pos);
    uint8_t GetServiceModeCursorPos() const;
    void SetRadioMonitorCursorPos(uint8_t pos);
    uint8_t GetRadioMonitorCursorPos() const;
    void SetSelectReleaseCursorPos(uint8_t pos);
    uint8_t GetSelectReleaseCursorPos() const;
    void SetAllShowInputTitleType(uint8_t v);
    uint8_t GetAllShowInputTitleType() const;
    void SetTunerEngineerInfoType(uint8_t v);
    uint8_t GetTunerEngineerInfoType() const;
    void SetModeInputTitleType(uint8_t v);
    uint8_t GetModeInputTitleType() const;
    void SetFMAMInputMode(int32_t mode);
    int32_t GetFMAMInputMode() const;

    void SetReleasePkg(uint8_t slot, const uint8_t* src, uint16_t len);
    uint8_t GetReleasePkg(uint8_t slot, uint8_t out[101]) const;
    void SetSwdlDetail(const uint8_t* src, uint16_t len);
    uint8_t GetSwdlDetail(uint8_t out[100]) const;
    void SetSwdlInfo(uint8_t slot, const uint8_t* src, uint16_t len);
    uint8_t GetSwdlInfo(uint8_t slot, uint8_t out[63]) const;
    void GetEngPs(uint32_t out[8]) const;
    bool ApplyRadioMonitorMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len,
                              bool update_field_strength, bool* is_full_status);

    void Convert2MonoSpace(uint32_t* dst, const uint32_t* src) const;

private:
    VServiceData();
    ~VServiceData();

    mutable QMutex m_lock;
    ServiceDataState m_state;
};

#endif // RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_DATA_H
