// Stock source: display/page/service/vservice_fmam_monitors_main.cpp
#include "display/page/service/vservice_fmam_monitors_main.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"

#include <stdio.h>
#include <string.h>

#include <QtCore/QString>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "control_logic/subsystem/service/vserviceproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/service/vservice_data.h"
#include "display/page/sound/vsoundsetupdata.h"
#include "service/osal/osal_api.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrFmAmMonitors = 0xe0;

QString ToMonoSpaceQString(const char* ascii) {
    uint32_t src[100];
    uint32_t dst[100];
    memset(src, 0, sizeof(src));
    memset(dst, 0, sizeof(dst));
    int n = 0;
    for (; ascii && ascii[n] != '\0' && n < 99; ++n) {
        src[n] = static_cast<unsigned char>(ascii[n]);
    }
    VServiceData::Instance()->Convert2MonoSpace(dst, src);
    QString out;
    for (int i = 0; i < n && dst[i] != 0; ++i) {
        out.append(QChar(static_cast<ushort>(dst[i])));
    }
    return out;
}

QString FormatMonoFreq(uint8_t type, uint16_t freq) {
    char raw[32];
    memset(raw, 0, sizeof(raw));
    if (type == 0) {
        snprintf(raw, sizeof(raw), "%.1f ", static_cast<double>(freq) / 100.0);
    } else {
        snprintf(raw, sizeof(raw), "%u ", static_cast<unsigned>(freq));
    }
    QString out = ToMonoSpaceQString(raw);
    out.append(QChar(type == 0 ? 0xf848 : 0xf849));
    return out;
}

QString FormatMonoUInt(uint32_t val) {
    char raw[32];
    snprintf(raw, sizeof(raw), "%u", static_cast<unsigned>(val));
    return ToMonoSpaceQString(raw);
}

QString FormatMonoPs(const uint32_t ps[8]) {
    uint32_t src[10];
    uint32_t dst[10];
    memset(src, 0, sizeof(src));
    memset(dst, 0, sizeof(dst));
    for (int i = 0; i < 8; ++i) src[i] = ps[i];
    VServiceData::Instance()->Convert2MonoSpace(dst, src);
    QString out;
    for (int i = 0; i < 8 && dst[i] != 0; ++i) {
        out.append(QChar(static_cast<ushort>(dst[i])));
    }
    return out;
}

void CancelTunerActiveOps() {
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t state = amfm->GetTunerState();
    if (state == 3 || state == 2) {
        amfm->OnSeekCancelOpera();
    }
    if (state == 8 || state == 6 || state == 7) {
        amfm->OnScanCancleOpera();
    }
}

void StopTunerScanIfActive() {
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t state = amfm->GetTunerState();
    if (state == 8 || state == 6 || state == 7) {
        amfm->OnScanStopOpera();
    }
}

} // namespace

