// Stock source: control_logic/subsystem/display/vdisplayproxy.cpp
//
// Phase 2 keeps the page-id plumbing (audio source -> logical page -> IGDT
// screen) and the popup slot states. The page-history stack, the popup
// manager (ShowPopPage 0x00053d94) and the per-page exceptions for phone,
// MirrorLink, CarPlay and Android Auto are TODO(phase3) where stock has them.
#include "control_logic/subsystem/display/vdisplayproxy.h"

#include <string.h>
#include <QtCore/QMutexLocker>
#include "display/vdisplaytask.h"
#include "control_logic/subsystem/media/vmediaproxy.h"

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "control_logic/vcontroltask.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "service/osal/osal_api.h"

#define DISPLAY_LOG(func, line, ...)                                                                       \
    do {                                                                                                   \
        log_simple("INFO", __VA_ARGS__);                                                                   \
        printlog(3, "INFO", "control_logic/subsystem/display/vdisplayproxy.cpp", func, line, __VA_ARGS__); \
    } while (0)

namespace {

// 0x003f3950 kPopPageScreen
// IGDT screen id per popup slot.
const uint8_t kPopPageScreen[VDisplayProxy::kPopPageCount] = {
    0x00, 0x00, 0x00, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x9f, 0x1a, 0x1a, 0x1a, 0xdf, 0xa2, 0x00, 0xd8,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x51, 0x77, 0x00, 0x00, 0x00, 0x7f, 0x00, 0x00, 0xb5, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x8f, 0x90, 0x91, 0x92, 0xdc, 0xb7, 0xb8, 0xba, 0xbb, 0xb9, 0xc5, 0x81, 0x82, 0x83, 0x84, 0x85,
    0x86, 0x00, 0x99, 0x87, 0x88, 0x9a, 0x89, 0x9b, 0x8a, 0x8b, 0x8c, 0x9d, 0x8e, 0x75, 0xa9, 0xaa, 0xac, 0x76,
    0xad, 0xae, 0xa7, 0xa8, 0xbc, 0xaf, 0xc0, 0x79, 0xc1, 0x8d, 0xc3, 0xcf, 0xd0, 0xd1, 0xd2, 0xd3, 0xd4, 0xd7,
    0x9e, 0xc2, 0x9c, 0xab, 0x00, 0xc9, 0x00, 0x51, 0x51, 0x51, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x98, 0xbe,
    0xbf, 0x7e, 0xca, 0xdb, 0xda, 0xd9, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xdd, 0x00, 0x00, 0x00, 0x00, 0x7b,
    0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xde, 0xde, 0xc7, 0x00, 0x80, 0xa5, 0xb0, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xa0, 0x51, 0x51, 0x00, 0xcd, 0x70, 0x72, 0x6e, 0x7d, 0x71, 0x72, 0x73, 0xce, 0xbd,
    0xa4, 0xa6, 0x7a, 0xd5, 0xb1, 0xc6, 0xe8, 0x0d, 0xc4, 0x78, 0x74, 0xb2, 0xd6, 0xb3, 0xa3, 0xb4, 0xb6, 0x6f,
};

const int kPageTuner = 1;
const int kPageMirrorLink = 10;
const int kNoRecoverPage = 0xff;

VDisplayProxy* g_displayProxy = 0;

// 0x00970560 g_lastMainPage
// Last logical main page (1..10) InsertPage showed. Name is ours.
int g_lastMainPage = 0;

// Pages InsertPage shows even while the HMI is off (popups, RVC, standby).
bool InsertAllowedWhileOff(int page_id) {
    return page_id == 0x13 || page_id == 0x12 || page_id == 0x0c || page_id == 0x0e || page_id == 8 ||
           page_id == 7 || page_id == 9;
}

} // namespace

// 0x00051e8c VDisplayProxy::VDisplayProxy
VDisplayProxy::VDisplayProxy()
    : QObject(0),
      m_sink(0),
      m_state(1),
      m_cur_display_page(0),
      m_main_page(0),
      m_prev_main_page(0),
      m_screen_off(0),
      m_region(0),
      m_language(0),
      m_measurement_mode(true),
      m_popup_consumed_key(false),
      m_carplay_dds(true),
      m_backlight_timer(0),
      m_pending_popup(0),
      m_media_play_context(0),
      m_car_fsg_reason(6),
      m_safecode(QString::fromAscii("0000")),
      m_safecode_lock_state(0xff),
      m_safecode_remaining_attempt(0xff),
      m_safecode_lock_minute(0x3c),
      m_safecode_unlock_src(0xff),
      m_safecode_raw_state(0xff),
      m_safecode_assembly_unlock_enable(0xff),
      m_safecode_assembly_unlock_count(0xff),
      m_safecode_assembly_key_flag(0),
      m_safecode_locking_flag(0),
      m_car_view_type(0),
      m_igdt_shown(0),
      m_touch_tone(true),
      m_logged_phase3_page(false),
      m_logged_page_fallback(false),
      m_lock(QMutex::Recursive) {
    PopStackInit(&m_pop_stack);
    memset(m_mmi_lang_list, 0, sizeof(m_mmi_lang_list));
    for (int i = 0; i < kPopPageCount; ++i) {
        m_pop_state[i] = 0;
        m_pop_timer[i].auto_ms = 0;
        m_pop_timer[i].hold_ms = 0;
        m_pop_timer[i].pending = 0;
    }
}

// 0x00052174 VDisplayProxy::Instance
VDisplayProxy* VDisplayProxy::Instance() {
    if (g_displayProxy == 0) {
        g_displayProxy = new VDisplayProxy();
    }
    return g_displayProxy;
}

// 0x000531a8 VDisplayProxy::Init
void VDisplayProxy::Init() {
    {
        QMutexLocker lock(&m_lock);
        m_state = 2;
        // TODO(phase3): popup timer setup (0x00037680, 0x00038248 x10), the
        // pop-page vectors (+0xc4, +0xcc) and 0x001cd104.
        m_screen_off = 0;
        m_language = 1;
        m_pending_popup = kPopPageCount;
        m_igdt_shown = 0;
    }
    // DEVIATION: stock VControlTask::PopupTimeOutSlot (timer +0x5c, 1000 ms,
    // 0x00033db4) calls the tick 0x00054c50; ours runs it on this object's
    // own 1 s timer.
    connect(&m_popup_tick, SIGNAL(timeout()), this, SLOT(PopupTimeOutTick()));
    m_popup_tick.start(1000);
}

void VDisplayProxy::SetDisplaySink(IDisplaySink* sink) {
    QMutexLocker lock(&m_lock);
    m_sink = sink;
}

void VDisplayProxy::EmitForceShow(uint8_t scr_id) {
    IDisplaySink* sink = 0;
    {
        QMutexLocker lock(&m_lock);
        sink = m_sink;
    }
    if (sink == 0) {
        log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy: no display sink, screen 0x%02x not shown\n", scr_id);
        return;
    }
    sink->SigForceShowPage(scr_id);
}

