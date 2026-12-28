// Stock source: display/page/climate/vClimate_timer_config.cpp
#include "display/page/climate/vClimate_timer_config.h"

#include <stdio.h>
#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/igdt/igdt_strings.h"
#include "display/page/climate/vClimate_timer_adjustment.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrTimerConfig = 0x23;

const uint32_t kAccentTags[12] = {
    0x42101443, 0x42101444, 0x42101445,
    0x42101b5d, 0x42101b5e, 0x42101b5f,
    0x42101b60, 0x42101b61, 0x42101b62,
    0x42101b63, 0x42101b64, 0x42101b65,
};

uint32_t TimerConfigAccent() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

uint32_t WeekdayConfigStrId(uint8_t wd) {
    switch (wd) {
    case 1: return 0xbcb2u;
    case 2: return 0xbce7u;
    case 3: return 0xbd1fu;
    case 4: return 0xbd55u;
    case 5: return 0xbd8au;
    case 6: return 0xbdbau;
    case 7: return 0xbdebu;
    case 8: return 0xbc80u;
    default: return 0xbcb2u;
    }
}

void GetStringUtf8(uint32_t str_id, char* out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    const char* s = IgdtGetString(str_id, VDisplayProxy::Instance()->GetLanguage());
    snprintf(out, out_sz, "%s", s ? s : "");
}

void AppendTabularDigit(unsigned d, char* out, size_t out_sz, size_t& pos) {
    // Stock 0x002b3254 / 0x002b37d0: tabular digits U+F830..U+F839 (UTF-8 EF A0 B0..B9).
    if (pos + 3 >= out_sz) return;
    out[pos++] = '\xef';
    out[pos++] = '\xa0';
    out[pos++] = static_cast<char>(0xb0 + (d % 10));
    out[pos] = '\0';
}

void AppendAscii(const char* s, char* out, size_t out_sz, size_t& pos) {
    if (!s) return;
    while (*s && pos + 1 < out_sz) out[pos++] = *s++;
    out[pos] = '\0';
}

void FormatClockTime(uint8_t hour, uint8_t minute, bool fmt24, char* out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    size_t pos = 0;
    out[0] = '\0';
    if (fmt24) {
        if (hour >= 10) AppendTabularDigit(hour / 10, out, out_sz, pos);
        AppendTabularDigit(hour % 10, out, out_sz, pos);
        AppendAscii(":", out, out_sz, pos);
        AppendTabularDigit(minute / 10, out, out_sz, pos);
        AppendTabularDigit(minute % 10, out, out_sz, pos);
    } else {
        const unsigned h12 = (hour % 12 == 0) ? 12u : static_cast<unsigned>(hour % 12);
        if (h12 >= 10) AppendTabularDigit(h12 / 10, out, out_sz, pos);
        AppendTabularDigit(h12 % 10, out, out_sz, pos);
        AppendAscii(":", out, out_sz, pos);
        AppendTabularDigit(minute / 10, out, out_sz, pos);
        AppendTabularDigit(minute % 10, out, out_sz, pos);
        AppendAscii(" ", out, out_sz, pos);
        const char* ampm = IgdtGetString(hour < 12 ? 0xc7u : 0xcau, VDisplayProxy::Instance()->GetLanguage());
        AppendAscii(ampm ? ampm : (hour < 12 ? "am" : "pm"), out, out_sz, pos);
    }
}

void FormatDurationMinutes(uint8_t dur, char* out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    size_t pos = 0;
    out[0] = '\0';
    if (dur >= 100) AppendTabularDigit(dur / 100, out, out_sz, pos);
    if (dur >= 10) AppendTabularDigit((dur % 100) / 10, out, out_sz, pos);
    AppendTabularDigit(dur % 10, out, out_sz, pos);
    AppendAscii(" ", out, out_sz, pos);
    // Stock 0x002b37d0: lookup 0xc69c ("%1 min") and skip the 3-char "%1 " prefix.
    const char* unit = IgdtGetString(0xc69cu, VDisplayProxy::Instance()->GetLanguage());
    if (unit && strlen(unit) > 3 && unit[0] == '%' && unit[2] == ' ') {
        AppendAscii(unit + 3, out, out_sz, pos);
    } else {
        AppendAscii("min", out, out_sz, pos);
    }
}

} // namespace

