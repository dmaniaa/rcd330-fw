// Stock source: display/page/base/basepage.cpp
#include "display/page/base/basepage.h"

#include <QtCore/QMetaType>

#include <stdio.h>
#include <string.h>
#include <sys/types.h>

#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/controls/controlbase/igdtbuttonbase.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/vmainpagestatusline.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::IgdtButtonBase;
using STDPlusLogicalControlLibrary::ItemContainer;

namespace {

const char kFile[] = "display/page/base/basepage.cpp";

// Status-line nodes (screen-independent tags inside every main screen).
const uint32_t kBranchMute = 0x1000000;
const uint32_t kBranchBapSensor = 0x1000004;  // BAP sensor / phone link icon
const uint32_t kBranchTemperature = 0x1000005;
const uint32_t kBranchBtConnected = 0x1000001;
const uint32_t kBranchBtBattery = 0x1000002;
const uint32_t kBranchBtSignal = 0x1000003;
const uint32_t kStateBtBattery = 0x3000000;
const uint32_t kStateBtSignal = 0x3000001;

// Ticks (VDisplayTask 20 ms timer, UpdateHeadline) between clock refreshes.
const uint8_t kHeadlineReload = 0x14;

// Stock globals shared by every page.
uint8_t g_headlineTicks = 0;        // 0x00a0f58b
// Stock 0x00a0f54d..0x00a0f551: raw-touch exclusion flags for the five status-line
// popup areas (0x002b8f88 / 0x002bb8e0).
bool g_rawTouchBlock[5] = {false, false, false, false, false};
bool g_headlineFirstTime = true;    // 0x0096c89e
// Every third UpdateHeadlineDisplay re-reads the mute and Bluetooth status.
const uint8_t kHeadlineStatusReload = 3;
uint8_t g_headlineStatusTicks = kHeadlineStatusReload;  // 0x0096c8a4
uint8_t g_headlineMute = 0;         // 0x00a0f57c

struct HeadlineBluetooth {
    bool connected;
    uint8_t battery;
    uint8_t signal;
    bool calling;
};

HeadlineBluetooth g_headlineBluetooth = {false, 0, 0, false};

// Part of 0x0002ad60, using the cached HFP connection and radio power.
bool ReadHeadlineBluetooth() {
    const BtState bt = VBTProxy::Instance()->GetState();
    const HeadlineBluetooth status = {
        bt.powered && bt.Connected(kBtProfileHfp), bt.battery, bt.signal,
        bt.calls[0].state == 1 || bt.calls[0].state == 2 || bt.calls[1].state == 1 || bt.calls[1].state == 2
    };
    const bool changed = status.connected != g_headlineBluetooth.connected ||
                         status.battery != g_headlineBluetooth.battery || status.signal != g_headlineBluetooth.signal ||
                         status.calling != g_headlineBluetooth.calling;
    g_headlineBluetooth = status;
    return changed;
}

// Part of 0x0002ad60. Battery levels use the stock table at 0x0044ebfc.
void RefreshHeadlineBluetooth() {
    const HeadlineBluetooth& bt = g_headlineBluetooth;
    hmi_wrapper_igdt_set_branch(kBranchBtConnected, bt.connected ? 0 : 1);
    if (!bt.connected) {
        hmi_wrapper_igdt_set_branch(kBranchBtBattery, 4);
        hmi_wrapper_igdt_set_branch(kBranchBtSignal, 1);
        return;
    }
    const uint16_t battery_states[] = {0, 1, 2, 3, 4, 4};
    const uint16_t battery = bt.battery < 6 ? battery_states[bt.battery] : 5;
    if (bt.calling && battery != 0) {
        hmi_wrapper_igdt_set_branch(kBranchBtBattery, 1);
    } else if (battery < 5) {
        hmi_wrapper_igdt_set_branch(kBranchBtBattery, 0);
        hmi_wrapper_igdt_set_state(kStateBtBattery, battery);
    } else {
        hmi_wrapper_igdt_set_branch(kBranchBtBattery, 4);
    }
    // TODO(phase3): missed-call and unread-SMS indicators, and signal suppression (+0xbf5e == 0x100).
    hmi_wrapper_igdt_set_branch(kBranchBtSignal, 0);
    hmi_wrapper_igdt_set_state(kStateBtSignal, bt.signal < 6 ? bt.signal + 1 : 0);
}

// Part of 0x0002ad60: the mute icon, shown while the mute status is 0.
// Audio mode 9 leaves it alone. Name is ours. The first-call copy and the
// refresh copy differ only in the App-Connect guards.
// TODO(phase3i): the refresh copy checks VPowerProxy +0xa4 (0x0005b8a0) and
// both check the VDisplayProxy App-Connect session flag +0xe0 (0x00051b74);
// with region 2 and either set, the first call forces the icon on (1) and
// the refresh skips it. Neither has a writer in ours yet (both 0).
void RefreshHeadlineMute() {
    VAudioProxy* audio = VAudioProxy::Instance();
    if (audio->GetAudioMode() == 9) return;
    hmi_wrapper_igdt_set_branch(kBranchMute, audio->GetMuteStatus() == 0 ? 1 : 0);
}

// ERROR "The pointer: %s == NULL" as stock (format string 0x003ec944).
void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

// Body of 0x0002ad60 (UpdateHeadlineDisplay).
void RefreshHeadlineTemperature() {
    VPowerProxy* power = VPowerProxy::Instance();
    const uint8_t ignition = power->GetIgnitionStatus();
    float value;
    bool fahrenheit;
    const bool mqb = power->GetPlatformType() == 2;
    if (mqb) {
        const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
        const unsigned branch = CarHeadlineBranch(car, ignition == 1);
        hmi_wrapper_igdt_set_branch(kBranchTemperature, branch);
        if (branch) return;
        const int tenths = CarHeadlineTemperature(car, ignition != 0);
        if (tenths == -1000) {
            hmi_wrapper_igdt_set_text_qstring(8, QString());
            return;
        }
        // MQB already supplies tenths in the selected unit (0x000b6d18).
        fahrenheit = car.temperatureUnit != 0;
        value = tenths / 10.0f;
    } else {
        hmi_wrapper_igdt_set_branch(kBranchTemperature, 0);
        const BapExtTemp env = VBAPProxy::Instance()->GetEnvStatus();
        if (env.invalid || !ignition) {
            hmi_wrapper_igdt_set_text_qstring(8, QString());
            return;
        }
        fahrenheit = env.unit_f != 0;
        value = env.temp_half_c * 0.5f;
        if (fahrenheit) value = value * 9.0f / 5.0f + 32.0f;
    }
    char text[16];
    snprintf(text, sizeof(text), fahrenheit && !mqb ? "%.0f" : "%.1f", static_cast<double>(value));
    IgdtWchar wtext[8];
    size_t n = strlen(text);
    if (n > 6) n = 6;
    for (size_t i = 0; i < n; ++i) wtext[i] = static_cast<unsigned char>(text[i]);
    wtext[n] = fahrenheit ? 0x2109 : 0x2103;
    wtext[n + 1] = 0;
    hmi_wrapper_igdt_set_text_tabular(8, wtext);
}

} // namespace

