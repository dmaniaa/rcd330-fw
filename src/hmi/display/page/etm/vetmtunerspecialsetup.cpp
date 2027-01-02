// Stock source: display/page/etm/vetmtunerspecialsetup.cpp
#include "display/page/etm/vetmtunerspecialsetup.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"

#include <string.h>

#include <QtCore/QString>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmTunerSpecialSetup = 0x4a;

uint16_t Le16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | static_cast<uint16_t>(static_cast<uint16_t>(p[1]) << 8);
}

void ApplyGlow0(IgdtButton* btn) {
    if (!btn) return;
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

void SetRowValue(IgdtButton* row, const QString& text) {
    if (!row) return;
    if (IgdtTextItem* t1 = row->GetTextItem(1)) t1->SetText(text, 0);
}

void SetArrowStates(IgdtButton* left, IgdtButton* right, bool left_disabled, bool right_disabled) {
    if (left) left->SetState(left_disabled ? 2 : 0);
    if (right) right->SetState(right_disabled ? 2 : 0);
}

} // namespace

// 0x0021b628 VETMTunerSpecialSetupPage::VETMTunerSpecialSetupPage
VETMTunerSpecialSetupPage::VETMTunerSpecialSetupPage()
    : m_if_auto(0),
      m_measure(0),
      m_ch_eq(0),
      m_refresh_pending(0),
      m_if_bw(0),
      m_hc_static(0),
      m_hc_dynamic(0),
      m_ms_transition(0),
      m_soft_mute(0),
      m_off_station(0),
      m_limiter(0),
      m_agc_mapped(0),
      m_ms_blending(0),
      m_q_in(0),
      m_q_out(0),
      m_am_accept(0),
      m_noise_blanker(0),
      m_deemph(0),
      m_off_station_idx(0),
      m_agc_raw(0),
      m_cursor(0),
      m_scrollbar(0),
      m_list(0),
      m_if_auto_btn(0),
      m_measure_btn(0),
      m_ch_eq_btn(0),
      m_timer_btn(0) {
    SetScreenId(kScrEtmTunerSpecialSetup);
    memset(m_agc_map, 0, sizeof(m_agc_map));
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x421024fb, 3, tint);
    TintSoundItems(0x421028a0, 9, tint);

    if (IgdtButton* back =
            ControlCreator::CreateButton(this, kScrEtmTunerSpecialSetup, 0x40101208, 0x2cf, 1, 0x3d, 0x3d, 1)) {
        connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnBackButton(Item*,int32_t,int32_t,int32_t)));
    }
    ControlCreator::CreateComposite(this, kScrEtmTunerSpecialSetup, 0x4010120d, 0, 0x3d, 800, 0x0c, 1);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpecialSetup, 0x401012cc, 0, 0x3f, 800, 0x19b, 3);

    ItemContainer items;

    m_if_auto_btn = ControlCreator::CreateSelectButton(kScrEtmTunerSpecialSetup, 0x4010120f,
                                                       0x16, 0x3f, 0x2f6, 0x47, 1);
    if (m_if_auto_btn) {
        m_if_auto_btn->SetText(0, "IF Bandwith selection");
        m_if_auto_btn->SetTextColor(0xff1a1a1a, 0x66666666);
        ApplyGlow0(m_if_auto_btn);
        connect(m_if_auto_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnListButton(Item*,int32_t,int32_t,int32_t)));
        m_rows.push_back(m_if_auto_btn);
        items.push_back(m_if_auto_btn);
    }

    m_measure_btn = ControlCreator::CreateSelectButton(kScrEtmTunerSpecialSetup, 0x40101214,
                                                       0x16, 0x83, 0x2f6, 0x47, 1);
    if (m_measure_btn) {
        m_measure_btn->SetTextColor(0xff1a1a1a, 0x66666666);
        ApplyGlow0(m_measure_btn);
        connect(m_measure_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnListButton(Item*,int32_t,int32_t,int32_t)));
        m_rows.push_back(m_measure_btn);
        items.push_back(m_measure_btn);
    }

    static const uint32_t kParamRowTags[13] = {
        0x40101219, 0x40101225, 0x40101231, 0x4010123d, 0x40101249, 0x40101255, 0x40101261,
        0x4010126d, 0x40101279, 0x40101285, 0x40101291, 0x4010129d, 0x401012a9,
    };
    for (int i = 0; i < 13; ++i) {
        const int32_t y = 199 + i * 0x44;
        IgdtButton* row = ControlCreator::CreateButton(kScrEtmTunerSpecialSetup, kParamRowTags[i],
                                                       0x16, y, 0x2f6, 0x47, 1);
        if (row) {
            row->SetTextColor(0xff1a1a1a, 0x66666666);
            m_rows.push_back(row);
            items.push_back(row);
        }
    }

    m_ch_eq_btn = ControlCreator::CreateSelectButton(kScrEtmTunerSpecialSetup, 0x401012b5,
                                                     0x16, 0x43b, 0x2f6, 0x47, 1);
    if (m_ch_eq_btn) {
        m_ch_eq_btn->SetTextColor(0xff1a1a1a, 0x66666666);
        ApplyGlow0(m_ch_eq_btn);
        connect(m_ch_eq_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnListButton(Item*,int32_t,int32_t,int32_t)));
        m_rows.push_back(m_ch_eq_btn);
        items.push_back(m_ch_eq_btn);
    }

    IgdtButton* deemph_row = ControlCreator::CreateButton(kScrEtmTunerSpecialSetup, 0x401012ba,
                                                          0x16, 0x47f, 0x2f6, 0x47, 1);
    if (deemph_row) {
        deemph_row->SetTextColor(0xff1a1a1a, 0x66666666);
        m_rows.push_back(deemph_row);
        items.push_back(deemph_row);
    }

    m_timer_btn = ControlCreator::CreateButton(kScrEtmTunerSpecialSetup, 0x401012c6,
                                               0x16, 0x4c3, 0x2f6, 0x47, 1);
    if (m_timer_btn) {
        m_timer_btn->SetTextColor(0xff1a1a1a, 0x66666666);
        ApplyGlow0(m_timer_btn);
        connect(m_timer_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnListButton(Item*,int32_t,int32_t,int32_t)));
        m_rows.push_back(m_timer_btn);
        items.push_back(m_timer_btn);
    }

    m_cursor =
        ControlCreator::CreateComposite(this, kScrEtmTunerSpecialSetup, 0x401012cd, 0x16, 0x3f, 0x2f6, 0x47, 3);
    for (size_t i = 0; i < items.size(); ++i) {
        if (IgdtButton* b = dynamic_cast<IgdtButton*>(items[i])) b->SetCursor(m_cursor);
    }

    m_scrollbar = Scrollbar::CreateDefault();
    if (m_scrollbar) AddChild(m_scrollbar);

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, m_scrollbar, 0x4010120e, 0x401012cc, 0x44, -3);
    AddChild(m_list);

    static const uint32_t kArrowLeftTags[14] = {
        0x4010121f, 0x4010122b, 0x40101237, 0x40101243, 0x4010124f, 0x4010125b, 0x40101267,
        0x40101273, 0x4010127f, 0x4010128b, 0x40101297, 0x401012a3, 0x401012af, 0x401012c0,
    };
    static const uint32_t kArrowRightTags[14] = {
        0x40101222, 0x4010122e, 0x4010123a, 0x40101246, 0x40101252, 0x4010125e, 0x4010126a,
        0x40101276, 0x40101282, 0x4010128e, 0x4010129a, 0x401012a6, 0x401012b2, 0x401012c3,
    };
    static const int32_t kArrowY[14] = {
        199, 0x10b, 0x14f, 0x193, 0x1d7, 0x21b, 0x25f,
        0x2a3, 0x2e7, 0x32b, 0x36f, 0x3b3, 0x3f7, 0x47f,
    };
    for (int i = 0; i < 14; ++i) {
        IgdtButton* left = ControlCreator::CreateButton(this, kScrEtmTunerSpecialSetup, kArrowLeftTags[i],
                                                        0x1d1, kArrowY[i], 0x47, 0x47, 3);
        IgdtButton* right = ControlCreator::CreateButton(this, kScrEtmTunerSpecialSetup, kArrowRightTags[i],
                                                         0x27c, kArrowY[i], 0x47, 0x47, 3);
        if (left) {
            left->SetTextColor(0xff1a1a1a, 0x66666666);
            connect(left, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                    SLOT(OnLeftButton(Item*,int32_t,int32_t,int32_t)));
        }
        if (right) {
            right->SetTextColor(0xff1a1a1a, 0x66666666);
            connect(right, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                    SLOT(OnRightButton(Item*,int32_t,int32_t,int32_t)));
        }
        m_left_btns.push_back(left);
        m_right_btns.push_back(right);
    }
}

