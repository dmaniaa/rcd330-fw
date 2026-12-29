// Stock source: display/page/base/vpopupmanager.h
#ifndef RCD330_HMI_DISPLAY_PAGE_BASE_VPOPUPMANAGER_H
#define RCD330_HMI_DISPLAY_PAGE_BASE_VPOPUPMANAGER_H

#include <stdint.h>

enum BtToggleDecision {
    kBtToggleNoOp = 0,
    kBtTogglePushSearchCancel = 1,
    kBtToggleShowIgnitionOff = 2,
    kBtToggleProceedEnable = 3
};

enum BtEnableDecision {
    kBtEnableShowWaitAndPowerOff = 0,
    kBtEnableShowDisableConfirm = 1,
    kBtEnableShowCarPlayBlock = 2,
    kBtEnableShowWaitAndPowerOn = 3
};

enum BtConnectDecision {
    kBtConnectNoOp = 0,
    kBtConnectDirectHfp = 1,
    kBtConnectConfirmOverwriteHfp = 2,
    kBtConnectDirectA2dp = 3,
    kBtConnectConfirmOverwriteA2dp = 4
};

enum BtDrivingDecision {
    kBtDrivingNoOp = 0,
    kBtDrivingShowWarning = 1,
    kBtDrivingPushPinEntry = 2
};

// Pure decision functions mirroring stock vpopupmanager (0x001fff50..0x002006b3).
BtToggleDecision BtDecideToggleEngine(bool searching, bool acc_on, bool bt_powered);
BtEnableDecision BtDecideEnableEngine(bool bt_powered, bool hfp_connected, int region_mode, bool mirrorlink_active);
BtConnectDecision BtDecideConnect(bool blocked, char from_page, bool profile_connected, bool same_device_has_profile);
BtDrivingDecision BtDecideDrivingBonding(uint8_t platform_type, uint8_t speed_threshold, uint16_t vehicle_speed,
                                         bool pin_required);

#ifndef HMI_HOST_TEST

#include <QtCore/QObject>
#include <QtCore/QString>

class vpopupmanager : public QObject {
    Q_OBJECT
public:
    enum BlueToothPopType {
        kBtPopToggleEngine = 0,
        kBtPopEnableEngine = 1
    };

    static vpopupmanager* Instance();

    void setBluetoothPopType(BlueToothPopType type);
    void startBTConnect(bool blocked, uint8_t dev_id, QString name, uint8_t index, char from_page);
    void startBTEnableEngine();
    void startBTToggleEngine();
    void startBTBondingCarIsDrivingNotOKay();

private:
    vpopupmanager();
};

#endif // HMI_HOST_TEST

#endif // RCD330_HMI_DISPLAY_PAGE_BASE_VPOPUPMANAGER_H