// 0x00054fcc VDisplayProxy::SetMainPage
void VDisplayProxy::SetMainPage(int audio_src, int force) {
    DISPLAY_LOG("SetMainPage", 0x375, " ==== HMI ==== INFO: VDisplayProxy::SetMainPage %d %d", audio_src, force);
    const int page = MainPageForAudioSource(audio_src);
    if (force != 1) {
        int cur_page = 0;
        {
            QMutexLocker lock(&m_lock);
            cur_page = m_cur_display_page;
        }
        // Stock 0x00054fcc: keep Setup (0x0b), ETM (0x0d), and Service/SWDL (0x11)
        // up when the audio source changes unless switching to Phone (4).
        if ((cur_page == 0x0b || cur_page == 0x0d || cur_page == 0x11) && page != 4) {
            SetMainPageId(page);
            return;
        }
        // DEVIATION: also check IsScreenShown(0xe0..0xe5) in case a service
        // screen was pushed without updating m_cur_display_page; still allow
        // Phone (page == 4) to interrupt per stock 0x00054fcc.
        VPageManager* pm = VPageManager::Instance();
        if (page != 4 && pm &&
            (pm->IsScreenShown(0xe0) || pm->IsScreenShown(0xe1) || pm->IsScreenShown(0xe2) ||
             pm->IsScreenShown(0xe3) || pm->IsScreenShown(0xe4) || pm->IsScreenShown(0xe5))) {
            SetMainPageId(page);
            return;
        }
    }
    SetMainPageId(page);
    if (VPowerProxy::Instance()->GetRecoverPage() == kNoRecoverPage) {
        InsertPage(page);
    }
}

// 0x00054314 VDisplayProxy::InsertPage
void VDisplayProxy::InsertPage(int page_id) {
    // TODO(phase3): phone page (4) in power state 7 closes the call popups.
    int cur_page = 0;
    int last_main = 0;
    {
        QMutexLocker lock(&m_lock);
        if (m_state == 1) {
            return;  // before Init
        }
        cur_page = m_cur_display_page;
        last_main = g_lastMainPage;
    }
    VPowerProxy* power = VPowerProxy::Instance();
    if (power->GetHmiRunFlag() == 0 && !InsertAllowedWhileOff(page_id)) {
        if (power->GetPhoneWakeFlag() == 0 && power->GetRemoteWakeFlag() == 0) {
            // TODO(phase3): stock also needs the page manager to have no page
            // up (0x0002bb70 == 0xff).
            if (last_main != 0) {
                return;
            }
        }
    }
    DISPLAY_LOG("InsertPage", 0x5bd,
                " ==== HMI ==== INFO: VDisplayProxy::InsertPage %d,m_cur_display_page %d, cur highest page = %d",
                page_id, cur_page, 0xff);
    // TODO(phase3): CarPlay / Android Auto page notifications (0x0032e158,
    // 0x00384db0), MirrorLink (10) and phone (4) page variants, and closing
    // the phone page when leaving it (0x000527e8).
    int show_page = page_id;
    const Phase2PageAction action = ResolvePhase2Page(page_id, last_main, &show_page);
    if (action == kPhase2PageIgnore) {
        // Stock 0x00054314 takes a separate branch for MirrorLink (10): it
        // checks screens 0x54..0x57, logs DISPLAY_PAGE_MIRRORLINK and never
        // emits table[10] (= 0).
        // DEVIATION: stock then records page 10 at LAB_000544a4; phase 2 has
        // no MirrorLink page, so it changes nothing (log once).
        // TODO(phase3): port the MirrorLink branch (0x001af674 / 0x0002b8b8).
        // DEVIATION: the same holds for every other page whose screen
        // VPageManager does not build in phase 2 (kPhase2PageScreens, e.g.
        // 2 -> 0x52 media, 8 -> 0x02 App-Connect menu) once a main page is
        // up: force-showing it would only drop the pages above its layer and
        // record a page that is not on screen.
        bool should_log = false;
        {
            QMutexLocker lock(&m_lock);
            if (!m_logged_phase3_page) {
                m_logged_phase3_page = true;
                should_log = true;
            }
        }
        if (should_log) {
            log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy::InsertPage: page %d not shown in phase 2\n", page_id);
        }
        return;
    }
    if (action == kPhase2PageFallBack) {
        // DEVIATION: a main page without a phase-2 screen while no main page
        // is up (boot with media / BT as the last source: the 0x81 audio mode
        // makes page 2 the main page) shows the Tuner shell (the stock boot
        // page) instead; a blank screen until RADIO / APP is worse.
        bool should_log = false;
        {
            QMutexLocker lock(&m_lock);
            if (!m_logged_page_fallback) {
                m_logged_page_fallback = true;
                should_log = true;
            }
        }
        if (should_log) {
            log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy::InsertPage: page %d not in phase 2, showing page %d\n",
                       page_id, show_page);
        }
        page_id = show_page;
    }
    const uint8_t scr = ScreenForPage(page_id);
    if (page_id == 8 || page_id == 9) {
        // TODO(phase3): in power state 7 these pages are pushed only when no
        // standby clock is up (0x00054470).
    }
    EmitForceShow(scr);
    if (page_id == kPageTuner) {
        const uint8_t st = VAMFMProxy::Instance()->GetTunerState();
        if ((st == 0x0c || st == 0x0d) && GetTopPopPage() != 0x78) {
            ShowPopPage(0x78);
        }
    }
    // Partial 0x00052ad4: popups with close-on-switch flag (0x967a81 != 0), e.g. seat heater 0x8d.
    if (GetPopPageState(0x8d) == kPopShown) {
        ClosePopSlot(0x8d);
    }
    if (power->GetHmiReadyFlag() == 0) {
        power->SetHmiReadyFlag(1);
    }
    bool update_main = false;
    {
        QMutexLocker lock(&m_lock);
        m_cur_display_page = page_id;
        if (page_id >= 1 && page_id <= 10) {
            g_lastMainPage = page_id;
            update_main = (page_id != m_main_page);
        }
    }
    if (update_main) {
        SetMainPageId(page_id);
    }
    // TODO(phase3): CarLife page notification (0x0036bb5c).
}

// 0x000530e4 VDisplayProxy::PushPage
void VDisplayProxy::PushPage(uint8_t scr_id) {
    uint8_t lock_state = 0xff;
    IDisplaySink* sink = 0;
    {
        QMutexLocker lock(&m_lock);
        lock_state = m_safecode_lock_state;
        sink = m_sink;
    }
    if (lock_state == 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2 && scr_id == 0x1f) {
        VBAPProxy* bap = VBAPProxy::Instance();
        bap->OnSetBAPClimateCMD(0x0f0f0604u, 0x0f);
        bap->SetClimatePopupShown(false);
        return;
    }
    if (sink == 0) {
        log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy: no display sink, screen 0x%02x not pushed\n", scr_id);
    } else {
        sink->SigShowPage(scr_id);
    }
    if (scr_id >= 0x54 && scr_id <= 0x57) {
        // MirrorLink screens make MirrorLink the main page.
        // TODO(phase3): page history push (0x00052ad4) and OnSaveAudioModeToVIP.
        QMutexLocker lock(&m_lock);
        m_main_page = kPageMirrorLink;
        m_cur_display_page = kPageMirrorLink;
    }
}