// 0x0021b35c VETMTunerSpecialSetupPage::~VETMTunerSpecialSetupPage
VETMTunerSpecialSetupPage::~VETMTunerSpecialSetupPage() {}

// 0x002204c0 VETMTunerSpecialSetupPage::init_screen
void VETMTunerSpecialSetupPage::InitScreen() {
    if (VETMData::Instance()->GetRadioMonitorType() == 1) {
        m_agc_map[0] = 0x5c;
        m_agc_map[1] = 0x59;
        m_agc_map[2] = 0x56;
        m_agc_map[3] = 0x53;
    } else {
        m_agc_map[0] = 0x61;
        m_agc_map[1] = 0x5e;
        m_agc_map[2] = 0x5b;
        m_agc_map[3] = 0x58;
    }
    UpdateSpecialSettingInfo();
    hmi_wrapper_igdt_set_text_qstring(0x3f7, QString::fromAscii("AM / FM Setup"));

    if (m_if_auto_btn) m_if_auto_btn->SetText(0, "IF Bandwidth Auto");
    if (m_measure_btn) m_measure_btn->SetText(0, "Measurement Mode");
    static const char* const kLabels[15] = {
        "IF Bandwidth selection",
        "High-Cut static",
        "High-Cut dynamic",
        "Soft mute",
        "Off station noise",
        "-3db Limiter starting point",
        "AGC starting point",
        "Mono/Stereo transition",
        "Mono/Stereo Blending timing",
        "Q-Level List in",
        "Q-Level List out",
        "AM acceptance level",
        "Noise blanker",
        "Channel EQ",
        "Set de-emphasis",
    };
    for (int i = 0; i < 15; ++i) {
        if (static_cast<size_t>(i + 2) < m_rows.size() && m_rows[i + 2]) {
            m_rows[i + 2]->SetText(0, kLabels[i]);
        }
    }
    if (m_timer_btn) m_timer_btn->SetText(0, "Timer");

    if (m_if_auto_btn) m_if_auto_btn->SetSelectIndex(m_if_auto ? 1 : 0);
    if (m_measure_btn) m_measure_btn->SetSelectIndex(m_measure ? 1 : 0);
    if (m_ch_eq_btn) m_ch_eq_btn->SetSelectIndex(m_ch_eq ? 1 : 0);
    for (size_t i = 0; i < m_left_btns.size() && i < m_right_btns.size(); ++i) {
        SetArrowStates(m_left_btns[i], m_right_btns[i], false, false);
    }
    RefreshScreen();
}

