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
    bool StopSearch();                                     // 0x000c0ea0
    void ResetAudioCmdComplete();
    bool ConfirmPair(bool accept);
    bool RequestConnect(uint8_t device_id, uint16_t profile);
    bool SetBTAudioEnabled(uint8_t enable);
    void onSetEtmAuthBlockCmd(uint8_t enable);
    void onGetEtmErrorLogCmd();                            // 0x000c6050
    uint8_t GetEtmAuthBlock() const;                       // 0x000c61c0
    uint8_t GetBTPairedDeviceNum() const;                  // 0x000c2b08
    uint8_t GetBTPhoneConnectDevname(char out[100]) const; // 0x000c23e4
    uint8_t GetConnectedProfileCount() const;              // 0x000c5d48
    QString GetOperatorString() const;                     // 0x000c5e1c
    uint8_t GetBtBattery() const;                          // 0x000c2fd8
    void GetRawCall1(uint8_t out[0xf8]) const;             // 0x000c5cd0
    uint32_t GetConnectedServices() const;                 // 0x000c2adc
    int GetPairedList(BtDevice out[5]) const;              // 0x000c3494
    bool IsPairedDeviceConnected(int index) const;         // 0x000c4760
    bool IsAvrcpConnected() const;                         // 0x000c61d0
    void OnSetBTOnCmd();                                   // 0x000bf9c8
    void OnSetBTOffCmd();                                  // 0x000bfa64
    void OnBTDisConnectCmd(uint8_t dev_id, uint16_t service, uint8_t reason); // 0x000bfcc0
    void OnBTReqDeletedDeviceListCmd(uint8_t dev_id);      // 0x000c03d8
    void OnBTPbDownloadAgainCmd(uint8_t mode);             // 0x000c1ae4
    void OnBTDelOneFavoriteCmd(uint8_t index);             // 0x000c1c28
    void OnBTDelAllFavoritesCmd();                         // 0x000c1cd4
    void OnBTDelOneProfileCmd(uint32_t dev_id);            // 0x000c1ea8
    void OnBTDelAllProfilesCmd();                          // 0x000c1f54
    void OnBTReqVoiceDialCmd();                            // 0x000c1674
    void OnBTDeactiveVoiceDialCmd();                       // 0x000c21e8
    void OnBTCancelGetRemoteSDPCmd();                      // 0x000c2274
    bool IsReminderEnabled() const;                        // 0x000c2a98
    void SetReminderEnabled(bool enabled);                 // 0x000c2aa8
    bool IsVoiceAvailable() const;                         // 0x000c2d10
    bool IsVoiceDialActive() const;                        // 0x000c54ec
    QString GetDialFailedNum() const;                      // 0x000c6aac
    uint8_t GetDialFailedStatus() const;                   // 0x000c5ca4
    void SetDialFailedStatus(uint8_t status);              // 0x000c5c94
    uint8_t GetDisconnLostService() const;                 // 0x000c8944
    QString GetHfpConnectedDevName() const;
    bool HasServiceReqDevice() const;
    void CommitOverwriteReq();                             // 0x000c94c8
    uint8_t GetHfpConnectState() const;                    // 0x000c2c00
    uint8_t IsBtPowered() const;                           // 0x000c32d0
    uint8_t IsPinCodeRequired() const;                     // 0x000c35c0
    void SetConnectFrom(uint8_t dev_id, uint8_t idx, uint8_t from); // 0x000c55cc
    uint8_t GetConnectFrom() const;                                 // 0x000c5700
    bool GetConnectCancelAddr(uint8_t from, uint8_t out_addr[8]) const;
    void OnBTConnectCancelCmd(const uint8_t addr[8]);               // 0x000c1fe0
    uint16_t GetProfileSelNo() const;                      // 0x000c6954
    void SetProfileSelNo(uint16_t sel_no);                 // 0x000c68dc
    struct OverwriteReq {
        BtDevice device;
        uint8_t index;
        uint8_t from_page;
        uint16_t keep_profile;
    };
    OverwriteReq GetOverwriteReqDevice() const;
    void SetOverwriteReqDevice(const BtDevice& dev, uint8_t idx, uint8_t from, uint16_t keep_profile);
    QString GetPasskeyString() const;
    QString GetRemoteDeviceName() const;
    QString GetServiceReqDeviceName() const;
    QString GetFailConnDevName() const;        // 0x000c5880
    QString GetPairStatusDevName() const;      // 0x000c5cb4
    QString GetBTRemoteDevName() const;        // 0x000c55f4
    QString GetSSPPairingDevName() const;      // 0x000c3328
    void GetDisConnDev(uint32_t* result, uint16_t* profile, QString* name) const; // 0x000c355c
    QString GetAbortBondDevName() const;       // 0x000c5974
    void GetAbortConnDev(uint16_t* profile, QString* name) const; // 0x000c5874
    bool GetConnUserAbort() const;                                // 0x000ca124
    void SetConnUserAbort(bool abort);                            // 0x000ca12c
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
    QString m_serv_req_name;
    QString m_remote_dev_name;
    QString m_fail_conn_dev_name;
    QString m_pair_status_name;
    QString m_disconn_dev_name;
    uint32_t m_disconn_dev_result;
    uint16_t m_disconn_dev_profile;
    uint16_t m_disconn_remain_services;
    uint8_t m_disconn_lost_service;
    QString m_dial_failed_num;
    uint8_t m_dial_failed_status;
    bool m_reminder_enabled;
    QString m_abort_conn_name;
    uint8_t m_abort_conn_dev_id;
    uint16_t m_abort_conn_profile;
    bool m_conn_user_abort;
    bool m_rejecting_call;
    bool m_accepting_call;
    // TODO(phase4): update from BT PIN-request notification (stock IsPinCodeRequired).
    bool m_pin_required;
    bool m_serv_req_valid;
    uint8_t m_serv_req_addr[8];
    uint16_t m_profile_sel_no;
    uint8_t m_connect_dev_id;
    uint8_t m_connect_idx;
    uint8_t m_connect_from;
    uint8_t m_connecting_addr[8];
    OverwriteReq m_overwrite_req;
    OverwriteReq m_overwrite_active;
    bool m_overwrite_pending;
    uint8_t m_etm_auth_block;     // +0xad91 (default 1 in 0x000bea40)
    uint8_t m_hf_service;         // +0x2c75 (0x1f/0x20 sub 0x23)
    char m_operator_name[0x82];   // +0x2bf3 (0x1f/0x20 sub 0x24)
    bool m_roaming;               // +0x2dac (0x1f/0x20 sub 0x26)
    uint8_t m_raw_call1[0xf8];    // +0x86d0 (0x1f/0x20 sub 0x09)
};

#endif