// 0x00053020 VDisplayProxy::ForceShowScreen
// Name is ours.
void VDisplayProxy::ForceShowScreen(uint8_t scr_id) {
    uint8_t lock_state = 0xff;
    bool close_8d = false;
    {
        QMutexLocker lock(&m_lock);
        lock_state = m_safecode_lock_state;
        close_8d = (scr_id == 0x1f && m_pop_state[0x8d] == kPopShown);
    }
    if (lock_state == 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2 && scr_id == 0x1f) {
        VBAPProxy* bap = VBAPProxy::Instance();
        bap->OnSetBAPClimateCMD(0x0f0f0604u, 0x0f);
        bap->SetClimatePopupShown(false);
        return;
    }
    if (close_8d) {
        ClosePopSlot(0x8d);
    }
    EmitForceShow(scr_id);
    if (scr_id >= 0x54 && scr_id <= 0x57) {
        QMutexLocker lock(&m_lock);
        m_main_page = kPageMirrorLink;
        m_cur_display_page = kPageMirrorLink;
    }
}

// 0x00050ce0 VDisplayProxy::GetTopPopPage
// Name is ours.
uint8_t VDisplayProxy::GetTopPopPage() const {
    QMutexLocker lock(&m_lock);
    return PopStackTop(m_pop_stack);
}

// 0x00050ffc VDisplayProxy::CheckPopupToShow
bool VDisplayProxy::CheckPopupToShow(uint8_t pop_id, uint32_t* allow_out) {
    if (allow_out == 0) {
        return false;
    }
    int cur_display_page = 0;
    {
        QMutexLocker lock(&m_lock);
        cur_display_page = m_cur_display_page;
    }
    VPowerProxy* power = VPowerProxy::Instance();
    PopCheckShowInput in;
    in.pop_id = pop_id;
    in.cur_display_page = cur_display_page;
    in.power_state = power->GetPowerState();
    in.hmi_run = power->GetHmiRunFlag();
    in.hmi_ready = power->GetHmiReadyFlag();
    in.region_mode = VAppConnectProxy::Instance()->GetRegionMode();
    if ((in.power_state == 3 || in.power_state == 6 || in.power_state == 0x0c) &&
        in.cur_display_page != 0x12 && in.hmi_ready == 0) {
        DISPLAY_LOG("CheckPopupToShow", 0xe2e,
                    " ==== HMI ==== INFO: HMI_PROC HMI not ready but a popup want to be shown %d", pop_id);
    }
    bool set_ready = false;
    const bool allow = PopCheckShow(in, &set_ready);
    if (set_ready) {
        power->SetHmiReadyFlag(1);
    }
    *allow_out = allow ? 1u : 0u;
    return allow;
}

// 0x00053d94 VDisplayProxy::ShowPopPage
// Name is ours.
void VDisplayProxy::ShowPopPage(uint8_t pop_id) {
    if (pop_id == 0x88 && VAudioProxy::Instance()->GetVolumeFocus()) return;
    if (pop_id >= kPopPageCount || pop_id == 0x9b) {
        return;
    }
    uint8_t lock_state = 0xff;
    {
        QMutexLocker lock(&m_lock);
        if (m_main_page == 0) {
            m_pending_popup = pop_id;
            return;
        }
        lock_state = m_safecode_lock_state;
    }
    if (lock_state == 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2 &&
        pop_id != 0x6f && pop_id != 0x70 && pop_id != 0x71 && pop_id != 0xa8) {
        return;
    }
    VPowerProxy* power = VPowerProxy::Instance();
    if (pop_id == 0x9d) {
        const uint8_t ps = power->GetPowerState();
        if (ps != 3 && ps != 6 && ps != 0x0c) {
            return;
        }
    }
    uint32_t allow = 0;
    if (!CheckPopupToShow(pop_id, &allow)) {
        return;
    }
    IDisplaySink* sink = 0;
    bool close_fpa_first = false;
    int32_t dismiss_id = -1;
    bool emit_dismiss_close = false;
    uint8_t dismiss_scr = 0;
    bool emit_hide_close = false;
    uint8_t hide_scr = 0;
    {
        QMutexLocker lock(&m_lock);
        const PopArbitrateResult arb = PopStackArbitrateShow(&m_pop_stack, pop_id);
        if (!arb.inserted) {
            return;
        }
        PopTimerStart(pop_id, &m_pop_timer[pop_id]);
        m_pop_state[pop_id] = kPopShown;
        close_fpa_first =
            (pop_id == 0x64 || pop_id == 0x66 || pop_id == 0x69 || pop_id == 0x6a) && m_pop_state[10] == kPopShown;
        sink = m_sink;
        if (arb.dismiss_pop_id >= 0 && arb.dismiss_pop_id < kPopPageCount) {
            dismiss_id = arb.dismiss_pop_id;
            dismiss_scr = kPopPageScreen[dismiss_id];
            bool shared = (dismiss_scr == kPopPageScreen[pop_id]);
            for (int i = 0; !shared && i < kPopStackSize; ++i) {
                const int32_t eid = m_pop_stack.entries[i].pop_id;
                if (m_pop_stack.entries[i].state == 1 && eid >= 0 && eid < kPopPageCount &&
                    kPopPageScreen[eid] == dismiss_scr) {
                    shared = true;
                }
            }
            emit_dismiss_close = !shared;
            m_pop_timer[dismiss_id].hold_ms = 0;
        } else if (arb.hide_pop_id >= 0 && arb.hide_pop_id < kPopPageCount) {
            hide_scr = kPopPageScreen[arb.hide_pop_id];
            bool shared = (hide_scr == kPopPageScreen[pop_id]);
            for (int i = 0; !shared && i < kPopStackSize; ++i) {
                const int32_t eid = m_pop_stack.entries[i].pop_id;
                if (m_pop_stack.entries[i].state == 1 && eid >= 0 && eid < kPopPageCount &&
                    kPopPageScreen[eid] == hide_scr) {
                    shared = true;
                }
            }
            emit_hide_close = !shared;
        }
    }
    if (close_fpa_first) {
        VBAPProxy::Instance()->CloseFpaPopup();
    }
    if (dismiss_id >= 0) {
        if (sink != 0 && emit_dismiss_close) {
            sink->SigClosePage(dismiss_scr);
        }
        ClosePage(static_cast<uint8_t>(dismiss_id));
    } else if (emit_hide_close && sink != 0) {
        sink->SigClosePage(hide_scr);
    }
    if (sink == 0) {
        log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy: no display sink, popup %u not shown\n", pop_id);
        return;
    }
    // Screen 0x00 is VPopupCom (the shared message popup), shown like any
    // other popup screen.
    sink->SigShowPage(kPopPageScreen[pop_id]);
    if (power->IsHMIOn() == 0 && PopPageWakeOnStandby(pop_id)) {
        if (pop_id == 0x0e) {
            power->SetBacklightOnOFF(1);
        } else {
            power->RestoreBacklight();
        }
    }
    if (pop_id == 0x0b || pop_id == 0x0e) {
        bool pop10_shown = false;
        bool popa8_shown = false;
        {
            QMutexLocker lock(&m_lock);
            pop10_shown = (m_pop_state[10] == kPopShown);
            lock_state = m_safecode_lock_state;
            popa8_shown = (m_pop_state[0xa8] == kPopShown);
        }
        if (pop10_shown) {
            VBAPProxy::Instance()->CloseFpaPopup();
        } else if (lock_state != 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2 && popa8_shown) {
            RemovePage(0xe8);
        }
    }
}

