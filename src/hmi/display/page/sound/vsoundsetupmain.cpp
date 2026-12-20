#include "display/page/sound/vsoundsetupmain.h"
#include "display/page/sound/vsoundsetupdata.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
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

// 0x001b4520 VSoundSetupMain::IgdtKeyHandler
unsigned VSoundSetupMain::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    return ev ? SoundKey(0xe6, ev->code) : 0;
}

// 0x001b4ea0 VSoundSetupMain::VSoundSetupMain
VSoundSetupMain::VSoundSetupMain() {
    IgdtButton* back = ControlCreator::CreateButton(this, 0xe6, 0x40102666, 719, 1, 61, 61, 1);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBackBtnClicked()));
    ControlCreator::CreateComposite(this, 0xe6, 0x4010266c, 0, 61, 800, 12, 1);
    TintSoundItems(0x421057f2, 3);
    hmi_wrapper_igdt_set_text_id(0xa93, 0x19ddd);

    const uint32_t tags[] = {0x4010264a, 0x4010264f, 0x40102654, 0x4010265a, 0x4010265f};
    const uint32_t labels[] = {0x1a075, VDiagProxy::Instance()->GetSpeakerCount() == 2 ? 0x19d0cu : 0x19e9fu,
                               0x19d20, 0x19d5e, 0x19cf8};
    ItemContainer rows;
    CompositeItem* cursor = ControlCreator::CreateComposite(this, 0xe6, 0x40102665, 22, 63, 758, 71, 3);
    TintSoundItems(0x421057e0, 9);
    for (int i = 0; i < 5; ++i) {
        const int y = 63 + i * 68;
        m_rows[i] = i == 4 ? ControlCreator::CreateSelectButton(0xe6, tags[i], 22, y, 758, 71, 1)
                           : ControlCreator::CreateButton(0xe6, tags[i], 22, y, 758, 71, 1);
        if (!m_rows[i]) continue;
        StyleRow(m_rows[i], cursor, labels[i]);
        connect(m_rows[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnRowClicked(Item*)));
        rows.push_back(m_rows[i]);
    }
    if (m_rows[2]) {
        if (IgdtTextItem* text = m_rows[2]->GetTextItem(1)) text->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
    }
    if (m_rows[4]) static_cast<VSelectButtonCtrl*>(m_rows[4])->SetSelectIndex(VDisplayProxy::Instance()->GetTouchTone());
    m_list = new StaticList(22, 63, 758, 411, rows, 0, 0x40102649, 0x40102664, 68, -3);
    AddChild(m_list);

    const uint32_t options[] = {0x19b80, 0x19ba6, 0x19bd0, 0x19c0e, 0x19c3a, 0x19c6d};
    const uint32_t presetTags[] = {0x40102670, 0x40102674, 0x40102679, 0x4010267e, 0x40102683, 0x40102688};
    cursor = ControlCreator::CreateComposite(this, 0xe6, 0x4010268d, 401, 63, 376, 71, 3);
    TintSoundItems(0x42105838, 9);
    ItemContainer choices;
    for (int i = 0; i < 6; ++i) {
        const int y = 63 + i * 68;
        m_presets[i] = ControlCreator::CreateSelectButton(0xe6, presetTags[i], 401, y, 376, 71, 0);
        if (!m_presets[i]) continue;
        StyleRow(m_presets[i], cursor, options[i]);
        if (i) m_presets[i]->SetDivider(ControlCreator::CreateComposite(this, 0xe6, presetTags[i] + 4,
                                                                       412, y + 1, 352, 2, 1));
        connect(m_presets[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnPresetClicked(Item*)));
        choices.push_back(m_presets[i]);
    }
    StaticList* list = new StaticList(401, 63, 376, 408, choices, 0, 0x4010266e, 0, 68, -3);
    CompositeItem* bg = ControlCreator::CreateComposite(0xe6, 0x4010266f, 377, 40, 424, 458, 3);
    m_dropdown = new VDropdownCtrl(6, list, 0x1000d1a, 0x1000d1b, bg, 0);
    m_dropdown->ShowDropDown(false, 0, true);
    AddChild(m_dropdown);
    ControlCreator::CreateComposite(this, 0xe6, 0x40102664, 0, 63, 800, 411, 3);
    SetPreset(VAudioProxy::Instance()->GetSetting(0x0d));
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) m_list->RemoveItem(2, true);
}

