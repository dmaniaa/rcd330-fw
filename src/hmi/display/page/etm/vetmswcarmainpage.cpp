// Stock source: display/page/etm/vetmswcarmainpage.cpp
#include "display/page/etm/vetmswcarmainpage.h"

#include <QtCore/QDate>
#include <QtCore/QTime>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmSwCarMain = 0x41;

uint32_t EtmCarThemeColor() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

void SetCarRow(StaticList* list, int row, const char* label, const QString& val) {
    if (!list) return;
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(list->GetItem(row))) {
        if (label) b->SetText(0, label);
        b->SetText(1, val.toLatin1().constData());
    }
}

} // namespace

// 0x0023d774 VETMSwCarMainPage::VETMSwCarMainPage
VETMSwCarMainPage::VETMSwCarMainPage()
    : m_speed_str(),
      m_cls_str(),
      m_cl15_str(),
      m_cl58_str(),
      m_cl58d_str(),
      m_cl58s_str(),
      m_light_sensor_str(),
      m_battery_str(),
      m_time_str(),
      m_date_str(),
      m_batt_ticks(0x19),
      m_list(0) {
    SetScreenId(kScrEtmSwCarMain);
    const uint32_t tint = EtmCarThemeColor();
    TintSoundItems(0x421022df, 3, tint);
    TintSoundItems(0x421022d5, 9, tint);

    if (IgdtTextItem* headline = ControlCreator::CreateText(this, kScrEtmSwCarMain, 0x451003b1)) {
        headline->SetText("Car", 0);
    }

    ControlCreator::CreateComposite(this, kScrEtmSwCarMain, 0x401010d1, 0, 0x3d, 800, 0x0c, 1);

    IgdtButton* back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10005cf,
                                      static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
            this, SLOT(OnBtnBackClicked(Item*,int32_t,int32_t,int32_t)));
    AddChild(back);

    ControlCreator::CreateComposite(this, kScrEtmSwCarMain, 0x401010cf, 0, 0x3f, 800, 0x19b, 3);
    Scrollbar* scroll = Scrollbar::CreateDefault();
    if (scroll) AddChild(scroll);

    IgdtTextItem* clamp_lbl = new IgdtTextItem(0x44100039u);
    IgdtButton* clamp_row = new IgdtButton(0x16, 0x83, 0x2ad, 0x47, 0x401010a4, 0, 0, 0,
                                           static_cast<ButtonBackground*>(0), clamp_lbl, 0, 0x401010a4);

    static const uint32_t kBtnTags[8] = {
        0x4010109e, 0x401010a5, 0x401010ab, 0x401010b1, 0x401010b7, 0x401010bd, 0x401010c3, 0x401010c9,
    };
    static const int32_t kBtnY[8] = {0x3f, 199, 0x10b, 0x14f, 0x193, 0x1d7, 0x21b, 0x25f};

    ItemContainer items;
    items.push_back(ControlCreator::CreateButton(kScrEtmSwCarMain, kBtnTags[0], 0x16, kBtnY[0], 0x2ad, 0x47, 1));
    items.push_back(clamp_row);
    for (int i = 1; i < 8; ++i) {
        items.push_back(ControlCreator::CreateButton(kScrEtmSwCarMain, kBtnTags[i], 0x16, kBtnY[i], 0x2ad, 0x47, 1));
    }

    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmSwCarMain, 0x401010d0, 0x16, 0x3f, 0x2ad, 0x47, 3);

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, scroll, 0x4010109d, 0x401010cf, 0x44, -3);
    AddChild(m_list);

    for (int i = 0; i < 9; ++i) {
        if (i == 1) continue;
        if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(i))) {
            b->SetTextColor(0xff1a1a1a, 0x66666666);
            b->SetCursor(cursor);
        }
    }
    if (cursor) cursor->SetVisibility(false);

    connect(this, SIGNAL(SigUpdateDisplayInfo()), this, SLOT(OnUpdateDisplayInfo()), Qt::QueuedConnection);
}

// 0x0023b9d4 VETMSwCarMainPage::~VETMSwCarMainPage
VETMSwCarMainPage::~VETMSwCarMainPage() {}

