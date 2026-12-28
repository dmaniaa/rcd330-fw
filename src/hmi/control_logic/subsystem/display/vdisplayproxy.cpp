// Stock source: control_logic/subsystem/display/vdisplayproxy.cpp
//
// Phase 2 keeps the page-id plumbing (audio source -> logical page -> IGDT
// screen) and the popup slot states. The page-history stack, the popup
// manager (ShowPopPage 0x00053d94) and the per-page exceptions for phone,
// MirrorLink, CarPlay and Android Auto are TODO(phase3) where stock has them.
#include "control_logic/subsystem/display/vdisplayproxy.h"

#include <string.h>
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
      m_backlight_timer(0),
      m_pending_popup(0),
      m_media_play_context(0),
      m_car_fsg_reason(6),
      m_safecode_lock_state(0xff),
      m_safecode_raw_state(0),
      m_safecode_unlock_src(0),
      m_car_view_type(0),
      m_igdt_shown(0),
      m_touch_tone(true),
      m_logged_phase3_page(false),
      m_logged_page_fallback(false) {
    // TODO(phase3): popup timer queue (+0x08), the 10-entry popup stack
    // (+0x64) and the page history. The popup table (0x00967a68) is
    // pop_page_table.cpp.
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
    m_state = 2;
    // TODO(phase3): popup timer setup (0x00037680, 0x00038248 x10), the
    // pop-page vectors (+0xc4, +0xcc) and 0x001cd104.
    m_screen_off = 0;
    m_language = 1;
    m_pending_popup = kPopPageCount;
    m_igdt_shown = 0;
    // DEVIATION: stock VControlTask::PopupTimeOutSlot (timer +0x5c, 1000 ms,
    // 0x00033db4) calls the tick 0x00054c50; ours runs it on this object's
    // own 1 s timer.
    connect(&m_popup_tick, SIGNAL(timeout()), this, SLOT(PopupTimeOutTick()));
    m_popup_tick.start(1000);
}

void VDisplayProxy::SetDisplaySink(IDisplaySink* sink) {
    m_sink = sink;
}

void VDisplayProxy::EmitForceShow(uint8_t scr_id) {
    if (m_sink == 0) {
        log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy: no display sink, screen 0x%02x not shown\n", scr_id);
        return;
    }
    m_sink->SigForceShowPage(scr_id);
}

// 0x00054fcc VDisplayProxy::SetMainPage
void VDisplayProxy::SetMainPage(int audio_src, int force) {
    DISPLAY_LOG("SetMainPage", 0x375, " ==== HMI ==== INFO: VDisplayProxy::SetMainPage %d %d", audio_src, force);
    const int page = MainPageForAudioSource(audio_src);
    if (force != 1) {
        // TODO(phase3): without force stock keeps phone, MirrorLink, CarPlay,
        // Android Auto, setup and popup pages up (0x00055060..0x00055230);
        // with none of those in phase 2 it takes the force path.
    }
    SetMainPageId(page);
    if (VPowerProxy::Instance()->GetRecoverPage() == kNoRecoverPage) {
        InsertPage(page);
    }
}

// 0x00054314 VDisplayProxy::InsertPage
void VDisplayProxy::InsertPage(int page_id) {
    // TODO(phase3): phone page (4) in power state 7 closes the call popups.
    if (m_state == 1) {
        return;  // before Init
    }
    VPowerProxy* power = VPowerProxy::Instance();
    if (power->GetHmiRunFlag() == 0 && !InsertAllowedWhileOff(page_id)) {
        if (power->GetPhoneWakeFlag() == 0 && power->GetRemoteWakeFlag() == 0) {
            // TODO(phase3): stock also needs the page manager to have no page
            // up (0x0002bb70 == 0xff).
            if (g_lastMainPage != 0) {
                return;
            }
        }
    }
    DISPLAY_LOG("InsertPage", 0x5bd,
                " ==== HMI ==== INFO: VDisplayProxy::InsertPage %d,m_cur_display_page %d, cur highest page = %d",
                page_id, m_cur_display_page, 0xff);
    // TODO(phase3): CarPlay / Android Auto page notifications (0x0032e158,
    // 0x00384db0), MirrorLink (10) and phone (4) page variants, and closing
    // the phone page when leaving it (0x000527e8).
    int show_page = page_id;
    const Phase2PageAction action = ResolvePhase2Page(page_id, g_lastMainPage, &show_page);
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
        if (!m_logged_phase3_page) {
            log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy::InsertPage: page %d not shown in phase 2\n", page_id);
            m_logged_phase3_page = true;
        }
        return;
    }
    if (action == kPhase2PageFallBack) {
        // DEVIATION: a main page without a phase-2 screen while no main page
        // is up (boot with media / BT as the last source: the 0x81 audio mode
        // makes page 2 the main page) shows the Tuner shell (the stock boot
        // page) instead; a blank screen until RADIO / APP is worse.
        if (!m_logged_page_fallback) {
            log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy::InsertPage: page %d not in phase 2, showing page %d\n",
                       page_id, show_page);
            m_logged_page_fallback = true;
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
    if (m_pop_state[0x8d] == kPopShown) {
        ClosePopSlot(0x8d);
    }
    // TODO(phase3): page history push (0x00052ad4) and VPowerProxy +0x15.
    m_cur_display_page = page_id;
    if (page_id >= 1 && page_id <= 10) {
        g_lastMainPage = page_id;
        if (page_id != m_main_page) {
            SetMainPageId(page_id);
        }
    }
    // TODO(phase3): CarLife page notification (0x0036bb5c).
}

