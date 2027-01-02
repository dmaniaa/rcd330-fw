// Stock source: control_logic/subsystem/pss/vpssproxy.cpp
//
// Persistent settings (opt/pss).
// System setup block 0x4b includes language, region and touch tone.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_PSS_VPSSPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_PSS_VPSSPROXY_H

#include <stdint.h>
#include <QtCore/QMutex>

#include "control_logic/subsystem/proxy_decoders.h"
#include "service/utility/vbaseproxy.h"

class QThread;
class VPssRetryTimer;

class VPSSProxy : public VBaseProxy {
public:
    static VPSSProxy* Instance();

    void Init();
    // Ours (DEVIATION): creates the setup-read retry timer on `thread`, which
    // must run an event loop (VControlTask's). Without it no retry happens.
    void SetSetupReadRetryThread(QThread* thread);
    // Requests PSS block 0x4b (HMI_SYSTEM_SETUP_PSS_NEWBLK). A fresh request
    // (VMF thread) also restarts the status-10 retry budget.
    void OnSendPSSReadSystemSetupStatusRequest();
    void OnSendPSSWriteSystemSetupStatusRequest();
    uint8_t GetSetupField(SetupField field) const;
    void SetSetupField(SetupField field, uint8_t value);
    bool GetSpellerLanguage(unsigned index) const;
    void SetSpellerLanguage(unsigned index, bool enabled);
    bool GetExlap() const;
    void RequestExlap(bool enabled);
    void ResetScreenSettings();
    bool ResetFactoryCategory(int row);
    bool FactoryResetAvailableNow(int row) const;
    void OnSendPSSWriteSystemExlapServerRequest(bool enabled);
    void OnSendPSSWriteSystemSafecodeLockStateRequest(uint8_t locked);
    void OnSendPSSWriteSystemSafecodeRemainingAttemptRequest(uint8_t attempts);
    void OnSendPSSWriteSystemSafecodeAssemblyUnlockRequest(uint8_t enable, uint8_t count);
    void OnSendPSSWriteSystemMMILanguageListRequest(const uint8_t* list, uint8_t len);
    void ReadAdditionalSetupBlocks();
    void OnSendPSSReadSystemExlapServerRequest();
    void OnSendPSSWriteBTFriendlyNameRequest(const uint8_t* name, unsigned length);
    // Ours (DEVIATION): the timed re-send of the 0x4b read (VPssRetryTimer,
    // VControlTask thread); keeps the retry budget.
    void ResendSystemSetupStatusRequest();
    void OnSendPSSReadDiagcodingRequest();
    bool IsBtConfiguredForMqb() const;
    void OnSendPSSSendMediaSubfolderincRequest();
    // Stores the media "Mix/Repeat including subfolders" flag (block 0x4f;
    // VMediaSetup::OnBtnSubfoldersClicked).
    void OnSendPSSWriteMediaSubfolderincRequest(uint8_t value);
    // 0x001c54c0 VPSSProxy::OnSendPSSWriteETMAAOption
    void OnSendPSSWriteETMAAOption(uint8_t opt1, uint8_t opt2, uint8_t drive_level);
    void GetEtmAaOptions(uint8_t* opt1, uint8_t* opt2, uint8_t* drive_level) const;

    virtual void RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);

private:
    VPSSProxy();
    mutable int m_bt_configured_for_mqb;

    bool m_logged;
    void SendSystemSetupReadMsg();

    // Ours: DEVIATION setup-read retry (see VPssRetryTimer).
    VPssRetryTimer* m_retry;
    SetupReadRetryState m_setup_retry;  // VMF thread only
    bool m_logged_no_retry_timer;
    bool ClearAppPreferences();
    bool WriteVehicleId();
    void WriteSpellerLocked();
    void SendScreenSetting(uint8_t item, uint8_t value);
    void HandleReply(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    mutable QMutex m_setup_lock;
    bool m_exlap;
    uint8_t m_speller[3];
    uint8_t m_setup_reply[kSetupReplyBytes];  // invalid until a complete successful read
    uint8_t m_aa_opt1;
    uint8_t m_aa_opt2;
    uint8_t m_aa_drive_level;
};

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_PSS_VPSSPROXY_H