// 0x001e67bc VService_FMAMMonitorsMainPage::VService_FMAMMonitorsMainPage
VService_FMAMMonitorsMainPage::VService_FMAMMonitorsMainPage()
    : m_timeout_enabled(1),
      m_timeout_ticks(0),
      m_pHeadline(0),
      m_pFrequency(0),
      m_pPs(0),
      m_pQuality(0),
      m_pMultipath(0),
      m_pNk(0),
      m_pAntenna(0),
      m_pFieldstrengthLabel(0),
      m_pFieldstrengthValue(0),
      m_pMaxDb(0),
      m_pMinDb(0),
      m_pProgressbar(0),
      m_bar_x(0x9e),
      m_bar_y(0x17e),
      m_bar_w(0),
      m_bar_h(0x0f) {
    SetScreenId(kScrFmAmMonitors);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x421056f6, 6, tint);
    ControlCreator::CreateComposite(this, kScrFmAmMonitors, 0x401025c8, 0, 0, 800, 480, 3);
    m_pHeadline = ControlCreator::CreateText(this, kScrFmAmMonitors, 0x401025db);
    if (m_pHeadline) m_pHeadline->SetText(0x16bd4);

    ItemContainer div_parts;
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 0x0c, 0x421056f9, 0));
    div_parts.push_back(new IgdtImageItem(8, 0x3d, 0x0e, 0x0c, 0x421056fa, 0));
    div_parts.push_back(new IgdtImageItem(0x16, 0x3d, 8, 0x0c, 0x421056fb, 0));
    CompositeItem* divider = new CompositeItem(0, 0x3d, 800, 0x0c, 0x401025da, 0, 1, div_parts, 0);
    divider->SetVisibility(true);
    AddChild(divider);

    IgdtButton* btn_back =
        new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0x10001d, 0, 0x10001d, 0x1000cf7,
                       static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
            SLOT(OnBtnBackClicked(Item*,int32_t,int32_t,int32_t)));
    AddChild(btn_back);

    CompositeBackground* prev_bg =
        ControlCreator::CreateCompositeBackground(kScrFmAmMonitors, 0x401025dc, 0x21b, 1, 0x5a, 0x3d, 1);
    CompositeBackground* next_bg =
        ControlCreator::CreateCompositeBackground(kScrFmAmMonitors, 0x401025dd, 0x275, 1, 0x5a, 0x3d, 1);
    IgdtButton* btn_prev =
        new IgdtButton(0x21b, 1, 0x5a, 0x3d, 0x1007bc, 0, 0x1007bc, 0x1000cf8,
                       prev_bg, static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_prev, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
            SLOT(OnBtnPreviousClicked(Item*,int32_t,int32_t,int32_t)));
    AddChild(btn_prev);

    IgdtButton* btn_next =
        new IgdtButton(0x275, 1, 0x5a, 0x3d, 0x1007bd, 0, 0x1007bd, 0x1000cf9,
                       next_bg, static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_next, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
            SLOT(OnBtnNextClicked(Item*,int32_t,int32_t,int32_t)));
    AddChild(btn_next);

    if (CompositeItem* bg = ControlCreator::CreateComposite(this, kScrFmAmMonitors, 0x401025c9, 2, 0x3f, 0x31e, 0x19f, 3)) {
        bg->SetSize(0x31e, 0x19f);
    }

    const uint32_t kTextTags[8] = {
        0x401025cb, 0x401025cc, 0x401025cd, 0x401025cf,
        0x401025d0, 0x401025d2, 0x401025d3, 0x401025d4,
    };
    IgdtTextItem** kTextSlots[8] = {
        &m_pFrequency, &m_pPs, &m_pQuality, &m_pMultipath,
        &m_pNk, &m_pAntenna, &m_pFieldstrengthLabel, &m_pFieldstrengthValue,
    };
    for (int i = 0; i < 8; ++i) {
        *kTextSlots[i] = ControlCreator::CreateText(this, kScrFmAmMonitors, kTextTags[i]);
        if (*kTextSlots[i]) {
            (*kTextSlots[i])->SetText("", 0);
            (*kTextSlots[i])->SetColor(0xff1a1a1a);
        }
    }

    m_pMinDb = ControlCreator::CreateText(this, kScrFmAmMonitors, 0x401025d8);
    if (m_pMinDb) {
        m_pMinDb->SetText("20dB\xc2\xb5V", 1);
        m_pMinDb->SetX(0x32);
        m_pMinDb->SetY(0x177);
        m_pMinDb->SetSize(0x66, 0x1b);
        m_pMinDb->SetColor(0xff1a1a1a);
    }
    m_pMaxDb = ControlCreator::CreateText(this, kScrFmAmMonitors, 0x401025d9);
    if (m_pMaxDb) {
        m_pMaxDb->SetText("120dB\xc2\xb5V", 1);
        m_pMaxDb->SetX(0x28a);
        m_pMaxDb->SetY(0x177);
        m_pMaxDb->SetSize(0x66, 0x1b);
        m_pMaxDb->SetColor(0xff1a1a1a);
    }

    ControlCreator::CreateComposite(this, kScrFmAmMonitors, 0x401025d6, 0x9e, 0x17e, 0x1e6, 0x0f, 0);
    m_pProgressbar = ControlCreator::CreateComposite(this, kScrFmAmMonitors, 0x401025d7, 0x9e, 0x17e, 0xc4, 0x0f, 1);
    if (m_pProgressbar) {
        m_pProgressbar->SetVisibility(false);
        m_pProgressbar->SetSize(0, 0x0f);
    }
}

