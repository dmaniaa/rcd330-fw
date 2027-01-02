// Stock source: display/page/etm/vetmversionmain.cpp
#include "display/page/etm/vetmversionmain.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/service/vserviceproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmVersionMain = 0x4e;

} // namespace

// 0x0020844c VETMVersionMainPage::VETMVersionMainPage
VETMVersionMainPage::VETMVersionMainPage()
    : m_list(0),
      m_title(0),
      m_btn_back(0) {
    SetScreenId(kScrEtmVersionMain);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x421029bb, 3, tint);
    TintSoundItems(0x421029b2, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmVersionMain, 0x4010134a, 0, 0x3d, 800, 0x0c, 1);

    m_title = new IgdtTextItem(0, 0, 0, 0, 0x44100049u, 0, 0, 0, 0, 0, 0);
    AddChild(m_title);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10006cf,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateComposite(this, kScrEtmVersionMain, 0x40101348, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmVersionMain, 0x40101349, 0x16, 0x3f, 0x2f6, 0x47, 3);

    ItemContainer items;
    IgdtButton* btn_hmi =
        ControlCreator::CreateButton(kScrEtmVersionMain, 0x4010133c, 0x16, 0x3f, 0x2f6, 0x47, 1);
    IgdtButton* btn_dl =
        ControlCreator::CreateButton(kScrEtmVersionMain, 0x40101342, 0x16, 0x83, 0x2f6, 0x47, 1);
    if (btn_hmi) {
        btn_hmi->SetCursor(cursor);
        items.push_back(btn_hmi);
    }
    if (btn_dl) {
        btn_dl->SetCursor(cursor);
        items.push_back(btn_dl);
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x4010133b, 0x40101348, 0x44, -3);
    AddChild(m_list);

    if (btn_hmi) {
        btn_hmi->SetText(0, "Version HMI");
        btn_hmi->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btn_hmi->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(btn_hmi, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnHmiClicked()));
    }
    if (btn_dl) {
        btn_dl->SetText(0, "Start Download");
        btn_dl->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btn_dl->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(btn_dl, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDownloadClicked()));
    }
}

VETMVersionMainPage::~VETMVersionMainPage() {}

// 0x002083f0 VETMVersionMainPage::Start
void VETMVersionMainPage::Start() {
    SetActive(true);
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x0020841c (outside Ghidra export): VETMVersionMainPage::Stop
void VETMVersionMainPage::Stop() {
    VBasePage::Stop();
}

// 0x002083b4 VETMVersionMainPage::OnBtnBackClicked
void VETMVersionMainPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmVersionMain);
}

// 0x002083c8 VETMVersionMainPage::OnBtnHmiClicked
void VETMVersionMainPage::OnBtnHmiClicked() {
    VDisplayProxy::Instance()->PushPage(0x4d);
}

// 0x002083dc VETMVersionMainPage::OnBtnDownloadClicked
void VETMVersionMainPage::OnBtnDownloadClicked() {
    VServiceProxy::Instance()->SendSWDownloadMode(1);
}

// 0x00208264 VETMVersionMainPage::IgdtKeyHandler
unsigned VETMVersionMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmVersionMain, ev->code);
}