// 0x001b4670 VSoundSetupMain::Start
void VSoundSetupMain::Start() {
    VBasePage::Start();
    FocusList();
}

// 0x001b4698 VSoundSetupMain::PopFront
void VSoundSetupMain::Resume() {
    VBasePage::Resume();
    FocusList();
}

// Stock 0x001b4dbc (no decompile export)
void VSoundSetupMain::OnVisibilityChanged(Item* item) {
    if (IsActive() && item == m_dropdown) FocusList();
}

void VSoundSetupMain::FocusList() {
    (m_dropdown->IsVisible() ? m_dropdown->GetList() : m_list)->TakeCursor();
}

// 0x001b47c0 VSoundSetupMain::OnBackBtnClicked
void VSoundSetupMain::OnBackBtnClicked() {
    VDisplayProxy* display = VDisplayProxy::Instance();
    const int mode = VAudioProxy::Instance()->GetAudioMode();
    VPageManager* pages = VPageManager::Instance();
    // Stock 0x00054ab0 returns to the active source when the setup
    // underneath Sound belongs to a source that is no longer playing.
    if (VSoundSetupData::BackToSource(pages->FindPage(0x53), pages->FindPage(0xfa), mode))
        display->InsertPage(display->GetMainPage());
    else
        display->RemovePage(0xe6);
}

// 0x001b4880 VSoundSetupMain::OnEQBtnClicked
void VSoundSetupMain::OnRowClicked(Item* item) {
    if (item == m_rows[2]) {
        m_dropdown->ShowDropDown(!m_dropdown->IsVisible(), 0, true);
    } else if (item == m_rows[4]) {
        VDisplayProxy* display = VDisplayProxy::Instance();
        display->SetTouchTone(!display->GetTouchTone());
        static_cast<VSelectButtonCtrl*>(m_rows[4])->SetSelectIndex(display->GetTouchTone());
    } else {
        VSoundSetupData::Instance()->SetCursorShown(VCursorLogic::Instance()->IsCursorShown());
        VDisplayProxy::Instance()->PushPage(item == m_rows[0] ? 0xfe : item == m_rows[1] ? 0xf6 : 0xf7);
    }
}

// 0x001b4994 VSoundSetupMain::OnPresetClicked
void VSoundSetupMain::OnPresetClicked(Item* item) {
    for (int i = 0; i < 6; ++i) {
        if (item != m_presets[i]) continue;
        const int preset = (i + 5) % 6;
        VAudioProxy::Instance()->SetSetting(0x0d, preset);
        SetPreset(preset);
        m_dropdown->ShowDropDown(false, 0, true);
        return;
    }
}

void VSoundSetupMain::SetPreset(int preset) {
    const uint32_t names[] = {0x19b8f, 0x19bba, 0x19be4, 0x19c22, 0x19c4e, 0x19b71};
    if (preset < 0 || preset >= 6) return;
    if (m_rows[2]) m_rows[2]->SetText(1, names[preset]);
    if (m_rows[3]) m_rows[3]->SetState(preset == 5 ? 0 : 2);
    m_dropdown->SetActive((preset + 1) % 6);
}

// 0x001b4a64 VSoundSetupMain::ReceiveMsg
void VSoundSetupMain::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgAudio && msg.grp == 0x3f && msg.len >= 3 && msg.data[0] == 0x0d)
        SetPreset(VAudioProxy::Instance()->GetSetting(0x0d));
}