// 0x000530e4 VDisplayProxy::PushPage
void VDisplayProxy::PushPage(uint8_t scr_id) {
    if (m_safecode_lock_state == 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2 && scr_id == 0x1f) {
        VBAPProxy* bap = VBAPProxy::Instance();
        bap->OnSetBAPClimateCMD(0x0f0f0604u, 0x0f);
        bap->SetClimatePopupShown(false);
        return;
    }
    if (m_sink == 0) {
        log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy: no display sink, screen 0x%02x not pushed\n", scr_id);
    } else {
        m_sink->SigShowPage(scr_id);
    }
    if (scr_id >= 0x54 && scr_id <= 0x57) {
        // MirrorLink screens make MirrorLink the main page.
        // TODO(phase3): page history push (0x00052ad4) and OnSaveAudioModeToVIP.
        m_main_page = kPageMirrorLink;
        m_cur_display_page = kPageMirrorLink;
    }
}

// 0x00053020 VDisplayProxy::ForceShowScreen
// Name is ours.
void VDisplayProxy::ForceShowScreen(uint8_t scr_id) {
    if (m_safecode_lock_state == 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2 && scr_id == 0x1f) {
        VBAPProxy* bap = VBAPProxy::Instance();
        bap->OnSetBAPClimateCMD(0x0f0f0604u, 0x0f);
        bap->SetClimatePopupShown(false);
        return;
    }
    if (scr_id == 0x1f && m_pop_state[0x8d] == kPopShown) {
        ClosePopSlot(0x8d);
    }
    EmitForceShow(scr_id);
    if (scr_id >= 0x54 && scr_id <= 0x57) {
        m_main_page = kPageMirrorLink;
        m_cur_display_page = kPageMirrorLink;
    }
}

// 0x00050ce0 VDisplayProxy::GetTopPopPage
// Name is ours. TODO(phase3g): walk the 10-entry popup priority stack (+0x64);
// for now returns the first active popup slot (covers 0x78 auto-store).
uint8_t VDisplayProxy::GetTopPopPage() const {
    for (int i = 0; i < kPopPageCount; ++i) {
        if (m_pop_state[i] == kPopShown) {
            return static_cast<uint8_t>(i);
        }
    }
    return kPopPageCount;
}

// 0x00053d94 VDisplayProxy::ShowPopPage
// Name is ours. TODO(phase3g): priority arbitration (0x00050ffc), popup timer
// table (0x00967a74), RVC/camera/BAP special cases and the 10-entry stack.
void VDisplayProxy::ShowPopPage(uint8_t pop_id) {
    if (pop_id == 0x88 && VAudioProxy::Instance()->GetVolumeFocus()) return;
    if (pop_id >= kPopPageCount || pop_id == 0x9b) {
        return;
    }
    if (m_main_page == 0) {
        m_pending_popup = pop_id;
        return;
    }
    if (m_safecode_lock_state == 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2 &&
        pop_id != 0x6f && pop_id != 0x70 && pop_id != 0x71 && pop_id != 0xa8) {
        return;
    }
    PopTimerStart(pop_id, &m_pop_timer[pop_id]);
    m_pop_state[pop_id] = kPopShown;
    if (m_sink == 0) {
        log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy: no display sink, popup %u not shown\n", pop_id);
        return;
    }
    // Screen 0x00 is VPopupCom (the shared message popup), shown like any
    // other popup screen.
    m_sink->SigShowPage(kPopPageScreen[pop_id]);
    if (pop_id == 0x0b || pop_id == 0x0e) {
        if (m_pop_state[10] == kPopShown) {
            VBAPProxy::Instance()->CloseFpaPopup();
        } else if (m_safecode_lock_state != 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2 &&
                   (m_pop_state[0xa8] == kPopShown)) {
            RemovePage(0xe8);
        }
    }
}

