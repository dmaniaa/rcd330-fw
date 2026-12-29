// Stock source: display/page/system_setup/vsystemsafecodeinputpage.cpp
#include "display/page/system_setup/vsystemsafecodeinputpage.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vigdteditfieldctrl.h"
#include "display/controls/controlparts/vkeypadctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::Item;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::VDynamicItem;
using STDPlusLogicalControlLibrary::VIgdtEditFieldCtrl;
using STDPlusLogicalControlLibrary::VKeyPadCtrl;

namespace {

const uint8_t kScreen = 0xe8;

struct DigitKeySpec {
    uint32_t tag;
    int32_t x, y;
    const char* label;
};

const DigitKeySpec kDigitKeys[10] = {
    {0x401026c5, 0xc5,  0x8b,  "1"},
    {0x401026c8, 0x14b, 0x8b,  "2"},
    {0x401026cb, 0x1d1, 0x8b,  "3"},
    {0x401026ce, 0xc5,  0xe0,  "4"},
    {0x401026d1, 0x14b, 0xe0,  "5"},
    {0x401026d4, 0x1d1, 0xe0,  "6"},
    {0x401026d7, 0xc5,  0x135, "7"},
    {0x401026da, 0x14b, 0x135, "8"},
    {0x401026dd, 0x1d1, 0x135, "9"},
    {0x401026e0, 0x14b, 0x18a, "0"},
};

const uint32_t kCharIconStates[24] = {
    0x3001515, 0x3001514, 0x3001516, 0x3001518, 0x3001517, 0x3001519,
    0x300151b, 0x300151a, 0x300151c, 0x300151e, 0x300151d, 0x300151f,
    0x3001521, 0x3001520, 0x3001522, 0x3001524, 0x3001523, 0x3001525,
    0x3001527, 0x3001526, 0x3001528, 0x300152a, 0x3001529, 0x300152b,
};

struct DividerSpec {
    uint32_t tag;
    int32_t x, y, w, h;
    int form;
};

const DividerSpec kDividers[13] = {
    {0x401026e6, 0x14a, 0x8d,  3,     0x53,  2},
    {0x401026e7, 0x1d0, 0x8d,  3,     0x53,  2},
    {0x401026e8, 0x14a, 0xe2,  3,     0x53,  2},
    {0x401026e9, 0x1d0, 0xe2,  3,     0x53,  2},
    {0x401026ea, 0x14a, 0x14b, 3,     0x53,  2},
    {0x401026eb, 0x1d0, 0x14b, 3,     0x53,  2},
    {0x401026ec, 0x14a, 0x18c, 3,     0x53,  2},
    {0x401026ed, 0x1d0, 0x18c, 3,     0x53,  2},
    {0x401026ee, 0xbc,  0x88,  3,     0x15c, 2},
    {0x401026ef, 0x25f, 0x88,  3,     0x15c, 2},
    {0x401026f0, 0xca,  0xdf,  0x18b, 3,     1},
    {0x401026f1, 0xca,  0x134, 0x18b, 3,     1},
    {0x401026f2, 0xca,  0x189, 0x18b, 3,     1},
};

} // namespace

// 0x0037ca88 hmi_system_safecode_input_event_handler
unsigned VSystemSafecodeInputPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return VDisplayProxy::Instance()->ReleasePopupHardKey(ev->code >> 8, *VPageManager::Instance());
}