// 0x00054c50 VDisplayProxy::PopupTimeOutTick
void VDisplayProxy::PopupTimeOutTick() {
    uint8_t expired[kPopPageCount];
    bool expired_bl_off[kPopPageCount];
    int expired_count = 0;
    bool screen_off_dim = false;
    {
        QMutexLocker lock(&m_lock);
        for (int i = 0; i < kPopPageCount; ++i) {
            if (m_pop_state[i] != kPopShown) continue;
            bool backlight_off = false;
            if (PopTimerTick(static_cast<uint32_t>(i), &m_pop_timer[i], &backlight_off)) {
                expired[expired_count] = static_cast<uint8_t>(i);
                expired_bl_off[expired_count] = backlight_off;
                ++expired_count;
            }
        }
        screen_off_dim = ScreenOffTick(m_backlight_timer) && m_screen_off;
    }
    for (int i = 0; i < expired_count; ++i) {
        if (expired_bl_off[i]) {
            VPowerProxy::Instance()->TurnOffBacklightForPopup();
        }
        ClosePage(expired[i]);
    }
    if (screen_off_dim)
        VPowerProxy::Instance()->SetBacklightOnOFF(0);
}

// 0x00050764 VDisplayProxy::ScreenOffEnabled
bool VDisplayProxy::ScreenOffEnabled() const {
    QMutexLocker lock(&m_lock);
    return m_screen_off != 0;
}

// 0x00050c50 VDisplayProxy::SetScreenOff
void VDisplayProxy::SetScreenOff(bool enabled) {
    {
        QMutexLocker lock(&m_lock);
        m_screen_off = enabled ? 1 : 0;
    }
    UpdateBacklight();
}

// 0x00050c58 VDisplayProxy::ClearBacklightTimer
void VDisplayProxy::ClearBacklightTimer() {
    QMutexLocker lock(&m_lock);
    m_backlight_timer = 0;
}

// 0x00050c64 VDisplayProxy::ResetPopTimer
void VDisplayProxy::ResetPopTimer(uint8_t pop_id) {
    if (pop_id >= kPopPageCount) return;
    QMutexLocker lock(&m_lock);
    m_pop_timer[pop_id].auto_ms = PopPageAutoCloseMs(pop_id);
}

// 0x000512d0 VDisplayProxy::CanDimDisplay
// Name is ours.
bool VDisplayProxy::CanDimDisplay() const {
    {
        QMutexLocker lock(&m_lock);
        if (PopStackHasActiveWake(m_pop_stack)) return false;
    }
    VPageManager* pm = VPageManager::Instance();
    if (pm->IsScreenShown(0x5c)) return false;
    const uint8_t mode = VAudioProxy::Instance()->GetAudioMode();
    if (mode == 9 || mode == 0x0e || mode == 0x11) return false;
    if (mode == 0x0c) {
        // TODO(phase3i): VCarPlayProxy 0x0032d4f0 once CarPlay proxy is ported.
        if (VControlTask* ctrl = VControlTask::Instance()) {
            const int cp = ctrl->GetCarPlayState();
            if (cp == 3 || cp == 5) return false;
        }
    }
    VBAPProxy* bap = VBAPProxy::Instance();
    if (bap->GetOpsPopupMode() != 0) return false;
    if (pm->IsScreenShown(0x1f) || pm->IsScreenShown(0x20) || pm->IsScreenShown(0x21) ||
        pm->IsScreenShown(0x22) || pm->IsScreenShown(0x23) || pm->IsScreenShown(0x24) ||
        pm->IsScreenShown(0xa5) || pm->IsScreenShown(0x1e)) {
        return false;
    }
    if (bap->IsClimatePopupShown()) return false;
    return true;
}

void VDisplayProxy::ClosePopSlot(uint8_t pop_id) {
    IDisplaySink* sink = 0;
    bool emit_close = false;
    int32_t restored = -1;
    {
        QMutexLocker lock(&m_lock);
        const bool was_shown = (PopStackState(m_pop_stack, pop_id) == 1);
        m_pop_state[pop_id] = kPopClosed;
        m_pop_timer[pop_id].auto_ms = 0;
        m_pop_timer[pop_id].hold_ms = 0;
        m_pop_timer[pop_id].pending = 0;
        restored = PopStackClose(&m_pop_stack, pop_id);
        sink = m_sink;
        if (sink != 0) {
            // Stock 0x00053b98 only emits SigClosePage when closing a shown (state 1)
            // popup, and skips it if another currently-shown (state 1) popup shares
            // the same screen (e.g. VPopupCom screen 0).
            if (was_shown) {
                bool shared = false;
                for (int i = 0; i < kPopStackSize; ++i) {
                    const int32_t eid = m_pop_stack.entries[i].pop_id;
                    if (m_pop_stack.entries[i].state == 1 && eid >= 0 && eid < kPopPageCount &&
                        kPopPageScreen[eid] == kPopPageScreen[pop_id]) {
                        shared = true;
                        break;
                    }
                }
                emit_close = !shared;
            }
            if (restored >= 0 && restored < kPopPageCount) {
                m_pop_state[restored] = kPopShown;
            }
        }
    }
    if (sink == 0) {
        log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy: no display sink, popup %u not closed\n", pop_id);
    } else {
        if (emit_close) {
            sink->SigClosePage(kPopPageScreen[pop_id]);
        }
        if (restored >= 0 && restored < kPopPageCount) {
            sink->SigShowPage(kPopPageScreen[restored]);
        }
    }
    VPowerProxy* power = VPowerProxy::Instance();
    const uint8_t ps = power->GetPowerState();
    if (ps != 3 && ps != 6 && ps != 0x0c && power->GetHmiRunFlag() == 0 && CanDimDisplay()) {
        power->TurnOffBacklightForPopup();
    }
}

// 0x00053b98 VDisplayProxy::ClosePage
void VDisplayProxy::ClosePage(uint8_t pop_id) {
    {
        QMutexLocker lock(&m_lock);
        if (pop_id >= kPopPageCount || m_pop_state[pop_id] != kPopShown) {
            return;
        }
        if (m_pop_timer[pop_id].hold_ms != 0) {
            m_pop_timer[pop_id].pending = 1;  // closed when the hold ends
            return;
        }
    }
    if (VPowerProxy::Instance()->IsHMIOn() == 1 && PopPageWakeOnStandby(pop_id)) {
        UpdateBacklight();
    }
    // TODO(phase3j): RVC popup 0x0e resets the camera (0x0004cfe4).
    ClosePopSlot(pop_id);
}