// 0x00220324 VETMTunerSpecialSetupPage::updateSpecialSettingInfo
void VETMTunerSpecialSetupPage::UpdateSpecialSettingInfo() {
    EtmSettingData s;
    memset(&s, 0, sizeof(s));
    VETMData::Instance()->GetEtmSettingData(&s);

    m_if_auto = s.bytes[0] != 0 ? 1 : 0;
    m_measure = VDisplayProxy::Instance()->GetMeasurementMode() ? 1 : 0;
    m_ch_eq = s.bytes[16] == 1 ? 1 : 0;
    m_if_bw = s.bytes[1];
    m_hc_static = s.bytes[2];
    m_hc_dynamic = s.bytes[3];
    m_soft_mute = s.bytes[4];
    m_off_station = static_cast<int8_t>(s.bytes[5]);
    m_limiter = s.bytes[6];
    m_agc_raw = s.bytes[7];
    m_agc_mapped = (m_agc_raw < 4) ? m_agc_map[m_agc_raw] : 0;
    m_ms_transition = s.bytes[8];
    m_ms_blending = Le16(s.bytes + 10);
    m_q_in = s.bytes[12];
    m_q_out = s.bytes[13];
    m_am_accept = s.bytes[14];
    m_noise_blanker = s.bytes[15];
    m_deemph = s.bytes[17];
    if (s.bytes[3] <= 10) m_off_station_idx = s.bytes[3];

    m_refresh_pending = 1;
    RefreshScreen();
}

