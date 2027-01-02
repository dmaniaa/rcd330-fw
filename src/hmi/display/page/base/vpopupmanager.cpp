// Stock source: display/page/base/vpopupmanager.cpp
#include "display/page/base/vpopupmanager.h"

BtToggleDecision BtDecideToggleEngine(bool searching, bool acc_on, bool bt_powered) {
    if (searching) return kBtTogglePushSearchCancel;
    if (!acc_on) return kBtToggleShowIgnitionOff;
    if (bt_powered) return kBtToggleNoOp;
    return kBtToggleProceedEnable;
}

BtEnableDecision BtDecideEnableEngine(bool bt_powered, bool hfp_connected, int region_mode, bool carplay_active) {
    if (bt_powered) {
        return hfp_connected ? kBtEnableShowDisableConfirm : kBtEnableShowWaitAndPowerOff;
    }
    if ((region_mode == 1 || region_mode == 2) && carplay_active) {
        return kBtEnableShowCarPlayBlock;
    }
    return kBtEnableShowWaitAndPowerOn;
}

BtConnectDecision BtDecideConnect(bool blocked, char from_page, bool profile_connected, bool same_device_has_profile) {
    if (blocked) return kBtConnectNoOp;
    if (from_page == 'j') {
        if (!profile_connected) return kBtConnectDirectHfp;
        if (same_device_has_profile) return kBtConnectNoOp;
        return kBtConnectConfirmOverwriteHfp;
    }
    if (from_page == 'P') {
        if (!profile_connected) return kBtConnectDirectA2dp;
        if (same_device_has_profile) return kBtConnectNoOp;
        return kBtConnectConfirmOverwriteA2dp;
    }
    return kBtConnectNoOp;
}

BtDrivingDecision BtDecideDrivingBonding(uint8_t platform_type, uint8_t speed_threshold, uint16_t vehicle_speed,
                                         bool pin_required) {
    const uint32_t limit = static_cast<uint32_t>(speed_threshold) * 100u;
    bool over_speed = false;
    if (vehicle_speed < limit) {
        if (speed_threshold == 0xfe && platform_type == 2) over_speed = true;
    } else if (speed_threshold != 0xff && platform_type == 2) {
        over_speed = true;
    }
    if (!over_speed && platform_type == 1 && vehicle_speed > 599u) {
        over_speed = true;
    }
    if (over_speed) return kBtDrivingShowWarning;
    return pin_required ? kBtDrivingPushPinEntry : kBtDrivingNoOp;
}

#ifndef HMI_HOST_TEST

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"

namespace {
vpopupmanager* g_popupManager = 0;
} // namespace

// 0x001ffee4 vpopupmanager::vpopupmanager
vpopupmanager::vpopupmanager() : QObject(0) {}

// 0x001fff08 vpopupmanager::Instance
vpopupmanager* vpopupmanager::Instance() {
    if (!g_popupManager) g_popupManager = new vpopupmanager();
    return g_popupManager;
}

// Stock 0x001fff50 vpopupmanager::startBTEnableEngine (tail-merged into 0x001ffff4)
void vpopupmanager::startBTEnableEngine() {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    // TODO(phase3i): query VCarPlayProxy active state (0x0032d164) once ported.
    const BtEnableDecision decision = BtDecideEnableEngine(
        state.powered, state.Connected(kBtProfileHfp) != 0, region, false);
    VDisplayProxy* display = VDisplayProxy::Instance();
    switch (decision) {
    case kBtEnableShowWaitAndPowerOff:
        display->ShowPopPage(0x59);
        bt->OnSetBTOffCmd();
        break;
    case kBtEnableShowDisableConfirm:
        display->ShowPopPage(0x5d);
        break;
    case kBtEnableShowCarPlayBlock:
        display->ShowPopPage(0xa1);
        break;
    case kBtEnableShowWaitAndPowerOn:
        display->ShowPopPage(0x59);
        bt->OnSetBTOnCmd();
        break;
    }
}

// 0x001ffff4 vpopupmanager::startBTToggleEngine
void vpopupmanager::startBTToggleEngine() {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    const BtToggleDecision decision = BtDecideToggleEngine(
        state.searching, VPowerProxy::Instance()->IsAccOn(), state.powered);
    VDisplayProxy* display = VDisplayProxy::Instance();
    switch (decision) {
    case kBtTogglePushSearchCancel:
        display->PushPage(0x8e);
        break;
    case kBtToggleShowIgnitionOff:
        display->ShowPopPage(0x51);
        break;
    case kBtToggleProceedEnable:
        startBTEnableEngine();
        break;
    case kBtToggleNoOp:
        break;
    }
}

// 0x0020009c vpopupmanager::setBluetoothPopType
void vpopupmanager::setBluetoothPopType(BlueToothPopType type) {
    if (type == kBtPopToggleEngine) {
        startBTToggleEngine();
    } else if (type == kBtPopEnableEngine) {
        startBTEnableEngine();
    }
}

// 0x002000d8 vpopupmanager::startBTConnect
void vpopupmanager::startBTConnect(bool blocked, uint8_t dev_id, QString name, uint8_t index, char from_page) {
    (void)name;
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    const bool is_hfp = (from_page == 'j');
    const uint16_t target_profile = is_hfp ? kBtProfileHfp : kBtProfileA2dp;
    const BtDevice* conn = state.Connected(target_profile);
    const bool same_dev = (conn != 0 && conn->id == dev_id);
    const BtConnectDecision decision = BtDecideConnect(blocked, from_page, conn != 0, same_dev);
    if (decision == kBtConnectNoOp) return;
    if (index >= state.paired.size()) return;
    const BtDevice& dev = state.paired[index];

    if (decision == kBtConnectDirectHfp || decision == kBtConnectDirectA2dp) {
        bt->SetProfileSelNo(0);
        bt->SetConnectFrom(dev.id, index, static_cast<uint8_t>(from_page));
        bt->RequestConnect(dev.id, is_hfp ? kBtProfileHfp : kBtProfileAvrcp);
        bt->SetProfileSelNo(0);
        return;
    }

    const uint16_t keep_profile = is_hfp
        ? (state.Connected(kBtProfileA2dp) && state.Connected(kBtProfileA2dp)->id == dev_id ? kBtProfileA2dp : 0)
        : (state.Connected(kBtProfileHfp) && state.Connected(kBtProfileHfp)->id == dev_id ? kBtProfileHfp : 0);
    bt->SetOverwriteReqDevice(dev, index, static_cast<uint8_t>(from_page), keep_profile);
    bt->SetProfileSelNo(is_hfp ? 2 : 4);
    VDisplayProxy::Instance()->ShowPopPage(0x49);
}

// 0x002005d8 vpopupmanager::startBTBondingCarIsDrivingNotOKay
void vpopupmanager::startBTBondingCarIsDrivingNotOKay() {
    const uint8_t platform = VPowerProxy::Instance()->GetPlatformType();
    const uint8_t speed_limit = VDiagProxy::Instance()->GetBtPairingSpeedLimit();
    const uint16_t speed = VBAPProxy::Instance()->GetVehicleSpeed();
    const bool pin_req = VBTProxy::Instance()->IsPinCodeRequired();
    const BtDrivingDecision decision = BtDecideDrivingBonding(platform, speed_limit, speed, pin_req);
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (decision == kBtDrivingShowWarning) {
        display->ShowPopPage(0x31);
    } else if (decision == kBtDrivingPushPinEntry) {
        if (display->GetPopPageState(0x57) == 1) display->ClosePage(0x57);
        display->PushPage(0x5b);
    }
}

#endif // HMI_HOST_TEST
