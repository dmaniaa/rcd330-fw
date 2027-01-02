// Stock source: control_logic/subsystem/power/vpowerproxy.cpp (printlog in
// 0x00056040).
//
// Power agent / VIP power proxy: tracks the pwr_agent power mode, ignition,
// platform type and VIP audio mode, switches the backlight, and hands every
// handled message on to VControlTask::PowersubsystemNotifyMsg (0x00034630)
// through IPowerNotifySink so this proxy does not depend on VControlTask.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_POWER_VPOWERPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_POWER_VPOWERPROXY_H

#include <stdint.h>
#include <QtCore/QMutex>

#include "service/utility/vbaseproxy.h"

// Bound by VControlTask::Init (Task 6). Stock calls
// VControlTask::Instance()->PowersubsystemNotifyMsg(grp, sub, data, len) at
// the end of VPowerProxy::RecieveVmfMsg; that builds the FILTER_MSG for
// VPowerNotifyFilter (e.g. HandleAudioModeStatus 0x00046054 for 0x74:0x01).
// PowersubsystemNotifyMsg runs on the VMF thread, from VmfThread::Dispatch
// with the listener mutex held: implementations must post the message to
// their own task instead of working inline, and must never register VMF
// groups or add listeners (that would deadlock).
class IPowerNotifySink {
public:
    virtual ~IPowerNotifySink() {}
    virtual void PowersubsystemNotifyMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) = 0;
};

class VPowerProxy : public VBaseProxy {
public:
    static VPowerProxy* Instance();

    void Init();
    void VIPKeyControl(uint8_t key);
    // NULL restores the default no-op sink.
    void SetPowerNotifySink(IPowerNotifySink* sink);

    void SendWakeStateToPowerAgent(int wake_state);
    void SendBtTelephoneStatus(uint8_t state);
    void SetBacklightOnOFF(uint8_t on);
    void SetHMIOn();
    void SetHMIOff();
    // Backlight on unless the over-temperature logic holds it off.
    void RestoreBacklight();
    // 0x00056ad4: direct backlight on (seat-heater display mode 4).
    void TurnOnBacklightDirect();
    // 0x00056a00: backlight off + standby screen 0x13 (popup 0x6d auto-close / standby re-dim).
    void TurnOffBacklightForPopup();
    // 0x0005a650: clear shutdown timer (if startup_state == 1) + TurnOffBacklightForPopup() (for 0xdc close).
    void ClearShutdownTimerAndOff();
    // Picks the page to show again after power-up (stock RecoverSetupMainPage).
    void RecoverSetupMainPage();