// 0x0002a7d0 VBasePage::VBasePage
VBasePage::VBasePage()
    : ComplexControl(0, 0, 800, 600, ItemContainer(), 0, 0), m_active(false), m_statusline(0), m_screen_id(-1) {
    // The page signals use these typedef names (SigClicked(Item*,int32_t,...)).
    qRegisterMetaType<int32_t>("int32_t");
    qRegisterMetaType<u_int32_t>("u_int32_t");
    m_statusline = new VMainPageStatusLine();
}

// 0x0002a8fc VBasePage::~VBasePage
VBasePage::~VBasePage() {
    delete m_statusline;
}

// 0x0002aa98 VBasePage::GetScreenId
int VBasePage::GetScreenId() const {
    return m_screen_id;
}

// Stock 0x0002aaa0 (no decompile export: a single store to +0x64).
void VBasePage::SetScreenId(int scr_id) {
    m_screen_id = scr_id;
}

// 0x0002adf0 VBasePage::Start
void VBasePage::Start() {
    UpdateHeadlineDisplay();
    m_active = true;
    if (GetScreenId() < 0) return;
    hmi_wrapper_igdt_insert_page((uint8_t)GetScreenId(), 0, this);
}

// 0x0002aaa8 VBasePage::Stop
void VBasePage::Stop() {
    ComplexControl::OnStop();
    if (GetScreenId() >= 0) {
        hmi_wrapper_igdt_remove_page((uint8_t)GetScreenId(), 0);
    }
    m_active = false;
}

// 0x0002aaf4 VBasePage::Pause
void VBasePage::Pause() {
    ComplexControl::OnPause();
    m_active = false;
}

// 0x0002ab0c VBasePage::Resume
void VBasePage::Resume() {
    m_active = true;
}

// 0x0002ab58 VBasePage::TouchScreenHandler
void VBasePage::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    if (!m_active) {
        const bool reachable = GetScreenId() >= 0 &&
                               VPageManager::Instance()->IsScreenInStack((uint8_t)GetScreenId()) &&
                               VDisplayProxy::Instance()->IsPopupStackClear();
        if (!reachable && type != 5) return;
    }
    // Areas a status-line popup covers take no raw touch (unsigned range
    // checks, as stock).
    const uint32_t ux = (uint32_t)x;
    const uint32_t uy = (uint32_t)y;
    if (g_rawTouchBlock[0] && ux < 0x160 && uy - 0x184u < 0x5c) return;
    if (g_rawTouchBlock[1] && ux < 0x160 && uy - 0x134u < 0x50) return;
    if (g_rawTouchBlock[2] && ux - 0x15fu < 99 && uy - 0x184u < 0x5d) return;
    if (g_rawTouchBlock[3] && ux - 0x1c1u < 0x160 && uy - 0x184u < 0x5c) return;
    if (g_rawTouchBlock[4] && ux - 0x1c1u <= 0x15f && uy - 0x130u <= 0x53) return;
    ComplexControl::TouchScreenHandler(x, y, type);
}

