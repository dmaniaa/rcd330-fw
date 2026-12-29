// Stock source: control_logic/subsystem/diag/vdiagproxy.cpp
//
// Diagnostics (opt/diag, opt/diag_eol). Init announces the HMI to diag.
// RecieveVmfMsg is TODO(phase3): partial coding support.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_DIAG_VDIAGPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_DIAG_VDIAGPROXY_H

#include <stdint.h>
#include <QtCore/QMutex>
#include "control_logic/subsystem/bap/vbap_com_if.h"

#include "service/utility/vbaseproxy.h"

class VDiagProxy : public VBaseProxy {
public:
    static VDiagProxy* Instance();

    void Init();
    bool GetSummerTimeCoding() const;
    bool ApplyAdaptation(uint8_t group, uint8_t sub, const uint8_t* data, uint16_t len);
    CarAdaptation GetAdaptation() const {
        QMutexLocker lock(&m_adaptationLock);
        return m_adaptation;
    }
    bool AdaptationBit(unsigned idx, unsigned bit = 0) const;
    bool GetTimeCoding() const;
    bool GetUnitsCoding() const;
    bool HasParkingAid() const;
    uint8_t GetSpeakerCount() const;
    // Stock 0x001fce34 (+0x7, 0xa1:0x10) and 0x001fce44 (+0xd, 0xa1:0x09).
    uint8_t GetDiagMode() const;
    uint8_t GetEolTouchBlock() const;
    // Stock 0x001fdca4 (+0x80), 0x001fdcac (+0x81), and 0x001fdcc4 (+0x84) from 0xa1:0x11.
    uint8_t GetSpeedLimit() const;
    uint8_t GetSpeedHyst() const;
    uint8_t GetBtPairingSpeedLimit() const;
    // Sends a diag response; NULL or more than 0x32 bytes is dropped.
    void OnResponesToDIAG(const uint8_t* buf, uint32_t len);
    // Name is ours: the 0xa0:0x07 message Init sends.
    void NotifyDiagReady();

    virtual void RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);

private:
    VDiagProxy();

    bool m_summerCoding;
    mutable QMutex m_adaptationLock;
    CarAdaptation m_adaptation;
    bool m_parkingAid;
    uint8_t m_speakers;
    volatile uint8_t m_diagMode;      // +0x07 (0xa1:0x10)
    volatile uint8_t m_eolTouchBlock; // +0x0d (0xa1:0x09)
    volatile uint8_t m_speedLimit;          // +0x80 (0xa1:0x11)
    volatile uint8_t m_speedHyst;           // +0x81 (0xa1:0x11)
    volatile uint8_t m_btPairingSpeedLimit; // +0x84 (0xa1:0x11)
    bool m_logged;
};

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_DIAG_VDIAGPROXY_H