// 0x001e4474 VService_FMAMMonitorsMainPage::~VService_FMAMMonitorsMainPage
VService_FMAMMonitorsMainPage::~VService_FMAMMonitorsMainPage() {
    m_timeout_enabled = 0;
}

// Leaf stub at 0x001e4500 (outside Ghidra export): VService_FMAMMonitorsMainPage::GetScreenId
int VService_FMAMMonitorsMainPage::GetScreenId() const {
    return kScrFmAmMonitors;
}

// 0x001e67a4 VService_FMAMMonitorsMainPage::Start
void VService_FMAMMonitorsMainPage::Start() {
    VBasePage::Start();
    const uint8_t type = VServiceData::Instance()->GetFMAMShowType();
    DisplayTitle(type);
    InitContents(type);
    UpdateFiledstrength(type);
}

// 0x001e4508 VService_FMAMMonitorsMainPage::DisplayTitle
void VService_FMAMMonitorsMainPage::DisplayTitle(uint8_t type) {
    if (!m_pHeadline) return;
    if (type == 0) {
        m_pHeadline->SetText(0x16bd4);
    } else if (type == 1) {
        m_pHeadline->SetText(0x16c0a);
    }
}

// 0x001e5678 VService_FMAMMonitorsMainPage::InitContents
void VService_FMAMMonitorsMainPage::InitContents(uint8_t type) {
    if (type == 0) {
        if (m_pFrequency) m_pFrequency->SetTextArg(0x16b2e, QString());
        if (m_pPs) m_pPs->SetTextArg(0x16b9b, QString());
        if (m_pQuality) m_pQuality->SetTextArg(0x16bc0, QString());
        if (m_pMultipath) m_pMultipath->SetTextArg(0x16b56, QString());
        if (m_pNk) m_pNk->SetTextArg(0x16b7f, QString());
        if (m_pAntenna) m_pAntenna->SetTextArg(0x16b1a, QString());
    } else if (type == 1) {
        if (m_pFrequency) m_pFrequency->SetTextArg(0x169af, QString());
        if (m_pPs) m_pPs->SetTextArg(0x16a77, QString());
        if (m_pQuality) m_pQuality->SetTextArg(0x16aa4, QString());
        if (m_pMultipath) m_pMultipath->SetTextArg(0x16a2e, QString());
        if (m_pNk) m_pNk->SetTextArg(0x16a59, QString());
        if (m_pAntenna) m_pAntenna->SetTextArg(0x1697b, QString());
    }
}

// 0x001e45e8 VService_FMAMMonitorsMainPage::UpdateContents
void VService_FMAMMonitorsMainPage::UpdateContents(uint8_t type) {
    VServiceData* sd = VServiceData::Instance();
    const QString freq = FormatMonoFreq(type, sd->GetEngFrequency());
    uint32_t ps_raw[8];
    sd->GetEngPs(ps_raw);
    const QString ps = FormatMonoPs(ps_raw);
    const QString qual = FormatMonoUInt(sd->GetSignalQuality());
    const QString mp = FormatMonoUInt(sd->GetMultipath());
    const QString nk = FormatMonoUInt(sd->GetNK());
    const QString ant = FormatMonoUInt(sd->GetAntenna());
    if (type == 0) {
        if (m_pFrequency) m_pFrequency->SetTextArg(0x16b2e, freq);
        if (m_pPs) m_pPs->SetTextArg(0x16b9b, ps);
        if (m_pQuality) m_pQuality->SetTextArg(0x16bc0, qual);
        if (m_pMultipath) m_pMultipath->SetTextArg(0x16b56, mp);
        if (m_pNk) m_pNk->SetTextArg(0x16b7f, nk);
        if (m_pAntenna) m_pAntenna->SetTextArg(0x16b1a, ant);
    } else if (type == 1) {
        if (m_pFrequency) m_pFrequency->SetTextArg(0x169af, freq);
        if (m_pPs) m_pPs->SetTextArg(0x16a77, ps);
        if (m_pQuality) m_pQuality->SetTextArg(0x16aa4, qual);
        if (m_pMultipath) m_pMultipath->SetTextArg(0x16a2e, mp);
        if (m_pNk) m_pNk->SetTextArg(0x16a59, nk);
        if (m_pAntenna) m_pAntenna->SetTextArg(0x1697b, ant);
    }
}