// 0x00054c50 VDisplayProxy::PopupTimeOutTick
void VDisplayProxy::PopupTimeOutTick() {
    for (int i = 0; i < kPopPageCount; ++i) {
        if (m_pop_state[i] != kPopShown) continue;
        if (PopTimerTick(static_cast<uint32_t>(i), &m_pop_timer[i])) {
            ClosePage(static_cast<uint8_t>(i));
        }
    }
    if (ScreenOffTick(m_backlight_timer) && m_screen_off)
        VPowerProxy::Instance()->SetBacklightOnOFF(0);
}

// 0x00050764 VDisplayProxy::ScreenOffEnabled
bool VDisplayProxy::ScreenOffEnabled() const { return m_screen_off != 0; }

// 0x00050c50 VDisplayProxy::SetScreenOff
void VDisplayProxy::SetScreenOff(bool enabled) {
    m_screen_off = enabled;
    UpdateBacklight();
}

// 0x00050c58 VDisplayProxy::ClearBacklightTimer
void VDisplayProxy::ClearBacklightTimer() {
    m_backlight_timer = 0;
}

// 0x00050c64 VDisplayProxy::ResetPopTimer
void VDisplayProxy::ResetPopTimer(uint8_t pop_id) {
    if (pop_id >= kPopPageCount) return;
    m_pop_timer[pop_id].auto_ms = PopPageAutoCloseMs(pop_id);
}

void VDisplayProxy::ClosePopSlot(uint8_t pop_id) {
    m_pop_state[pop_id] = kPopClosed;
    m_pop_timer[pop_id].auto_ms = 0;
    m_pop_timer[pop_id].hold_ms = 0;
    m_pop_timer[pop_id].pending = 0;
    // TODO(phase3): pop the 10-entry popup stack and re-show the popup under
    // it (0x00051828, 0x00053454), and dim the display when the HMI is off
    // and no popup is left (0x000512d0, 0x00056a00).
    if (m_sink == 0) {
        log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy: no display sink, popup %u not closed\n", pop_id);
        return;
    }
    // Multiple pop IDs share VPopupCom (screen 0). Its timeout can show the
    // successor before closing the original ID (0x00142f08).
    for (int i = 0; i < kPopPageCount; ++i) {
        if (m_pop_state[i] == kPopShown && kPopPageScreen[i] == kPopPageScreen[pop_id]) return;
    }
    m_sink->SigClosePage(kPopPageScreen[pop_id]);
}

// 0x00053b98 VDisplayProxy::ClosePage
void VDisplayProxy::ClosePage(uint8_t pop_id) {
    if (pop_id >= kPopPageCount || m_pop_state[pop_id] != kPopShown) {
        return;
    }
    if (m_pop_timer[pop_id].hold_ms != 0) {
        m_pop_timer[pop_id].pending = 1;  // closed when the hold ends
        return;
    }
    // TODO(phase3): RVC popup 0x0e resets the camera (0x0004cfe4).
    ClosePopSlot(pop_id);
}

// 0x000537fc VDisplayProxy::ForceClosePage
// Name is ours.
void VDisplayProxy::ForceClosePage(uint8_t pop_id) {
    if (pop_id >= kPopPageCount || m_pop_state[pop_id] != kPopShown) {
        return;
    }
    const uint8_t scr = kPopPageScreen[pop_id];
    ClosePopSlot(pop_id);
    if (scr == 0x1a || scr == 0xdf) {
        VBAPProxy::Instance()->CloseOpsPopup();
    }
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
    const uint8_t source = mode == 9 || mode == 14 || mode == 17 ? audio->GetSecondaryAudioChannel() : mode;
    if (m_main_page == page && !(page == 2 && media->IsMediaSource(source))) {
        int next = m_prev_main_page;
        if (next == 3 || next == 4) next = 1;
        m_main_page = next;
        m_prev_main_page = 1;
    } else if (page == m_prev_main_page &&
               !(page == 2 && media->IsMediaSource(audio->GetSecondaryAudioChannel()) &&
                 (mode == 11 || mode == 12))) {
        m_prev_main_page = 1;
    }
    audio->OnSaveAudioModeToVIP();
}

