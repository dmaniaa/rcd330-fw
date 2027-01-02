// Stock source: display/page/etm/vetmtunertimerinfo.cpp
#include "display/page/etm/vetmtunertimerinfo.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"

#include <string.h>

#include <QtCore/QString>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmTunerTimerInfo = 0x4c;

uint16_t Le16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | static_cast<uint16_t>(static_cast<uint16_t>(p[1]) << 8);
}

} // namespace

// 0x002236b0 VETMTunerTimerInfoPage::VETMTunerTimerInfoPage
VETMTunerTimerInfoPage::VETMTunerTimerInfoPage()
    : m_selected(-1),
      m_dirty(0),
      m_non_rds_sec(0),
      m_timer_speed_msec(0),
      m_n_speed_trigger(0),
      m_n_speed_mult_fm(0),
      m_n_speed_mult_am(0),
      m_cursor(0),
      m_list(0) {
    SetScreenId(kScrEtmTunerTimerInfo);
    memset(m_rows, 0, sizeof(m_rows));
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x421028fe, 12, tint);

    if (IgdtButton* back =
            ControlCreator::CreateButton(this, kScrEtmTunerTimerInfo, 0x401012e1, 0x2cf, 1, 0x3d, 0x3d, 1)) {
        connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnBackButton(Item*,int32_t,int32_t,int32_t)));
    }
    ControlCreator::CreateComposite(this, kScrEtmTunerTimerInfo, 0x401012e6, 0, 0x3d, 800, 0x0c, 1);

    static const uint32_t kRowTags[5] = {
        0x401012e9, 0x401012ef, 0x401012f5, 0x401012fb, 0x40101301
    };
    static const int32_t kRowY[5] = {0x3f, 0x83, 199, 0x10b, 0x14f};

    ItemContainer items;
    for (int i = 0; i < 5; ++i) {
        m_rows[i] = ControlCreator::CreateButton(kScrEtmTunerTimerInfo, kRowTags[i], 0x16, kRowY[i], 0x2f6, 0x47, 1);
        if (!m_rows[i]) continue;
        m_rows[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t0 = m_rows[i]->GetTextItem(0)) {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        if (IgdtTextItem* t1 = m_rows[i]->GetTextItem(1)) {
            t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        }
        connect(m_rows[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnListButton(Item*,int32_t,int32_t,int32_t)));
        items.push_back(m_rows[i]);
    }

    m_cursor =
        ControlCreator::CreateComposite(this, kScrEtmTunerTimerInfo, 0x401012e8, 0x16, 0x3f, 0x2f6, 0x47, 3);
    for (size_t i = 0; i < items.size(); ++i) {
        if (IgdtButton* b = dynamic_cast<IgdtButton*>(items[i])) b->SetCursor(m_cursor);
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x401012e7, 0, 0x44, -3);
    AddChild(m_list);
}

// 0x0022269c VETMTunerTimerInfoPage::~VETMTunerTimerInfoPage
VETMTunerTimerInfoPage::~VETMTunerTimerInfoPage() {}

// 0x0022272c VETMTunerTimerInfoPage::init_screen
void VETMTunerTimerInfoPage::InitScreen() {
    hmi_wrapper_igdt_set_text_qstring(0x41b, QString::fromAscii("AM/FM Timer"));
    static const char* const kLabels[5] = {
        "Non RDS detect (sec)",
        "Timer speed tune trigger (msec)",
        "n speed tune trigger",
        "n speed tune multipier FM",
        "n speed tune multipier AM",
    };
    const uint32_t vals[5] = {
        m_non_rds_sec,
        m_timer_speed_msec,
        m_n_speed_trigger,
        m_n_speed_mult_fm,
        m_n_speed_mult_am,
    };
    for (int i = 0; i < 5; ++i) {
        if (!m_rows[i]) continue;
        m_rows[i]->SetText(0, kLabels[i]);
        if (IgdtTextItem* t1 = m_rows[i]->GetTextItem(1)) t1->SetText(QString::number(vals[i]), 0);
    }
}

// 0x00222e88 VETMTunerTimerInfoPage::refresh_screen
void VETMTunerTimerInfoPage::RefreshScreen() {
    if (!m_dirty) return;
    const uint32_t vals[5] = {
        m_non_rds_sec,
        m_timer_speed_msec,
        m_n_speed_trigger,
        m_n_speed_mult_fm,
        m_n_speed_mult_am,
    };
    for (int i = 0; i < 5; ++i) {
        if (!m_rows[i]) continue;
        if (IgdtTextItem* t1 = m_rows[i]->GetTextItem(1)) t1->SetText(QString::number(vals[i]), 0);
    }
    m_dirty = 0;
}

// VETMTunerTimerInfoPage::Start (stock 0x00222e34, not exported by Ghidra)
void VETMTunerTimerInfoPage::Start() {
    SetActive(true);
    EtmSettingData s;
    memset(&s, 0, sizeof(s));
    VETMData::Instance()->GetEtmSettingData(&s);
    m_non_rds_sec = Le16(s.bytes + 18);
    m_timer_speed_msec = Le16(s.bytes + 20);
    m_n_speed_trigger = s.bytes[22];
    m_n_speed_mult_fm = s.bytes[23];
    m_n_speed_mult_am = s.bytes[24];
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    InitScreen();
    VBasePage::Start();
}

// 0x002234b4 VETMTunerTimerInfoPage::Resume
void VETMTunerTimerInfoPage::Resume() {
    VBasePage::Resume();
    EtmSettingData s;
    memset(&s, 0, sizeof(s));
    VETMData::Instance()->GetEtmSettingData(&s);
    m_non_rds_sec = Le16(s.bytes + 18);
    m_timer_speed_msec = Le16(s.bytes + 20);
    m_n_speed_trigger = s.bytes[22];
    m_n_speed_mult_fm = s.bytes[23];
    m_n_speed_mult_am = s.bytes[24];
    m_dirty = 1;
    RefreshScreen();
}

// 0x00223530 VETMTunerTimerInfoPage::SelectItem
void VETMTunerTimerInfoPage::UpdateValue(int index) {
    if (index < 0 || index > 4) return;
    VETMData::Instance()->SetAdjustValueType(index);
    VDisplayProxy::Instance()->PushPage(0x4b);
}

// 0x00223600 VETMTunerTimerInfoPage::OnBackButton
void VETMTunerTimerInfoPage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScrEtmTunerTimerInfo);
}

// 0x00223614 VETMTunerTimerInfoPage::OnListButton
void VETMTunerTimerInfoPage::OnListButton(Item* item, int32_t, int32_t, int32_t) {
    m_selected = -1;
    for (int i = 0; i < 5; ++i) {
        if (item == m_rows[i]) m_selected = i;
    }
    UpdateValue(m_selected);
}

// 0x002236a4..0x002236ac RRE handlers (forward to BasePage/StaticList)
void VETMTunerTimerInfoPage::RREUpHandler() {
    VBasePage::RREUpHandler();
}

void VETMTunerTimerInfoPage::RREDnHandler() {
    VBasePage::RREDnHandler();
}

void VETMTunerTimerInfoPage::RREPushHandler(int state) {
    VBasePage::RREPushHandler(state);
}

// 0x002225d0 VETMTunerTimerInfoPage::IgdtKeyHandler
unsigned VETMTunerTimerInfoPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmTunerTimerInfo, ev->code);
}
