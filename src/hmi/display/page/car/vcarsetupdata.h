// Stock source: display/page/car/vcarsetupdata.h
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCARSETUPDATA_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCARSETUPDATA_H

#include <stdint.h>

class VCarSetupData {
public:
    static VCarSetupData* Instance();
    ~VCarSetupData();

    uint8_t GetMfaResetType() const { return m_mfaResetType; }
    void SetMfaResetType(uint8_t type) { m_mfaResetType = type; }
    bool GetCursorShowFlag() const { return m_cursorShowFlag; }
    void SetCursorShowFlag(bool show) { m_cursorShowFlag = show; }

private:
    VCarSetupData();

    uint8_t m_mfaResetType;
    bool m_cursorShowFlag;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCARSETUPDATA_H
