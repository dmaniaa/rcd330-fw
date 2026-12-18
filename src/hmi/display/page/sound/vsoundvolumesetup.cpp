#include "display/page/sound/vsoundvolumesetup.h"
#include "display/page/sound/vsoundsetupdata.h"
#include "control_logic/input/vknobdriver.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/base/pagemanager.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vexpandbuttonctrl.h"
#include "display/controls/controlparts/vigdtlistexpandsliderctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

namespace {
const uint8_t selectors[] = {2, 6, 3, 0x1c, 7, 8, 9};
const int low[] = {5, 0, 0, 5};
const int high[] = {30, 7, 3, 20};
}

// 0x001b6ad8 VSoundVolumeSetup::IgdtKeyHandler
unsigned VSoundVolumeSetup::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    if ((ev->code >> 8) == 3 && VPowerProxy::Instance()->GetPlatformType() != 2) {
        VSoundVolumeSetup* page = static_cast<VSoundVolumeSetup*>(VPageManager::Instance()->FindPage(0xfe));
        if (page && page->m_edit >= 0 && page->m_edit < 4) return hmi_wrapper_igdt_release_key(3);
    }
    return SoundKey(0xfe, ev->code);
}

// 0x001b958c VSoundVolumeSetup::VSoundVolumeSetup
VSoundVolumeSetup::VSoundVolumeSetup() : m_edit(-1), m_focus(-1) {
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    const int platform = VPowerProxy::Instance()->GetPlatformType();
    m_visible[0] = m_visible[1] = true;
    m_visible[2] = platform != 2 || VDiagProxy::Instance()->HasParkingAid();
    m_visible[3] = region > 2;
    m_visible[4] = !(region == 2 && platform == 2) && VAppConnectProxy::Instance()->GetSubMode() != 1;
    m_visible[5] = VBTProxy::Instance()->IsBtFunctionAvailable() || region > 2;
    m_visible[6] = region != 1 && region != 2;
    ControlCreator::CreateComposite(this, 0xfe, 0x40103007, 0, 0, 800, 480, 3);
    ControlCreator::CreateComposite(this, 0xfe, 0x40103066, 0, 63, 800, 411, 3);
    IgdtButton* back = ControlCreator::CreateButton(this, 0xfe, 0x40103068, 719, 1, 61, 61, 1);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    ControlCreator::CreateComposite(this, 0xfe, 0x4010306e, 0, 61, 800, 12, 1);
    TintSoundItems(0x42106c46, 3);
    TintSoundItems(0x42106c34, 9);
    m_cursor = ControlCreator::CreateComposite(this, 0xfe, 0x40103067, 22, 63, 758, 68, 3);
    hmi_wrapper_igdt_set_text_id(0xe2f, 0x19e32);
    const uint32_t labels[] = {0x19eb3, 0x19f26, 0x1a01b, 0x1cafa, 0x19fa1, 0x19fe4, 0x1a02a};
    const uint32_t colors[] = {0x42106b50, 0x42106b97, 0x42106bba, 0x42106bd5};
    const uint32_t indicators[] = {0x42106b76, 0x42106bab, 0x42106bca, 0x42106bf1};
    for (int i = 0; i < 4; ++i) {
        TintSoundItems(colors[i], 1);
        TintSoundItems(indicators[i], high[i] - low[i] + 1);
        hmi_wrapper_igdt_set_state(0x3001ad3 + i, region ? 1 : 0);
        m_button[i] = new VExpandButtonCtrl(this, i);
        m_button[i]->SetText(labels[i]);
        connect(m_button[i], SIGNAL(SigClicked(int)), this, SLOT(OnExpandClicked(int)));
        m_slider[i] = new VIgdtListExpandSliderCtrl(this, i);
        m_slider[i]->SetRange(low[i], high[i]);
        connect(m_slider[i], SIGNAL(SigValue(int,int32_t)), this, SLOT(OnValueChanged(int,int32_t)));
    }
    const uint32_t listTags[] = {0x40103077, 0x40103091, 0x401030a9};
    const uint32_t choices[] = {0x16c5e, 0x16c7f, 0x16ca6};
    for (int i = 0; i < 3; ++i) {
        TintSoundItems(0x42106c7c + 60 * i, 9);
        m_level[i] = ControlCreator::CreateButton(this, 0xfe, 0x4010304e + 8 * i, 22, 335 + 68 * i, 758, 71, 1);
        if (m_level[i]) {
            // Stock OnScrollBarDisplayed (0x1b8c00), wide list without a scroll bar.
            hmi_wrapper_igdt_set_x(0x40103055 + 8 * i, 37);
            const uint32_t arrow = 0x42106c0a + 14 * i;
            hmi_wrapper_igdt_set_x(arrow, 725);
            hmi_wrapper_igdt_set_x(arrow + 1, 720);
            hmi_wrapper_igdt_set_x(arrow + 2, 725);
            if (IgdtTextItem* text = m_level[i]->GetTextItem(1)) text->SetX(426);
            m_level[i]->SetText(0, labels[i + 4]);
            m_level[i]->SetTextColor(0xff1a1a1a, 0x66666666);
            connect(m_level[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnRowClicked(Item*)));
        }
        ItemContainer rows;
        const uint32_t tag = listTags[i];
        for (int j = 0; j < 3; ++j) {
            const uint32_t id = tag + (j == 0 ? 2 : j == 1 ? 6 : 11);
            VSelectButtonCtrl* option = ControlCreator::CreateSelectButton(0xfe, id, 401, 63 + j * 68, 377, 71, 0);
            m_option[i][j] = option;
            if (!option) continue;
            option->SetText(0, choices[j]);
            option->SetTextColor(0xff1a1a1a, 0x66666666);
            connect(option, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnChoiceClicked(Item*)));
            rows.push_back(option);
        }
        StaticList* list = new StaticList(401, 63, 377, 411, rows, 0, tag, 0, 68, -3);
        CompositeItem* bg = ControlCreator::CreateComposite(0xfe, tag + 1, 340, 40, 388, 254, 3);
        m_menu[i] = new VDropdownCtrl(3, list, 0x10010d2 + i * 10, 0x10010d3 + i * 10, bg, 0);
        m_menu[i]->ShowDropDown(false, 0, true);
        AddChild(m_menu[i]);
    }
}

