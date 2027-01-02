// Stock source: control_logic/subsystem/diag/vdiagproxy.cpp
//
// Diagnostics (opt/diag, opt/diag_eol). Init announces the HMI to diag.
// All shared diagnostic/EOL/display-test/adaptation state is mutex-guarded;
// m_lock is never held across calls into other proxies, VDisplayTask, or VMF.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_DIAG_VDIAGPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_DIAG_VDIAGPROXY_H

#include <stdint.h>
#include <QtCore/QMutex>
#include "control_logic/subsystem/bap/vbap_com_if.h"
#include "control_logic/subsystem/proxy_decoders.h"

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
    // Stock 0x001fce34 (+0x7), 0x001fce3c (+0x8), 0x001fce44 (+0xd), 0x001fce4c (+0xe).
    uint8_t GetDiagMode() const;
    uint8_t GetAudioModeBackup() const;
    uint8_t GetEolTouchBlock() const;
    uint8_t GetDiagETMStatus() const;
    uint8_t GetMlCountryCode() const;
    uint8_t GetDiagEolStatus() const;
    uint8_t GetDiagKeyStatus() const;
    DiagDisplayTestState GetDisplayTestState() const;
    uint8_t GetDiagMQBDisplayTesttype() const;
    void ClearDiagDisplayTestStatus();
    void DiagDisplayTestForMQBDiag(const uint8_t* data, uint16_t len);
    void GetDiagVersion(uint8_t out[0x20]) const;
    // Stock 0x001fdca4..0x001fdccc (+0x80..+0x85) from 0xa1:0x11.
    uint8_t GetSpeedLimit() const;
    uint8_t GetSpeedHyst() const;
    uint8_t GetSpeedLimit2() const;
    uint8_t GetSpeedHyst2() const;
    uint8_t GetBtPairingSpeedLimit() const;
    uint8_t GetBtPairingSpeedHyst() const;
    uint8_t GetThresholdHigh() const;
    uint8_t GetRvcDiagByte() const;
    uint8_t GetFactoryResetStatus() const;
    uint8_t GetFactoryResetDone() const;
    // Sends a diag response; NULL or more than 0x32 bytes is dropped.
    void OnResponesToDIAG(const uint8_t* buf, uint32_t len);
    // Name is ours: the 0xa0:0x07 message Init sends.
    void NotifyDiagReady();

    virtual void RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);

private:
    VDiagProxy();
    void SendDiagResponse8(uint8_t a, uint8_t b, uint8_t c, uint8_t d);
    void SendDiagMqbCodingStatus();
    void SendDiagButtonStatuses();

    mutable QMutex m_lock;
    mutable QMutex m_adaptationLock;
    CarAdaptation m_adaptation;
    bool m_parkingAid;                // +0x04
    uint8_t m_mlCountryCode;          // +0x05 (0xa1:0x15)
    DiagEolState m_eol;               // +0x06 (0x73:0x02/0x03/0x0f)
    uint8_t m_diagMode;               // +0x07 (0xa1:0x10)
    uint8_t m_audioModeBackup;        // +0x08 (0xa1:0x10)
    uint8_t m_speakers;               // +0x09 (0x73:0x13)
    uint8_t m_diagKeyStatus;          // +0x0a
    DiagDisplayTestState m_dispTest;  // +0x0b, +0x11..+0x13 (0x73:0x1a)
    uint8_t m_diagBtStatus;           // +0x0c (0x73:0x1d)
    uint8_t m_eolTouchBlock;          // +0x0d (0xa1:0x09)
    uint8_t m_diagEtmStatus;          // +0x0e (0xa1:0x0a, default 1)
    uint8_t m_factoryResetStatus;     // +0x0f (0x73:0x1b)
    bool m_summerCoding;              // +0x7c (0xa1:0x17)
    uint8_t m_rvcDiagByte;            // +0x7d (0xa1:0x1c, default 3)
    uint8_t m_thresholdHigh;          // +0x7e (0xa1:0x1b, default 0xff)
    uint8_t m_speedLimit;             // +0x80 (0xa1:0x11)
    uint8_t m_speedHyst;              // +0x81 (0xa1:0x11)
    uint8_t m_speedLimit2;            // +0x82 (0xa1:0x11)
    uint8_t m_speedHyst2;             // +0x83 (0xa1:0x11)
    uint8_t m_btPairingSpeedLimit;    // +0x84 (0xa1:0x11)
    uint8_t m_btPairingSpeedHyst;     // +0x85 (0xa1:0x11)
    uint8_t m_buttonStatus[11];       // +0x8c..+0xb4 (0xa1:0x01)
    uint8_t m_diagVersion[0x20];      // +0x100 (0xa1:0x14)
    uint8_t m_factoryResetDone;       // +0x120 (0x73:0x1b)
    bool m_logged;
};

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_DIAG_VDIAGPROXY_H
