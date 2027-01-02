// Stock source: display/page/etm/vetmswtelmainpage.cpp
#include "display/page/etm/vetmswtelmainpage.h"

#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/listelem.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmSwTelMain = 0x45;

uint32_t EtmTelThemeColor() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

void SetTelRow(StaticList* list, int row, int slot, const QString& val) {
    if (!list) return;
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(list->GetItem(row))) {
        b->SetText(slot, val.toUtf8().constData());
    }
}

void SetTelRow(StaticList* list, int row, int slot, const char* val) {
    if (!list) return;
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(list->GetItem(row))) {
        b->SetText(slot, val);
    }
}

} // namespace

// 0x0022da50 VETMSwTelMainPage::VETMSwTelMainPage
VETMSwTelMainPage::VETMSwTelMainPage()
    : m_list(0),
      m_back(0),
      m_scroll(0),
      m_bt_status(),
      m_mic_count(0),
      m_dev_name(),
      m_profile_count(0),
      m_battery(0),
      m_operator(),
      m_call1(),
      m_call2() {
    SetScreenId(kScrEtmSwTelMain);
    const uint32_t tint = EtmTelThemeColor();
    TintSoundItems(0x42102431, 3, tint);
    TintSoundItems(0x42102427, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmSwTelMain, 0x4010119a, 0, 0x3d, 800, 0x0c, 1);

    m_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000619,
                            static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_back);

    ControlCreator::CreateComposite(this, kScrEtmSwTelMain, 0x40101198, 0, 0x3f, 800, 0x19b, 3);
    m_scroll = Scrollbar::CreateDefault();
    if (m_scroll) AddChild(m_scroll);

    IgdtTextItem* mic_lbl = new IgdtTextItem(0x16, 199, 0x2ad, 0x47, 0x44100042u, 0, 0, 0, 0, 0, 0x40101179u);
    AddChild(mic_lbl);

    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmSwTelMain, 0x40101199, 0x16, 0x3f, 0x2ad, 0x47, 3);

    static const uint32_t kBtnTags[7] = {
        0x4010116d, 0x40101173, 0x4010117a, 0x40101180, 0x40101186, 0x4010118c, 0x40101192,
    };
    static const int32_t kBtnY[7] = {0x3f, 0x83, 0x10b, 0x14f, 0x193, 0x1d7, 0x21b};

    ItemContainer items;
    IgdtButton* buttons[7] = {};
    for (int i = 0; i < 7; ++i) {
        buttons[i] = ControlCreator::CreateButton(kScrEtmSwTelMain, kBtnTags[i], 0x16, kBtnY[i], 0x2ad, 0x47, 1);
        if (buttons[i]) {
            buttons[i]->SetCursor(cursor);
            buttons[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        }
    }
    items.push_back(buttons[0]);
    items.push_back(buttons[1]);
    items.push_back(new ListElem(mic_lbl, 10));
    for (int i = 2; i < 7; ++i) {
        items.push_back(buttons[i]);
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, m_scroll, 0x4010116c, 0x40101198, 0x44, -3);
    AddChild(m_list);
}

// 0x0022c1a8 VETMSwTelMainPage::~VETMSwTelMainPage
VETMSwTelMainPage::~VETMSwTelMainPage() {}

// 0x0022c3bc VETMSwTelMainPage::refresh_screen
void VETMSwTelMainPage::RefreshScreen() {
    SetTelRow(m_list, 0, 1, m_bt_status);
    SetTelRow(m_list, 1, 1, QString::number(m_mic_count));
    SetTelRow(m_list, 3, 1, m_dev_name);
    if (m_profile_count == 0xff) SetTelRow(m_list, 4, 1, "");
    else SetTelRow(m_list, 4, 1, QString::number(m_profile_count));
    if (m_battery == 0xff) SetTelRow(m_list, 5, 1, "");
    else SetTelRow(m_list, 5, 1, QString::number(m_battery));
    SetTelRow(m_list, 6, 1, m_operator);
    SetTelRow(m_list, 7, 1, m_call1);
    SetTelRow(m_list, 7, 2, m_call2);
}

// 0x0022ce84 VETMSwTelMainPage::updateDisplayInfo
void VETMSwTelMainPage::UpdateDisplayInfo() {
    VBTProxy* bt = VBTProxy::Instance();
    const bool powered = bt->IsBtPowered() != 0;
    const bool has_paired = bt->GetBTPairedDeviceNum() != 0;
    const bool hfp_conn = bt->GetHfpConnectState() != 0;

    m_bt_status = QString::fromAscii(EtmBtTelStatus(powered, has_paired, hfp_conn));
    m_mic_count = 1;
    if (powered && has_paired && hfp_conn) {
        char name_buf[100];
        memset(name_buf, 0, sizeof(name_buf));
        bt->GetBTPhoneConnectDevname(name_buf);
        m_dev_name = QString::fromUtf8(name_buf);
        m_profile_count = bt->GetConnectedProfileCount();
        m_battery = bt->GetBtBattery();
        m_operator = bt->GetOperatorString();
        uint8_t raw_call[0xf8];
        memset(raw_call, 0, sizeof(raw_call));
        bt->GetRawCall1(raw_call);
        char call_buf[128] = {};
        EtmFormatBtCall1(raw_call, call_buf);
        m_call1 = QString::fromUtf8(call_buf);
    } else {
        m_dev_name = QString();
        m_profile_count = 0xff;
        m_battery = 0xff;
        m_operator = QString();
        m_call1 = QString();
        m_call2 = QString();
    }
    RefreshScreen();
}

// VETMSwTelMainPage::Start (outside Ghidra export: 0x0022da10)
void VETMSwTelMainPage::Start() {
    SetActive(true);
    UpdateDisplayInfo();
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    VBasePage::Start();
}

// VETMSwTelMainPage::Stop (outside Ghidra export: 0x0022c3b0)
void VETMSwTelMainPage::Stop() {
    VBasePage::Stop();
}

// VETMSwTelMainPage::Resume (outside Ghidra export: 0x0022c3b8)
void VETMSwTelMainPage::Resume() {
    VBasePage::Resume();
}

// VETMSwTelMainPage::ReceiveMsg (outside Ghidra export: 0x0022d94c)
void VETMSwTelMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt) return;
    if (msg.grp != 0x1f && msg.grp != 0x20) return;
    switch (msg.sub) {
    case 7:
    case 8:
    case 9:
    case 0x15:
    case 0x16:
    case 0x23:
    case 0x24:
    case 0x26:
    case 0x27:
        UpdateDisplayInfo();
        break;
    default:
        break;
    }
}

// 0x0022c39c VETMSwTelMainPage::OnBtnBackClicked
void VETMSwTelMainPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmSwTelMain);
}

// 0x0022c0e4 VETMSwTelMainPage::IgdtKeyHandler
unsigned VETMSwTelMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmSwTelMain, ev->code);
}