// 0x001e6754 VService_FMAMMonitorsMainPage::UpdateFiledstrength
void VService_FMAMMonitorsMainPage::UpdateFiledstrength(uint8_t type) {
    uint8_t fs = VServiceData::Instance()->GetFieldstrength();
    if (fs > 120) fs = 120;
    const QString fs_text = FormatMonoUInt(fs);
    m_bar_w = ServiceFmAmFieldWidth(fs);
    if (type == 0) {
        if (m_pFieldstrengthLabel) m_pFieldstrengthLabel->SetText(0x16b42);
        if (m_pFieldstrengthValue) m_pFieldstrengthValue->SetTextArg(0x70a, fs_text);
    } else if (type == 1) {
        if (m_pFieldstrengthLabel) m_pFieldstrengthLabel->SetText(0x169f4);
        if (m_pFieldstrengthValue) m_pFieldstrengthValue->SetTextArg(0x6e4, fs_text);
    } else {
        return;
    }
    if (m_pProgressbar) {
        m_pProgressbar->SetVisibility(m_bar_w != 0);
        m_pProgressbar->SetSize(m_bar_w, m_bar_h);
    }
}

// 0x001e65ec VService_FMAMMonitorsMainPage::OnReceiveMsg
void VService_FMAMMonitorsMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgService || msg.len < 3) return;
    const uint8_t type = VServiceData::Instance()->GetFMAMShowType();
    bool is_full = false;
    // Stock 0x001e65ec zeroes field_strength on 0x3b updates in screen 0xe0.
    if (!VServiceData::Instance()->ApplyRadioMonitorMsg(
            msg.grp, msg.sub, msg.data, static_cast<uint16_t>(msg.len - 2u), false, &is_full)) {
        return;
    }
    UpdateContents(type);
    if (is_full) UpdateFiledstrength(type);
}

// 0x001e5c84 VService_FMAMMonitorsMainPage::OnBtnBackClicked
void VService_FMAMMonitorsMainPage::OnBtnBackClicked(Item*, int32_t, int32_t, int32_t) {
    const bool single_radio =
        VPowerProxy::Instance()->GetPlatformType() == 2 &&
        VPowerProxy::Instance()->GetCodingFlag88() == 1;
    VServiceData::Instance()->SetShowPageMode(single_radio ? 0 : 1);
    CancelTunerActiveOps();
    VDisplayProxy::Instance()->PushPage(0xe1);
    VDisplayProxy::Instance()->RemovePage(kScrFmAmMonitors);
}

// 0x001e5d50 VService_FMAMMonitorsMainPage::OnBtnPreviousClicked
void VService_FMAMMonitorsMainPage::OnBtnPreviousClicked(Item*, int32_t, int32_t, int32_t) {
    StopTunerScanIfActive();
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t state = amfm->GetTunerState();
    if (state == 3 || state == 2) {
        amfm->OnSeekStopOpera();
    } else {
        amfm->OnSeekDnOpera();
    }
}

