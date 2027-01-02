// Stock source: display/page/etm/vetmadjustvalue.cpp
#include "display/page/etm/vetmadjustvalue.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"

#include <string.h>
#include <unistd.h>

#include <QtCore/QString>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmAdjustValue = 0x4b;

const char* AdjustTitle(int type) {
    switch (type) {
    case 0: return "Non RDS detect (sec)";
    case 1: return "Timer speed tune trigger (msec)";
    case 2: return "n speed tune trigger";
    case 3: return "n speed tune multipier FM";
    case 4: return "n speed tune multipier AM";
    case 5: return "HMI Brightness";
    default: return "";
    }
}

} // namespace

// 0x00224368 VETMAdjustValuerPage::VETMAdjustValuerPage
VETMAdjustValuerPage::VETMAdjustValuerPage()
    : m_type(6),
      m_auto_brightness(0),
      m_got_brightness(1),
      m_btn_add(0),
      m_btn_minus(0),
      m_btn_auto(0) {
    SetScreenId(kScrEtmAdjustValue);
    memset(&m_spec, 0, sizeof(m_spec));
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x421028b2, 3, tint);

    if (IgdtButton* back =
            ControlCreator::CreateButton(this, kScrEtmAdjustValue, 0x401012cf, 0x2cf, 1, 0x3d, 0x3d, 1)) {
        connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnBackButton(Item*,int32_t,int32_t,int32_t)));
    }
    ControlCreator::CreateComposite(this, kScrEtmAdjustValue, 0x401012d4, 0, 0x3d, 800, 0x0c, 1);

    m_btn_minus =
        ControlCreator::CreateButton(this, kScrEtmAdjustValue, 0x401012d8, 0xe6, 0xf0, 0x3d, 0x3d, 3);
    if (m_btn_minus) {
        connect(m_btn_minus, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnMinusButton(Item*,int32_t,int32_t,int32_t)));
    }

    m_btn_add =
        ControlCreator::CreateButton(this, kScrEtmAdjustValue, 0x401012d5, 0x1fe, 0xf0, 0x3d, 0x3d, 3);
    if (m_btn_add) {
        connect(m_btn_add, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnAddButton(Item*,int32_t,int32_t,int32_t)));
    }

    m_btn_auto =
        ControlCreator::CreateSelectButton(this, kScrEtmAdjustValue, 0x401012db, 0x16, 0x14f, 0x2f6, 0x47, 1);
    if (m_btn_auto) {
        m_btn_auto->SetTextColor(0xff1a1a1a, 0x66666666);
        m_btn_auto->SetText(0, "Auto Brightness");
        if (IgdtTextItem* t = m_btn_auto->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_btn_auto, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnToneBtnClicked(Item*,int32_t,int32_t,int32_t)));
    }
}

// 0x00224880 VETMAdjustValuerPage::~VETMAdjustValuerPage
VETMAdjustValuerPage::~VETMAdjustValuerPage() {}

// 0x00224b5c VETMAdjustValuerPage::init_screen
void VETMAdjustValuerPage::InitScreen() {
    EtmSettingData s;
    memset(&s, 0, sizeof(s));
    VETMData::Instance()->GetEtmSettingData(&s);

    hmi_wrapper_igdt_set_text_qstring(0x418, QString::fromAscii(AdjustTitle(m_type)));
    if (!EtmAdjustLoadSpec(m_type, s.bytes, &m_spec)) return;

    if (m_type == 5) {
        if (m_got_brightness == 0) {
            if (m_btn_auto) {
                m_btn_auto->SetVisibility(false);
                m_btn_auto->SetSelectIndex(0);
            }
            m_auto_brightness = 0;
            uint8_t day = 0;
            uint8_t night = 0;
            VPowerProxy::Instance()->GetBrightnessValues(&day, &night);
            m_spec.value = day;
            hmi_wrapper_igdt_set_text_qstring(0x419, QString::number(day));
        } else {
            if (m_btn_auto) m_btn_auto->SetVisibility(true);
        }
        return;
    }

    if (m_btn_auto) m_btn_auto->SetVisibility(false);
    UpdateScreen();
}

// 0x00224924 VETMAdjustValuerPage::updateScreen
void VETMAdjustValuerPage::UpdateScreen() {
    if (m_btn_minus) m_btn_minus->SetState(m_spec.value > m_spec.min_val ? 0 : 2);
    if (m_btn_add) m_btn_add->SetState(m_spec.value < m_spec.max_val ? 0 : 2);
    hmi_wrapper_igdt_set_text_qstring(0x419, QString::number(m_spec.value));
}

