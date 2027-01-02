// Stock source: display/page/etm/vetmmediamonitor.cpp
#include "display/page/etm/vetmmediamonitor.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmMediaMonitor = 0x3b;

uint32_t EtmMediaMonThemeColor() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

} // namespace

// 0x0023f878 VETMMediaMonitorPage::VETMMediaMonitorPage
VETMMediaMonitorPage::VETMMediaMonitorPage()
    : m_list(0),
      m_back(0),
      m_speed_str(),
      m_type_str(),
      m_cat_str(),
      m_mode_str(),
      m_err_str() {
    SetScreenId(kScrEtmMediaMonitor);
    const uint32_t tint = EtmMediaMonThemeColor();
    TintSoundItems(0x421020c0, 3, tint);
    TintSoundItems(0x421020b7, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmMediaMonitor, 0x40100fc4, 0, 0x3d, 800, 0x0c, 1);

    m_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000582,
                            static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_back);

    ControlCreator::CreateComposite(this, kScrEtmMediaMonitor, 0x40100fc2, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(kScrEtmMediaMonitor, 0x40100fc3, 0x16, 0x3f, 0x2f6, 0x47, 3);
    if (cursor) AddChild(cursor);

    static const uint32_t kBtnTags[4] = {0x40100faa, 0x40100fb0, 0x40100fb6, 0x40100fbc};
    static const int32_t kBtnY[4] = {0x3f, 0x83, 199, 0x10b};

    ItemContainer items;
    IgdtButton* buttons[4] = {};
    for (int i = 0; i < 4; ++i) {
        buttons[i] = ControlCreator::CreateButton(kScrEtmMediaMonitor, kBtnTags[i], 0x16, kBtnY[i], 0x2f6, 0x47, 1);
        if (buttons[i]) {
            buttons[i]->SetCursor(cursor);
            items.push_back(buttons[i]);
        }
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100fa9, 0x40100fc2, 0x44, -3);
    AddChild(m_list);

    for (int i = 0; i < 4; ++i) {
        if (!buttons[i]) continue;
        buttons[i]->SetTextColor(0xff1a1a1a, 0x66666666);
    }
    if (buttons[3]) {
        if (IgdtTextItem* t = buttons[3]->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        buttons[3]->SetText(0, "File Information");
        connect(buttons[3], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnFileInfoClicked()));
    }
}

// 0x0023e788 VETMMediaMonitorPage::~VETMMediaMonitorPage
VETMMediaMonitorPage::~VETMMediaMonitorPage() {}

// 0x0023e9cc VETMMediaMonitorPage::refresh_screen
void VETMMediaMonitorPage::RefreshScreen() {
    if (!m_list) return;
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(0))) b->SetText(1, m_type_str.toUtf8().constData());
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(1))) b->SetText(1, m_cat_str.toUtf8().constData());
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(2))) b->SetText(1, m_err_str.toUtf8().constData());
}

// 0x0023edb8 VETMMediaMonitorPage::updateDisplayInfo
void VETMMediaMonitorPage::UpdateDisplayInfo() {
    uint8_t status[5] = {};
    VMediaProxy::Instance()->GetMediaStatus(status);
    m_speed_str = QString::number(status[1]) + QString::fromAscii("X");
    m_type_str = QString::fromAscii(EtmMediaTypeName(status[2]));
    m_cat_str = QString::fromAscii(EtmMediaCategoryName(status[3]));
    m_mode_str = QString::fromAscii("0");
    m_err_str = QString::fromAscii(EtmMediaErrorName(status[4]));
    RefreshScreen();
}

// VETMMediaMonitorPage::Start (outside Ghidra export: 0x0023f848)
void VETMMediaMonitorPage::Start() {
    SetActive(true);
    UpdateDisplayInfo();
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// VETMMediaMonitorPage::ReceiveMsg (outside Ghidra export: 0x0023f818)
void VETMMediaMonitorPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgMedia && msg.grp == 0x2a && msg.len >= 3 && msg.data[0] == 0x20) {
        UpdateDisplayInfo();
    }
}

// 0x0023e97c VETMMediaMonitorPage::OnBtnBackClicked
void VETMMediaMonitorPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmMediaMonitor);
}

// 0x0023e990 VETMMediaMonitorPage::OnBtnFileInfoClicked
void VETMMediaMonitorPage::OnBtnFileInfoClicked() {
    VDisplayProxy::Instance()->PushPage(0x3a);
}

// VETMMediaMonitorPage::IgdtKeyHandler (stock handler outside Ghidra export)
unsigned VETMMediaMonitorPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmMediaMonitor, ev->code);
}