// 0x0021d850 VETMTunerSpecialSetupPage::refresh_screen
void VETMTunerSpecialSetupPage::RefreshScreen() {
    if (!m_refresh_pending || m_rows.size() < 18 || m_left_btns.size() < 14 || m_right_btns.size() < 14) {
        return;
    }
    if (m_if_auto_btn) m_if_auto_btn->SetSelectIndex(m_if_auto ? 1 : 0);
    SetArrowStates(m_left_btns[0], m_right_btns[0], m_if_auto != 0 || m_if_bw < 2,
                   m_if_auto != 0 || m_if_bw > 14);
    SetRowValue(m_rows[2], QString::number(m_if_bw));

    SetArrowStates(m_left_btns[1], m_right_btns[1], m_hc_static >= 12, m_hc_static == 0);
    SetRowValue(m_rows[3], m_hc_static != 0 ? (QString::fromAscii("-") + QString::number(m_hc_static))
                                            : QString::number(0));

    SetArrowStates(m_left_btns[2], m_right_btns[2], m_off_station_idx == 0, m_off_station_idx >= 10);
    SetRowValue(m_rows[4], QString::number(m_hc_dynamic));

    SetArrowStates(m_left_btns[3], m_right_btns[3], m_soft_mute == 0, m_soft_mute >= 20);
    SetRowValue(m_rows[5], QString::number(m_soft_mute));

    SetArrowStates(m_left_btns[4], m_right_btns[4], m_off_station <= -40, m_off_station >= -10);
    SetRowValue(m_rows[6], QString::number(static_cast<int>(m_off_station)));

    SetArrowStates(m_left_btns[5], m_right_btns[5], m_limiter < 7, m_limiter >= 20);
    SetRowValue(m_rows[7], QString::number(m_limiter));

    SetArrowStates(m_left_btns[6], m_right_btns[6], m_agc_raw < 0x51, m_agc_raw >= 0x6e);
    SetRowValue(m_rows[8], QString::number(m_agc_raw));

    SetArrowStates(m_left_btns[7], m_right_btns[7], m_ms_transition < 0x15, m_ms_transition >= 0x28);
    SetRowValue(m_rows[9], QString::number(m_ms_transition));

    SetArrowStates(m_left_btns[8], m_right_btns[8], m_ms_blending < 6, m_ms_blending >= 30);
    SetRowValue(m_rows[10], QString::number(m_ms_blending));

    SetArrowStates(m_left_btns[9], m_right_btns[9], m_q_in < 0x33, m_q_in >= 0x50);
    SetRowValue(m_rows[11], QString::number(m_q_in));

    SetArrowStates(m_left_btns[10], m_right_btns[10], m_q_out < 0x15, m_q_out >= 0x3c);
    SetRowValue(m_rows[12], QString::number(m_q_out));

    SetArrowStates(m_left_btns[11], m_right_btns[11], m_am_accept < 7, m_am_accept >= 0x20);
    SetRowValue(m_rows[13], QString::number(m_am_accept));

    SetArrowStates(m_left_btns[12], m_right_btns[12], m_noise_blanker == 0, m_noise_blanker >= 100);
    SetRowValue(m_rows[14], QString::number(m_noise_blanker));

    if (m_ch_eq_btn) m_ch_eq_btn->SetSelectIndex(m_ch_eq ? 1 : 0);

    SetArrowStates(m_left_btns[13], m_right_btns[13], m_deemph < 0x33, m_deemph >= 0x4b);
    SetRowValue(m_rows[16], QString::number(m_deemph));

    if (m_measure_btn) m_measure_btn->SetSelectIndex(m_measure ? 1 : 0);
    m_refresh_pending = 0;
}

// 0x00222504 VETMTunerSpecialSetupPage::Start
void VETMTunerSpecialSetupPage::Start() {
    SetActive(true);
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    InitScreen();
    VBasePage::Start();
}

