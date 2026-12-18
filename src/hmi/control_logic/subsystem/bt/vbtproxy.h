// Stock source: control_logic/subsystem/bt/vbtproxy.cpp
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_BT_VBTPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_BT_VBTPROXY_H

#include <stdint.h>

#include <QtCore/QMutex>
#include <QtCore/QString>

#include "control_logic/subsystem/bt/bt_state.h"

#include "service/utility/vbaseproxy.h"

class VBTProxy : public VBaseProxy {
public:
    static VBTProxy* Instance();
    void Init();
    void SetBtCoding(uint8_t coding);
    uint8_t GetA2dpConnectState() const; // 0x000c2b90
    uint8_t GetCallNum() const;          // 0x000c32e0
    // Bluetooth coded and usable on this platform (setup page row, BT
    // picker).
    bool IsPhoneFunctionAvailable() const;
    bool IsBtFunctionAvailable() const;  // 0x000c89a8
    // +0xd26 / +0xd25 flags behind setup popups 0x42 / 0x4d. Names ours.
    uint8_t IsBtSearching() const;       // 0x000c5d2c
    uint8_t IsBtPairing() const;         // 0x000c5d0c
    // Paired devices with an audio profile (A2DP / AVRCP).
    int GetPairedBtAudioListNum() const;                   // 0x000c4cd8
    QString GetPairedBtAudioListName(int index) const;     // 0x000c4dcc
    uint8_t GetPairedBtAudioListDevid(int index) const;    // 0x000c4f30
    uint16_t GetConnectedA2dpDevid() const;                // 0x000c5830
    uint8_t IsA2dpConnected() const;                       // 0x000c5980
    uint8_t IsBtReady() const;                             // 0x000c579c
    // The page the BT search page returns to.
    uint8_t GetBtSourcePage() const;
    void SetBtSourcePage(uint8_t screen);                  // 0x000c67b8
    BtState GetState() const;
    bool SendCommand(const BtCommand& command);
    void RequestPairedDevices();
    bool StartSearch();
    void ResetAudioCmdComplete();
    bool ConfirmPair(bool accept);
    bool RequestConnect(uint8_t device_id, uint16_t profile);
    bool SetBTAudioEnabled(uint8_t enable);
    QString GetA2dpUnableConnectedDeviceName() const;
    void SetA2dpUnableConnectedDeviceName(const QString& name);
    bool GetRejectingFlag() const;
    void SetRejectingFlag(bool rejecting);
    void SetAcceptingFlag(bool accepting);
    bool SendSwDownloadMode(uint8_t mode);
    virtual void RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);

private:
    VBTProxy();
    void RemoteSPPkeyParse(const uint8_t* data);
    const BtDevice* AudioDeviceAt(int index) const;  // requires m_mutex
    mutable QMutex m_mutex;
    BtState m_state;
    uint8_t m_coding;  // Coding bit 0 and bit 2 back stock +4 and +5.
    uint8_t m_source_page;  // +0x12 (name ours)
    QString m_a2dp_unable_name;
    bool m_rejecting_call;
    bool m_accepting_call;
};

#endif