// 0x0037d390 VSystemSafecodeInputPage::VSystemSafecodeInputPage
VSystemSafecodeInputPage::VSystemSafecodeInputPage()
    : m_headline(0),
      m_btn_back(0),
      m_keypad(0),
      m_editField(0),
      m_btn_backspace(0),
      m_btn_ok(0),
      m_btn_subspellerArrow(0),
      m_subspeller_pre(0),
      m_subspeller_next(0),
      m_subspeller(0),
      m_flywindow_inactive(0),
      m_subspeller_open(0),
      m_char_count(0) {
    m_btn_back = ControlCreator::CreateButton(this, kScreen, 0x401026b1, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_btn_back) {
        m_btn_back->SetVisibility(false);
        connect(m_btn_back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBackBtnClicked(Item*, int32_t, int32_t, int32_t)));
    }

    m_headline = new IgdtTextItem(0xad3);
    if (m_headline) {
        AddChild(m_headline);
        m_headline->SetText(0x1867d);
    }

    ControlCreator::CreateComposite(this, kScreen, 0x401026b7, 0, 0x3d, 800, 0xc, 1);
    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    hmi_wrapper_igdt_set_color(0x4210588f, accent);
    hmi_wrapper_igdt_set_color(0x42105890, accent);
    hmi_wrapper_igdt_set_color(0x42105891, accent);

    ItemContainer keys;
    for (int i = 0; i < 10; ++i) {
        IgdtButton* btn = ControlCreator::CreateButton(kScreen, kDigitKeys[i].tag, kDigitKeys[i].x,
                                                       kDigitKeys[i].y, 0x89, 0x58, 0);
        if (btn) {
            btn->SetText(0, kDigitKeys[i].label);
            if (IgdtTextItem* t = btn->GetTextItem(0)) {
                t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            }
        }
        keys.push_back(btn);
    }

    m_keypad = new VKeyPadCtrl(keys, VKeyPadCtrl::kTypeNumber, 0, 0);
    if (m_keypad) {
        AddChild(m_keypad);
        const bool enabled = VDisplayProxy::Instance()->GetSafeCodeRemainingAttempt() != 0;
        for (uint8_t d = 0; d < 10; ++d) {
            m_keypad->SetKeyEnabled(d, enabled);
        }
    }

    m_btn_backspace = ControlCreator::CreateButton(this, kScreen, 0x401026ba, 0x209, 0x46, 0x5b, 0x46, 3);
    if (m_btn_backspace) m_btn_backspace->SetState(2);

    m_btn_ok = ControlCreator::CreateButton(this, kScreen, 0x401026e3, 0x1d6, 400, 0x88, 0x4c, 3);
    if (m_btn_ok) {
        m_btn_ok->SetState(2);
        connect(m_btn_ok, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnOkClicked(Item*, int32_t, int32_t, int32_t)));
    }

    ControlCreator::CreateComposite(this, kScreen, 0x401026b8, 0xbc, 0x46, 0x14d, 0x46, 3);
    IgdtTextItem* entry_text = ControlCreator::CreateText(kScreen, 0x45100acd);
    VDynamicItem* entry_cursor = ControlCreator::CreateDynamicItem(kScreen, 0x430002af);
    m_editField = new VIgdtEditFieldCtrl(entry_text, 0xad4, entry_cursor, 4);
    if (m_editField) {
        AddChild(m_editField);
        if (m_keypad) {
            connect(m_keypad, SIGNAL(SigKeyClicked(uint32_t)), m_editField, SLOT(OnKeyClicked(uint32_t)));
        }
        connect(m_editField, SIGNAL(SigCharNum(int)), this, SLOT(OnCharNum(int)));
        connect(m_editField, SIGNAL(SigString(QString)), this, SLOT(OnString(QString)));
        if (m_btn_backspace) {
            connect(m_btn_backspace, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), m_editField,
                    SLOT(OnBackSpaceClick(Item*, int32_t, int32_t, int32_t)));
            connect(m_btn_backspace, SIGNAL(SigLongPress(Item*, int32_t, int32_t)), m_editField,
                    SLOT(OnBackSpaceLongPress(Item*, int32_t, int32_t)));
        }
    }

    ControlCreator::CreateComposite(this, kScreen, 0x401026bd, 0x19e, -4, 0xb3, 0x57, 3);
    ControlCreator::CreateComposite(this, kScreen, 0x401026be, 0x141, 0x37, 3, 0x44, 2);

    m_btn_subspellerArrow = new IgdtButton(0x1e0, 0x46, 0x2f, 0x26, 0x401026b9, 0x1000d38, 0x1007e0, 0x1000d39, 0,
                                           static_cast<IgdtTextItem*>(0), 0, 0x401026b9);
    if (m_btn_subspellerArrow) {
        AddChild(m_btn_subspellerArrow);
        m_btn_subspellerArrow->SetVisibility(true);
        m_btn_subspellerArrow->SetState(2);
        connect(m_btn_subspellerArrow, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnSubspellerArrowClicked(Item*, int32_t, int32_t, int32_t)));
    }

    m_subspeller_pre = ControlCreator::CreateButton(this, kScreen, 0x401026bf, 0x1a7, 4, 0x51, 0x47, 0);
    if (m_subspeller_pre && m_editField) {
        connect(m_subspeller_pre, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), m_editField,
                SLOT(OnPreClick(Item*, int32_t, int32_t, int32_t)));
    }

    m_subspeller_next = ControlCreator::CreateButton(this, kScreen, 0x401026c2, 0x1f7, 4, 0x51, 0x47, 0);
    if (m_subspeller_next && m_editField) {
        connect(m_subspeller_next, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), m_editField,
                SLOT(OnNextClick(Item*, int32_t, int32_t, int32_t)));
    }

    m_subspeller = ControlCreator::CreateDynamicItem(this, kScreen, 0x1000d3c);
    if (m_subspeller) m_subspeller->SetDynIndex(0);

    ControlCreator::CreateComposite(this, kScreen, 0x4010018e, 0, 0, 800, 0x1e0, 0);
    m_flywindow_inactive = ControlCreator::CreateDynamicItem(this, kScreen, 0x100004e);
    if (m_flywindow_inactive) m_flywindow_inactive->SetDynIndex(0);

    for (int i = 0; i < 13; ++i) {
        ControlCreator::CreateComposite(this, kScreen, kDividers[i].tag, kDividers[i].x, kDividers[i].y,
                                        kDividers[i].w, kDividers[i].h, kDividers[i].form);
    }
}

