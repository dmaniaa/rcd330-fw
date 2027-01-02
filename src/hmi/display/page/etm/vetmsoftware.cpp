// Stock source: display/page/etm/vetmsoftware.cpp
#include "display/page/etm/vetmsoftware.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmSoftware = 0x3e;

} // namespace

// 0x0020a9fc VETMSoftwarePage::VETMSoftwarePage
VETMSoftwarePage::VETMSoftwarePage()
    : m_list(0) {
    SetScreenId(kScrEtmSoftware);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x421021cb, 3, tint);
    TintSoundItems(0x421021c2, 9, tint);

    Scrollbar* scrollbar = Scrollbar::CreateDefault();
    if (scrollbar) AddChild(scrollbar);

    ControlCreator::CreateComposite(this, kScrEtmSoftware, 0x4010103f, 0, 0x3d, 800, 0x0c, 1);

    IgdtButton* btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10005ad,
                                          static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(btn_back);

    ControlCreator::CreateComposite(this, kScrEtmSoftware, 0x4010103d, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmSoftware, 0x4010103e, 0x16, 0x3f, 0x2f6, 0x47, 3);

    static const uint32_t kBtnTags[9] = {
        0x40101007, 0x4010100d, 0x40101013, 0x40101019, 0x4010101f,
        0x40101025, 0x4010102b, 0x40101031, 0x40101037,
    };
    static const int32_t kBtnY[9] = {0x3f, 0x83, 199, 0x10b, 0x14f, 0x193, 0x1d7, 0x21b, 0x25f};
    static const char* const kLabels[9] = {
        "Power Management",
        "Audio Management",
        "HMI Look and Feel",
        "Car",
        "Phone",
        "Bluetooth",
        "Mirrorlink",
        "Carplay",
        "Androidauto",
    };
    static const char* const kSlots[9] = {
        SLOT(OnBtnPowerClicked()),
        SLOT(OnBtnAudioClicked()),
        SLOT(OnBtnHmiClicked()),
        SLOT(OnBtnCarClicked()),
        SLOT(OnBtnPhoneClicked()),
        SLOT(OnBtnBluetoothClicked()),
        SLOT(OnBtnMirrorlinkClicked()),
        SLOT(OnBtnCarplayClicked()),
        SLOT(OnBtnAndroidautoClicked()),
    };

    ItemContainer items;
    IgdtButton* buttons[9] = {};
    for (int i = 0; i < 9; ++i) {
        buttons[i] = ControlCreator::CreateButton(kScrEtmSoftware, kBtnTags[i], 0x16, kBtnY[i], 0x2f6, 0x47, 1);
        if (buttons[i]) {
            buttons[i]->SetCursor(cursor);
            items.push_back(buttons[i]);
        }
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, scrollbar, 0x40101006, 0x4010103d, 0x44, -3);
    AddChild(m_list);

    for (int i = 0; i < 9; ++i) {
        if (!buttons[i]) continue;
        buttons[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = buttons[i]->GetTextItem(0)) {
            t->SetText(kLabels[i], 0);
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(buttons[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kSlots[i]);
    }

    VAppConnectProxy* ac = VAppConnectProxy::Instance();
    uint8_t cl = 0, cp = 0, ml = 0, aa = 0;
    ac->GetAvailableApps(&cl, &cp, &ml);
    ac->GetFMAvailableAppRow(&aa, &cp, &ml);
    const int region = ac->GetRegionMode();
    bool removed = false;
    for (int row = 6; row <= 8; ++row) {
        if (!EtmSoftwareRowVisible(row, region, ml != 0, cp != 0, aa != 0)) {
            m_list->RemoveItem(row, false);
            removed = true;
        }
    }
    if (removed) m_list->UpdateList();
}

VETMSoftwarePage::~VETMSoftwarePage() {}

// 0x0020a880 VETMSoftwarePage::Start
void VETMSoftwarePage::Start() {
    SetActive(true);
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x0020a8bc (outside Ghidra export): VETMSoftwarePage::Stop
void VETMSoftwarePage::Stop() {
    VBasePage::Stop();
}

// 0x0020a91c VETMSoftwarePage::OnBtnBackClicked
void VETMSoftwarePage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmSoftware);
}

// 0x0020a930 VETMSoftwarePage::OnBtnPowerClicked
void VETMSoftwarePage::OnBtnPowerClicked() {
    VPowerProxy* power = VPowerProxy::Instance();
    power->onSendGetStandbyTimerValue();
    power->onSendGetPowerSaveTimerValue();
    power->onSendGetPowerDownDelayTimerValue();
    VDisplayProxy::Instance()->PushPage(EtmSoftwareTargetScreen(0));
}

// 0x0020a95c VETMSoftwarePage::OnBtnAudioClicked
void VETMSoftwarePage::OnBtnAudioClicked() {
    VDisplayProxy::Instance()->PushPage(EtmSoftwareTargetScreen(1));
}

// 0x0020a970 VETMSoftwarePage::OnBtnHmiClicked
void VETMSoftwarePage::OnBtnHmiClicked() {
    VDisplayProxy::Instance()->PushPage(EtmSoftwareTargetScreen(2));
}

// 0x0020a984 VETMSoftwarePage::OnBtnCarClicked
void VETMSoftwarePage::OnBtnCarClicked() {
    VDisplayProxy::Instance()->PushPage(EtmSoftwareTargetScreen(3));
}

// 0x0020a998 VETMSoftwarePage::OnBtnPhoneClicked
void VETMSoftwarePage::OnBtnPhoneClicked() {
    VDisplayProxy::Instance()->PushPage(EtmSoftwareTargetScreen(4));
}

// 0x0020a9ac VETMSoftwarePage::OnBtnBluetoothClicked
void VETMSoftwarePage::OnBtnBluetoothClicked() {
    VDisplayProxy::Instance()->PushPage(EtmSoftwareTargetScreen(5));
}

// 0x0020a9c0 VETMSoftwarePage::OnBtnMirrorlinkClicked
void VETMSoftwarePage::OnBtnMirrorlinkClicked() {
    VDisplayProxy::Instance()->PushPage(EtmSoftwareTargetScreen(6));
}

// 0x0020a9d4 VETMSoftwarePage::OnBtnCarplayClicked
void VETMSoftwarePage::OnBtnCarplayClicked() {
    VDisplayProxy::Instance()->PushPage(EtmSoftwareTargetScreen(7));
}

// 0x0020a9e8 VETMSoftwarePage::OnBtnAndroidautoClicked
void VETMSoftwarePage::OnBtnAndroidautoClicked() {
    VDisplayProxy::Instance()->PushPage(EtmSoftwareTargetScreen(8));
}

// 0x0020a738 VETMSoftwarePage::IgdtKeyHandler
unsigned VETMSoftwarePage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmSoftware, ev->code);
}