// 0x0022045c VETMTunerSpecialSetupPage::ReceiveMsg
void VETMTunerSpecialSetupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgVmf || msg.grp != 0x6f || msg.sub != 0 || msg.len < 3) return;
    if (msg.data[0] != 0x3c) return;
    EtmSettingData s;
    memset(&s, 0, sizeof(s));
    size_t copy_len = msg.len - 3u;
    if (copy_len > sizeof(s.bytes)) copy_len = sizeof(s.bytes);
    memcpy(s.bytes, msg.data + 1, copy_len);
    VETMData::Instance()->SetEtmSettingData(&s);
    if (IsActive()) UpdateSpecialSettingInfo();
}

// 0x0021ae10 VETMTunerSpecialSetupPage::AdjustParam: OnLeftButton (OnRightButton at 0x0021aff8)
void VETMTunerSpecialSetupPage::AdjustParam(int param_id, bool inc) {
    EtmSettingData s;
    memset(&s, 0, sizeof(s));
    VETMData::Instance()->GetEtmSettingData(&s);
    if (!EtmSpecialSetupStep(s.bytes, param_id, inc, &m_off_station_idx)) return;
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    amfm->OnSendItem32Opera(s.bytes, 0x1a);
    amfm->OnBandQuery31Opera();
}

// 0x0021b1f0 VETMTunerSpecialSetupPage::OnBackButton
void VETMTunerSpecialSetupPage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScrEtmTunerSpecialSetup);
}

// 0x0021b204 VETMTunerSpecialSetupPage::OnListButton
void VETMTunerSpecialSetupPage::OnListButton(Item* item, int32_t, int32_t, int32_t) {
    EtmSettingData s;
    memset(&s, 0, sizeof(s));
    VETMData::Instance()->GetEtmSettingData(&s);

    if (item == m_if_auto_btn) {
        s.bytes[0] ^= 1u;
        VAMFMProxy* amfm = VAMFMProxy::Instance();
        amfm->OnSendItem32Opera(s.bytes, 0x1a);
        amfm->OnBandQuery31Opera();
        if (m_if_auto_btn) m_if_auto_btn->SetSelectIndex(m_if_auto ? 1 : 0);
    } else if (item == m_measure_btn) {
        m_measure ^= 1u;
        VDisplayProxy::Instance()->SetMeasurementMode(m_measure != 0);
        if (m_measure_btn) m_measure_btn->SetSelectIndex(m_measure ? 1 : 0);
    } else if (item == m_ch_eq_btn) {
        m_ch_eq ^= 1u;
        s.bytes[16] = m_ch_eq;
        VAMFMProxy::Instance()->OnSendItem32Opera(s.bytes, 0x1a);
        if (m_ch_eq_btn) m_ch_eq_btn->SetSelectIndex(m_ch_eq ? 1 : 0);
    } else if (item == m_timer_btn) {
        VDisplayProxy::Instance()->PushPage(0x4c);
    }
}

// 0x0021b4a0 VETMTunerSpecialSetupPage::OnLeftButton
void VETMTunerSpecialSetupPage::OnLeftButton(Item* item, int32_t, int32_t, int32_t) {
    for (size_t i = 0; i < m_left_btns.size(); ++i) {
        if (item == m_left_btns[i]) {
            AdjustParam(static_cast<int>(i) + 1, false);
            return;
        }
    }
}

// 0x0021b564 VETMTunerSpecialSetupPage::OnRightButton
void VETMTunerSpecialSetupPage::OnRightButton(Item* item, int32_t, int32_t, int32_t) {
    for (size_t i = 0; i < m_right_btns.size(); ++i) {
        if (item == m_right_btns[i]) {
            AdjustParam(static_cast<int>(i) + 1, true);
            return;
        }
    }
}

// 0x0021b340..0x0021b348 RRE handlers
void VETMTunerSpecialSetupPage::RREUpHandler() {
    VBasePage::RREUpHandler();
}

void VETMTunerSpecialSetupPage::RREDnHandler() {
    VBasePage::RREDnHandler();
}

void VETMTunerSpecialSetupPage::RREPushHandler(int state) {
    VBasePage::RREPushHandler(state);
}

// 0x0021acf4 VETMTunerSpecialSetupPage::IgdtKeyHandler
unsigned VETMTunerSpecialSetupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmTunerSpecialSetup, ev->code);
}