// 0x0023bd60 VETMSwCarMainPage::refresh_screen
void VETMSwCarMainPage::RefreshScreen() {
    if (!m_list) return;
    if (VPowerProxy::Instance()->GetPlatformType() == 2) {
        SetCarRow(m_list, 4, "CL_58d", m_cl58d_str);
        SetCarRow(m_list, 5, "CL_58s", m_cl58s_str);
        if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(6))) {
            b->SetText(0, "Battery State");
            hmi_wrapper_igdt_set_text_tabular_ascii(0x38c, m_battery_str.toUtf8().constData());
        }
        if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(7))) {
            b->SetText(0, "Time");
            hmi_wrapper_igdt_set_text_tabular_ascii(0x38e, m_time_str.toUtf8().constData());
        }
        SetCarRow(m_list, 8, "Date", m_date_str);
    } else {
        SetCarRow(m_list, 4, "CL_58", m_cl58_str);
        SetCarRow(m_list, 5, "Light sensor", m_light_sensor_str);
        SetCarRow(m_list, 6, "Time", m_time_str);
        SetCarRow(m_list, 7, "Battery State", m_battery_str);
    }
    SetCarRow(m_list, 0, 0, m_speed_str);
    SetCarRow(m_list, 2, 0, m_cls_str);
    SetCarRow(m_list, 3, 0, m_cl15_str);
}

// 0x0023cc20 VETMSwCarMainPage::updateDisplayInfo
void VETMSwCarMainPage::UpdateDisplayInfo() {
    VBAPProxy* bap = VBAPProxy::Instance();
    char buf[24] = {};
    EtmFormatCarSpeed(bap->GetVehicleSpeed(), buf);
    m_speed_str = QString::fromAscii(buf);
    m_cls_str = QString::fromAscii(bap->GetClS() ? "ON" : "OFF");
    m_cl15_str = QString::fromAscii(bap->GetCl15() ? "ON" : "OFF");

    const uint8_t platform = VPowerProxy::Instance()->GetPlatformType();
    if (platform == 1) {
        m_cl58_str = QString::number(bap->GetCl58());
        m_light_sensor_str = QString::number(bap->GetLightSensor());
    } else if (platform == 2) {
        m_cl58d_str = QString::number(bap->GetCl58d());
        m_cl58s_str = QString::number(bap->GetCl58s());
        m_date_str = QDate::currentDate().toString(QString::fromAscii("dd:MM:yyyy"));
    }

    EtmFormatCarBattery(VPowerProxy::Instance()->GetBatteryVoltage(), buf);
    m_battery_str = QString::fromAscii(buf);
    m_time_str = QTime::currentTime().toString(QString::fromAscii("hh:mm:ss"));
    RefreshScreen();
}

// 0x0023d5a4 VETMSwCarMainPage::init_screen
void VETMSwCarMainPage::InitScreen() {
    if (m_list) {
        if (VPowerProxy::Instance()->GetPlatformType() == 2) {
            m_list->RestoreItem(8, true);
        } else {
            m_list->RemoveItem(8, true);
        }
    }
    UpdateDisplayInfo();
}

// 0x0023d658 VETMSwCarMainPage::Start
void VETMSwCarMainPage::Start() {
    SetActive(true);
    InitScreen();
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    VBasePage::Start();
}

// VETMSwCarMainPage::Stop (outside Ghidra export: 0x0023bd48)
void VETMSwCarMainPage::Stop() {
    VBasePage::Stop();
}

// 0x0023d700 VETMSwCarMainPage::ReceiveMsg
void VETMSwCarMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0xa2 &&
        (msg.sub == 2 || msg.sub == 3 || msg.sub == 5)) {
        UpdateDisplayInfo();
    }
    if (msg.type == kDisplayMsgPower && msg.len >= 3 && msg.data[0] == 0x8b) {
        UpdateDisplayInfo();
    }
}

void VETMSwCarMainPage::OnUpdateDisplayInfo() {
    UpdateDisplayInfo();
}

void VETMSwCarMainPage::OnBtnBackClicked(Item* item, int32_t x, int32_t y, int32_t press_type) {
    (void)item;
    (void)x;
    (void)y;
    (void)press_type;
    VDisplayProxy::Instance()->RemovePage(kScrEtmSwCarMain);
}

// VETMSwCarMainPage::IgdtKeyHandler (stock handler outside Ghidra export)
unsigned VETMSwCarMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmSwCarMain, ev->code);
}