// 0x002b5810 VClimateTimerConfigPage::VClimateTimerConfigPage
VClimateTimerConfigPage::VClimateTimerConfigPage()
    : m_list(0) {
    for (int i = 0; i < 4; ++i) m_rows[i] = 0;

    const uint32_t accent = TimerConfigAccent();
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    hmi_wrapper_igdt_set_text_id(0x2c5, 0xc2b4u);
    ControlCreator::CreateComposite(this, kScrTimerConfig, 0x40100a32, 0, 0x3d, 800, 0xc, 1);

    IgdtButton* backBtn = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000391, 0, 0, 0, 0);
    connect(backBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(backBtn);

    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(
        this, kScrTimerConfig, 0x40100cf8, 0x16, 0x3f, 0x2f4, 0x55, 3);
    if (cursor) cursor->SetVisibility(false);

    static const uint32_t kRowTags[4] = {0x40100ce3, 0x40100ce8, 0x40100ced, 0x40100cf2};
    static const int kRowY[4] = {0x3f, 0x91, 0xe3, 0x135};
    static const uint32_t kRowTitle[4] = {0xc1ceu, 0xc21au, 0xc267u, 0xc190u};
    static const char* const kSlots[4] = {
        SLOT(OnBtnDuration1Clicked()),
        SLOT(OnBtnDuration2Clicked()),
        SLOT(OnBtnDuration3Clicked()),
        SLOT(OnBtnDurationRunClicked()),
    };

    ItemContainer items;
    for (int i = 0; i < 4; ++i) {
        m_rows[i] = ControlCreator::CreateButton(kScrTimerConfig, kRowTags[i], 0x16, kRowY[i], 0x2f4, 0x55, 0);
        if (!m_rows[i]) continue;
        m_rows[i]->SetCursor(cursor);
        m_rows[i]->SetText(0, kRowTitle[i]);
        m_rows[i]->SetTextColor(0xffffffffu, 0x73737373u);
        if (IgdtTextItem* t0 = m_rows[i]->GetTextItem(0)) t0->SetGlowIds(0x42100bfd, 0x42100bfe, 0x42100bff);
        if (IgdtTextItem* t1 = m_rows[i]->GetTextItem(1)) t1->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (i < 3) {
            if (IgdtTextItem* t2 = m_rows[i]->GetTextItem(2)) t2->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        }
        connect(m_rows[i], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, kSlots[i]);
        items.push_back(m_rows[i]);
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f4, 0x19b, items, 0, 0x40100ce2, 0x40100cf7, 0x52, -3);
    AddChild(m_list);

    ControlCreator::CreateCompositeBackground(this, kScrTimerConfig, 0x40100ce7, 0x16, 0x90, 0x2f4, 3, 1);
    ControlCreator::CreateCompositeBackground(this, kScrTimerConfig, 0x40100cec, 0x16, 0xe2, 0x2f4, 3, 1);
    ControlCreator::CreateCompositeBackground(this, kScrTimerConfig, 0x40100cf1, 0x16, 0x134, 0x2f4, 3, 1);
    ControlCreator::CreateCompositeBackground(this, kScrTimerConfig, 0x40100cf6, 0x16, 0x186, 0x2f4, 3, 1);
}

VClimateTimerConfigPage::~VClimateTimerConfigPage() {}

// 0x002b56e8 VClimateTimerConfigPage::IsBlocked
bool VClimateTimerConfigPage::IsBlocked() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const VDiagProxy* diag = VDiagProxy::Instance();
    if (car.vehicleSpeed != 0 && diag->AdaptationBit(9, 3)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(10);
        return true;
    }
    if (!diag->AdaptationBit(9, 2) && car.speedDrivingLock) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return true;
    }
    return false;
}

