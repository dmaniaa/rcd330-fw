// Stock source: display/page/etm/vetmversionhmi.cpp
#include "display/page/etm/vetmversionhmi.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"

#include <string.h>

#include <QtCore/QString>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmVersionHmi = 0x4d;

} // namespace

// 0x00209df0 VETMVersionHMIPage::VETMVersionHMIPage
VETMVersionHMIPage::VETMVersionHMIPage()
    : m_list(0),
      m_title(0),
      m_btn_back(0),
      m_scrollbar(0) {
    SetScreenId(kScrEtmVersionHmi);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42102991, 3, tint);
    TintSoundItems(0x42102988, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmVersionHmi, 0x4010133a, 0, 0x3d, 800, 0x0c, 1);

    m_title = new IgdtTextItem(0, 0, 0, 0, 0x44100048u, 0, 0, 0, 0, 0, 0);
    AddChild(m_title);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10006ca,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    m_scrollbar = Scrollbar::CreateDefault();
    if (m_scrollbar) AddChild(m_scrollbar);

    ControlCreator::CreateComposite(this, kScrEtmVersionHmi, 0x40101338, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmVersionHmi, 0x40101339, 0x16, 0x3f, 0x2ad, 0x47, 3);

    static const uint32_t kBtnTags[8] = {
        0x40101308, 0x4010130e, 0x40101314, 0x4010131a,
        0x40101320, 0x40101326, 0x4010132c, 0x40101332,
    };
    static const int32_t kBtnY[8] = {0x3f, 0x83, 199, 0x10b, 0x14f, 0x193, 0x1d7, 0x21b};

    ItemContainer items;
    for (int i = 0; i < 8; ++i) {
        IgdtButton* btn =
            ControlCreator::CreateButton(kScrEtmVersionHmi, kBtnTags[i], 0x16, kBtnY[i], 0x2ad, 0x47, 1);
        if (btn) {
            btn->SetTextColor(0xff1a1a1a, 0x66666666);
            btn->SetCursor(cursor);
            items.push_back(btn);
        }
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, m_scrollbar, 0x40101307, 0x40101338, 0x44, -3);
    AddChild(m_list);
    UpdateList();
}

VETMVersionHMIPage::~VETMVersionHMIPage() {}

// 0x00209018 VETMVersionHMIPage::UpdateList
void VETMVersionHMIPage::UpdateList() {
    if (!m_list) return;
    VPowerProxy* power = VPowerProxy::Instance();
    const VPowerProxy::Versions versions = power->GetVersions();
    const char* sw_src = power->GetPlatformType() == 2 ? versions.software[1] : versions.software[0];
    char sw[11];
    memset(sw, 0, sizeof(sw));
    memcpy(sw, sw_src, 10);

    static const char* const kLabels[8] = {
        "HMI Model Version:",
        "HMI Software Version:",
        "HMI Text Version:",
        "HMI Skin:",
        "HMI Widgets:",
        "HMI Speller:",
        "HMI PO Prio:",
        "Graphic Spec:",
    };
    const char* values[8] = {
        "MIB2-CW39",
        sw,
        0,  // string id 0x213
        "140919",
        "140919",
        "V0.2E_14CW12",
        "V1.3E_14CW38GY",
        "V2.6",
    };
    for (int i = 0; i < 8; ++i) {
        IgdtButton* btn = dynamic_cast<IgdtButton*>(m_list->GetItem(i));
        if (!btn) continue;
        if (IgdtTextItem* label = btn->GetTextItem(0)) label->SetText(QString::fromAscii(kLabels[i]), 0);
        if (IgdtTextItem* val = btn->GetTextItem(1)) {
            if (i == 2) val->SetText(0x213);
            else val->SetText(QString::fromAscii(values[i]), 0);
        }
    }
}

// 0x00209db8 VETMVersionHMIPage::Start
void VETMVersionHMIPage::Start() {
    UpdateList();
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x00208fe0 (outside Ghidra export): VETMVersionHMIPage::Stop
void VETMVersionHMIPage::Stop() {
    VBasePage::Stop();
}

// 0x00208fcc VETMVersionHMIPage::OnBtnBackClicked
void VETMVersionHMIPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmVersionHmi);
}

// 0x00208e7c VETMVersionHMIPage::IgdtKeyHandler
unsigned VETMVersionHMIPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmVersionHmi, ev->code);
}
