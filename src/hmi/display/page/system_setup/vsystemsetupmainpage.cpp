#include "display/page/system_setup/vsystemsetupmainpage.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "control_logic/vcontroltask.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/slider.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {
// 0x00156d4c VSystemSetupMainPage::GetSetupScrollBar
Scrollbar* GetSetupScrollBar() {
    IgdtTextItem* const no_text = 0;
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x1000d9f, 0, 0x1000d9f, 0x1000d9f, 0, no_text, 0, 0);
    IgdtButton* down =
        new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x1000da0, 0, 0x1000da0, 0x1000da0, 0, no_text, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x4100008d, 0, 0x4100008d, 0x1000da1, 0, no_text,
                                      0, 0x4100008d);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x42105aca, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x42105acb, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x42105acc, 0));
    CompositeBackground* track = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, 2, parts, 0);
    track->SetSize(55, 402);
    IgdtButton* background =
        new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x401027c9, 0, track, no_text, 0, 0);
    Slider* indicator = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x401027c8, 0x401027c8, up, down, indicator, background, 0, 100, 6);
}

void Style(IgdtButton* button, CompositeItem* cursor) {
    button->SetCursor(cursor);
    button->SetTextColor(0xff1a1a1a, 0x66666666);
    if (IgdtTextItem* text = button->GetTextItem(0)) text->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    if (IgdtTextItem* text = button->GetTextItem(1)) text->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
}
}

unsigned VSystemSetupMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    return ev ? SoundKey(0xee, ev->code) : 0;
}

// 0x0015716c VSystemSetupMainPage::VSystemSetupMainPage
VSystemSetupMainPage::VSystemSetupMainPage() : m_list(0), m_dropdown(0), m_unmount(0) {
    IgdtButton* back = new IgdtButton(719, 1, 61, 61, 0, 0, 0x10001d, 0x1000391, 0,
                                      static_cast<IgdtTextItem*>(0), 0, 0);
    AddChild(back);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    ControlCreator::CreateComposite(this, 0xee, 0x40100a32, 0, 61, 800, 12, 1);
    TintSoundItems(0x42101443, 3, 0xffd88000);
    ItemContainer parts;
    for (int i = 0; i < 9; ++i)
        parts.push_back(new IgdtImageItem(i % 3 == 2 ? 32 : i % 3 * 8, i < 3 ? 63 : i < 6 ? 73 : 88,
                                          i % 3 == 1 ? 24 : 8, i < 3 ? 10 : 15, 0x4210159b + i, 0));
    CompositeItem* mask = new CompositeItem(0, 63, 800, 411, 0, 0, 3, parts, 0);
    mask->SetSize(800, 411);
    mask->SetVisibility(true);
    AddChild(mask);

    CompositeItem* cursor = ControlCreator::CreateComposite(this, 0xee, 0x401027c7, 22, 63, 758, 71, 3);
    TintSoundItems(0x42105ac1, 9, 0xffd88000);
    ItemContainer rows;
    for (int i = 0; i < 13; ++i) {
        const uint32_t tag = 0x4010277a + i * 6 - (i > 4);
        const int y = 63 + 68 * i;
        m_rows[i] = i == 4 ? ControlCreator::CreateSelectButton(0xee, tag, 22, y, 685, 71, 1)
                           : ControlCreator::CreateButton(0xee, tag, 22, y, 685, 71, 1);
        if (!m_rows[i]) continue;
        if ((i == 5 || i == 9) && m_rows[i]->GetTextItemCount() == 1)
            m_rows[i]->AddTextItem(new IgdtTextItem(i == 5 ? 0xb3d : 0xb42));
        Style(m_rows[i], cursor);
        connect(m_rows[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnRowClicked(Item*)));
        rows.push_back(m_rows[i]);
    }
    m_list = new StaticList(22, 63, 758, 411, rows, GetSetupScrollBar(), 0x40102779, 0x40100ad1, 68, -3);
    AddChild(m_list);

    const uint32_t tags[] = {0x401027d3, 0x401027d7, 0x401027dc, 0x401027e2, 0x401027f1, 0x401027f5};
    for (int first = 0; first <= 4; first += 4) {
        const int count = first ? 2 : 4;
        cursor = ControlCreator::CreateComposite(this, 0xee, first ? 0x401027fa : 0x401027e7, 364, 63, 340, 71, 3);
        TintSoundItems(first ? 0x42105b36 : 0x42105b05, 9, 0xffd88000);
        ItemContainer choices;
        for (int i = first; i < first + count; ++i) {
            const int y = 63 + (i - first) * 68;
            m_choices[i] = ControlCreator::CreateSelectButton(0xee, tags[i], 364, y, 340, 71, 0);
            if (!m_choices[i]) continue;
            Style(m_choices[i], cursor);
            if (i != first)
                m_choices[i]->SetDivider(ControlCreator::CreateComposite(this, 0xee, tags[i] + 4, 375, y + 1, 318, 2, 1));
            connect(m_choices[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnChoiceClicked(Item*)));
            choices.push_back(m_choices[i]);
        }
        StaticList* list = new StaticList(364, 63, 340, 411, choices, 0, first ? 0x401027ef : 0x401027d1, 0, 68, -3);
        CompositeItem* bg = ControlCreator::CreateComposite(0xee, first ? 0x401027f0 : 0x401027d2,
                                                            340, 40, 388, first ? 186 : 322, 3);
        VDropdownCtrl*& menu = first ? m_unmount : m_dropdown;
        // The highlighted copy sits above the mask, outside the scrolling main list.
        IgdtButton* header = ControlCreator::CreateButton(this, 0xee, first ? 0x401027e9 : 0x401027cb,
                                                         22, first ? 675 : 403, 685, 71, 1);
        if (header) Style(header, 0);
        menu = new VDropdownCtrl(count, list, first ? 0x1000dae : 0x1000da2, first ? 0x1000daf : 0x1000da3, bg, header);
        menu->ShowDropDown(false, 0, true);
        AddChild(menu);
    }
    m_dropdown->ShowItem(2, false);
    m_dropdown->ShowItem(3, false);
    SetViewOption();
    UpdateAllText();
}