    struct Versions {
        char part[12], hardware[4], software[2][11];
        uint8_t ap[4], vip[4], bluetooth[2];
    };
    Versions GetVersions() const;
    void onSendGetDateTimeValidStatus();
    void onSendRequestClockDate();
    void onSendGetFlatformType();
    void onSendGetVersionInfo();
    void onSendGetDiagCodingInfo();
    void onSendGetDeviceStatus();
    void onSendGetHostStartStatus();
    void onSendBrightnessValueToVIP(uint8_t val);
    void GetBrightnessValues(uint8_t* day, uint8_t* night) const;
    void onSendResetEtmSettingCmd();
    void onSendGetStandbyTimerValue();
    void onSendGetPowerSaveTimerValue();
    void onSendGetPowerDownDelayTimerValue();
    void onSendGetHardwareInfo();
    void onSendGetMemoryInfo();
    void onSendSetStandbyTimerValue(uint16_t val);
    void onSendSetHourModeTimerValue(uint8_t val);
    void onSendSetPhoneTimerValue(uint8_t val);
    void onSendSetPowerSaveTimerValue(uint8_t val);
    void onSendSetPowerDownDelayTimerValue(uint8_t val);
    void onSendGetHourModeTimerValue();
    void onSendGetPhoneTimerValue();
    void onSendSetPowerDefaultValue();
    void GetMemoryInfo(uint16_t* used, uint16_t* total) const;
    uint16_t GetStandbyTimerValue() const;
    uint8_t GetPowerSaveTimerValue() const;
    uint8_t GetHourModeTimerValue() const;
    uint8_t GetPhoneTimerValue() const;
    void GetResetCounts(uint16_t* auto_resets, uint16_t* manual_resets) const;
    void onSendGetBatteryState();
    uint16_t GetBatteryVoltage() const;
    uint16_t GetHardwareInfo() const;
    uint8_t GetPlatformType() const;
    uint8_t GetPlatformSub() const;
    uint8_t GetVehicleModel() const;
    void SetVehicleCoding(uint8_t coding);
    // +0x65: the VIP ACC status (0 off). Name is ours.
    bool IsAccOn() const;
    // +0x9c: group 0x0c sub 0x12 data[0]; bit 0 = Bluetooth coded. Name is
    // ours.
    uint8_t GetBtCodingFlags() const;
    void RecomputeBtCoding();
    // +0x66, the VIP ignition status (0 off).
    uint8_t GetIgnitionStatus() const;
    // Stock name; returns the backlight state SetBacklightOnOFF stored (+0x85).
    uint8_t IsHMIOn() const;
    uint8_t GetRvcCoded() const;
    void SetRvcCoded(uint8_t coded);
    int CheckBacklightAfterCamera();
    void SetStartupDone(uint8_t state);
    uint8_t GetAuxMode() const;
    bool HasUsbDevice() const;
    // +0x14: group 0x0c sub 0x0f data[0] != 0 (gates the media eject flow).
    // Name is ours.
    uint8_t GetDiscStatus() const { return m_disc_status; }
    // +0x17: PA_OUT_DEV_STS data[1] bits 4..5 (SD slot). Name is ours.
    uint8_t GetSdSlotStatus() const { return m_sd_slot_status; }
    // +0x0b: set by the MEDIA key while the HMI is off. Name is ours.
    void SetKeyWakeFlag() { m_key_wake = 1; }
    uint8_t GetPowerState() const;
    void GetTimeDisplayFlags(uint8_t* f0, uint8_t* f1, uint8_t* f2) const;
    int GetRecoverPage() const;
    void SetRecoverPage(int page);
    uint8_t GetPhoneWakeFlag() const;
    bool GetECallMuteStatus() const;
    uint8_t GetRemoteWakeFlag() const;
    void SetBtCallInterrupt(bool active);
    // +0x8d, set by the temperature-protection power mode.
    uint8_t GetTempProtect() const;
    // 0x0005b950: once-per-ignition error popup gates (+0xac, +0xad OPS, +0xae Climate).
    uint8_t GetErrorPopupOnceFlag(int type) const;
    void ClearErrorPopupOnceFlag(int type);
    // +0x88: bit 1 of a PSS coding byte (names ours). The lowline tuner page
    // keeps the band on RADIO while it is 1.
    void SetCodingFlag88(const uint8_t* coding_byte);
    uint8_t GetCodingFlag88() const;
    // Asks pwr_agent for the current power state ({0b 03 00 03 0c 01 02}).
    void GetPwrCurStateToPowerAgent();
    // Replies to pwr_agent's periodic watchdog ping (0x6e:0xd9 -> {0b 02 00 03 6e a b}).
    void SendHeartbeatToPowerAgent(uint8_t status, uint8_t reason);
    // 0x00056524: sends VIP/pwr_agent active-call handover ACK (0x8f:0x2e {1}).
    void SendActiveCallHandoverAck();
    // SafeCode VIP power commands (0x0005656c / 0x00056614 / 0x000566c8).
    void RequestShutdownRadio();
    void RequestDisableHourMode(bool disable);
    void SetSafeCodeHourModeDisable(bool disable);
    uint32_t GetHandoverTime() const { return m_handover_time; }
    void SetSavedHandoverTicks(uint32_t ticks);
    // +0x04: set while the HMI is running (RUN / TEMP_ON), read by
    // VDisplayProxy and VAudioProxy.
    uint8_t GetHmiRunFlag() const { return m_hmi_run; }
    // +0x15: set once the first page is inserted (VDisplayProxy::InsertPage / 0xa8).
    uint8_t GetHmiReadyFlag() const { return m_hmi_ready; }
    void SetHmiReadyFlag(uint8_t ready) { m_hmi_ready = ready; }
    // +0x06, read inline by stock (e.g. VAudioProxy::InsertAudioMode).
    uint8_t GetStartupState() const { return m_startup_state; }