// 0x002b4630 VClimateTimerConfigPage::RefreshRows
void VClimateTimerConfigPage::RefreshRows() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const bool fmt24 = !VSystemTimeCalendarProxy::Instance()->GetCalendar().twelve_hour;
    for (int i = 0; i < 3; ++i) {
        if (!m_rows[i]) continue;
        char dayBuf[64];
        char timeBuf[32];
        GetStringUtf8(WeekdayConfigStrId(car.climTimers[i].weekday), dayBuf, sizeof(dayBuf));
        FormatClockTime(car.climTimers[i].hour, car.climTimers[i].minute, fmt24, timeBuf, sizeof(timeBuf));
        m_rows[i]->SetText(1, dayBuf);
        m_rows[i]->SetText(2, timeBuf);
        m_rows[i]->SetTextColor(0xffffffffu, 0x73737373u);
    }
    if (m_rows[3]) {
        uint8_t dur = car.climParkDuration;
        if (dur < 10) {
            dur = 10;
            VBAPProxy::Instance()->OnSetBAPClimateTimerDuration(dur);
        } else if (dur > 60) {
            dur = 60;
            VBAPProxy::Instance()->OnSetBAPClimateTimerDuration(dur);
        } else if (dur % 10 != 0) {
            dur = static_cast<uint8_t>((dur / 10) * 10);
            if (dur < 10) dur = 10;
            VBAPProxy::Instance()->OnSetBAPClimateTimerDuration(dur);
        }
        char durBuf[64];
        FormatDurationMinutes(dur, durBuf, sizeof(durBuf));
        m_rows[3]->SetText(1, durBuf);
        m_rows[3]->SetTextColor(0xffffffffu, 0x73737373u);
    }
}

void VClimateTimerConfigPage::Start() {
    RefreshRows();
    VBasePage::Start();
}

void VClimateTimerConfigPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrTimerConfig);
}

// 0x002b57e0 VClimateTimerConfigPage::OnBtnDuration1Clicked
void VClimateTimerConfigPage::OnBtnDuration1Clicked() {
    if (IsBlocked()) return;
    VClimateTimerAdjustmentPage::SetSelectedTimer(1);
    VDisplayProxy::Instance()->PushPage(0x22);
}

// 0x002b57b0 VClimateTimerConfigPage::OnBtnDuration2Clicked
void VClimateTimerConfigPage::OnBtnDuration2Clicked() {
    if (IsBlocked()) return;
    VClimateTimerAdjustmentPage::SetSelectedTimer(2);
    VDisplayProxy::Instance()->PushPage(0x22);
}

// 0x002b5780 VClimateTimerConfigPage::OnBtnDuration3Clicked
void VClimateTimerConfigPage::OnBtnDuration3Clicked() {
    if (IsBlocked()) return;
    VClimateTimerAdjustmentPage::SetSelectedTimer(3);
    VDisplayProxy::Instance()->PushPage(0x22);
}

// 0x002b5760 VClimateTimerConfigPage::OnBtnDurationRunClicked
void VClimateTimerConfigPage::OnBtnDurationRunClicked() {
    if (IsBlocked()) return;
    VDisplayProxy::Instance()->PushPage(0x24);
}

// 0x002b54c8 VClimateTimerConfigPage::OnReceiveMsg
void VClimateTimerConfigPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x33 || sel == 0x34 || sel == 0x35 || sel == 0x4e) {
            RefreshRows();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}

// 0x002b3188 hmi_climate_timer_config_event_handler
unsigned VClimateTimerConfigPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    if (key == 7 || key == 8 || key == 6) {
        return hmi_wrapper_igdt_release_key(key) ? 1u : 0u;
    }
    return 0;
}