// 0x001b76b4 VSoundVolumeSetup::Start
void VSoundVolumeSetup::Start() {
    for (int i = 0; i < 7; ++i) SetValue(i, VAudioProxy::Instance()->GetSetting(selectors[i]));
    if (VSoundSetupData::Instance()->IsCursorShown()) m_focus = 0;
    VBasePage::Start();
    VAudioProxy::Instance()->SetVolumeFocus(0);
    Layout();
}

// 0x001b6c68 VSoundVolumeSetup::Stop
void VSoundVolumeSetup::Stop() {
    Select(-1);
    VAudioProxy::Instance()->SetSetting(0x1c, 0, 0);
    VBasePage::Stop();
}

void VSoundVolumeSetup::Pause() {
    VKnobDriver::SetSoundEditing(false);
    VBasePage::Pause();
}

// 0x001b6cf0 VSoundVolumeSetup::PopFront
void VSoundVolumeSetup::Resume() {
    VBasePage::Resume();
    VKnobDriver::SetSoundEditing(m_edit >= 0);
    if (m_edit >= 4) m_menu[m_edit - 4]->GetList()->TakeCursor();
}

// 0x001b7088 VSoundVolumeSetup::Update
void VSoundVolumeSetup::SetValue(int row, int value) {
    if (row < 4) {
        value = qBound(low[row], value, high[row]);
        m_slider[row]->SetValue(value);
        m_button[row]->SetValueText(QString::number(value));
    } else {
        const uint32_t names[] = {0x16c46, 0x16c70, 0x16c8e};
        value = qBound(0, value, 2);
        if (m_level[row - 4]) m_level[row - 4]->SetText(1, names[value]);
        m_menu[row - 4]->SetActive(value);
    }
}

void VSoundVolumeSetup::Layout() {
    // The supported PQ/MQB configurations have at most six visible rows.
    hmi_wrapper_igdt_set_x(0x40100343, -10000);
    if (m_cursor) m_cursor->SetX(m_focus < 0 ? -10000 : 22);
    int y = 63;
    for (int i = 0; i < 7; ++i) {
        if (m_cursor && i == m_focus) m_cursor->SetY(y);
        if (i < 4) {
            m_button[i]->MoveTo(y);
            m_button[i]->Show(m_visible[i]);
            m_button[i]->SetExpanded(m_edit == i);
            m_button[i]->SetFocused(m_focus == i);
            m_slider[i]->MoveTo(y + 61);
            m_slider[i]->Show(m_edit == i);
        } else if (IgdtButton* row = m_level[i - 4]) {
            row->SetY(y);
            row->SetVisibility(m_visible[i]);
            row->SetSelected(m_focus == i);
        }
        if (m_visible[i]) y += m_edit == i && i < 4 ? 136 : 68;
    }
}

