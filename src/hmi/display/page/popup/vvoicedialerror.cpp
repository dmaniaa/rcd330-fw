// Stock source: display/page/popup/vvoicedialerror.cpp
#include "display/page/popup/vvoicedialerror.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xc6;
const uint8_t kSlot = 0xa7;
const unsigned kLineTextIds[6] = {0x9da, 0x9db, 0x9dc, 0x9dd, 0x9de, 0x9df};

} // namespace

// 0x003950dc hmi_eventhandler_popup_voice_dial_error
unsigned VVoicedialerror::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00395844 VVoicedialerror::VVoicedialerror
VVoicedialerror::VVoicedialerror()
    : m_background(0), m_backgroundline(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010251b, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010251c, 0x4e, 0x3c, 0x283, 3, 0);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x4010251e, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnOK) {
        if (IgdtTextItem* t = m_btnOK->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOkClick()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x00395f84 VVoicedialerror::~VVoicedialerror
VVoicedialerror::~VVoicedialerror() {}

// 0x00396008 VVoicedialerror::Start
void VVoicedialerror::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VVoicedialerror::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00396054 VVoicedialerror::OnOkClick
void VVoicedialerror::OnOkClick() {
    VDisplayProxy* display = VDisplayProxy::Instance();
    display->ClosePage(kSlot);
    display->RemovePage(0x6c);
}

// 0x00396080 VVoicedialerror::TouchScreenEvent
void VVoicedialerror::TouchScreenHandler(int32_t x, int32_t y, int raw_type) {
    if (m_btnOK) {
        const int32_t bx = m_btnOK->GetAbsX();
        const int32_t by = m_btnOK->GetAbsY();
        const int32_t bw = m_btnOK->GetWidth();
        const int32_t bh = m_btnOK->GetHeight();
        if (x >= bx && x <= bx + bw && y >= by && y <= by + bh) {
            return;
        }
    }
    if (raw_type == 5 && IsActive()) {
        VDisplayProxy::Instance()->ForceClosePage(kSlot);
    }
}

// 0x00395158 VVoicedialerror::InitDataToDynamicWare
void VVoicedialerror::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x1d215);
    if (m_btnOK) m_btnOK->SetText(0, 0x1b30e);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 2 || lang == 3 || lang == 4) {
        if (m_lines[1]) m_lines[1]->SetText(0x1d2e6);
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnOK) m_btnOK->SetY(0x61);
    } else {
        if (m_background) m_background->SetSize(800, 0xbc);
        if (m_backgroundline) m_backgroundline->SetY(0x3c);
        if (m_btnOK) m_btnOK->SetY(0x39);
    }
}
