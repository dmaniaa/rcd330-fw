#include "display/page/system_setup/vsystemsetup_screensetuppage.h"
#include "display/page/sound/vsoundsetupdata.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/page/base/pagemanager.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

namespace {
void StyleRow(IgdtButton* button, CompositeItem* cursor, uint32_t label) {
    button->SetCursor(cursor);
    button->SetText(0, label);
    button->SetTextColor(0xff1a1a1a, 0x66666666);
    if (IgdtTextItem* text = button->GetTextItem(0)) text->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
}
}

// 0x0014f65c VSystemSetupScreensetupPage::IgdtKeyHandler
unsigned VSystemSetupScreensetupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    return ev ? SoundKey(0xef, ev->code) : 0;
}

// 0x00151590 VSystemSetupScreensetupPage::VSystemSetupScreensetupPage
VSystemSetupScreensetupPage::VSystemSetupScreensetupPage() {
    ControlCreator::CreateComposite(this, 0xef, 0x401027fb, 0, 0, 800, 480, 3);
    IgdtButton* back = new IgdtButton(719, 1, 61, 61, 0, 0, 0x10001d, 0x1000dbe, 0,
                                      static_cast<IgdtTextItem*>(0), 0, 0);
    AddChild(back);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBackBtnClicked()));
    ControlCreator::CreateComposite(this, 0xef, 0x40102811, 0, 61, 800, 12, 1);
    TintSoundItems(0x42105b80, 3, 0xffd88000);
    hmi_wrapper_igdt_set_text_id(0xb52, 0x18e16);

    const uint32_t tags[] = {0x401027fd, 0x401027ff, 0x40102807, 0x4010280d};
    const uint32_t labels[] = {0x193be, 0x18d50, 0x18cde, 0x18d97};
    ItemContainer rows;
    CompositeItem* cursor = ControlCreator::CreateComposite(this, 0xef, 0x40102810, 22, 63, 758, 71, 3);
    TintSoundItems(0x42105b77, 9);
    for (int i = 0; i < 4; ++i) {
        const int y = 63 + i * 68;
        m_rows[i] = i == 1 ? ControlCreator::CreateButton(0xef, tags[i], 22, y, 758, 71, 1)
                           : ControlCreator::CreateSelectButton(0xef, tags[i], 22, y, 758, 71, 1);
        if (!m_rows[i]) continue;
        StyleRow(m_rows[i], cursor, labels[i]);
        connect(m_rows[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnRowClicked(Item*)));
        rows.push_back(m_rows[i]);
    }
    m_list = new StaticList(22, 63, 758, 275, rows, 0, 0x401027fc, 0x4010280f, 68, -3);
    AddChild(m_list);
    ControlCreator::CreateComposite(this, 0xef, 0x4010280f, 0, 63, 800, 411, 3);
    const uint32_t options[] = {0x18388, 0x183c4, 0x183ec, 0x18422, 0x18468};
    const uint32_t brightnessTags[] = {0x4010281d, 0x40102821, 0x40102826, 0x4010282b, 0x40102830};
    cursor = ControlCreator::CreateComposite(this, 0xef, 0x40102835, 401, 63, 376, 71, 3);
    TintSoundItems(0x42105bc9, 9);
    ItemContainer choices;
    for (int i = 0; i < 5; ++i) {
        const int y = 63 + i * 68;
        m_choices[i] = ControlCreator::CreateSelectButton(0xef, brightnessTags[i], 401, y, 376, 71, 0);
        if (!m_choices[i]) continue;
        StyleRow(m_choices[i], cursor, options[i]);
        if (i) m_choices[i]->SetDivider(ControlCreator::CreateComposite(this, 0xef, brightnessTags[i] + 4,
                                                                       412, y + 1, 352, 2, 1));
        connect(m_choices[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBrightnessClicked(Item*)));
        choices.push_back(m_choices[i]);
    }
    StaticList* list = new StaticList(401, 63, 376, 408, choices, 0, 0x4010281b, 0, 68, -3);
    CompositeItem* bg = ControlCreator::CreateComposite(0xef, 0x4010281c, 377, 40, 424, 390, 3);
    IgdtButton* button = ControlCreator::CreateButton(this, 0xef, 0x40102813, 22, 131, 758, 71, 1);
    if (button) {
        StyleRow(button, cursor, 0x18d50);
        connect(button, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnKeypadClicked()));
    }
    m_dropdown = new VDropdownCtrl(5, list, 0x1000dbf, 0x1000dc0, bg, button);
    m_dropdown->ShowDropDown(false, 0, true);
    AddChild(m_dropdown);
}