// 0x001b7188 VSoundVolumeSetup::Select
void VSoundVolumeSetup::Select(int row, bool dismissMenu) {
    const bool closingMenu = m_edit >= 4;
    if (closingMenu) m_menu[m_edit - 4]->ShowDropDown(false, 0, true);
    if (row == m_edit) row = -1;
    m_edit = row;
    VKnobDriver::SetSoundEditing(row >= 0);
    if (!dismissMenu)
        VAudioProxy::Instance()->SetVolumeFocus(row >= 0 && row < 4 ? row + 1 : 0);
    Layout();
    if (row >= 4) {
        VDropdownCtrl* menu = m_menu[row - 4];
        menu->ShowDropDown(true, qBound(0, VAudioProxy::Instance()->GetSetting(selectors[row]), 2), true);
        menu->GetList()->TakeCursor();
    }
}

void VSoundVolumeSetup::OnRowClicked(Item* item) {
    m_focus = -1;
    for (int i = 0; i < 3; ++i) if (item == m_level[i]) return Select(i + 4);
}

void VSoundVolumeSetup::OnExpandClicked(int row) {
    m_focus = -1;
    Select(row);
}

void VSoundVolumeSetup::OnValueChanged(int row, int32_t value) {
    m_button[row]->SetValueText(QString::number(value));
    VAudioProxy::Instance()->SetSetting(selectors[row], value);
}

// 0x001b896c VSoundVolumeSetup::OnAuxQuietClicked
void VSoundVolumeSetup::OnChoiceClicked(Item* item) {
    if (m_edit < 4) return;
    for (int i = 0; i < 3; ++i) {
        if (item != m_option[m_edit - 4][i]) continue;
        VAudioProxy::Instance()->SetSetting(selectors[m_edit], i);
        SetValue(m_edit, i);
        Select(-1, true);
        return;
    }
}

bool VSoundVolumeSetup::DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev) {
    const bool handled = VBasePage::DispatchIgdtTouch(tag, ev);
    if (m_edit >= 4 && !m_menu[m_edit - 4]->IsVisible()) Select(-1, true);
    return handled;
}

// 0x001b76ec VSoundVolumeSetup::ReceiveMsg
void VSoundVolumeSetup::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && msg.grp == 0x1f && (msg.sub == 0x1c || msg.sub == 9)) {
        Select(-1);
        return;
    }
    if (msg.type != kDisplayMsgAudio || msg.grp != 0x3f || msg.len < 3) return;
    for (int i = 0; i < 7; ++i)
        if (msg.data[0] == selectors[i] || (i == 3 && msg.data[0] == 0x19))
            SetValue(i, VAudioProxy::Instance()->GetSetting(selectors[i]));
}

void VSoundVolumeSetup::Rotate(int step) {
    if (m_edit >= 4) {
        if (step > 0) VBasePage::RREUpHandler();
        else VBasePage::RREDnHandler();
    } else if (m_edit >= 0) {
        m_slider[m_edit]->Step(step);
    } else {
        if (m_focus < 0) m_focus = 0;
        else {
            int next = m_focus + step;
            while (next >= 0 && next < 7 && !m_visible[next]) next += step;
            if (next >= 0 && next < 7) m_focus = next;
        }
        Layout();
    }
}

void VSoundVolumeSetup::RREUpHandler() { Rotate(1); }
void VSoundVolumeSetup::RREDnHandler() { Rotate(-1); }

void VSoundVolumeSetup::RREPushHandler(int state) {
    if (m_edit >= 4) VBasePage::RREPushHandler(state);
    else if (state == 4 || state == 6 || state == 8 || state == 10) Select(m_edit >= 0 ? -1 : m_focus);
}

// 0x001b7fd0 VSoundVolumeSetup::OnBtnBackClicked
void VSoundVolumeSetup::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(0xfe);
}
