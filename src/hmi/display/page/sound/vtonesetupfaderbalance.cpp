#include "display/page/sound/vtonesetupfaderbalance.h"
#include "display/page/sound/vsoundsetupdata.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/slider.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

// 0x001bffd8 VToneSetupFaderBalance::VToneSetupFaderBalance
VToneSetupFaderBalance::VToneSetupFaderBalance()
    : m_balanceOnly(VDiagProxy::Instance()->GetSpeakerCount() == 2),
      m_x(VAudioProxy::Instance()->GetSetting(0x0b)), m_y(VAudioProxy::Instance()->GetSetting(0x0c)) {
    ControlCreator::CreateComposite(this, 0xf6, 0x40102d07, 0, 0, 800, 480, 3);
    ControlCreator::CreateComposite(this, 0xf6, 0x40102d2f, 0, 63, 800, 417, 3);
    IgdtButton* back = ControlCreator::CreateButton(this, 0xf6, 0x40102d08, 719, 1, 61, 61, 1);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    ControlCreator::CreateComposite(this, 0xf6, 0x40102d0e, 0, 61, 800, 12, 1);
    TintSoundItems(0x42106578, 3);
    TintSoundItems(0x4210659a, 3);
    hmi_wrapper_igdt_set_text_id(0xc52, m_balanceOnly ? 0x19ccf : 0x19c81);
    const uint32_t tags[] = {0x40102d0f, 0x40102d21, 0x40102d27, 0x40102d1b, 0x40102d15};
    const int x[] = {488, 680, 584, 584, 584};
    const int y[] = {223, 223, 123, 323, 223};
    for (int i = 0; i < 5; ++i) {
        m_buttons[i] = ControlCreator::CreateButton(this, 0xf6, tags[i], x[i], y[i], 93, 97, 1);
        if (!m_buttons[i]) continue;
        if (m_balanceOnly && (i == 2 || i == 3)) m_buttons[i]->SetVisibility(false);
        connect(m_buttons[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnDirection(Item*)));
        if (i != 4) connect(m_buttons[i], SIGNAL(SigHold(Item*,int32_t,int32_t)), this, SLOT(OnDirection(Item*)));
    }
    IgdtImageItem* mark = new IgdtImageItem(190, 232, 80, 80, 0x4210659a, 0x40102d2d);
    m_crosshair = new Slider(mark, 0x40102d2e, 28, 72, 320, 320);
    AddChild(m_crosshair);
    if (m_balanceOnly) m_crosshair->SetRange(28, 144, 320, 0);
    m_crosshair->SetValue(m_x * 18, m_y * 18);
    VPowerProxy* power = VPowerProxy::Instance();
    const bool mqb = power->GetPlatformType() == 2;
    hmi_wrapper_igdt_set_branch(0x1000fc5, mqb ? 1 : 0);
    const int model = power->GetVehicleModel();
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    int state = model - 1;
    if (region == 0 && model > 10) state = 16;
    if (region == 1 && !mqb && (model == 0 || model == 7 || model > 26)) state = 18;
    hmi_wrapper_igdt_set_state(mqb ? 0x3001935 : 0x3001934, state);
}

// 0x001c09f4 VToneSetupFaderBalance::DispatchIgdtTouch
bool VToneSetupFaderBalance::DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev) {
    if (tag != 0x1000fc5 && tag != 0x40102d2e) return VBasePage::DispatchIgdtTouch(tag, ev);
    if (ev.type & IGDT_TOUCH_CANCEL_PAGE) return true;
    const int x = (qBound(70, int(ev.x), 390) - 70 + 17) / 18;
    const int y = (qBound(112, int(ev.y), 432) - 112 + 17) / 18;
    // DEVIATION: the display tick may drain several moves before Qt dispatches
    // timer events. Measure the stock 150 ms centre pause against elapsed time.
    const bool centre = qAbs(x - 9) <= 1 && (m_balanceOnly || qAbs(y - 9) <= 1);
    if ((ev.type & 0xff) == IGDT_TOUCH_PRESS) m_pause = QTime();
    if (centre) m_pause.restart();
    if (centre || (!m_pause.isNull() && m_pause.elapsed() < 150)) {
        SetPosition(9, 9, true);
    } else {
        m_pause = QTime();
        SetPosition(x, y, true);
    }
    return true;
}

// 0x001c132c VToneSetupFaderBalance::OnSliding
void VToneSetupFaderBalance::SetPosition(int x, int y, bool both) {
    x = qBound(0, x, 18);
    y = m_balanceOnly ? 4 : qBound(0, y, 18);
    VAudioProxy* audio = VAudioProxy::Instance();
    if (!m_balanceOnly && (both || y != m_y)) audio->SetSetting(0x0c, y);
    if (both || x != m_x) audio->SetSetting(0x0b, x);
    m_x = x;
    m_y = y;
    m_crosshair->SetValue(x * 18, y * 18);
}

void VToneSetupFaderBalance::OnDirection(Item* item) {
    if (item == m_buttons[4]) SetPosition(9, 9, true);
    else if (item == m_buttons[0]) SetPosition(m_x - 1, m_y);
    else if (item == m_buttons[1]) SetPosition(m_x + 1, m_y);
    else if (item == m_buttons[2]) SetPosition(m_x, m_y - 1);
    else SetPosition(m_x, m_y + 1);
}

void VToneSetupFaderBalance::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgAudio || msg.grp != 0x3f || msg.len < 3) return;
    if (msg.data[0] == 0x0b) m_x = VAudioProxy::Instance()->GetSetting(msg.data[0]);
    else if (msg.data[0] == 0x0c && !m_balanceOnly) m_y = VAudioProxy::Instance()->GetSetting(msg.data[0]);
    else return;
    m_crosshair->SetValue(m_x * 18, m_y * 18);
}

void VToneSetupFaderBalance::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(0xf6);
}
