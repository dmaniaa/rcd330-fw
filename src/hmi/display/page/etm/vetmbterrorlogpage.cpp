// Stock source: display/page/etm/vetmbterrorlogpage.cpp
#include "display/page/etm/vetmbterrorlogpage.h"

#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/dynamiclist.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmBtErrorLog = 0x2f;

uint32_t EtmBtErrThemeColor() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

} // namespace

// 0x00231990 VETMBtErrorLogPage::VETMBtErrorLogPage
VETMBtErrorLogPage::VETMBtErrorLogPage()
    : m_list(0),
      m_count(0) {
    SetScreenId(kScrEtmBtErrorLog);
    memset(m_entries, 0, sizeof(m_entries));

    const uint32_t tint = EtmBtErrThemeColor();
    TintSoundItems(0x42101443, 3, tint);
    TintSoundItems(0x42101e75, 9, tint);

    IgdtButton* back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000391,
                                      static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(back);

    ControlCreator::CreateComposite(this, kScrEtmBtErrorLog, 0x40100a32, 0, 0x3d, 800, 0x0c, 1);
    ControlCreator::CreateComposite(this, kScrEtmBtErrorLog, 0x40100ea3, 0, 0x3f, 800, 0x1a2, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(kScrEtmBtErrorLog, 0x40100ea4, 0x16, 0x3f, 0x2f6, 0x47, 3);

    ItemContainer rows;
    for (int i = 0; i < 18; ++i) {
        const uint32_t tag = 0x40100e37u + static_cast<uint32_t>(i * 6);
        const int32_t y = 0x3f + i * 0x44;
        IgdtButton* btn = ControlCreator::CreateButton(kScrEtmBtErrorLog, tag, 0x16, y, 0x2f6, 0x47, 1);
        if (btn) {
            btn->SetCursor(cursor);
            btn->SetTextColor(0xff1a1a1a, 0x66666666);
            rows.push_back(btn);
        }
    }

    Scrollbar* scroll = Scrollbar::CreateDefault();
    if (scroll) AddChild(scroll);

    StaticList* pool =
        new StaticList(0x16, 0x3f, 0x2f6, 0x19b, rows, scroll, 0x40100e36, 0x40100ea3, 0x44, -3, true);
    m_list = new DynamicList(pool, this, 0);
    connect(m_list, SIGNAL(SigItemClicked(Item*,int32_t,int32_t)),
            this, SLOT(OnItemClicked(Item*,int32_t,int32_t)));
    AddChild(m_list);
}

// 0x00231718 VETMBtErrorLogPage::~VETMBtErrorLogPage
VETMBtErrorLogPage::~VETMBtErrorLogPage() {}

// 0x002318a0 VETMBtErrorLogPage::Start
void VETMBtErrorLogPage::Start() {
    SetActive(true);
    if (m_list) {
        m_list->SetItemNum(static_cast<int32_t>(m_count), 0);
        m_list->UpdateList();
        m_list->CaptureCursor();
    }
    VBasePage::Start();
}

// VETMBtErrorLogPage::Resume (outside Ghidra export: 0x002318e4)
void VETMBtErrorLogPage::Resume() {
    VBasePage::Resume();
}

// 0x002318e8 VETMBtErrorLogPage::ReceiveMsg
void VETMBtErrorLogPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt) return;
    if (msg.grp != 0x1f && msg.grp != 0x20) return;
    if (msg.sub != 'O') return;
    if (msg.len < 4) return;
    uint32_t count = msg.data[1];
    if (count > 10) count = 10;
    const uint32_t payload_bytes = msg.len > 4 ? (msg.len - 4) : 0;
    const uint32_t max_entries = payload_bytes / 0x12u;
    if (count > max_entries) count = max_entries;
    m_count = count;
    memset(m_entries, 0, sizeof(m_entries));
    if (m_count > 0) memcpy(m_entries, msg.data + 2, m_count * 0x12u);
    if (m_list) {
        m_list->UpdateList();
    }
}

int32_t VETMBtErrorLogPage::GetItemCount() {
    return static_cast<int32_t>(m_count);
}

// 0x00230e0c VETMBtErrorLogPage::BindDataToItem
void VETMBtErrorLogPage::BindDataToItem(int32_t index, Item* item) {
    IgdtButton* btn = dynamic_cast<IgdtButton*>(item);
    if (!btn || index < 0 || index >= 10) return;
    const uint8_t* entry = m_entries + index * 0x12;
    const char* err = EtmBtErrorLabel(entry[0], entry[1]);
    if (err[0] != '\0') btn->SetText(1, err);

    uint8_t today[7] = {};
    VBAPProxy::Instance()->GetDate(today);
    char raw_ts[16] = {};
    memcpy(raw_ts, entry + 3, 15);
    raw_ts[15] = '\0';
    char ts_buf[24] = {};
    EtmFormatBtErrorTimestamp(today, raw_ts, ts_buf);
    btn->SetText(2, ts_buf);
}

void VETMBtErrorLogPage::OnItemClicked(Item* item, int32_t index, int32_t press_type) {
    (void)item;
    (void)index;
    (void)press_type;
}

// 0x0023187c VETMBtErrorLogPage::OnBtnBackClicked
void VETMBtErrorLogPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmBtErrorLog);
}

// 0x00230c9c VETMBtErrorLogPage::IgdtKeyHandler
unsigned VETMBtErrorLogPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmBtErrorLog, ev->code);
}