// 0x000537fc VDisplayProxy::ClosePopImmediate
// Name is ours.
void VDisplayProxy::ClosePopImmediate(uint8_t pop_id) {
    {
        QMutexLocker lock(&m_lock);
        if (pop_id >= kPopPageCount || m_pop_state[pop_id] != kPopShown) {
            return;
        }
    }
    const uint8_t scr = kPopPageScreen[pop_id];
    ClosePopSlot(pop_id);
    if (scr == 0x1a || scr == 0xdf) {
        VBAPProxy::Instance()->CloseOpsPopup();
    }
}

void VDisplayProxy::ForceClosePage(uint8_t pop_id) {
    ClosePopImmediate(pop_id);
}

// 0x00050b88 VDisplayProxy::GetPopupConsumedKey
// Name is ours.
bool VDisplayProxy::GetPopupConsumedKey() const {
    QMutexLocker lock(&m_lock);
    return m_popup_consumed_key;
}

// 0x00050b80 VDisplayProxy::SetPopupConsumedKey
// Name is ours.
void VDisplayProxy::SetPopupConsumedKey(bool consumed) {
    QMutexLocker lock(&m_lock);
    m_popup_consumed_key = consumed;
}

// 0x00050b64 VDisplayProxy::GetMeasurementMode
// Name is ours.
bool VDisplayProxy::GetMeasurementMode() const {
    QMutexLocker lock(&m_lock);
    return m_measurement_mode;
}

// 0x00050b50 VDisplayProxy::SetMeasurementMode
// Name is ours.
void VDisplayProxy::SetMeasurementMode(bool enabled) {
    {
        QMutexLocker lock(&m_lock);
        m_measurement_mode = enabled;
    }
    VPSSProxy::Instance()->OnSendPSSWriteSystemSetupStatusRequest();
}

// 0x00050bb8 VDisplayProxy::GetCarPlayDds
bool VDisplayProxy::GetCarPlayDds() const {
    QMutexLocker lock(&m_lock);
    return m_carplay_dds;
}

// 0x00050b90 VDisplayProxy::SetCarPlayDds
void VDisplayProxy::SetCarPlayDds(bool enabled) {
    {
        QMutexLocker lock(&m_lock);
        m_carplay_dds = enabled;
    }
    // Stock 0x00050bc0 inverts +0x4f when writing kSetupAppFlag in block 0x4b.
    // TODO(phase3i): also update VPSSProxy block 0x4b decoding (0x00050ba4) once wired.
    VPSSProxy::Instance()->SetSetupField(kSetupAppFlag, enabled ? 0 : 1);
}

// 0x000506d0 VDisplayProxy::RemoveMainPage
// With 0x000505fc inlined: the main page of the removed source falls back to
// the previous main page (CarPlay / Android Auto pages fall back to the
// tuner), or the previous main page is forgotten.
void VDisplayProxy::RemoveMainPage(int audio_src) {
    DISPLAY_LOG("RemoveMainPage", 0x502, " ==== HMI ==== INFO: VDisplayProxy::RemoveMainPage %d", audio_src);
    // Table 0x003f3a14 (audio source 1..13 -> main page, 0 = none).
    static const int kMainPageOfSource[13] = {1, 1, 2, 2, 2, 2, 2, 2, 0, 5, 6, 7, 10};
    if (audio_src < 1 || audio_src > 13 || kMainPageOfSource[audio_src - 1] == 0) return;
    const int page = kMainPageOfSource[audio_src - 1];
    VAudioProxy* audio = VAudioProxy::Instance();
    VMediaProxy* media = VMediaProxy::Instance();
    // Stock 0x00047278 resolves announcement and no-media modes through the queue.
    const uint8_t mode = audio->GetAudioMode();
    const uint8_t sec = audio->GetSecondaryAudioChannel();
    const uint8_t source = mode == 9 || mode == 14 || mode == 17 ? sec : mode;
    const bool src_is_media = media->IsMediaSource(source);
    const bool sec_is_media = media->IsMediaSource(sec);
    {
        QMutexLocker lock(&m_lock);
        if (m_main_page == page && !(page == 2 && src_is_media)) {
            int next = m_prev_main_page;
            if (next == 3 || next == 4) next = 1;
            m_main_page = next;
            m_prev_main_page = 1;
        } else if (page == m_prev_main_page &&
                   !(page == 2 && sec_is_media && (mode == 11 || mode == 12))) {
            m_prev_main_page = 1;
        }
    }
    audio->OnSaveAudioModeToVIP();
}

// 0x000515f8 VDisplayProxy::RemovePage
void VDisplayProxy::RemovePage(uint8_t scr_id) {
    IDisplaySink* sink = 0;
    {
        QMutexLocker lock(&m_lock);
        sink = m_sink;
    }
    if (sink == 0) {
        log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy: no display sink, screen 0x%02x not removed\n", scr_id);
        return;
    }
    sink->SigClosePage(scr_id);
}

// 0x00054ab0 VDisplayProxy::ReturnFromEtm
void VDisplayProxy::ReturnFromEtm() {
    // TODO(phase3i): MirrorLink & active-call branches (0x001af95c / 0x001afa10 / 0x000c32e0).
    const int recover = VPowerProxy::Instance()->GetRecoverPage();
    if (recover != 0xff) {
        // TODO(phase3i): MirrorLink/AppConnect checks (0x0036bab4 / 0x00348700) for recover 6/9.
        InsertPage(recover);
        VPowerProxy::Instance()->SetRecoverPage(0xff);
    } else {
        int main_page = 0;
        {
            QMutexLocker lock(&m_lock);
            main_page = m_main_page;
        }
        if (main_page != 0) InsertPage(main_page);
        else RemovePage(0x39);
    }
    if (VPageManager::Instance()->HasScreenEntry(0xee)) RemovePage(0xee);
}

// 0x00050d74 VDisplayProxy::GetMediaPlayContext
// Name is ours.
int VDisplayProxy::GetMediaPlayContext() const {
    QMutexLocker lock(&m_lock);
    return m_media_play_context;
}

// 0x00050d6c VDisplayProxy::SetMediaPlayContext
// Name is ours.
void VDisplayProxy::SetMediaPlayContext(int context) {
    QMutexLocker lock(&m_lock);
    m_media_play_context = context;
}

// 0x00050ad0 VDisplayProxy::GetLanguage
int VDisplayProxy::GetLanguage() const {
    QMutexLocker lock(&m_lock);
    return m_language;
}

// 0x000508e8 VDisplayProxy::GetRegion
// Name is ours.
int VDisplayProxy::GetRegion() const {
    QMutexLocker lock(&m_lock);
    return m_region;
}