// The IGDT wrapper refreshes registered text ids once in hmi_wrapper_igdt_set_lang.
// 0x0002ab18 VBasePage::OnReceiveMsg
void VBasePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x0002acd0 VBasePage::DispatchIgdtTouch
bool VBasePage::DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev) {
    if (!m_active) {
        if (GetScreenId() < 0) return false;
        if (!VPageManager::Instance()->IsScreenInStack((uint8_t)GetScreenId())) return false;
        if (!VDisplayProxy::Instance()->IsPopupStackClear()) return false;
    }
    // 0x002c7c40: the first child that takes the touch ends the walk.
    IgdtTouchEvent copy = ev;
    return ComplexControl::IgdtTouchScreenHandler(tag, &copy);
}

// 0x0002ad60 VBasePage::UpdateHeadlineDisplay
void VBasePage::UpdateHeadlineDisplay() {
    if (!m_statusline) {
        LogNull("m_statusline", "UpdateHeadlineDisplay", 0x165);
        return;
    }
    VPowerProxy* power = VPowerProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (power->GetPlatformType() == 2 && power->GetIgnitionStatus() == 1 &&
        car.fsg[1].status == 2 && VDiagProxy::Instance()->AdaptationBit(0x11, 0)) {
        uint16_t branch = 5;
        uint32_t text_id = 0x18524;
        switch (car.drivingProfile) {
        case 1: branch = 1; text_id = 0x184b8; break;
        case 3: branch = 2; text_id = 0x184c7; break;
        case 4: branch = 3; text_id = 0x184d6; break;
        case 5: branch = 4; text_id = 0x184e5; break;
        case 6: branch = 5; text_id = 0x184fd; break;
        case 7: branch = 5; text_id = 0x18515; break;
        default: break;
        }
        hmi_wrapper_igdt_set_branch(kBranchBapSensor, branch);
        hmi_wrapper_igdt_set_text_id(7, text_id);
    } else {
        hmi_wrapper_igdt_set_branch(kBranchBapSensor, 0);
    }
    VAudioProxy* audio = VAudioProxy::Instance();
    if (g_headlineFirstTime) {
        g_headlineMute = audio->GetMuteStatus();
        ReadHeadlineBluetooth();
        RefreshHeadlineMute();
    }
    bool changed = false;
    if (--g_headlineStatusTicks == 0) {
        g_headlineStatusTicks = kHeadlineStatusReload;
        const uint8_t mute = audio->GetMuteStatus();
        const bool bt_changed = ReadHeadlineBluetooth();
        changed = bt_changed || mute != g_headlineMute;
        g_headlineMute = mute;
    }
    if (g_headlineTicks == 0) {
        g_headlineTicks = kHeadlineReload;
        RefreshHeadlineTemperature();
        m_statusline->setTitleBarTime();
    }
    --g_headlineTicks;
    if (!changed && !g_headlineFirstTime) return;
    g_headlineFirstTime = false;
    RefreshHeadlineMute();
    RefreshHeadlineBluetooth();
}

namespace {

bool PageCanTakeRre(const VBasePage* page) {
    if (page->IsActive()) return true;
    const int scr_id = page->GetScreenId();
    return scr_id >= 0 && VPageManager::Instance()->IsScreenInStack((uint8_t)scr_id) &&
           VDisplayProxy::Instance()->IsPopupStackClear();
}

} // namespace

// 0x0002ae64 VBasePage::RREUpHandler
void VBasePage::RREUpHandler() {
    if (!PageCanTakeRre(this)) return;
    STDPlusLogicalControlLibrary::VCursorLogic::Instance()->RREUpHandler();
}

// 0x0002af10 VBasePage::RREDnHandler
void VBasePage::RREDnHandler() {
    if (!PageCanTakeRre(this)) return;
    STDPlusLogicalControlLibrary::VCursorLogic::Instance()->RREDnHandler();
}

// Stock 0x0002afbc (vtable slot 0x114; no decompile export).
void VBasePage::RREPushHandler(int state) {
    if (!PageCanTakeRre(this)) return;
    STDPlusLogicalControlLibrary::VCursorLogic::Instance()->RREPushHandler(state);
}

void VBasePage::SetRawTouchBlock(int index, bool blocked) {
    if (index >= 0 && index < 5) {
        g_rawTouchBlock[index] = blocked;
    }
}

void VBasePage::ClearRawTouchBlocks() {
    for (int i = 0; i < 5; ++i) {
        g_rawTouchBlock[i] = false;
    }
}