// 0x00155da4 VSystemSetupMainPage::SetViewOption
void VSystemSetupMainPage::SetViewOption() {
    const bool mqb = VPowerProxy::Instance()->GetPlatformType() == 2;
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    m_list->RestoreAllItems(false);
    if (!mqb || !VDiagProxy::Instance()->GetTimeCoding()) m_list->RemoveItem(2, false);
    if (!region) m_list->RemoveItem(4, false);
    if (region != 2) m_list->RemoveItem(6, false);
    if (!mqb || !VDiagProxy::Instance()->GetUnitsCoding()) m_list->RemoveItem(7, false);
    if (!VBTProxy::Instance()->IsPhoneFunctionAvailable()) m_list->RemoveItem(8, false);
    m_list->UpdateList();
}

// 0x00154078 VSystemSetupMainPage::UpdateAllText
void VSystemSetupMainPage::UpdateAllText() {
    const uint32_t labels[] = {0x19458, 0x192f5, 0x19449,
        VAppConnectProxy::Instance()->GetRegionMode() == 2 ? 0x19354u : 0x19328u,
        0x1f595, 0x1939e, 0x192b8, 0x19467, 0x192cc, 0x19558, 0x19319, 0x19476, 0x192db};
    hmi_wrapper_igdt_set_text_id(0xb46, 0x194dd);
    for (int i = 0; i < 13; ++i)
        if (m_rows[i]) m_rows[i]->SetText(0, labels[i]);
    const int keyboard = VPSSProxy::Instance()->GetSetupField(kSetupKeyboard);
    if (m_rows[5]) m_rows[5]->SetText(1, keyboard ? 0x1928f : 0x1926b);
    const int region = VDisplayProxy::Instance()->GetRegion();
    const int regions[] = {0, 1, 0xff, 4, 2, 3};
    for (int i = 0; i < 6; ++i)
        if (regions[i] == region) hmi_wrapper_igdt_set_state(0x3001586, i);
    if (m_rows[9]) m_rows[9]->SetText(1, 0x19549);
    const uint32_t options[] = {0x1927f, 0x192a8, 0, 0, 0x1953a, 0x1f8};
    for (int i = 0; i < 6; ++i)
        if (m_choices[i] && options[i]) m_choices[i]->SetText(0, options[i]);
}

// 0x00155fec VSystemSetupMainPage::UpdateSoundAndBTState
void VSystemSetupMainPage::UpdateState() {
    const bool busy = VBTProxy::Instance()->GetCallNum() != 0;
    if (m_rows[0]) m_rows[0]->SetState(busy ? 2 : 0);
    if (m_rows[8]) m_rows[8]->SetState(busy ? 2 : 0);
    if (m_rows[4]) static_cast<VSelectButtonCtrl*>(m_rows[4])->SetSelectIndex(VPSSProxy::Instance()->GetExlap());
    VAudioProxy* audio = VAudioProxy::Instance();
    const bool sd = audio->IsMediaDeviceAvailable(3);
    const bool usb = audio->IsMediaDeviceAvailable(1) || audio->IsMediaDeviceAvailable(2);
    if (m_rows[9]) m_rows[9]->SetState(sd || usb ? 0 : 2);
    if (m_choices[4]) m_choices[4]->SetState(sd ? 0 : 2);
    if (m_choices[5]) m_choices[5]->SetState(usb ? 0 : 2);
}