// 0x001e5dc4 VService_FMAMMonitorsMainPage::OnBtnNextClicked
void VService_FMAMMonitorsMainPage::OnBtnNextClicked(Item*, int32_t, int32_t, int32_t) {
    StopTunerScanIfActive();
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t state = amfm->GetTunerState();
    if (state == 3 || state == 2) {
        amfm->OnSeekStopOpera();
    } else {
        amfm->OnSeekUpOpera();
    }
}

// 0x001e5e84 VService_FMAMMonitorsMainPage::RREUpHandler
void VService_FMAMMonitorsMainPage::RREUpHandler() {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScrFmAmMonitors) ||
            !VDisplayProxy::Instance()->IsPopupStackClear()) {
            return;
        }
    }
    StopTunerScanIfActive();
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t state = amfm->GetTunerState();
    if (state == 3 || state == 2) {
        amfm->OnSeekStopOpera();
    } else {
        amfm->OnManualSeekUpOpera();
    }
}

// 0x001e5f30 VService_FMAMMonitorsMainPage::RREDnHandler
void VService_FMAMMonitorsMainPage::RREDnHandler() {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScrFmAmMonitors) ||
            !VDisplayProxy::Instance()->IsPopupStackClear()) {
            return;
        }
    }
    StopTunerScanIfActive();
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t state = amfm->GetTunerState();
    if (state == 3 || state == 2) {
        amfm->OnSeekStopOpera();
    } else {
        amfm->OnManualSeekDnOpera();
    }
}

// Vtable slot 0x114 at 0x001e5fdc (outside Ghidra export): VService_FMAMMonitorsMainPage::RREPushHandler
void VService_FMAMMonitorsMainPage::RREPushHandler(int state) {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScrFmAmMonitors) ||
            !VDisplayProxy::Instance()->IsPopupStackClear()) {
            return;
        }
    }
    if (state != 4 && state != 6 && state != 8 && state != 10) return;
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t tstate = amfm->GetTunerState();
    if (tstate == 3 || tstate == 2) {
        amfm->OnSeekStopOpera();
        return;
    }
    if (tstate == 8 || tstate == 6 || tstate == 7) {
        amfm->OnScanStopOpera();
        return;
    }
    amfm->OnScanOpera();
}

// Stock vtable 0x8fcca0+0x104 points to TimeOut(int) (0x001e5e38), invoked by
// VPageManager::UpdateHeadline(20) every 20 ms display tick.
void VService_FMAMMonitorsMainPage::UpdateHeadlineDisplay() {
    VBasePage::UpdateHeadlineDisplay();
    TimeOut(20);
}

// Slot 0x104 at 0x001e5e38 (outside Ghidra export): VService_FMAMMonitorsMainPage::TimeOut
void VService_FMAMMonitorsMainPage::TimeOut(int interval_ms) {
    if (!m_timeout_enabled) return;
    m_timeout_ticks = static_cast<uint8_t>(m_timeout_ticks + 1u);
    if (static_cast<int>(m_timeout_ticks) * interval_ms >= 1000) {
        VServiceProxy::Instance()->SendRadioMonitorType(0);
        m_timeout_ticks = 0;
    }
}

// 0x001e42c4 VService_FMAMMonitorsMainPage::IgdtKeyHandler
unsigned VService_FMAMMonitorsMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    if (key == 7 || key == 8 || key == 6) {
        if (VBasePage* page = VPageManager::Instance()->FindPage(kScrFmAmMonitors)) {
            if (key == 7) page->RREUpHandler();
            else if (key == 8) page->RREDnHandler();
            else page->RREPushHandler(state);
        }
        return hmi_wrapper_igdt_release_key(key) ? 1 : 0;
    }
    const bool hard_cancel =
        key == 1 || key == 2 || key == 4 || key == 5 ||
        (key == 3 && VPowerProxy::Instance()->GetPlatformType() == 2);
    if (hard_cancel && (state == 4 || state == 6 || state == 8 || state == 10)) {
        if (!VPageManager::Instance()->FindPage(0xf9)) {
            CancelTunerActiveOps();
        }
    }
    return 0;
}
