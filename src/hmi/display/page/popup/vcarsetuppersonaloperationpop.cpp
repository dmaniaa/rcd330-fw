// Stock source: display/page/popup/vcarsetuppersonaloperationpop.cpp
#include "display/page/popup/vcarsetuppersonaloperationpop.h"

#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x74;

} // namespace

// 0x003a7430 hmi_popup_car_setup_personal_operation_event_handler
unsigned vCarSetupPersnalOperationPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint16_t key = ev->code >> 8;
    const uint16_t act = ev->code & 0x0f;
    if ((act == 4 || act == 5) &&
        (key == 1 || key == 2 || key == 4 || key == 5 ||
         (key == 3 && VPowerProxy::Instance()->GetPlatformType() == 2))) {
        VDisplayProxy::Instance()->ForceClosePage(0xac);
    }
    return VDisplayProxy::Instance()->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x003a74ac vCarSetupPersnalOperationPop::vCarSetupPersnalOperationPop
vCarSetupPersnalOperationPop::vCarSetupPersnalOperationPop()
    : m_firstTxt(0), m_secondTxt(0), m_popBg(0) {
    m_popBg = ControlCreator::CreateComposite(this, kScreen, 0x40102186, 0, -3, 800, 0xbc, 3);
    m_firstTxt = new IgdtTextItem(0x77f);
    m_secondTxt = new IgdtTextItem(0x780);
    if (m_firstTxt) {
        AddChild(m_firstTxt);
        m_firstTxt->SetText("", 0);
    }
    if (m_secondTxt) {
        AddChild(m_secondTxt);
        m_secondTxt->SetText("", 0);
    }
}

// 0x003a7794 vCarSetupPersnalOperationPop::~vCarSetupPersnalOperationPop
vCarSetupPersnalOperationPop::~vCarSetupPersnalOperationPop() {}

// 0x003a7818 vCarSetupPersnalOperationPop::Start
void vCarSetupPersnalOperationPop::Start() {
    VBasePage::Start();
    if (m_firstTxt) {
        const uint8_t st = VBAPProxy::Instance()->GetCarStatus().persStatus;
        const int lang = VDisplayProxy::Instance()->GetLanguage();
        if (st == 4) {
            if (lang == 2 || lang == 4) {
                if (m_popBg) m_popBg->SetSize(800, 0x82);
                m_firstTxt->SetText(0x1ef08u);
                if (m_secondTxt) m_secondTxt->SetText(0x1efe1u);
            } else {
                if (m_popBg) m_popBg->SetSize(800, 0x5a);
                m_firstTxt->SetText(0x1ef08u);
            }
        } else if (st == 3) {
            if (lang == 1 || lang == 3) {
                if (m_popBg) m_popBg->SetSize(800, 0x5a);
                m_firstTxt->SetText(0x1ede4u);
            } else {
                if (m_popBg) m_popBg->SetSize(800, 0x82);
                m_firstTxt->SetText(0x1ede4u);
                if (m_secondTxt) m_secondTxt->SetText(0x1eea6u);
            }
        }
    }
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void vCarSetupPersnalOperationPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x003a7c98 vCarSetupPersnalOperationPop::ReceiveMsg
void vCarSetupPersnalOperationPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && msg.grp == 0x0c && msg.sub == 0x04 &&
        VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->ClosePage(0xac);
    }
}
