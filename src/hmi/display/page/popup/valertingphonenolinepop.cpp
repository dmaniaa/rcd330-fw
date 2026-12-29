// Stock source: display/page/popup/valertingphonenolinepop.cpp
#include "display/page/popup/valertingphonenolinepop.h"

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

const uint8_t kScreen = 0x91;
const uint8_t kSlot = 0x28;

} // namespace

// 0x0012b330 scr_popup_alert_phone_no_line_free_event_handler
unsigned VAlertPhoneNoLinePop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0012b3f4 VAlertPhoneNoLinePop::VAlertPhoneNoLinePop
VAlertPhoneNoLinePop::VAlertPhoneNoLinePop()
    : m_backgroundline(0), m_background(0), m_text(0), m_btnBack(0) {
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010225b, 0x4e, 0x3c, 0x283, 3, 0);
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010225a, 0, 0, 800, 0xbc, 3);
    m_text = new IgdtTextItem(0x83c);
    if (m_text) {
        m_text->SetText("System Settings", 0);
        AddChild(m_text);
    }
    m_btnBack = ControlCreator::CreateButton(this, kScreen, 0x4010225c, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnBack) {
        connect(m_btnBack, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnBackClicked(Item*, int32_t, int32_t)));
    }
}

// 0x0012b270 VAlertPhoneNoLinePop::~VAlertPhoneNoLinePop
VAlertPhoneNoLinePop::~VAlertPhoneNoLinePop() {}

// 0x0012b3cc VAlertPhoneNoLinePop::Start
void VAlertPhoneNoLinePop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VAlertPhoneNoLinePop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

void VAlertPhoneNoLinePop::OnBtnBackClicked(Item*, int32_t, int32_t) {
    VDisplayProxy::Instance()->ClosePage(kSlot);
}