// 0x000509b0 VDisplayProxy::SetRegion
// Name is ours.
void VDisplayProxy::SetRegion(int region) {
    int lang = 0;
    if (region < 0 || region > 0xff ||
        !RegionToLanguage(static_cast<uint8_t>(region), VAppConnectProxy::Instance()->GetRegionMode(),
                          VBAPProxy::Instance()->GetVehicleCountry(), &lang)) {
        return;
    }
    {
        QMutexLocker lock(&m_lock);
        m_region = region;
    }
    SetLanguage(lang);
}

// 0x000508f0 VDisplayProxy::SetLanguage
// Name is ours.
void VDisplayProxy::SetLanguage(int lang) {
    if (lang < 0 || lang > 4) return;
    {
        QMutexLocker lock(&m_lock);
        m_language = lang;
    }
    hmi_wrapper_igdt_set_lang(lang);
    const uint8_t code = BapLanguageCode(lang, VAppConnectProxy::Instance()->GetRegionMode(),
                                         VPowerProxy::Instance()->GetPlatformType());
    if (code) VBAPProxy::Instance()->OnSetBAPSetLanguage(code);
    if (VDisplayTask* display = VDisplayTask::Instance()) display->PostLanguageMsg(lang);
}

// 0x00050abc VDisplayProxy::ApplyRegion
// Name is ours.
void VDisplayProxy::ApplyRegion(int region) {
    if ((region < 0 || region > 4) && region != 0xff) return;
    SetRegion(region);
    VPSSProxy::Instance()->SetSetupField(kSetupRegion, region);
}

// 0x00050598 VDisplayProxy::GetMainPage
int VDisplayProxy::GetMainPage() const {
    QMutexLocker lock(&m_lock);
    return m_main_page;
}

// 0x00050590 VDisplayProxy::GetCurDisplayPage
int VDisplayProxy::GetCurDisplayPage() const {
    QMutexLocker lock(&m_lock);
    return m_cur_display_page;
}

// 0x000505b8 VDisplayProxy::SetMainPageId
// Name is ours.
void VDisplayProxy::SetMainPageId(int page_id) {
    {
        QMutexLocker lock(&m_lock);
        if (page_id != m_main_page) {
            m_prev_main_page = m_main_page;
            m_main_page = page_id;
            // TODO(phase3): leaving MirrorLink resets its state (0x001af954,
            // 0x001af964).
        }
    }
    VAudioProxy::Instance()->OnSaveAudioModeToVIP();
}

// 0x00050058 VDisplayProxy::GetPopPageState
// Name is ours.
int VDisplayProxy::GetPopPageState(uint32_t pop_id) const {
    if (pop_id >= kPopPageCount) {
        return 0;
    }
    QMutexLocker lock(&m_lock);
    return m_pop_state[pop_id];
}

// 0x000500b4 VDisplayProxy::NotifyHmiOn
// Name is ours; stock body is empty.
void VDisplayProxy::NotifyHmiOn() {}

// 0x00050bcc VDisplayProxy::UpdateBacklight
// Name is ours.
void VDisplayProxy::UpdateBacklight() {
    VPowerProxy* power = VPowerProxy::Instance();
    if (power->GetHmiRunFlag() == 0) {
        QMutexLocker lock(&m_lock);
        m_backlight_timer = 0;
        return;
    }
    uint8_t screen_off = 0;
    {
        QMutexLocker lock(&m_lock);
        screen_off = m_screen_off;
        m_backlight_timer = (screen_off == 0) ? 0 : 10;
    }
    if (screen_off == 0) {
        if (power->GetRemoteWakeFlag() != 0) {
            power->RestoreBacklight();
        }
        if (power->GetPhoneWakeFlag() == 0) {
            return;
        }
    } else {
        if (VBAPProxy::Instance()->IsClimatePopupShown()) {
            return;
        }
    }
    power->RestoreBacklight();
}

// 0x000516f8 VDisplayProxy::ScheduleBacklight
void VDisplayProxy::ScheduleBacklight(int ms) {
    if (VDisplayTask* task = VDisplayTask::Instance()) {
        task->ScheduleBacklight(ms);
    }
}

// 0x00051b34 VDisplayProxy::GetSystemSafecode
QString VDisplayProxy::GetSystemSafecode() const {
    QMutexLocker lock(&m_lock);
    return m_safecode;
}

// 0x00051b6c VDisplayProxy::SetSystemSafecode
void VDisplayProxy::SetSystemSafecode(const QString& code) {
    QMutexLocker lock(&m_lock);
    m_safecode = code;
}

// 0x00051b74 VDisplayProxy::GetSafeCodeLockState
uint8_t VDisplayProxy::GetSafeCodeLockState() const {
    QMutexLocker lock(&m_lock);
    return m_safecode_lock_state;
}

// 0x00051b7c VDisplayProxy::SetSafeCodeLockState
void VDisplayProxy::SetSafeCodeLockState(uint8_t state) {
    QMutexLocker lock(&m_lock);
    m_safecode_lock_state = state;
}

// 0x00051b84 VDisplayProxy::GetSafeCodeRemainingAttempt
uint8_t VDisplayProxy::GetSafeCodeRemainingAttempt() const {
    QMutexLocker lock(&m_lock);
    return m_safecode_remaining_attempt;
}

// 0x00051b8c VDisplayProxy::SetSafeCodeRemainingAttempt
void VDisplayProxy::SetSafeCodeRemainingAttempt(uint8_t attempts) {
    {
        QMutexLocker lock(&m_lock);
        m_safecode_remaining_attempt = attempts;
    }
    VPSSProxy::Instance()->OnSendPSSWriteSystemSafecodeRemainingAttemptRequest(attempts);
}

// 0x00051ba8 VDisplayProxy::GetSafeCodeLockMinute
uint8_t VDisplayProxy::GetSafeCodeLockMinute() const {
    QMutexLocker lock(&m_lock);
    return m_safecode_lock_minute;
}

// 0x00051bb0 VDisplayProxy::SetSafeCodeLockMinute
void VDisplayProxy::SetSafeCodeLockMinute(uint8_t minutes) {
    QMutexLocker lock(&m_lock);
    m_safecode_lock_minute = minutes;
}

// 0x00051bd0 VDisplayProxy::SetSafeCodeRawState
void VDisplayProxy::SetSafeCodeRawState(uint8_t raw) {
    QMutexLocker lock(&m_lock);
    m_safecode_raw_state = raw;
}

// 0x00051bc0 VDisplayProxy::SetSafeCodeUnlockSrc
void VDisplayProxy::SetSafeCodeUnlockSrc(uint8_t src) {
    QMutexLocker lock(&m_lock);
    m_safecode_unlock_src = src;
}

// 0x00051be8 VDisplayProxy::GetSafeCodeAssemblyUnlockEnable
uint8_t VDisplayProxy::GetSafeCodeAssemblyUnlockEnable() const {
    QMutexLocker lock(&m_lock);
    return m_safecode_assembly_unlock_enable;
}

// 0x00051bf0 VDisplayProxy::SetSafeCodeAssemblyUnlockEnable
void VDisplayProxy::SetSafeCodeAssemblyUnlockEnable(uint8_t enable) {
    QMutexLocker lock(&m_lock);
    m_safecode_assembly_unlock_enable = enable;
}

