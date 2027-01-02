// Stock source: display/page/etm/vetmbtdeviceinfo.cpp
#include "display/page/etm/vetmbtdeviceinfo.h"

#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmBtDeviceInfo = 0x2d;

uint32_t EtmBtDevInfoThemeColor() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

void SetRowText(StaticList* list, int row, const char* text) {
    if (!list) return;
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(list->GetItem(row))) {
        if (IgdtTextItem* t = b->GetTextItem(1)) t->SetText(text, 0);
    }
}

void SetRowText(StaticList* list, int row, const QString& text) {
    if (!list) return;
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(list->GetItem(row))) {
        if (IgdtTextItem* t = b->GetTextItem(1)) t->SetText(text, 0);
    }
}

} // namespace

// 0x00235964 VETMBtDeviceInfoPage::VETMBtDeviceInfoPage
VETMBtDeviceInfoPage::VETMBtDeviceInfoPage()
    : m_dirty(0),
      m_mac(),
      m_name(),
      m_class_str(),
      m_security_support(0),
      m_afh_support(0),
      m_connected(0),
      m_paired(0),
      m_hfp(0),
      m_a2dp(0),
      m_avrcp(0),
      m_map(0),
      m_pbap(0),
      m_list(0),
      m_title(0),
      m_back(0),
      m_scroll(0) {
    SetScreenId(kScrEtmBtDeviceInfo);
    const uint32_t tint = EtmBtDevInfoThemeColor();
    TintSoundItems(0x42101d1f, 3, tint);
    TintSoundItems(0x42101d16, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmBtDeviceInfo, 0x40100dc5, 0, 0x3d, 800, 0x0c, 1);

    m_title = new IgdtTextItem(0, 0, 0, 0, 0x4410000fu, 0, 0, 0, 0, 0, 0);
    AddChild(m_title);

    m_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10004dd,
                            static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_back);

    ControlCreator::CreateComposite(this, kScrEtmBtDeviceInfo, 0x40100dc3, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmBtDeviceInfo, 0x40100dc4, 0x16, 0x3f, 0x2ad, 0x47, 3);

    ItemContainer items;
    for (int i = 0; i < 12; ++i) {
        const uint32_t tag = 0x40100d7bu + static_cast<uint32_t>(i * 6);
        const int32_t y = 0x3f + i * 0x44;
        IgdtButton* btn = ControlCreator::CreateButton(kScrEtmBtDeviceInfo, tag, 0x16, y, 0x2ad, 0x47, 1);
        if (btn) {
            btn->SetCursor(cursor);
            btn->SetTextColor(0xff1a1a1a, 0x66666666);
            items.push_back(btn);
        }
    }

    m_scroll = Scrollbar::CreateDefault();
    if (m_scroll) AddChild(m_scroll);

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, m_scroll, 0x40100d7a, 0x40100dc3, 0x44, -3);
    AddChild(m_list);
}

// 0x00234778 VETMBtDeviceInfoPage::~VETMBtDeviceInfoPage
VETMBtDeviceInfoPage::~VETMBtDeviceInfoPage() {}

// 0x002347fc VETMBtDeviceInfoPage::refresh_screen
void VETMBtDeviceInfoPage::RefreshScreen() {
    if (!m_dirty) return;
    SetRowText(m_list, 0, m_mac);
    SetRowText(m_list, 1, m_name);
    SetRowText(m_list, 2, m_class_str);
    SetRowText(m_list, 3, m_security_support ? "Support" : "Not support");
    SetRowText(m_list, 4, m_afh_support ? "Support" : "Not support");
    SetRowText(m_list, 5, m_connected ? "Yes" : "No");
    SetRowText(m_list, 6, m_paired ? "Yes" : "No");
    SetRowText(m_list, 7, m_hfp ? "Connected" : "Not connected");
    SetRowText(m_list, 8, m_a2dp ? "Connected" : "Not connected");
    SetRowText(m_list, 9, m_avrcp ? "Connected" : "Not connected");
    SetRowText(m_list, 10, m_map ? "Connected" : "Not connected");
    SetRowText(m_list, 11, m_pbap ? "Connected" : "Not connected");
    m_dirty = 0;
}

// 0x002355d4 VETMBtDeviceInfoPage::updateDisplayInfo
void VETMBtDeviceInfoPage::UpdateDisplayInfo() {
    VETMData* etm = VETMData::Instance();
    const uint32_t sel = etm->GetEtmBtDevicesSelectedIndex();
    EtmBtInquiryEntry entries[30];
    memset(entries, 0, sizeof(entries));
    const int count = etm->GetEtmBtInquiryData(entries);
    if (count <= 0 || sel >= 30) return;

    const uint8_t* entry = entries[sel].bytes;
    char mac[20] = {};
    EtmFormatBtMac(entry, mac);
    m_mac = QString::fromAscii(mac);

    char name[128] = {};
    size_t n = 0;
    while (n < sizeof(name) - 1 && (0x10 + n) < 0x90 && entry[0x10 + n] != '\0') {
        name[n] = static_cast<char>(entry[0x10 + n]);
        ++n;
    }
    name[n] = '\0';
    m_name = QString::fromUtf8(name);
    m_class_str = QString();
    m_security_support = 0;
    m_afh_support = 0;
    m_paired = 0;
    m_connected = 0;
    m_hfp = 0;
    m_a2dp = 0;
    m_avrcp = 0;
    m_map = 0;
    m_pbap = 0;

    VBTProxy* bt = VBTProxy::Instance();
    BtDevice paired[5];
    const int paired_count = bt->GetPairedList(paired);
    for (int i = 0; i < paired_count; ++i) {
        if (memcmp(paired[i].address, entry + 4, 3) == 0 &&
            memcmp(paired[i].address + 4, entry + 8, 4) == 0) {
            m_paired = 1;
            m_connected = bt->IsPairedDeviceConnected(i) ? 1 : 0;
            if (m_connected) {
                const uint32_t svc = bt->GetConnectedServices();
                m_hfp = (svc & 2) ? 1 : 0;
                m_a2dp = (svc & 8) ? 1 : 0;
                m_avrcp = bt->IsAvrcpConnected() ? 1 : 0;
                m_map = (svc & 4) ? 1 : 0;
                m_pbap = (svc & 0x20) ? 1 : 0;
            }
            break;
        }
    }
    m_dirty = 1;
}

// 0x00235918 VETMBtDeviceInfoPage::Start
void VETMBtDeviceInfoPage::Start() {
    SetActive(true);
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    UpdateDisplayInfo();
    RefreshScreen();
    VBasePage::Start();
}

// 0x002347b8 VETMBtDeviceInfoPage::Resume
void VETMBtDeviceInfoPage::Resume() {
    VBasePage::Resume();
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
}

// VETMBtDeviceInfoPage::ReceiveMsg (outside Ghidra export: 0x002347f4)
void VETMBtDeviceInfoPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x00234794 VETMBtDeviceInfoPage::OnBtnBackClicked
void VETMBtDeviceInfoPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmBtDeviceInfo);
}

// 0x0023456c VETMBtDeviceInfoPage::IgdtKeyHandler
unsigned VETMBtDeviceInfoPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmBtDeviceInfo, ev->code);
}
