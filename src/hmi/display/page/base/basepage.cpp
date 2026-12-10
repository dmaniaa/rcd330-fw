// Stock source: display/page/base/basepage.cpp
#include "display/page/base/basepage.h"

#include <QtCore/QMetaType>

#include <stdio.h>
#include <string.h>
#include <sys/types.h>

#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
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
const uint32_t kBranchBtSignal = 0x1000002;
const uint32_t kBranchBtBattery = 0x1000003;

// Ticks (VDisplayTask 20 ms timer, UpdateHeadline) between clock refreshes.
const uint8_t kHeadlineReload = 0x14;

// Stock globals shared by every page.
uint8_t g_headlineTicks = 0;        // 0x00a0f58b
// Stock 0x00a0f54d..0x00a0f551: raw-touch exclusion flags for the five status-line
// popup areas. TODO(phase3e): their writers (0x002b9184, 0x002bb8dc) are not
// ported, so they stay false.
bool g_rawTouchBlock[5] = {false, false, false, false, false};
bool g_headlineFirstTime = true;    // 0x0096c89e
// Every third UpdateHeadlineDisplay re-reads the mute status.
const uint8_t kHeadlineMuteReload = 3;
uint8_t g_headlineMuteTicks = kHeadlineMuteReload;  // 0x0096c8a4
uint8_t g_headlineMute = 0;         // 0x00a0f57c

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

// Body of 0x0002ad60 (UpdateHeadlineDisplay): the outside temperature in
// status text 8 off platform 2, from the raw VIP byte (C + 50) * 2 as
// "%.1f" plus U+2103 (C) or U+2109 (F), with tabular digits.
// TODO(phase3f): platform 2 shows BAP sensor icons (branch 0x1000005 1..3)
// and the BAP temperature (+0x59e, 0x000b6cc8) instead.
void RefreshHeadlineTemperature() {
    hmi_wrapper_igdt_set_branch(kBranchTemperature, 0);
    VPowerProxy* power = VPowerProxy::Instance();
    if (power->GetPlatformType() == 2) return;
    const BapExtTemp& env = VBAPProxy::Instance()->GetEnvStatus();
    if (env.invalid || power->GetIgnitionStatus() == 0) {
        hmi_wrapper_igdt_set_text_qstring(8, QString());
        return;
    }
    float value = static_cast<float>(env.temp_half_c * 0.5);
    if (env.unit_f) value = value * 9.0f / 5.0f + 32.0f;
    char text[16];
    snprintf(text, sizeof(text), "%.1f", static_cast<double>(value));
    IgdtWchar wtext[8];
    size_t n = strlen(text);
    if (n > 6) n = 6;
    for (size_t i = 0; i < n; ++i) wtext[i] = static_cast<unsigned char>(text[i]);
    wtext[n] = env.unit_f ? 0x2109 : 0x2103;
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

// TODO(phase3e): stock handles type 0x0e with grp 1 (the language refresh)
// by re-applying every IGDT text item in the 0x00a0f590 list; nothing posts
// type 0x0e yet. Every other message, the VMF ones included, is ignored.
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

// Reduced port: stock also drives the BAP sensor / phone-link icon
// (BAP 0x000b691c, phone 0x001fcea4), the outside temperature (platform 2
// only) and the BT signal / battery icons (VBTProxy 0x000c2c00..). Phase 2
// has none of those proxies, so the status line shows the stock values for
// "no BAP, no phone, no BT". The mute icon is ported.
// 0x0002ad60 VBasePage::UpdateHeadlineDisplay
void VBasePage::UpdateHeadlineDisplay() {
    if (!m_statusline) {
        LogNull("m_statusline", "UpdateHeadlineDisplay", 0x165);
        return;
    }
    // TODO(phase3): BAP sensor 1 + phone link (0x001fcea4) set branch 1..5
    // and text 7; without them stock takes the branch-0 path.
    hmi_wrapper_igdt_set_branch(kBranchBapSensor, 0);
    VAudioProxy* audio = VAudioProxy::Instance();
    if (g_headlineFirstTime) {
        // TODO(phase3c): the BT state cache (VBTProxy 0x000c2c00..0x000c32d0).
        g_headlineMute = audio->GetMuteStatus();
        RefreshHeadlineMute();
    }
    bool changed = false;
    if (--g_headlineMuteTicks == 0) {
        g_headlineMuteTicks = kHeadlineMuteReload;
        const uint8_t mute = audio->GetMuteStatus();
        if (mute != g_headlineMute) {
            g_headlineMute = mute;
            changed = true;
        }
        // TODO(phase3c): the BT connection / signal / battery / call state
        // (VBTProxy 0x000c2c00..0x000c32d0, 0x000c23c8) also mark a change.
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
    // No BT phone connected (VBTProxy 0x000c2c00 / 0x000c32d0 == 0).
    hmi_wrapper_igdt_set_branch(kBranchBtConnected, 1);
    hmi_wrapper_igdt_set_branch(kBranchBtSignal, 4);
    hmi_wrapper_igdt_set_branch(kBranchBtBattery, 1);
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