void VSystemSetupScreensetupPage::Start() {
    VBasePage::Start();
    Refresh();
    FocusList();
}

void VSystemSetupScreensetupPage::Resume() {
    VBasePage::Resume();
    Refresh();
    FocusList();
}

void VSystemSetupScreensetupPage::OnVisibilityChanged(Item* item) {
    if (IsActive() && item == m_dropdown) FocusList();
}

void VSystemSetupScreensetupPage::FocusList() {
    (m_dropdown->IsVisible() ? m_dropdown->GetList() : m_list)->TakeCursor();
}

// 0x0014fd8c VSystemSetupScreensetupPage::OnBtnKeypadClicked
void VSystemSetupScreensetupPage::OnBtnKeypadClicked() {
    m_dropdown->ShowDropDown(false, 0, true);
    FocusList();
}

void VSystemSetupScreensetupPage::OnBackBtnClicked() {
    VDisplayProxy::Instance()->RemovePage(0xef);
}

// 0x0014f7c4 VSystemSetupScreensetupPage::OnBtnDisplayOffClicked
// Also dispatches 0x0014f948, 0x0014fa84 and 0x0014fc08.
void VSystemSetupScreensetupPage::OnRowClicked(Item* item) {
    VDisplayProxy* display = VDisplayProxy::Instance();
    VPSSProxy* pss = VPSSProxy::Instance();
    if (m_dropdown->IsVisible()) return;
    if (item == m_rows[0]) display->SetScreenOff(!display->ScreenOffEnabled());
    if (item == m_rows[1]) m_dropdown->ShowDropDown(true, 1, true);
    if (item == m_rows[2]) display->SetTouchTone(!display->GetTouchTone());
    if (item == m_rows[3]) pss->SetSetupField(kSetupClock, !pss->GetSetupField(kSetupClock));
    Refresh();
}

// 0x001513cc VSystemSetupScreensetupPage::OnBtnVeryBrightClicked
void VSystemSetupScreensetupPage::OnBrightnessClicked(Item* item) {
    for (int i = 0; i < 5; ++i) {
        if (item != m_choices[i]) continue;
        VPSSProxy::Instance()->SetSetupField(kSetupBrightness, i);
        m_dropdown->ShowDropDown(false, 0, true);
        SetBrightness(i);
        return;
    }
}

void VSystemSetupScreensetupPage::Refresh() {
    VDisplayProxy* display = VDisplayProxy::Instance();
    VPSSProxy* pss = VPSSProxy::Instance();
    if (m_rows[0]) static_cast<VSelectButtonCtrl*>(m_rows[0])->SetSelectIndex(display->ScreenOffEnabled());
    if (m_rows[2]) static_cast<VSelectButtonCtrl*>(m_rows[2])->SetSelectIndex(display->GetTouchTone());
    if (m_rows[3]) static_cast<VSelectButtonCtrl*>(m_rows[3])->SetSelectIndex(pss->GetSetupField(kSetupClock));
    SetBrightness(pss->GetSetupField(kSetupBrightness));
}

// 0x00150984 VSystemSetupScreensetupPage::SetBrightness
void VSystemSetupScreensetupPage::SetBrightness(int brightness) {
    const uint32_t names[] = {0x18356, 0x1839c, 0x183d8, 0x183fc, 0x18436};
    if (brightness < 0 || brightness >= 5) return;
    if (m_rows[1]) m_rows[1]->SetText(1, names[brightness]);
    m_dropdown->SetActive(brightness);
}
