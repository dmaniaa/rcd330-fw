// Stock source: display/page/etm/vetmcarplay.cpp
#include "display/page/etm/vetmcarplay.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/phase3_stubs.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmCarPlay = 0x32;

} // namespace

// 0x00388c30 VETMCarPlay::VETMCarPlay
VETMCarPlay::VETMCarPlay()
    : m_dds(1),
      m_headline(0),
      m_txtversion(0),
      m_btn_back(0),
      m_list(0),
      m_btn_dds(0) {
    SetScreenId(kScrEtmCarPlay);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42101e9b, 3, tint);
    TintSoundItems(0x42101e92, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmCarPlay, 0x40100eb2, 0, 0x3d, 800, 0x0c, 1);

    m_headline = ControlCreator::CreateTextItem(this, kScrEtmCarPlay, 0x4510034c);
    if (m_headline) {
        m_headline->SetText("CarPlay", 0);
    }

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x100052d,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateComposite(this, kScrEtmCarPlay, 0x40100d66, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmCarPlay, 0x40100eb1, 0x16, 0x3f, 0x2f6, 0x47, 3);

    IgdtButton* btn_version =
        ControlCreator::CreateButton(kScrEtmCarPlay, 0x40100ea6, 0x16, 0x3f, 0x2f6, 0x47, 1);
    if (btn_version) {
        btn_version->SetText(0, "Apple Communication Plugin Version:");
        btn_version->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t0 = btn_version->GetTextItem(0)) {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        if (IgdtTextItem* t1 = btn_version->GetTextItem(1)) {
            t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        }
        btn_version->SetCursor(cursor);
    }

    m_btn_dds = ControlCreator::CreateSelectButton(kScrEtmCarPlay, 0x40100eac, 0x16, 0x83, 0x2f6, 0x47, 1);
    if (m_btn_dds) {
        m_btn_dds->SetText(0, "DDs control");
        m_btn_dds->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t0 = m_btn_dds->GetTextItem(0)) {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        m_btn_dds->SetCursor(cursor);
        connect(m_btn_dds, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDDsClicked()));
    }

    ItemContainer items;
    if (btn_version) items.push_back(btn_version);
    if (m_btn_dds) items.push_back(m_btn_dds);

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100ea5, 0x40100d66, 0x44, -3);
    AddChild(m_list);

    m_txtversion = new IgdtTextItem(0x323);
    AddChild(m_txtversion);
    char version[16] = {};
    // Uses existing VCarPlayProxy::GetVersion (0x0032eb10, populated from 0xc3:0x10).
    // TODO(phase3i): port remaining VCarPlayProxy session state and live refresh.
    VCarPlayProxy::Instance()->GetVersion(version, sizeof(version));
    m_txtversion->SetText(QString::fromAscii(version), 0);
}

// 0x00388a8c VETMCarPlay::~VETMCarPlay
VETMCarPlay::~VETMCarPlay() {}

// 0x00388b10 VETMCarPlay::Start
void VETMCarPlay::Start() {
    SetActive(true);
    m_dds = VDisplayProxy::Instance()->GetCarPlayDds() ? 1 : 0;
    if (m_btn_dds) {
        m_btn_dds->SetSelectIndex(m_dds ? 1 : 0);
    }
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// VETMCarPlay::Stop (stock 0x00388c0c, outside Ghidra export)
void VETMCarPlay::Stop() {
    VBasePage::Stop();
}

// VETMCarPlay::ReceiveMsg (stock 0x00388c2c, outside Ghidra export)
void VETMCarPlay::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x003889a8 VETMCarPlay::OnBtnBackClicked
void VETMCarPlay::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmCarPlay);
}

// 0x003889bc VETMCarPlay::OnBtnDDsClicked
void VETMCarPlay::OnBtnDDsClicked() {
    m_dds ^= 1;
    VDisplayProxy::Instance()->SetCarPlayDds(m_dds != 0);
    if (m_btn_dds) {
        m_btn_dds->SetSelectIndex(m_dds ? 1 : 0);
    }
}

// 0x003888f4 VETMCarPlay::IgdtKeyHandler
unsigned VETMCarPlay::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmCarPlay, ev->code);
}
