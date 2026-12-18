#include "display/page/sound/vsoundnormalvolumepopuppage.h"
#include "display/page/sound/vsoundsetupdata.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

// 0x0014c0ac VSoundNormalVolumePopupPage::VSoundNormalVolumePopupPage
VSoundNormalVolumePopupPage::VSoundNormalVolumePopupPage()
    : m_wide(VAppConnectProxy::Instance()->GetRegionMode() == 0) {
    ControlCreator::CreateComposite(this, 0xde, 0x4010258a, 0, 0, 800, 87, 3);
    CompositeItem* bg = ControlCreator::CreateComposite(this, 0xde, 0x4010258b, 87, 26, 582, 11, 1);
    m_valuefront = ControlCreator::CreateComposite(this, 0xde, 0x4010258c, 87, 26, 582, 11, 1);
    if (bg) {
        bg->SetX(m_wide ? 87 : 187);
        bg->SetSize(m_wide ? 689 : 582, 11);
    }
    if (m_valuefront) m_valuefront->SetX(m_wide ? 87 : 187);
    IgdtTextItem* text = new IgdtTextItem(0xa5b);
    AddChild(text);
    text->SetSize(m_wide ? 0 : 108, 27);
}

// 0x0014bf38 VSoundNormalVolumePopupPage::Start
void VSoundNormalVolumePopupPage::Start() {
    hmi_wrapper_igdt_set_branch(0x1000cd6, 0);
    InitDataToDynamicWare();
    VBasePage::Start();
    // Presentation is synchronous in the recreated IGDT wrapper (stock callback 0x14b940).
    hmi_wrapper_igdt_set_branch(0x1000cd6, 1);
}

// 0x0014ba68 VSoundNormalVolumePopupPage::InitDataToDynamicWare
void VSoundNormalVolumePopupPage::InitDataToDynamicWare() {
    VAudioProxy* audio = VAudioProxy::Instance();
    const int level = qMin(30, int(audio->GetVolumeStatus().active));
    if (m_valuefront) {
        m_valuefront->SetVisibility(level != 0);
        if (level) m_valuefront->SetSize(12 + (m_wide ? 677 : 570) * level / 30, 11);
    }
    const int mode = audio->GetAudioMode();
    const bool phone = mode == 9 || mode == 14 || mode == 17;
    TintSoundItems(0x421056ae, 3, phone ? 0xff309048 : 0xffc00010);
    hmi_wrapper_igdt_set_state(0x30014c0, phone ? 1 : 0);
    if (!m_wide) hmi_wrapper_igdt_set_text_id(0xa5b, phone ? 0x1b911 : 0x1b8f5);
}

void VSoundNormalVolumePopupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgAudio && msg.grp == 0x3f) InitDataToDynamicWare();
}