    virtual void RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);

private:
    VPowerProxy();
    // Both return false where stock returns before the notify.
    bool HandleModeChange(const uint8_t* data, uint16_t len);
    bool HandleRunMode(uint8_t mode);

    IPowerNotifySink* m_notify_sink;
    uint8_t m_hmi_run;            // +0x04
    // +0x06: 1 = WS_IDLE / not started, 2 = startup done. main() writes 1
    // before VmfThread::start(); every later access is on the VMF thread.
    uint8_t m_startup_state;
    uint8_t m_power_state;        // +0x1a: last PA_OUT_MODE_CHG mode
    uint8_t m_run_state;          // +0x1b
    uint8_t m_grp0d_0;            // +0x1c
    uint8_t m_grp0d_1;            // +0x1d
    uint8_t m_aux_mode;           // +0x1e
    uint8_t m_key_wake;           // +0x0b
    uint8_t m_disc_status;        // +0x14
    uint8_t m_hmi_ready;          // +0x15
    uint8_t m_sd_slot_status;     // +0x17
    uint8_t m_running_init;       // +0x16: 1 after WS_RUNNING
    uint8_t m_audio_mode;         // +0x64: VIP audio mode (0x74:0x01 0x81)
    uint8_t m_acc_status;         // +0x65
    uint8_t m_ignition_status;    // +0x66
    uint8_t m_brightness_day;     // +0x67
    uint8_t m_brightness_night;   // +0x68
    uint8_t m_time_flags[3];      // +0x80..0x82
    mutable QMutex m_version_lock;
    Versions m_versions;
    uint8_t m_platform_type;      // +0x83
    uint8_t m_platform_sub;       // +0x84
    uint8_t m_backlight_on;       // +0x85
    uint8_t m_vehicleModel;
    bool m_zeroCoding;
    uint8_t m_vrm_info;           // +0x86
    uint8_t m_coding_flag88;      // +0x88
    uint8_t m_rvc_coded;          // +0x8a
    uint8_t m_temp_protect;       // +0x8d
    uint8_t m_remote_wake;        // +0x8e
    uint8_t m_phone_wake;         // +0x8f
    uint8_t m_ign_mode_c;         // +0x9b: mode == 0x0c
    uint8_t m_bt_coding;          // +0x9c
    uint8_t m_bt_coding_raw;      // ours: raw 0x0c:0x12 byte before platform/region arrives
    bool m_bt_coding_received;
    int m_recover_page;           // +0xa0
    mutable int m_ecall_mute;    // +0xa4 (atomically published)
    uint8_t m_first_wake_reason;  // +0xa7
    uint8_t m_safecode_hour_mode_disable; // +0xa8 (0xff unset, 0/1)
    uint8_t m_err_flag_ac;        // +0xac
    uint8_t m_err_flag_ad;        // +0xad (OPS error popup once-per-ignition)
    uint8_t m_err_flag_ae;        // +0xae (Climate error popup once-per-ignition)
    uint8_t m_wake_reason;        // +0xaf
    int16_t m_temp_mode;          // +0x76
    int16_t m_temp_disp;          // +0x78
    int16_t m_temp_mech;          // +0x7a
    uint16_t m_standby_timer;     // +0x6a
    uint8_t m_power_save_timer;   // +0x6c
    uint8_t m_power_down_delay_timer; // +0x6d
    uint16_t m_auto_reset_count;  // +0x6e
    uint16_t m_manual_reset_count;// +0x70
    uint16_t m_hw_info;           // +0x72
    uint8_t m_hour_mode_timer;    // +0x74
    uint8_t m_phone_timer;        // +0x75
    uint16_t m_mem_total_mb;      // +0x7c
    uint16_t m_mem_used_mb;       // +0x7e
    uint8_t m_prev_temp_state;    // DAT_00969960 (initial 2)
    uint32_t m_handover_time;     // +0x0c
    uint32_t m_saved_handover_ticks; // +0x10
};

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_POWER_VPOWERPROXY_H
