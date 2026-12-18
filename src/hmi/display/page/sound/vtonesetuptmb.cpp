#include "display/page/sound/vtonesetuptmb.h"
#include "display/page/sound/vsoundsetupdata.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/vigdtexpandsliderctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

// 0x001be810 VToneSetupTMB::VToneSetupTMB
VToneSetupTMB::VToneSetupTMB() {
    IgdtButton* back = ControlCreator::CreateButton(this, 0xf7, 0x40102d36, 719, 1, 61, 61, 1);
    IgdtButton* reset = ControlCreator::CreateButton(this, 0xf7, 0x40102d30, 629, 1, 90, 61, 1);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBackBtnClicked()));
    connect(reset, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnRestBtnClicked()));
    ControlCreator::CreateComposite(this, 0xf7, 0x40102d3c, 0, 61, 800, 12, 1);
    ControlCreator::CreateComposite(this, 0xf7, 0x40102d3d, 2, 63, 797, 415, 3);
    TintSoundItems(0x421065b8, 3);
    hmi_wrapper_igdt_set_text_id(0xc53, 0x1a0f2);
    const uint32_t labels[] = {0x1a098, 0x1a0b5, 0x1a0d2};
    const uint32_t colors[] = {0x421065c6, 0x421065dc, 0x421065f3};
    for (int i = 0; i < 3; ++i) {
        hmi_wrapper_igdt_set_text_id(0xc54 + i, labels[i]);
        TintSoundItems(colors[i] - 2, 1, 0xffff0000);
        TintSoundItems(colors[i], 2);
        m_slider[i] = new VIgdtExpandSliderCtrl(this, i);
        m_slider[i]->SetValue(VAudioProxy::Instance()->GetSetting(0x0e + i));
        connect(m_slider[i], SIGNAL(SigValue(int,int32_t)), this, SLOT(OnValueChanged(int,int32_t)));
    }
}

// 0x001bfa64 VToneSetupTMB::OnRestBtnClicked
void VToneSetupTMB::OnRestBtnClicked() {
    for (int i = 2; i >= 0; --i) {
        VAudioProxy::Instance()->SetSetting(0x0e + i, 9);
        m_slider[i]->SetValue(9);
    }
}

// 0x001bfb0c VToneSetupTMB::OnBassValueChanged
void VToneSetupTMB::OnValueChanged(int row, int32_t value) {
    VAudioProxy::Instance()->SetSetting(0x0e + row, value);
}

void VToneSetupTMB::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgAudio && msg.grp == 0x3f && msg.len >= 3 && msg.data[0] >= 0x0e && msg.data[0] <= 0x10)
        m_slider[msg.data[0] - 0x0e]->SetValue(VAudioProxy::Instance()->GetSetting(msg.data[0]));
}

// 0x001bfaf8 VToneSetupTMB::OnBackBtnClicked
void VToneSetupTMB::OnBackBtnClicked() {
    VDisplayProxy::Instance()->RemovePage(0xf7);
}
