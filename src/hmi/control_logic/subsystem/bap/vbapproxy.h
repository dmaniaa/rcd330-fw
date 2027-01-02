// Stock source: control_logic/subsystem/bap/vbapproxy.cpp (printlog in
// 0x000b61ac).
//
// BAP / CAN vehicle data via the VIP. Phase 2 keeps the boot sensor queries
// and the environment status (outside temperature, night mode) the status
// bar shows.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_BAP_VBAPPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_BAP_VBAPPROXY_H

#include <stdint.h>
#include <QtCore/QMutex>

#include "control_logic/subsystem/proxy_decoders.h"
#include "service/utility/vbaseproxy.h"

class VBAPProxy : public VBaseProxy {
public:
    static VBAPProxy* Instance();

    void Init();
    void OnGetBapVersionInfo();
    void OnSetBAPSetLanguage(uint8_t code);
    uint8_t GetUnit(unsigned row) const {
        QMutexLocker lock(&m_unitLock);
        return row < 6 ? m_units[row] : 0;
    }
    void SetUnit(unsigned row, uint8_t code);
    // Sends a BAP info request for one sensor id (0x3c..0x40, 0x58..0x5c);
    // other ids are ignored.
    void OnSetBAPInfo(uint8_t id);
    // Boot query: requests the ten sensor ids main() asks for.
    void RequestSensorInfo();
    void OnSetBAPHMIStartUp();
    void SendBapPowerRequest(bool startup);
    void OnSendNetworkHMIStartUp();
    void OnSetBAPHMIShutDown();
    void OnSetBAPResetDriveData(uint8_t which);
    void OnSetBAPMfaOption(int index, uint8_t value);
    void RequestStartStopStopReasons();
    void RequestStartStopRestartReasons();
    void RequestStartStopProhibitReasons();
    void RequestStartStopStopReasonItems(uint16_t start, uint16_t count);
    void RequestStartStopRestartReasonItems(uint16_t start, uint16_t count);
    void RequestStartStopProhibitReasonItems(uint16_t start, uint16_t count);
    void OnsetBapEscStatus(uint8_t status);
    void OnSetBAPTiresConfirm();
    void OnSetBAPMirror(int which, uint8_t value);
    void OnSetBAPAutoWiper(uint8_t value);
    void OnSetBAPAutoWiperReverse(uint8_t value);
    void OnSetBAPSeatKeyActive(uint8_t value);
    void OnSetBAPSeatEasyEntry(uint8_t left, uint8_t right);
    void OnSetBAPWdwAutoClose(uint8_t value);
    void OnSetBAPOpenComfort(uint8_t value);
    void OnSetBAPAutoRainClose(uint8_t value);
    void OnSetBAPDoorOpen(uint8_t zone, uint8_t mode);
    void OnSetBAPAutoLock(uint8_t value);
    void OnSetBAPAutoUnlock(uint8_t value);
    void OnSetBAPEasyOpen(uint8_t value);
    void OnSetBAPBootCover(uint8_t value);
    void OnSetBAPAlarmSystem(uint8_t value);
    void OnSetBAPIntMonitorSystem(uint8_t value);
    void OnSetBAPResetCategory(uint8_t selector);
    void OnReqCarVsPersonalizationLength();
    void OnReqCarVsPersonalizationData(uint8_t start, uint8_t count);
    void OnSetCarVsPersonalizationData(uint8_t index, const char* name, uint8_t len);
    void OnSetBAPPersonalStatus(uint8_t active, uint8_t keyAssign);
    void OnSetBAPUserProfileAction(uint8_t op, uint8_t action, uint8_t user);
    void OnSetBAPScalarSetting(uint8_t selector, uint8_t value);
    void OnSetBAPReadFPALength();
    void OnSetBAPReadFPAConfig(uint16_t start, uint16_t count);
    void OnSetBAPChangeFPAConfig(uint8_t index, uint8_t value);
    void OnSetBAPResetIndividualProfile();
    // Climate & SafeCode TX senders (Task 7)
    void OnSetBAPClimateCMD(uint32_t word, uint8_t b4);
    void OnSetBAPClimateOFF(uint8_t value);
    void OnSetBAPClimateSWHeater(uint8_t value);
    void OnSetBAPClimateSteeringWheelHeater(uint8_t value);
    void OnSetBAPClimateSeatWheelHeater(uint8_t syncSeat);
    void OnSetBAPSteelWheelHeaterOnOff();
    void OnSetBAPSteelWheelHeaterSet(uint8_t value);
    void OnSetBAPSteelWheelHeaterAutoOnOff(uint8_t value);
    void OnSetBAPWindowHeaterOnOff(uint8_t value);
    void OnSetBAPWindowHeaterToggle();
    void OnSetBAPClimateAutoWinHeater(uint8_t value);
    void OnSetBAPClimateAutoAuxiliaryHeater(uint8_t value);
    void OnSetBAPClimateAutoAirCirculation(uint8_t value);
    void OnSetBAPClimateACSetup(uint8_t value);
    void OnSetBAPClimateSYNC(uint8_t value);
    void OnSetBAPClimateRearLock(uint8_t value);
    void OnSetBAPClimateRearTemperature(uint16_t tempTenths, uint8_t unit);
    void OnSetBAPAirClean(uint8_t value);
    void OnSetBAPClimateParkheaterMode(uint8_t value);
    void OnSetBAPClimateParkheaterStatus(uint8_t value);
    void OnSetBAPClimateTimerDuration(uint8_t value);
    void OnSetBAPClimateSeatHeaterLevel(uint8_t seatIdx1to4, uint8_t level);
    void OnSetBAPClimateTimerAdjust(uint8_t timerIdx1to3, uint8_t minute, uint8_t hour, uint8_t weekday);
    void OnSetBAPClimateParkheaterTimerSelect(uint8_t sel);
    void OnSetBAPResetClimateSetting();
    void OnSetBAPFpaPopUp(uint8_t op, uint8_t id);
    void OnsetBapSelectProfile(uint8_t profile);
    bool IsFpaAvailable() const;
    void CloseFpaPopup();
    void OnSendNetworkSafecodeLockState(uint8_t state);
    // OPS / PDC TX senders & state (Task 8)
    bool IsOpsAvailable() const;
    int GetOpsSensorLayout() const;
    uint8_t GetOpsPopupMode() const {
        QMutexLocker lock(&m_statusLock);
        return m_car.opsPopupMode;
    }
    void SetOpsPopupMode(uint8_t mode);
    bool GetOpsRvcFlag() const {
        QMutexLocker lock(&m_statusLock);
        return m_car.opsRvcFlag;
    }
    bool GetOpsPopupActive() const {
        QMutexLocker lock(&m_statusLock);
        return m_car.opsPopupActive;
    }
    void OnSetBAPOPSPopUp(uint8_t cmd, uint8_t val);
    void CloseOpsPopup();
    void OpenOpsPopup();
    void onSetApsMuteCmd(uint8_t val);
    void onSetApsManeuverCmd(uint8_t val);
    void onSetApsSetupManeuverCmd(uint8_t val);
    void OnSetBAPPdcAutoActivate(uint8_t val);
    void OnSetBAPPdcActive(uint8_t val);
    void OnSetBAPPdcFrontVolume(uint8_t vol);
    void OnSetBAPPdcFrontFreq(uint8_t freq);
    void OnSetBAPPdcRearVolume(uint8_t vol);
    void OnSetBAPPdcRearFreq(uint8_t freq);
    uint8_t GetPdcPending(int idx) const {
        if (idx < 0 || idx >= 4) return 0;
        QMutexLocker lock(&m_statusLock);
        return m_pdcPending[idx];
    }
    void ClearPdcPending(int idx) {
        if (idx < 0 || idx >= 4) return;
        QMutexLocker lock(&m_statusLock);
        m_pdcPending[idx] = 0;
    }
    bool IsClimatePopupShown() const {
        QMutexLocker lock(&m_statusLock);
        return m_car.climPopupShown;
    }
    void SetClimatePopupShown(bool shown) {
        QMutexLocker lock(&m_statusLock);
        m_car.climPopupShown = shown;
    }
    void ClearSeatPopupFlags() {
        QMutexLocker lock(&m_statusLock);
        for (int i = 0; i < 4; ++i) m_car.climSeatPopup[i] = 0;
    }
    void SetSeatPopupFlag(int idx, uint8_t val) {
        if (idx < 0 || idx >= 4) return;
        QMutexLocker lock(&m_statusLock);
        m_car.climSeatPopup[idx] = val;
    }
    void UpdateClimateFunctions();
    uint8_t GetPersAction() const {
        QMutexLocker lock(&m_statusLock);
        return m_persAction;
    }
    void SetPersAction(uint8_t action) {
        QMutexLocker lock(&m_statusLock);
        m_persAction = action;
    }
    uint8_t GetPersTargetUser() const {
        QMutexLocker lock(&m_statusLock);
        return m_persTargetUser;
    }
    void SetPersTargetUser(uint8_t user) {
        QMutexLocker lock(&m_statusLock);
        m_persTargetUser = user;
    }