// 0x0037ce74 VSystemSafecodeInputPage::~VSystemSafecodeInputPage
VSystemSafecodeInputPage::~VSystemSafecodeInputPage() {}

// 0x0037cbb4 VSystemSafecodeInputPage::SetCharIcon
void VSystemSafecodeInputPage::SetCharIcon(bool arabic) {
    const int state = arabic ? 1 : 0;
    for (int i = 0; i < 24; ++i) {
        hmi_wrapper_igdt_set_state(kCharIconStates[i], state);
    }
}

// 0x0037caa4 VSystemSafecodeInputPage::InitDataToDynamicWare
void VSystemSafecodeInputPage::InitDataToDynamicWare() {
    if (m_btn_back) m_btn_back->SetVisibility(false);
    const bool enabled = VDisplayProxy::Instance()->GetSafeCodeRemainingAttempt() != 0;
    if (m_keypad) {
        for (uint8_t d = 0; d < 10; ++d) {
            m_keypad->SetKeyEnabled(d, enabled);
        }
    }
    if (m_btn_backspace) m_btn_backspace->SetState(2);
    if (m_btn_ok) m_btn_ok->SetState(2);
    if (m_btn_subspellerArrow) {
        m_btn_subspellerArrow->SetVisibility(true);
        m_btn_subspellerArrow->SetState(2);
    }
    m_pin = QString::fromAscii("");
    m_char_count = 0;
    if (m_editField) m_editField->ClearAll();
}