void VSystemSetupMainPage::Start() {
    VBasePage::Start();
    // 0x153e28 uses event 8 for entry and 4 for exit. Pausing a subpage
    // keeps the setup session active.
    VPSSProxy::Instance()->SetSetupField(kSetupActive, 1);
    UpdateAllText();
    UpdateState();
    m_list->TakeCursor();
}

// 0x00153e28 VSystemSetupMainPage::Stop
// DEVIATION: the page lifecycle handles both branches of the stock callback.
void VSystemSetupMainPage::Stop() {
    VPSSProxy::Instance()->SetSetupField(kSetupActive, 0);
    VBasePage::Stop();
}

void VSystemSetupMainPage::Resume() {
    VBasePage::Resume();
    UpdateAllText();
    UpdateState();
    m_list->TakeCursor();
}

// 0x00156490 VSystemSetupMainPage::ReceiveMsg
void VSystemSetupMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == 0xe && msg.grp == 1) UpdateAllText();
    UpdateState();
}

// 0x00155cb0 VSystemSetupMainPage::OnVisibilityChanged
void VSystemSetupMainPage::OnVisibilityChanged(Item* item) {
    if (!IsActive() || !m_dropdown || !m_unmount) return;
    if (item == m_dropdown || item == m_unmount)
        (item->IsVisible() ? (item == m_dropdown ? m_dropdown : m_unmount)->GetList() : m_list)->TakeCursor();
}

// 0x00155230 VSystemSetupMainPage::OnBtnBackClicked
void VSystemSetupMainPage::OnBtnBackClicked() {
    VDisplayProxy* display = VDisplayProxy::Instance();
    display->InsertPage(display->GetMainPage());
}

// 0x00155240 VSystemSetupMainPage::OnBtnSoundClicked
void VSystemSetupMainPage::OnRowClicked(Item* item) {
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (item == m_rows[4]) {
        VPSSProxy* pss = VPSSProxy::Instance();
        pss->RequestExlap(!pss->GetExlap());
    } else if (item == m_rows[8]) {
        if (!VPowerProxy::Instance()->IsAccOn()) display->ShowPopPage(0x51);
        else if (VBTProxy::Instance()->IsBtSearching()) display->ShowPopPage(0x42);
        else if (VBTProxy::Instance()->IsBtPairing()) display->ShowPopPage(0x4d);
        else display->PushPage(0x5d);
    } else if (item == m_rows[5] || item == m_rows[9]) {
        const bool keyboard = item == m_rows[5];
        VDropdownCtrl* menu = keyboard ? m_dropdown : m_unmount;
        if (keyboard) m_dropdown->SetActive(VPSSProxy::Instance()->GetSetupField(kSetupKeyboard));
        menu->ShowDropDown(true, (m_list->GetItemY(keyboard ? 5 : 9) - m_list->GetScrollPos()) / 68, true);
    } else {
        const uint8_t screens[] = {0xe6, 0xef, 0xf2, 0xed, 0, 0, 0xe9, 0xf1, 0, 0, 0xeb, 0xf0, 0xea};
        for (int i = 0; i < 13; ++i)
            if (item == m_rows[i]) display->PushPage(screens[i]);
    }
}

// 0x001559d8 VSystemSetupMainPage::OnBtnDropdownKeypadItem1Clicked
void VSystemSetupMainPage::OnChoiceClicked(Item* item) {
    if (item == m_choices[0] || item == m_choices[1]) {
        VPSSProxy::Instance()->SetSetupField(kSetupKeyboard, item == m_choices[1]);
        UpdateAllText();
    } else {
        const bool sd = item == m_choices[4];
        const bool ipod = !sd && VAudioProxy::Instance()->IsMediaDeviceAvailable(1);
        VControlTask::Instance()->StartUnmountingTimer(1000, sd ? 2 : ipod ? 4 : 3);
        VMediaProxy::Instance()->OnUnmountOpera(sd ? 2 : ipod ? 4 : 1);
    }
    (item == m_choices[0] || item == m_choices[1] ? m_dropdown : m_unmount)->ShowDropDown(false, 0, true);
}