    CarStatus GetCarStatus() const {
        QMutexLocker lock(&m_statusLock);
        return m_car;
    }
    int GetSavedTrip() const {
        QMutexLocker lock(&m_statusLock);
        return m_savedTrip;
    }
    void SetSavedTrip(int trip) {
        QMutexLocker lock(&m_statusLock);
        m_savedTrip = trip;
    }
    BapExtTemp GetEnvStatus() const {
        QMutexLocker lock(&m_statusLock);
        return m_env;
    }
    // Vehicle country from 0xa2:0x06; 0 while not valid.
    uint8_t GetVehicleCountry() const;
    // Stock 0x000afd64: vehicle speed (speed * 100); 0 when stationary/unknown.
    uint16_t GetVehicleSpeed() const {
        QMutexLocker lock(&m_statusLock);
        return m_car.vehicleSpeed;
    }
    // Stock 0x000b1f04: APS active byte from 0xa2:0x02 (+0x230).
    uint8_t GetApsActive() const {
        QMutexLocker lock(&m_statusLock);
        return m_apsActive;
    }
    // Phase 3h Task 7: clamp, light sensor & date getters for ETM Car/BT pages.
    uint8_t GetClS() const;                   // 0x000b1f0c
    uint8_t GetCl15() const;                  // 0x000b1f14
    uint8_t GetCl58() const;                  // 0x000b1f1c
    uint8_t GetCl58d() const;                 // 0x000b1f24
    uint8_t GetCl58s() const;                 // 0x000b1f2c
    uint8_t GetLightSensor() const;           // 0x000b1f34
    void GetDate(uint8_t out[7]) const;       // 0x000b1fb8
    bool KeysEnabled() const { return m_keys_enabled; }
    bool GetFsgChanged() const {
        QMutexLocker lock(&m_statusLock);
        return m_fsgChanged;
    }
    void SetFsgChanged(bool changed) {
        QMutexLocker lock(&m_statusLock);
        m_fsgChanged = changed;
    }