// 0x000515f8 VDisplayProxy::RemovePage
void VDisplayProxy::RemovePage(uint8_t scr_id) {
    if (m_sink == 0) {
        log_simple("INFO", " ==== HMI ==== INFO: VDisplayProxy: no display sink, screen 0x%02x not removed\n", scr_id);
        return;
    }
    m_sink->SigClosePage(scr_id);
}

// 0x00050d74 VDisplayProxy::GetMediaPlayContext
// Name is ours.
int VDisplayProxy::GetMediaPlayContext() const {
    return m_media_play_context;
}

// 0x00050d6c VDisplayProxy::SetMediaPlayContext
// Name is ours.
void VDisplayProxy::SetMediaPlayContext(int context) {
    m_media_play_context = context;
}

// 0x00050ad0 VDisplayProxy::GetLanguage
int VDisplayProxy::GetLanguage() const {
    return m_language;
}

// 0x000508e8 VDisplayProxy::GetRegion
// Name is ours.
int VDisplayProxy::GetRegion() const {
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
    m_region = region;
    SetLanguage(lang);
}

// 0x000508f0 VDisplayProxy::SetLanguage
// Name is ours.
void VDisplayProxy::SetLanguage(int lang) {
    if (lang < 0 || lang > 4) return;
    m_language = lang;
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
    return m_main_page;
}

// 0x00050590 VDisplayProxy::GetCurDisplayPage
int VDisplayProxy::GetCurDisplayPage() const {
    return m_cur_display_page;
}

// 0x000505b8 VDisplayProxy::SetMainPageId
// Name is ours.
void VDisplayProxy::SetMainPageId(int page_id) {
    if (page_id != m_main_page) {
        m_prev_main_page = m_main_page;
        m_main_page = page_id;
        // TODO(phase3): leaving MirrorLink resets its state (0x001af954,
        // 0x001af964).
    }
    VAudioProxy::Instance()->OnSaveAudioModeToVIP();
}