// 0x0037cf50 VSystemSafecodeInputPage::Start
void VSystemSafecodeInputPage::Start() {
    const bool arabic = VAppConnectProxy::Instance()->GetRegionMode() == 2 &&
                        VDisplayProxy::Instance()->GetLanguage() == 3;
    SetCharIcon(arabic);
    InitDataToDynamicWare();
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// Stock 0x0037cfb8 (no decompile export): VSystemSafecodeInputPage::End
void VSystemSafecodeInputPage::Stop() {
    if (m_editField) m_editField->End();
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// Stock 0x0037cfd0 (no decompile export): VSystemSafecodeInputPage::ReceiveMsg
void VSystemSafecodeInputPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgDisplay && msg.grp == 3) {
        if (VDisplayProxy::Instance()->GetSafeCodeRemainingAttempt() != 0) {
            InitDataToDynamicWare();
        }
    }
}

// 0x0037d030 VSystemSafecodeInputPage::OnBackBtnClicked
void VSystemSafecodeInputPage::OnBackBtnClicked(Item*, int32_t, int32_t, int32_t) {}

// 0x0037d034 VSystemSafecodeInputPage::OnOkClicked
void VSystemSafecodeInputPage::OnOkClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy* display = VDisplayProxy::Instance();
    uint8_t attempts = display->GetSafeCodeRemainingAttempt();
    const SafeCodePinResult res = EvaluateSafeCodePinSubmit(
        m_pin.toAscii().constData(), display->GetSystemSafecode().toAscii().constData(), &attempts);
    if (res == kSafeCodePinMatch) {
        display->SetSafeCodeUnlockSrc(0);
        display->UnlockSafeCode();
        return;
    }
    if (attempts != display->GetSafeCodeRemainingAttempt()) {
        display->SetSafeCodeRemainingAttempt(attempts);
        if (res == kSafeCodePinWrongLock && m_btn_ok) {
            m_btn_ok->SetState(2);
        }
    }
    display->ShowPopPage(0x71);
}

// 0x0037d120 VSystemSafecodeInputPage::OnSubspellerArrowClicked
void VSystemSafecodeInputPage::OnSubspellerArrowClicked(Item*, int32_t, int32_t, int32_t) {
    m_subspeller_open = (m_subspeller_open == 0) ? 1 : 0;
    if (m_subspeller) m_subspeller->SetDynIndex(m_subspeller_open);
    if (m_flywindow_inactive) m_flywindow_inactive->SetDynIndex(m_subspeller_open);
}

// 0x0037d244 VSystemSafecodeInputPage::OnString
void VSystemSafecodeInputPage::OnString(QString text) {
    m_pin = text;
}

// 0x0037d24c VSystemSafecodeInputPage::OnCharNum
void VSystemSafecodeInputPage::OnCharNum(int count) {
    m_char_count = count;
    if (count > 3) {
        if (m_keypad) {
            for (uint8_t d = 0; d < 10; ++d) m_keypad->SetKeyEnabled(d, false);
        }
        if (m_btn_backspace) m_btn_backspace->SetState(0);
        if (m_btn_ok) m_btn_ok->SetState(0);
        if (m_btn_subspellerArrow) m_btn_subspellerArrow->SetState(0);
        return;
    }
    const bool enabled = VDisplayProxy::Instance()->GetSafeCodeRemainingAttempt() != 0;
    if (m_keypad) {
        for (uint8_t d = 0; d < 10; ++d) m_keypad->SetKeyEnabled(d, enabled);
    }
    if (m_char_count < 1) {
        if (m_btn_backspace) m_btn_backspace->SetState(2);
        m_subspeller_open = 0;
        if (m_subspeller) m_subspeller->SetDynIndex(0);
        if (m_flywindow_inactive) m_flywindow_inactive->SetDynIndex(0);
        if (m_btn_subspellerArrow) m_btn_subspellerArrow->SetState(2);
        if (m_btn_ok) m_btn_ok->SetState(2);
        return;
    }
    if (m_btn_backspace) m_btn_backspace->SetState(0);
    if (m_btn_subspellerArrow) m_btn_subspellerArrow->SetState(0);
    if (m_btn_ok) m_btn_ok->SetState(2);
}
