// Stock source: display/page/etm/vetmdevicespreferencestatus.cpp
#include "display/page/etm/vetmdevicespreferencestatus.h"

#include <stdio.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/slider.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmDevicesPreference = 0x33;

// 0x003a3794 VETMDevicesPreferenceStatusPage::GetDeviceListScrollBar
Scrollbar* CreateDeviceListScrollbar() {
    IgdtTextItem* const no_text = 0;
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x1000542, 0, 0x1000542, 0x1000542, 0, no_text, 0, 0);
    IgdtButton* down =
        new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x1000543, 0, 0x1000543, 0x1000543, 0, no_text, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x4100003f, 0, 0x4100003f, 0x1000544, 0, no_text,
                                      0, 0x4100003f);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x42101f0d, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x42101f0e, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x42101f0f, 0));
    CompositeBackground* track = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, 2, parts, 0);
    IgdtButton* background = new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x40100ef3, 0,
                                            static_cast<ButtonBackground*>(track), no_text, 0, 0);
    if (!knob) return 0;
    Slider* indicator = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x40100ef2, 0x40100ef2, up, down, indicator, background, 0, 100, 6);
}

} // namespace

// 0x003a3bb4 VETMDevicesPreferenceStatusPage::VETMDevicesPreferenceStatusPage
VETMDevicesPreferenceStatusPage::VETMDevicesPreferenceStatusPage()
    : m_list(0),
      m_btn_back(0),
      m_headline(0),
      m_scrollbar(0) {
    SetScreenId(kScrEtmDevicesPreference);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42101f10, 3, tint);
    TintSoundItems(0x42101f04, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmDevicesPreference, 0x40100ef4, 0, 0x3d, 800, 0x0c, 1);

    m_headline = new IgdtTextItem(0x330);
    m_headline->SetText("Devices Preference Status List", 0);
    AddChild(m_headline);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x1003bf, 0x1000545,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateComposite(this, kScrEtmDevicesPreference, 0x40100ef0, 0, 0x3f, 800, 0x1a2, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmDevicesPreference, 0x40100ef1, 0x16, 0x3f, 0x2f6, 0x47, 3);

    ItemContainer items;
    for (int i = 0; i < 10; ++i) {
        const uint32_t tag = 0x40100eb4u + static_cast<uint32_t>(i * 6);
        const int32_t y = 0x3f + i * 0x44;
        IgdtButton* btn = ControlCreator::CreateButton(kScrEtmDevicesPreference, tag, 0x16, y, 0x2ad, 0x47, 1);
        if (btn) {
            btn->SetCursor(cursor);
            items.push_back(btn);
        }
    }

    m_scrollbar = CreateDeviceListScrollbar();
    if (m_scrollbar) AddChild(m_scrollbar);

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, m_scrollbar, 0x40100eb3, 0x40100ef0, 0x44, -3);
    AddChild(m_list);

    for (int i = 0; i < 10; ++i) {
        IgdtButton* btn = dynamic_cast<IgdtButton*>(m_list->GetItem(i));
        if (!btn) continue;
        char label[16];
        snprintf(label, sizeof(label), "Device %d", i + 1);
        btn->SetText(0, label);
        btn->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t0 = btn->GetTextItem(0)) {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
    }
}

// 0x003a30cc VETMDevicesPreferenceStatusPage::~VETMDevicesPreferenceStatusPage
VETMDevicesPreferenceStatusPage::~VETMDevicesPreferenceStatusPage() {}

// 0x003a32d8 VETMDevicesPreferenceStatusPage::updateDeviceList
void VETMDevicesPreferenceStatusPage::UpdateDeviceList() {
    if (!m_list) return;
    // TODO(phase3i): populate device names from VAppConnectProxy::GetDeviceList (0x00348ca0)
    // once connect_mgr groups 0xc8 / 0xc9 are decoded.
    for (int i = 0; i < 10; ++i) {
        m_list->RemoveItem(i, false);
    }
}

// 0x003a374c VETMDevicesPreferenceStatusPage::Start
void VETMDevicesPreferenceStatusPage::Start() {
    SetActive(true);
    UpdateDeviceList();
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    VBasePage::Start();
}

// VETMDevicesPreferenceStatusPage::Stop (stock 0x003a32bc, outside Ghidra export)
void VETMDevicesPreferenceStatusPage::Stop() {
    VBasePage::Stop();
}

// 0x003a3708 VETMDevicesPreferenceStatusPage::PushBack
void VETMDevicesPreferenceStatusPage::Resume() {
    UpdateDeviceList();
    VBasePage::Resume();
    if (m_list) {
        m_list->RestoreAllItems(true);
        m_list->UpdateList();
        m_list->TakeCursor();
    }
}

// VETMDevicesPreferenceStatusPage::RREUpHandler (stock 0x003a3158, outside Ghidra export)
void VETMDevicesPreferenceStatusPage::RREUpHandler() {
    VCursorLogic::Instance()->RREUpHandler();
}

// 0x003a31c4 VETMDevicesPreferenceStatusPage::RREDnHandler
void VETMDevicesPreferenceStatusPage::RREDnHandler() {
    VCursorLogic::Instance()->RREDnHandler();
}

// VETMDevicesPreferenceStatusPage::RREPushHandler (stock 0x003a3230, outside Ghidra export)
void VETMDevicesPreferenceStatusPage::RREPushHandler(int state) {
    VCursorLogic::Instance()->RREPushHandler(state);
}

// 0x003a32a8 VETMDevicesPreferenceStatusPage::OnBtnBackClicked
void VETMDevicesPreferenceStatusPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmDevicesPreference);
}

// 0x003a3008 VETMDevicesPreferenceStatusPage::IgdtKeyHandler
unsigned VETMDevicesPreferenceStatusPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmDevicesPreference, ev->code);
}
