// Stock source: display/page/popup/vphonedialfailedpop.cpp
#include "display/page/popup/vphonedialfailedpop.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x90;
const uint8_t kSlot = 0x27;
const unsigned kLineTextIds[6] = {0x835, 0x836, 0x837, 0x838, 0x839, 0x83a};

} // namespace

// 0x00187efc scr_popup_alert_phone_dial_failed_event_handler
unsigned VPhoneDialFailedPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00188ce0 VPhoneDialFailedPop::VPhoneDialFailedPop
VPhoneDialFailedPop::VPhoneDialFailedPop()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102252, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102253, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x40102254, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnOK) {
        m_btnOK->SetY(0x39);
        if (IgdtTextItem* t = m_btnOK->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x00189540 VPhoneDialFailedPop::~VPhoneDialFailedPop
VPhoneDialFailedPop::~VPhoneDialFailedPop() {}

// 0x001895c4 VPhoneDialFailedPop::Start
void VPhoneDialFailedPop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// 0x001895ec VPhoneDialFailedPop::End
void VPhoneDialFailedPop::Stop() {
    VBasePage::Stop();
    VPhoneData::Instance()->SetUnknownNumFlag(false);
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00189638 VPhoneDialFailedPop::OnOKClicked
bool VPhoneDialFailedPop::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x00189658 VPhoneDialFailedPop::TouchScreenEvent
void VPhoneDialFailedPop::TouchScreenHandler(int32_t x, int32_t y, int raw_type) {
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

void VPhoneDialFailedPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x12432);
    }
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (m_lines[1]) m_lines[1]->SetText(0x12441);
    if (lang == 4 && m_lines[2]) m_lines[2]->SetText(0x124a7);

    if (VPhoneData::Instance()->GetUnknownNumFlag()) {
        if (m_lines[0]) m_lines[0]->SetText(0x10097);
    } else {
        const QByteArray num = VBTProxy::Instance()->GetDialFailedNum().toUtf8();
        if (m_lines[0]) m_lines[0]->SetText(num.constData(), 0);
    }

    const uint8_t reason = VBTProxy::Instance()->GetDialFailedStatus();
    if (reason == 1) {
        if (lang == 4) {
            if (m_lines[2]) m_lines[2]->SetText(0x124a7);
            if (m_lines[3]) m_lines[3]->SetText(0xfb02);
        } else {
            if (m_lines[2]) m_lines[2]->SetText(0xfb02);
        }
    } else if (reason == 2) {
        if (lang == 4) {
            if (m_lines[2]) m_lines[2]->SetText(0x124a7);
            if (m_lines[3]) m_lines[3]->SetText(0xfb44);
        } else {
            if (m_lines[2]) m_lines[2]->SetText(0xfb44);
        }
    }

    if (reason == 1 || reason == 2) {
        if (lang == 4) {
            if (m_background) m_background->SetSize(800, 0x134);
            if (m_backgroundline) m_backgroundline->SetY(0xb4);
            if (m_btnOK) m_btnOK->SetY(0xb1);
        } else {
            if (m_background) m_background->SetSize(800, 0x10c);
            if (m_backgroundline) m_backgroundline->SetY(0x8c);
            if (m_btnOK) m_btnOK->SetY(0x89);
        }
    } else if (lang == 4) {
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnOK) m_btnOK->SetY(0x89);
    } else {
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnOK) m_btnOK->SetY(0x61);
    }
}