// 0x00050058 VDisplayProxy::GetPopPageState
// Name is ours.
int VDisplayProxy::GetPopPageState(uint32_t pop_id) const {
    if (pop_id >= kPopPageCount) {
        return 0;
    }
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
        m_backlight_timer = 0;
        return;
    }
    if (m_screen_off == 0) {
        m_backlight_timer = 0;
        if (power->GetRemoteWakeFlag() != 0) {
            power->RestoreBacklight();
        }
        if (power->GetPhoneWakeFlag() == 0) {
            return;
        }
    } else {
        m_backlight_timer = 10;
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

// 0x00051b74 VDisplayProxy::GetSafeCodeLockState
uint8_t VDisplayProxy::GetSafeCodeLockState() const {
    return m_safecode_lock_state;
}

// 0x00051b7c VDisplayProxy::SetSafeCodeLockState
void VDisplayProxy::SetSafeCodeLockState(uint8_t state) {
    m_safecode_lock_state = state;
}

// 0x00051bd0 VDisplayProxy::SetSafeCodeRawState
void VDisplayProxy::SetSafeCodeRawState(uint8_t raw) {
    m_safecode_raw_state = raw;
}

// 0x00051bc0 VDisplayProxy::SetSafeCodeUnlockSrc
void VDisplayProxy::SetSafeCodeUnlockSrc(uint8_t src) {
    m_safecode_unlock_src = src;
}

// 0x00053a54 VDisplayProxy::UnlockSafeCode
void VDisplayProxy::UnlockSafeCode() {
    m_safecode_lock_state = 0;
    if (m_safecode_unlock_src < 2) {
        VBAPProxy::Instance()->OnSendNetworkSafecodeLockState(0);
        VPSSProxy::Instance()->OnSendPSSWriteSystemSafecodeLockStateRequest(0);
    }
    VPSSProxy* pss = VPSSProxy::Instance();
    if (pss->GetExlap()) {
        pss->RequestExlap(true);
    } else {
        pss->RequestExlap(false);
    }
    if (VBAPProxy::Instance()->GetOpsPopupMode() != 0) {
        if (VControlTask* ctrl = VControlTask::Instance()) ctrl->CameraSubsystemNotifyMsg(1);
    }
}

// 0x000540b0 VDisplayProxy::LockSafeCode
void VDisplayProxy::LockSafeCode() {
    m_safecode_unlock_src = 0xff;
    m_safecode_lock_state = 1;
    VPSSProxy* pss = VPSSProxy::Instance();
    pss->OnSendPSSWriteSystemSafecodeLockStateRequest(1);
    VBAPProxy::Instance()->OnSendNetworkSafecodeLockState(1);
    pss->RequestExlap(false);
    if (VBAPProxy::Instance()->GetOpsPopupMode() != 0) {
        if (VControlTask* ctrl = VControlTask::Instance()) ctrl->CameraSubsystemNotifyMsg(0);
    }
}

// 0x000505a8 VDisplayProxy::SetMainPageValue
// Name is ours.
void VDisplayProxy::SetMainPageValue(int page_id) {
    m_main_page = page_id;
}

// 0x000505b0 VDisplayProxy::SetPrevMainPageValue
// Name is ours.
void VDisplayProxy::SetPrevMainPageValue(int page_id) {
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
// Name is ours. TODO(phase3): stock walks the 10-entry popup stack (+0x64)
// for an entry in state 1 whose popup table row (0x00967a82) is not
// transparent; the stack is not ported, so it is always clear.
bool VDisplayProxy::IsPopupStackClear() const {
    return true;
}

// 0x00052360 VDisplayProxy::AddPopupRect
// Name is ours.
void VDisplayProxy::AddPopupRect(int32_t x, int32_t y, int32_t w, int32_t h) {
    PopupRect r = {x, y, w, h};
    m_popup_rects.push_back(r);
}

// 0x00055328 VDisplayProxy::ClearPopupRects
// Name is ours.
void VDisplayProxy::ClearPopupRects() {
    m_popup_rects.clear();
}

// 0x00055434 VDisplayProxy::IsInPopupRect
// Name is ours.
bool VDisplayProxy::IsInPopupRect(int32_t x, int32_t y) const {
    for (size_t i = 0; i < m_popup_rects.size(); ++i) {
        const PopupRect& r = m_popup_rects[i];
        if (r.x < x && x < r.x + r.w && r.y < y && y < r.y + r.h) return true;
    }
    return false;
}

// 0x000518b0 VDisplayProxy::ReleasePopupHardKey
// Name is ours. DEVIATION: stock's 0x00051728 walks the 10-entry popup
// stack (+0x64) for a shown entry with the key-block flag; the stack is not
// ported, so ours looks at the shown popup slots.
unsigned VDisplayProxy::ReleasePopupHardKey(int key, const IPageQuery& pages) {
    PopupKeyPassInput in;
    in.key = key;
    in.platform = VPowerProxy::Instance()->GetPlatformType();
    // 0x001afa10: a MirrorLink screen (0x54..0x57) is shown.
    bool mirrorlink = false;
    for (uint8_t scr = 0x54; scr <= 0x57; ++scr) {
        if (pages.IsScreenShown(scr)) mirrorlink = true;
    }
    in.group = PopupKeyGroup(m_cur_display_page, mirrorlink);
    in.audio_mode = VAudioProxy::Instance()->GetAudioMode();
    in.popup_blocks = false;
    for (int i = 0; i < kPopPageCount; ++i) {
        if (m_pop_state[i] == kPopShown && PopPageBlocksKeys(static_cast<uint32_t>(i)) && (i < 10 || i > 14)) {
            in.popup_blocks = true;
        }
    }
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
int VDisplayProxy::GetSecondaryPage() const { return m_prev_main_page; }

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
    return m_car_fsg_reason;
}

// 0x00054194 VDisplayProxy::ShowCarFsgOperatePop
int VDisplayProxy::ShowCarFsgOperatePop(int code) {
    uint8_t pop_slot = 9;
    switch (code) {
    case 1:
    case 5:
        m_car_fsg_reason = 5;
        pop_slot = 4;
        break;
    case 2:
    case 3:
        m_car_fsg_reason = 0;
        pop_slot = 5;
        break;
    case 4:
        m_car_fsg_reason = 2;
        pop_slot = 6;
        break;
    case 9:
        m_car_fsg_reason = 3;
        pop_slot = 3;
        break;
    case 10:
        m_car_fsg_reason = 1;
        pop_slot = 7;
        break;
    case 0x0c:
        m_car_fsg_reason = 4;
        pop_slot = 8;
        break;
    default:
        m_car_fsg_reason = 6;
        pop_slot = 9;
        break;
    }
    ShowPopPage(pop_slot);
    return 1;
}