// 0x00051bf8 VDisplayProxy::GetSafeCodeAssemblyUnlockCount
uint8_t VDisplayProxy::GetSafeCodeAssemblyUnlockCount() const {
    QMutexLocker lock(&m_lock);
    return m_safecode_assembly_unlock_count;
}

// 0x00051c00 VDisplayProxy::SetSafeCodeAssemblyUnlockCount
void VDisplayProxy::SetSafeCodeAssemblyUnlockCount(uint8_t count) {
    QMutexLocker lock(&m_lock);
    m_safecode_assembly_unlock_count = count;
}

// 0x00051c08 VDisplayProxy::SyncSafeCodeAssemblyUnlockToPSS
void VDisplayProxy::SyncSafeCodeAssemblyUnlockToPSS() {
    uint8_t enable = 0xff;
    uint8_t count = 0xff;
    {
        QMutexLocker lock(&m_lock);
        enable = m_safecode_assembly_unlock_enable;
        count = m_safecode_assembly_unlock_count;
    }
    VPSSProxy::Instance()->OnSendPSSWriteSystemSafecodeAssemblyUnlockRequest(enable, count);
}

// 0x00051c38 VDisplayProxy::GetSafeCodeAssemblyKeyFlag
uint8_t VDisplayProxy::GetSafeCodeAssemblyKeyFlag() const {
    QMutexLocker lock(&m_lock);
    return m_safecode_assembly_key_flag;
}

// 0x00051c40 VDisplayProxy::SetSafeCodeAssemblyKeyFlag
void VDisplayProxy::SetSafeCodeAssemblyKeyFlag(uint8_t flag) {
    QMutexLocker lock(&m_lock);
    m_safecode_assembly_key_flag = flag;
}

// 0x00051c48 VDisplayProxy::GetSafeCodeLockingFlag
uint8_t VDisplayProxy::GetSafeCodeLockingFlag() const {
    QMutexLocker lock(&m_lock);
    return m_safecode_locking_flag;
}

// 0x00051b08 VDisplayProxy::SetSafeCodeLockingFlag
void VDisplayProxy::SetSafeCodeLockingFlag(bool locking) {
    {
        QMutexLocker lock(&m_lock);
        m_safecode_locking_flag = locking ? 1 : 0;
    }
    if (VControlTask* ctrl = VControlTask::Instance()) {
        ctrl->StartSafeCodeLockTimer(locking);
    }
    VPowerProxy::Instance()->SetSafeCodeHourModeDisable(locking);
}

// 0x00054038 VDisplayProxy::ShowSafeCodeIfLocked
void VDisplayProxy::ShowSafeCodeIfLocked() {
    bool popa8_shown = false;
    uint8_t remaining = 0xff;
    {
        QMutexLocker lock(&m_lock);
        popa8_shown = (m_pop_state[0xa8] == kPopShown);
        remaining = m_safecode_remaining_attempt;
    }
    if (!(popa8_shown && VPageManager::Instance()->FindPage(0xe8) != 0)) {
        ForceShowScreen(0xe8);
    }
    if (remaining == 0) {
        ShowPopPage(0x70);
        SetSafeCodeLockingFlag(true);
    }
}

// 0x000539dc VDisplayProxy::CloseSafeCodePopups
void VDisplayProxy::CloseSafeCodePopups() {
    ClosePopImmediate(0x6f);
    if (GetPopPageState(0x70) == kPopShown) {
        SetSafeCodeLockingFlag(false);
        ClosePopImmediate(0x70);
    }
    ClosePopImmediate(0x71);
    if (VBAPProxy::Instance()->GetOpsPopupMode() == 0) {
        RemovePage(0xe8);
    }
    {
        QMutexLocker lock(&m_lock);
        m_safecode_lock_minute = 0x3c;
    }
}

// 0x00053a54 VDisplayProxy::UnlockSafeCode
void VDisplayProxy::UnlockSafeCode() {
    uint8_t unlock_src = 0xff;
    bool clear_assembly = false;
    {
        QMutexLocker lock(&m_lock);
        m_safecode_lock_state = 0;
        unlock_src = m_safecode_unlock_src;
        if (unlock_src == 0 && m_safecode_assembly_unlock_enable == 1) {
            m_safecode_assembly_unlock_enable = 0;
            m_safecode_assembly_unlock_count = 0;
            clear_assembly = true;
        }
    }
    if (unlock_src < 2) {
        VBAPProxy::Instance()->OnSendNetworkSafecodeLockState(0);
        VPSSProxy::Instance()->OnSendPSSWriteSystemSafecodeLockStateRequest(0);
        SetSafeCodeRemainingAttempt(2);
    } else if (unlock_src == 2) {
        if (VControlTask* ctrl = VControlTask::Instance()) {
            ctrl->StartSafeCodeAssemblyTimer();
        }
    }
    if (clear_assembly) {
        SyncSafeCodeAssemblyUnlockToPSS();
    }
    if (VBAPProxy::Instance()->GetOpsPopupMode() != 0) {
        if (VControlTask* ctrl = VControlTask::Instance()) ctrl->CameraSubsystemNotifyMsg(1);
    }
    CloseSafeCodePopups();
    VPSSProxy* pss = VPSSProxy::Instance();
    if (pss->GetExlap()) {
        pss->RequestExlap(true);
    } else {
        pss->RequestExlap(false);
    }
    // TODO(phase3i): port remaining SafeCode unlock resume hooks once App-Connect
    // / BT / Media unlock-resume paths are complete: audio unmute (0x00049000),
    // media resume (0x000d7a08), BT resume (0x000ca674), App-Connect resume (0x00347ba4).
}

// 0x000540b0 VDisplayProxy::LockSafeCode
void VDisplayProxy::LockSafeCode() {
    {
        QMutexLocker lock(&m_lock);
        m_safecode_unlock_src = 0xff;
        m_safecode_lock_state = 1;
    }
    VPSSProxy* pss = VPSSProxy::Instance();
    pss->OnSendPSSWriteSystemSafecodeLockStateRequest(1);
    VBAPProxy::Instance()->OnSendNetworkSafecodeLockState(1);
    pss->RequestExlap(false);
    const uint8_t ps = VPowerProxy::Instance()->GetPowerState();
    if (ps == 3 || ps == 6 || ps == 0x0c) {
        ShowSafeCodeIfLocked();
    }
    if (VBAPProxy::Instance()->GetOpsPopupMode() != 0) {
        if (VControlTask* ctrl = VControlTask::Instance()) ctrl->CameraSubsystemNotifyMsg(0);
    }
}

// 0x000505a8 VDisplayProxy::SetMainPageValue
// Name is ours.
void VDisplayProxy::SetMainPageValue(int page_id) {
    QMutexLocker lock(&m_lock);
    m_main_page = page_id;
}

// 0x000505b0 VDisplayProxy::SetPrevMainPageValue
// Name is ours.
void VDisplayProxy::SetPrevMainPageValue(int page_id) {
    QMutexLocker lock(&m_lock);
    m_prev_main_page = page_id;
}

