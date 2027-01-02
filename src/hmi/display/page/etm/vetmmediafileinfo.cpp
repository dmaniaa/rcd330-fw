// Stock source: display/page/etm/vetmmediafileinfo.cpp
#include "display/page/etm/vetmmediafileinfo.h"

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

const uint8_t kScrEtmMediaFileInfo = 0x3a;

uint32_t EtmMediaFileThemeColor() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

} // namespace

// 0x0024126c VETMMediaFileInfoPage::VETMMediaFileInfoPage
VETMMediaFileInfoPage::VETMMediaFileInfoPage()
    : m_list(0),
      m_back(0),
      m_codec(),
      m_samplerate(),
      m_bitrate(),
      m_channel(),
      m_last_dev(0) {
    SetScreenId(kScrEtmMediaFileInfo);
    const uint32_t tint = EtmMediaFileThemeColor();
    TintSoundItems(0x42102084, 3, tint);
    TintSoundItems(0x4210207b, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmMediaFileInfo, 0x40100fa8, 0, 0x3d, 800, 0x0c, 1);

    m_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x100057c,
                            static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_back);

    ControlCreator::CreateComposite(this, kScrEtmMediaFileInfo, 0x40100fa6, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(kScrEtmMediaFileInfo, 0x40100fa7, 0x16, 0x3f, 0x2f6, 0x47, 3);
    if (cursor) AddChild(cursor);

    static const uint32_t kBtnTags[4] = {0x40100f8e, 0x40100f94, 0x40100f9a, 0x40100fa0};
    static const int32_t kBtnY[4] = {0x3f, 0x83, 199, 0x10b};
    static const char* const kLabels[4] = {"Codec", "Samplerate", "Bitrate", "Channel"};

    ItemContainer items;
    IgdtButton* buttons[4] = {};
    for (int i = 0; i < 4; ++i) {
        buttons[i] = ControlCreator::CreateButton(kScrEtmMediaFileInfo, kBtnTags[i], 0x16, kBtnY[i], 0x2f6, 0x47, 1);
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
        buttons[i]->SetText(0, kLabels[i]);
    }
}

// 0x00240590 VETMMediaFileInfoPage::~VETMMediaFileInfoPage
VETMMediaFileInfoPage::~VETMMediaFileInfoPage() {}

// 0x00240760 VETMMediaFileInfoPage::refresh_screen
void VETMMediaFileInfoPage::RefreshScreen() {
    if (!m_list) return;
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(0))) b->SetText(1, m_codec.toUtf8().constData());
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(1))) b->SetText(1, m_samplerate.toUtf8().constData());
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(2))) b->SetText(1, m_bitrate.toUtf8().constData());
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(3))) b->SetText(1, m_channel.toUtf8().constData());
}

// 0x00240c90 VETMMediaFileInfoPage::updateDisplayInfo
void VETMMediaFileInfoPage::UpdateDisplayInfo() {
    uint8_t raw[7] = {};
    VMediaProxy::Instance()->GetMediaRecord(raw);
    uint8_t dev = 0, codec = 0, channel = 0;
    uint16_t samplerate = 0, bitrate = 0;
    EtmDecodeMediaRecord(raw, &dev, &codec, &samplerate, &bitrate, &channel);
    m_last_dev = dev;
    m_codec = QString::fromAscii(EtmMediaCodecName(codec));
    m_samplerate = QString::number(samplerate);
    m_bitrate = QString::number(bitrate);
    m_channel = QString::fromAscii(EtmMediaChannelName(channel));
    RefreshScreen();
}

// VETMMediaFileInfoPage::Start (outside Ghidra export: 0x0024123c)
void VETMMediaFileInfoPage::Start() {
    SetActive(true);
    UpdateDisplayInfo();
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// VETMMediaFileInfoPage::Resume (outside Ghidra export: 0x0024075c)
void VETMMediaFileInfoPage::Resume() {
    VBasePage::Resume();
}

// 0x00241198 VETMMediaFileInfoPage::ReceiveMsg
void VETMMediaFileInfoPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgMedia || msg.grp != 0x2a || msg.len < 3) return;
    if (msg.data[0] == 0x17) {
        if (msg.len >= 4 && msg.data[1] == m_last_dev) UpdateDisplayInfo();
    } else if (msg.data[0] == 0x21) {
        UpdateDisplayInfo();
    }
}

// 0x00240740 VETMMediaFileInfoPage::OnBtnBackClicked
void VETMMediaFileInfoPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmMediaFileInfo);
}

// 0x002404cc VETMMediaFileInfoPage::IgdtKeyHandler
unsigned VETMMediaFileInfoPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmMediaFileInfo, ev->code);
}
