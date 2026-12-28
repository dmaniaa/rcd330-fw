// Stock source: display/page/car/vcar_service_interval.cpp
#include "display/page/car/vcar_service_interval.h"

#include <stdio.h>
#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/igdt/igdt_strings.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarService = 0x16;

void AsciiToWchar(const char* src, IgdtWchar* dst, unsigned max_len) {
    unsigned i = 0;
    for (; src && src[i] && i + 1 < max_len; ++i) {
        dst[i] = static_cast<IgdtWchar>(static_cast<unsigned char>(src[i]));
    }
    dst[i] = 0;
}

void FormatDistanceUnit(uint8_t unit, IgdtWchar* out, unsigned max_len) {
    const int lang = hmi_wrapper_igdt_get_lang();
    const char* s = "km";
    if (unit == 0) {
        if (lang == 1) s = "\xe5\x85\xac\xe9\x87\x8c";       // 公里
        else if (lang == 3) s = "\xd0\xba\xd0\xbc";          // км
        else s = "km";
    } else {
        if (lang == 1) s = "\xe8\x8b\xb1\xe9\x87\x8c";       // 英里
        else if (lang == 3) s = "\xd0\xbc\xd0\xb8\xd0\xbb\xd1\x8c"; // миль
        else s = "miles";
    }
    IgdtUtf8ToUtf32(s, out, max_len);
}

void SetCollapsedFormattedText(unsigned text_id, uint32_t str_id, const IgdtWchar* a1,
                               const IgdtWchar* a2, const IgdtWchar* a3) {
    IgdtWchar raw[256];
    hmi_wrapper_igdt_format_localized(raw, str_id, a1, a2, a3);
    IgdtWchar clean[256];
    unsigned out = 0;
    for (unsigned i = 0; raw[i] != 0 && out < 255; ++i) {
        if (raw[i] == ' ' && raw[i + 1] == ' ') continue;
        clean[out++] = raw[i];
    }
    clean[out] = 0;
    hmi_wrapper_igdt_set_text_wstr(text_id, clean);
}

// Shared formatter for Stock 0x00288f28 (Inspection) and 0x0028b470 (Oil).
void FormatServiceEntry(unsigned text_id, const CarStatus::Service& dist, const CarStatus::Service& days,
                        uint32_t str_due_1d, uint32_t str_due_nd,
                        uint32_t str_in_1d, uint32_t str_in_nd, uint32_t str_now) {
    char num[24];
    IgdtWchar w_dist[48] = {};
    IgdtWchar w_unit[24] = {};
    IgdtWchar w_days[24] = {};
    IgdtWchar w_dash[8] = {'-', '-', '-', 0};

    if (dist.status == 3 || days.status == 3) {
        // Overdue
        if (dist.status == 3 && days.status == 3) {
            snprintf(num, sizeof(num), "%u", static_cast<unsigned>(dist.value));
            AsciiToWchar(num, w_dist, 48);
            FormatDistanceUnit(dist.unit, w_unit, 24);
            snprintf(num, sizeof(num), "%u", static_cast<unsigned>(days.value));
            AsciiToWchar(num, w_days, 24);
            SetCollapsedFormattedText(text_id, days.value < 2 ? str_due_1d : str_due_nd, w_dist, w_unit, w_days);
        } else if (dist.status == 3) {
            snprintf(num, sizeof(num), "%u", static_cast<unsigned>(dist.value));
            AsciiToWchar(num, w_dist, 48);
            FormatDistanceUnit(dist.unit, w_unit, 24);
            SetCollapsedFormattedText(text_id, str_due_1d, w_dist, w_unit, w_dash);
        } else {
            snprintf(num, sizeof(num), "%u", static_cast<unsigned>(days.value));
            AsciiToWchar(num, w_days, 24);
            SetCollapsedFormattedText(text_id, days.value < 2 ? str_due_1d : str_due_nd, w_dash, 0, w_days);
        }
        return;
    }

    if (dist.status == 2 || days.status == 2) {
        // Due in X km / Y days
        IgdtWchar w_dist_with_unit[72] = {};
        if (dist.status == 2) {
            snprintf(num, sizeof(num), "%u", static_cast<unsigned>(dist.value));
            AsciiToWchar(num, w_dist, 48);
            FormatDistanceUnit(dist.unit, w_unit, 24);
            unsigned pos = 0;
            for (unsigned i = 0; w_dist[i] && pos < 70; ++i) w_dist_with_unit[pos++] = w_dist[i];
            if (pos < 70) w_dist_with_unit[pos++] = ' ';
            for (unsigned i = 0; w_unit[i] && pos < 70; ++i) w_dist_with_unit[pos++] = w_unit[i];
            w_dist_with_unit[pos] = 0;
        } else {
            AsciiToWchar("---", w_dist_with_unit, 72);
        }
        if (days.status == 2) {
            snprintf(num, sizeof(num), "%u", static_cast<unsigned>(days.value));
            AsciiToWchar(num, w_days, 24);
            SetCollapsedFormattedText(text_id, days.value < 2 ? str_in_1d : str_in_nd, w_dist_with_unit, 0, w_days);
        } else {
            SetCollapsedFormattedText(text_id, str_in_1d, w_dist_with_unit, 0, w_dash);
        }
        return;
    }

    SetCollapsedFormattedText(text_id, str_now, 0, 0, 0);
}

} // namespace