    virtual void RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);
    void UpdateClimateDisplayMode();
    void UpdateSeatheaterDisplayMode();
    // 0x000b71f4: BEM battery low (0x6b) & shutdown (0x64) popup evaluation.
    void SetSystemBatteryLowWarningOnOff(uint8_t warn1, uint8_t warn2);
    void RefreshBatteryLowWarning();
    // Phase 3h Task 3: BAP EOL test getters (+0x53c..+0x53f) & 0xa4:0x14 response.
    uint8_t GetEolTestType() const;
    uint8_t GetEolLcdStyle() const;
    uint8_t GetEolPattern() const;
    uint8_t GetEolGestureMode() const;
    void OnSetBAPEolResponse(uint8_t type, uint8_t ok);

private:
    VBAPProxy();
    void HandleClimateDisplayMode(const uint8_t* data, uint16_t len);
    void HandleOpsPopupCmd(const uint8_t* data, uint16_t len);
    void NotifyOpsModeTransition(uint8_t oldMode, uint8_t newMode);
    uint32_t ComputeDisplayMode();

    mutable QMutex m_statusLock;
    CarStatus m_car;
    uint8_t m_pdcPending[4];  // +0x5f4..+0x5f7 (frontVol, frontFreq, rearVol, rearFreq)
    int m_savedTrip;          // +0x5e8
    uint8_t m_persAction;     // +0x5f8
    uint8_t m_persTargetUser; // +0xac
    BapExtTemp m_env;      // +0x23c raw temp, +0x23d unit, +0x955 night
    uint8_t m_env_p0;      // +0x236
    uint8_t m_env_p6;      // +0x954
    uint8_t m_cl_s;        // +0x231 (0xa2:0x03)
    uint8_t m_cl_15;       // +0x232 (0xa2:0x03)
    uint8_t m_cl_58;       // +0x233 (0xa2:0x03)
    uint8_t m_cl_58d;      // +0x234 (0xa2:0x05, MQB)
    uint8_t m_cl_58s;      // +0x235 (0xa2:0x05, MQB)
    uint8_t m_date[7];     // +0x23e (zeroed in 0x000af434)
    uint8_t m_country_valid;  // +0x245
    uint8_t m_country;        // +0x246
    bool m_keys_enabled;  // +0x66
    bool m_logged;
    bool m_bapStopped;  // +0x5e7, owned by the VMF thread
    int m_bapAckRetries;
    bool m_fsgChanged;  // +0x518, set when 0x0a FSG status changes
    BatteryWarningState m_batteryWarn;  // +0x5a2..+0x5a4
    uint8_t m_eolTestType;              // +0x53c
    uint8_t m_eolLcdStyle;              // +0x53d
    uint8_t m_eolPattern;               // +0x53e
    uint8_t m_eolGestureMode;           // +0x53f
    uint8_t m_apsActive;                // +0x230 (0xa2:0x02)
    mutable QMutex m_unitLock;
    uint8_t m_units[6];
};

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_BAP_VBAPPROXY_H
