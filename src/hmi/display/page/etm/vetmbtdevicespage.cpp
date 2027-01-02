// Stock source: display/page/etm/vetmbtdevicespage.cpp
#include "display/page/etm/vetmbtdevicespage.h"

#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/dynamiclist.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/slider.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmBtDevices = 0x2e;

uint32_t EtmBtDevicesThemeColor() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

// 0x00233228 VETMBtDevicesPage::CreateScrollbar
Scrollbar* CreateBtDevicesScrollbar() {
    IgdtTextItem* const no_text = 0;
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x1000502, 0, 0x1000502, 0x1000502, 0, no_text, 0, 0);
    IgdtButton* down =
        new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x1000503, 0, 0x1000503, 0x1000503, 0, no_text, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x4100003e, 0, 0x4100003e, 0x1000504, 0, no_text,
                                      0, 0x4100003e);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x42101dd0, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x42101dd1, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x42101dd2, 0));
    CompositeBackground* track = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, 2, parts, 0);
    IgdtButton* background = new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x40100e35, 0,
                                            static_cast<ButtonBackground*>(track), no_text, 0, 0);
    if (!knob) return 0;
    Slider* indicator = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x40100e34, 0x40100e34, up, down, indicator, background, 0, 100, 6);
}

} // namespace

// 0x00233648 VETMBtDevicesPage::VETMBtDevicesPage
VETMBtDevicesPage::VETMBtDevicesPage()
    : m_list(0),
      m_scroll(0),
      m_count(0) {
    SetScreenId(kScrEtmBtDevices);
    const uint32_t tint = EtmBtDevicesThemeColor();
    TintSoundItems(0x42101443, 3, tint);
    TintSoundItems(0x42101dc7, 9, tint);

    m_count = VETMData::Instance()->GetEtmBtInquiryDataNum();

    IgdtButton* back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000391,
                                      static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(back);

    ControlCreator::CreateComposite(this, kScrEtmBtDevices, 0x40100a32, 0, 0x3d, 800, 0x0c, 1);
    ControlCreator::CreateComposite(this, kScrEtmBtDevices, 0x40100ad1, 0, 0x3f, 800, 0x1a2, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(kScrEtmBtDevices, 0x40100e33, 0x16, 0x3f, 0x2f6, 0x47, 3);

    ItemContainer rows;
    for (int i = 0; i < 18; ++i) {
        const uint32_t tag = 0x40100dc7u + static_cast<uint32_t>(i * 6);
        const int32_t y = 0x3f + i * 0x44;
        IgdtButton* btn = ControlCreator::CreateButton(kScrEtmBtDevices, tag, 0x16, y, 0x2f6, 0x47, 1);
        if (btn) {
            btn->SetCursor(cursor);
            btn->SetTextColor(0xff1a1a1a, 0x66666666);
            if (IgdtTextItem* t = btn->GetTextItem(0)) {
                t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            }
            rows.push_back(btn);
        }
    }

    m_scroll = CreateBtDevicesScrollbar();
    if (m_scroll) AddChild(m_scroll);

    StaticList* pool =
        new StaticList(0x16, 0x3f, 0x2f6, 0x19b, rows, m_scroll, 0x40100dc6, 0x40100ad1, 0x44, -3, true);
    m_list = new DynamicList(pool, this, 0);
    connect(m_list, SIGNAL(SigItemClicked(Item*,int32_t,int32_t)),
            this, SLOT(OnItemClicked(Item*,int32_t,int32_t)));
    AddChild(m_list);
}

// 0x00232fc4 VETMBtDevicesPage::~VETMBtDevicesPage
VETMBtDevicesPage::~VETMBtDevicesPage() {}

void VETMBtDevicesPage::RefreshCount() {
    m_count = VETMData::Instance()->GetEtmBtInquiryDataNum();
    if (m_list) {
        m_list->SetItemNum(m_count, 0);
        m_list->UpdateData();
    }
}

// 0x002330d4 VETMBtDevicesPage::Start
void VETMBtDevicesPage::Start() {
    SetActive(true);
    m_count = VETMData::Instance()->GetEtmBtInquiryDataNum();
    if (m_list) {
        m_list->UpdateList();
        m_list->CaptureCursor();
        m_list->ScrollToItem(0);
    }
    VBasePage::Start();
}

// 0x0023312c VETMBtDevicesPage::Resume
void VETMBtDevicesPage::Resume() {
    VBasePage::Resume();
    m_count = VETMData::Instance()->GetEtmBtInquiryDataNum();
    if (m_list) {
        m_list->SetScrollBarRefresh(true);
        m_list->UpdateList();
        m_list->CaptureCursor();
    }
}

// 0x00233168 VETMBtDevicesPage::ReceiveMsg
void VETMBtDevicesPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt) return;
    if (msg.grp != 0x1f && msg.grp != 0x20) return;
    if (msg.sub == 3 || msg.sub == 7 || msg.sub == 8 || msg.sub == 0x15 || msg.sub == 0x16) {
        RefreshCount();
    } else if (msg.sub == 2 && msg.len == 0x92) {
        EtmBtInquiryEntry entry;
        memcpy(entry.bytes, msg.data, sizeof(entry.bytes));
        VETMData::Instance()->SetEtmBtInquiryData(&entry);
        RefreshCount();
    }
}

// VETMBtDevicesPage::GetItemCount (unexported trivial getter; 0x00232afc is OnBtnBackClicked)
int32_t VETMBtDevicesPage::GetItemCount() {
    return m_count;
}

// 0x00232b3c VETMBtDevicesPage::BindDataToItem
void VETMBtDevicesPage::BindDataToItem(int32_t index, Item* item) {
    IgdtButton* btn = dynamic_cast<IgdtButton*>(item);
    if (!btn || index < 0 || index >= 30) return;
    EtmBtInquiryEntry entries[30];
    memset(entries, 0, sizeof(entries));
    VETMData::Instance()->GetEtmBtInquiryData(entries);
    char label[128] = {};
    EtmFormatBtDeviceLabel(entries[index].bytes, label);
    btn->SetText(0, label);
}

// 0x00232b10 VETMBtDevicesPage::OnItemClicked
void VETMBtDevicesPage::OnItemClicked(Item* item, int32_t index, int32_t press_type) {
    (void)item;
    (void)press_type;
    if (index < 0 || index >= m_count) return;
    VETMData::Instance()->SetEtmBtDevicesSelectedIndex(static_cast<uint32_t>(index));
    VDisplayProxy::Instance()->PushPage(0x2d);
}

// 0x00232afc VETMBtDevicesPage::OnBtnBackClicked
void VETMBtDevicesPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmBtDevices);
}

// 0x002329ac VETMBtDevicesPage::IgdtKeyHandler
unsigned VETMBtDevicesPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmBtDevices, ev->code);
}