// 0x0028e22c VCarServiceIntervalPage::VCarServiceIntervalPage
VCarServiceIntervalPage::VCarServiceIntervalPage()
    : m_btn_back(0), m_show_inspect(true), m_show_oil(true) {
    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    hmi_wrapper_igdt_set_color(0x42101443, accent);
    hmi_wrapper_igdt_set_color(0x42101444, accent);
    hmi_wrapper_igdt_set_color(0x42101445, accent);

    ControlCreator::CreateCompositeBackground(this, kScrCarService, 0x40100a33, 2, 0x3f, 0x31e, 0x19f, 3);
    ItemContainer line_parts;
    line_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 0x0c, 0x42101443, 0));
    line_parts.push_back(new IgdtImageItem(0, 0x3d, 0x0e, 0x0c, 0x42101444, 0));
    line_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 0x0c, 0x42101445, 0));
    CompositeBackground* line = new CompositeBackground(0, 0x3d, 800, 0x0c, 0, 0, 1, line_parts, 0x40100a32);
    AddChild(line);

    IgdtTextItem* const no_text = 0;
    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000391, 0, no_text, 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    InitScreen();
}

VCarServiceIntervalPage::~VCarServiceIntervalPage() {}

void VCarServiceIntervalPage::Start() {
    InitScreen();
    VBasePage::Start();
}

void VCarServiceIntervalPage::Resume() {
    VBasePage::Resume();
    InitScreen();
}

// 0x0028e0e4 VCarServiceIntervalPage::init_screen
void VCarServiceIntervalPage::InitScreen() {
    hmi_wrapper_igdt_set_text_id(0x22d, 0xaa03);
    hmi_wrapper_igdt_set_text_id(0x22e, 0xaa12);
    hmi_wrapper_igdt_set_text_id(0x230, 0x9f87);
    hmi_wrapper_igdt_set_text_id(0x232, 0x9e0f);
    UpdateInfo();
    UpdateVin();
}

// 0x00288d98 VCarServiceIntervalPage::UpdateVin
void VCarServiceIntervalPage::UpdateVin() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.vin[0] == '\0') {
        hmi_wrapper_igdt_set_text_utf8(0x22f, "---");
    } else {
        hmi_wrapper_igdt_set_text_utf8(0x22f, car.vin);
    }
}

// 0x0028db7c VCarServiceIntervalPage::updateinfo
void VCarServiceIntervalPage::UpdateInfo() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_show_inspect = car.fsg[0x21].status != 0 && car.fsg[0x20].status != 0;
    m_show_oil = car.fsg[0x1f].status != 0 && car.fsg[0x1e].status != 0;

    if (m_show_inspect && m_show_oil) {
        hmi_wrapper_igdt_set_text_id(0x230, 0x9f87);
        hmi_wrapper_igdt_set_text_id(0x232, 0x9e0f);
        UpdateInspectInfo();
        UpdateOilInfo();
    } else if (m_show_inspect) {
        hmi_wrapper_igdt_set_text_id(0x230, 0x9f87);
        UpdateInspectInfo();
        hmi_wrapper_igdt_set_text_utf8(0x232, "");
        hmi_wrapper_igdt_set_text_utf8(0x233, "");
    } else if (m_show_oil) {
        hmi_wrapper_igdt_set_text_utf8(0x232, "");
        hmi_wrapper_igdt_set_text_utf8(0x233, "");
        hmi_wrapper_igdt_set_text_id(0x230, 0x9e0f);
        UpdateOilInfo();
    } else {
        hmi_wrapper_igdt_set_text_utf8(0x230, "");
        hmi_wrapper_igdt_set_text_utf8(0x231, "");
        hmi_wrapper_igdt_set_text_utf8(0x232, "");
        hmi_wrapper_igdt_set_text_utf8(0x233, "");
    }
}

// 0x00288f28 VCarServiceIntervalPage::UpdateInspectInfo
void VCarServiceIntervalPage::UpdateInspectInfo() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const bool all_empty =
        car.service[0].status <= 1 && car.service[1].status <= 1 &&
        car.service[2].status <= 1 && car.service[3].status <= 1;
    if (all_empty) {
        hmi_wrapper_igdt_set_text_id(0x231, 0x9ee6);
        return;
    }
    FormatServiceEntry(0x231, car.service[0], car.service[1],
                       0x9ed7, 0x9ec8, 0x9eb9, 0x9eaa, 0x9e9b);
}

// 0x0028b470 VCarServiceIntervalPage::UpdateOilInfo
void VCarServiceIntervalPage::UpdateOilInfo() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const unsigned target_id = m_show_inspect ? 0x233 : 0x231;
    const bool all_empty =
        car.service[0].status <= 1 && car.service[1].status <= 1 &&
        car.service[2].status <= 1 && car.service[3].status <= 1;
    if (all_empty) {
        if (m_show_oil) hmi_wrapper_igdt_set_text_id(target_id, 0x9ee6);
        return;
    }
    FormatServiceEntry(target_id, car.service[2], car.service[3],
                       0x9dad, 0x9d32, 0x9cdb, 0x9c6b, 0x9c30);
}

void VCarServiceIntervalPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarService);
}

// 0x0028e164 VCarServiceIntervalPage::ReceiveMsg
void VCarServiceIntervalPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && msg.grp == 0x0c && msg.sub == 4) {
        if (VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
            VDisplayProxy::Instance()->RemovePage(kScrCarService);
            return;
        }
    } else if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 3) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x0a || (sel >= 0x1b && sel <= 0x1e)) {
            UpdateInfo();
        }
    } else if (msg.type == kDisplayMsgBap && msg.grp == 0xa2 && msg.sub == 7) {
        UpdateVin();
    }
    VBasePage::OnReceiveMsg(msg);
}

unsigned VCarServiceIntervalPage::IgdtKeyHandler(const IgdtKeyEvent*) {
    return 0;
}