// 0x00224a10 VETMAdjustValuerPage::setValue
void VETMAdjustValuerPage::SetValue(bool inc) {
    EtmSettingData s;
    memset(&s, 0, sizeof(s));
    VETMData::Instance()->GetEtmSettingData(&s);

    if (!EtmAdjustApplyStep(m_type, &m_spec, inc, s.bytes)) {
        if (m_type != 5) UpdateScreen();
        return;
    }

    if (m_type == 5) {
        VPowerProxy::Instance()->onSendBrightnessValueToVIP(static_cast<uint8_t>(m_spec.value));
        if (m_auto_brightness) {
            m_auto_brightness = 0;
            if (m_btn_auto) m_btn_auto->SetSelectIndex(0);
        }
        return;
    }

    VAMFMProxy* amfm = VAMFMProxy::Instance();
    amfm->OnSendItem32Opera(s.bytes, 0x1a);
    amfm->OnBandQuery31Opera();
    UpdateScreen();
}

// VETMAdjustValuerPage::Start (stock 0x00225024, not exported by Ghidra)
void VETMAdjustValuerPage::Start() {
    m_got_brightness = 0;
    m_type = VETMData::Instance()->GetAdjustValueType();
    InitScreen();
    usleep(100000);
    VBasePage::Start();
}

// VETMAdjustValuerPage::OnReceiveMsg (stock 0x00225060, not exported by Ghidra)
void VETMAdjustValuerPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgPower || msg.grp != 0x74 || msg.sub != 1 || m_type != 5 || msg.len < 3) return;
    if (msg.data[0] != 0x84) return;
    m_got_brightness = 1;
    if (m_btn_auto) m_btn_auto->SetVisibility(true);
    uint8_t day = 0;
    uint8_t night = 0;
    VPowerProxy::Instance()->GetBrightnessValues(&day, &night);
    m_spec.value = day;
    if (night != 0) {
        m_auto_brightness = 1;
        if (m_btn_auto) m_btn_auto->SetSelectIndex(1);
        if (m_btn_minus) m_btn_minus->SetState(2);
        if (m_btn_add) m_btn_add->SetState(2);
        VPowerProxy::Instance()->onSendBrightnessValueToVIP(0xff);
        hmi_wrapper_igdt_set_text_qstring(0x419, QString::number(50));
    } else {
        m_auto_brightness = 0;
        if (m_btn_auto) m_btn_auto->SetSelectIndex(0);
        UpdateScreen();
    }
}

// 0x002251b0 VETMAdjustValuerPage::OnBackButton
void VETMAdjustValuerPage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    // Cancel: do not send any VMF write or modify VETMData.
    VDisplayProxy::Instance()->RemovePage(kScrEtmAdjustValue);
}

// 0x002251e0 VETMAdjustValuerPage::OnMinusButton
void VETMAdjustValuerPage::OnMinusButton(Item*, int32_t, int32_t, int32_t) {
    SetValue(false);
    UpdateScreen();
}

// 0x002251c4 VETMAdjustValuerPage::OnAddButton
void VETMAdjustValuerPage::OnAddButton(Item*, int32_t, int32_t, int32_t) {
    SetValue(true);
    UpdateScreen();
}

// 0x002251fc VETMAdjustValuerPage::OnToneBtnClicked
void VETMAdjustValuerPage::OnToneBtnClicked(Item*, int32_t, int32_t, int32_t) {
    m_auto_brightness ^= 1u;
    if (m_auto_brightness == 0) {
        if (m_btn_add) m_btn_add->SetState(0);
        if (m_btn_minus) m_btn_minus->SetState(0);
        VPowerProxy::Instance()->onSendBrightnessValueToVIP(static_cast<uint8_t>(m_spec.value));
        if (m_btn_auto) m_btn_auto->SetSelectIndex(0);
        UpdateScreen();
    } else {
        if (m_btn_add) m_btn_add->SetState(2);
        if (m_btn_minus) m_btn_minus->SetState(2);
        VPowerProxy::Instance()->onSendBrightnessValueToVIP(0xff);
        if (m_btn_auto) m_btn_auto->SetSelectIndex(1);
        hmi_wrapper_igdt_set_text_qstring(0x419, QString::number(50));
    }
}

// VETMAdjustValuerPage::IgdtKeyHandler (stock 0x00224358, not exported by Ghidra)
unsigned VETMAdjustValuerPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}