// 0x000517f4 VDisplayProxy::SetIgdtShown
// Name is ours.
void VDisplayProxy::SetIgdtShown(uint8_t shown) {
    m_igdt_shown = shown;
}

// 0x000517fc VDisplayProxy::IsIgdtShown
// Name is ours.
uint8_t VDisplayProxy::IsIgdtShown() const {
    return m_igdt_shown;
}

// 0x000514f4 VDisplayProxy::IsPopupScreen
// Name is ours.
bool VDisplayProxy::IsPopupScreen(uint8_t scr_id) const {
    if (scr_id == 0) {
        return false;
    }
    for (int i = 0; i < kPopPageCount; ++i) {
        if (kPopPageScreen[i] == scr_id) {
            return true;
        }
    }
    return false;
}

// 0x0005149c VDisplayProxy::IsPopupStackClear
// Name is ours.
bool VDisplayProxy::IsPopupStackClear() const {
    QMutexLocker lock(&m_lock);
    return PopStackIsClear(m_pop_stack);
}

// 0x00052360 VDisplayProxy::AddPopupRect
// Name is ours.
void VDisplayProxy::AddPopupRect(int32_t x, int32_t y, int32_t w, int32_t h) {
    PopupRect r = {x, y, w, h};
    QMutexLocker lock(&m_lock);
    m_popup_rects.push_back(r);
}

// 0x00055328 VDisplayProxy::ClearPopupRects
// Name is ours.
void VDisplayProxy::ClearPopupRects() {
    QMutexLocker lock(&m_lock);
    m_popup_rects.clear();
}

// 0x00055434 VDisplayProxy::IsInPopupRect
// Name is ours.
bool VDisplayProxy::IsInPopupRect(int32_t x, int32_t y) const {
    QMutexLocker lock(&m_lock);
    for (size_t i = 0; i < m_popup_rects.size(); ++i) {
        const PopupRect& r = m_popup_rects[i];
        if (r.x < x && x < r.x + r.w && r.y < y && y < r.y + r.h) return true;
    }
    return false;
}

// 0x000518b0 VDisplayProxy::ReleasePopupHardKey
// Name is ours.
unsigned VDisplayProxy::ReleasePopupHardKey(int key, const IPageQuery& pages) {
    PopupKeyPassInput in;
    in.key = key;
    in.platform = VPowerProxy::Instance()->GetPlatformType();
    // 0x001afa10: a MirrorLink screen (0x54..0x57) is shown.
    bool mirrorlink = false;
    for (uint8_t scr = 0x54; scr <= 0x57; ++scr) {
        if (pages.IsScreenShown(scr)) mirrorlink = true;
    }
    int cur_display_page = 0;
    {
        QMutexLocker lock(&m_lock);
        cur_display_page = m_cur_display_page;
        // 0x00051728: walk the 10-entry popup stack for a shown key-blocking popup.
        in.popup_blocks = PopStackBlocksKeys(m_pop_stack);
    }
    in.group = PopupKeyGroup(cur_display_page, mirrorlink);
    in.audio_mode = VAudioProxy::Instance()->GetAudioMode();
    // 0x000517a8; stock also tests VAMFMProxy +0x3c, which stays 0.
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    in.tuner_blocks = key == 1 && (amfm->GetTunerPageActive() == 0 || amfm->GetFlag3d() != 0);
    in.page_1f_shown = pages.IsScreenShown(0x1f);
    in.phone_page_shown = pages.IsScreenShown(0x7c) || pages.IsScreenShown(4) || pages.IsScreenShown(2);
    in.page_67_shown = pages.IsScreenShown(0x67);
    if (!PopupKeyPasses(in)) return 0;
    return hmi_wrapper_igdt_release_key(static_cast<uint8_t>(key)) ? 1u : 0u;
}

// 0x000502b0 VDisplayProxy::NotifyMuteIcon
void VDisplayProxy::NotifyMuteIcon(uint8_t mute) {
    VDisplayTask* display = VDisplayTask::Instance();
    if (display) display->PostAudioSubsystemMsg(1, mute, &mute, 0);
}

// 0x000505a0 VDisplayProxy::GetSecondaryPage
int VDisplayProxy::GetSecondaryPage() const {
    QMutexLocker lock(&m_lock);
    return m_prev_main_page;
}

// 0x00050844 VDisplayProxy::GetTouchTone
bool VDisplayProxy::GetTouchTone() const { return __sync_fetch_and_add(&m_touch_tone, 0) != 0; }

// 0x0005083c VDisplayProxy::RestoreTouchTone
void VDisplayProxy::RestoreTouchTone(bool enabled) {
    __sync_lock_test_and_set(&m_touch_tone, enabled);
}

// 0x00050828 VDisplayProxy::SetTouchTone
void VDisplayProxy::SetTouchTone(bool enabled) {
    RestoreTouchTone(enabled);
    VPSSProxy::Instance()->OnSendPSSWriteSystemSetupStatusRequest();
}

// 0x00051c50 VDisplayProxy::SetMmiLanguageEnabled
void VDisplayProxy::SetMmiLanguageEnabled(uint8_t idx, uint8_t enabled) {
    if (idx >= sizeof(m_mmi_lang_list)) return;
    QMutexLocker lock(&m_lock);
    m_mmi_lang_list[idx] = enabled;
}

// 0x00051c74 VDisplayProxy::GetMmiLanguageList
void VDisplayProxy::GetMmiLanguageList(uint8_t out[5]) const {
    if (!out) return;
    QMutexLocker lock(&m_lock);
    memcpy(out, m_mmi_lang_list, sizeof(m_mmi_lang_list));
}

// 0x00051c7c VDisplayProxy::GetCarViewType
uint8_t VDisplayProxy::GetCarViewType() const {
    return m_car_view_type;
}

// 0x00051c84 VDisplayProxy::SetCarViewType
void VDisplayProxy::SetCarViewType(uint8_t view) {
    m_car_view_type = view;
}

// 0x0005158c VDisplayProxy::GetCarFsgReason
int VDisplayProxy::GetCarFsgReason() const {
    QMutexLocker lock(&m_lock);
    return m_car_fsg_reason;
}

// 0x00054194 VDisplayProxy::ShowCarFsgOperatePop
int VDisplayProxy::ShowCarFsgOperatePop(int code) {
    uint8_t pop_slot = 9;
    int reason = 6;
    switch (code) {
    case 1:
    case 5:
        reason = 5;
        pop_slot = 4;
        break;
    case 2:
    case 3:
        reason = 0;
        pop_slot = 5;
        break;
    case 4:
        reason = 2;
        pop_slot = 6;
        break;
    case 9:
        reason = 3;
        pop_slot = 3;
        break;
    case 10:
        reason = 1;
        pop_slot = 7;
        break;
    case 0x0c:
        reason = 4;
        pop_slot = 8;
        break;
    default:
        reason = 6;
        pop_slot = 9;
        break;
    }
    {
        QMutexLocker lock(&m_lock);
        m_car_fsg_reason = reason;
    }
    ShowPopPage(pop_slot);
    return 1;
}
