// Stock source: display/page/etm/vetmtunermonitor.cpp
#include "display/page/etm/vetmtunermonitor.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"

#include <string.h>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmTunerMonitor = 0x47;

void CancelActiveTunerOps() {
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t st = amfm->GetTunerState();
    if (st == 3 || st == 2) amfm->OnSeekCancelOpera();
    if (st == 8 || st == 6 || st == 7) amfm->OnScanCancleOpera();
}

void StopScanIfActive() {
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t st = amfm->GetTunerState();
    if (st == 8 || st == 6 || st == 7) amfm->OnScanStopOpera();
}

bool CheckActiveOrInStack() {
    if (VPageManager::Instance()->IsScreenInStack(kScrEtmTunerMonitor) &&
        VDisplayProxy::Instance()->IsPopupStackClear()) {
        return true;
    }
    return false;
}

uint16_t Le16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | static_cast<uint16_t>(static_cast<uint16_t>(p[1]) << 8);
}

} // namespace

// 0x002177dc VETMTunerMonitorPage::VETMTunerMonitorPage
VETMTunerMonitorPage::VETMTunerMonitorPage()
    : m_measure(0),
      m_ticks(50),
      m_headline(0),
      m_txt_freq(0),
      m_freq_text() {
    SetScreenId(kScrEtmTunerMonitor);
    memset(m_val, 0, sizeof(m_val));
    memset(m_monitor, 0, sizeof(m_monitor));

    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42102452, 3, tint);
    m_measure = VDisplayProxy::Instance()->GetMeasurementMode() ? 1 : 0;

    ControlCreator::CreateComposite(this, kScrEtmTunerMonitor, 0x4010119c, 0, 0, 800, 0x1e0, 3);

    m_headline = new IgdtTextItem(0x18, 8, 0x1eb, 0x2d, 0x3de, 1, 0, 0, 0, 0, 0, 0x401011a3);
    m_headline->SetColor(0xff1a1a1a);
    m_headline->SetText("FM Monitor", 1);
    m_headline->SetVisibility(true);
    AddChild(m_headline);

    ItemContainer div_parts;
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 0x0c, 0x42102452, 0));
    div_parts.push_back(new IgdtImageItem(8, 0x3d, 0x0e, 0x0c, 0x42102453, 0));
    div_parts.push_back(new IgdtImageItem(0x16, 0x3d, 8, 0x0c, 0x42102454, 0));
    CompositeItem* divider = new CompositeItem(0, 0x3d, 800, 0x0c, 0x401011a2, 0, 1, div_parts, 0);
    divider->SetVisibility(true);
    AddChild(divider);

    IgdtButton* btn_back =
        new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0x10001d, 0, 0x10001d, 0x100061d,
                       static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
            SLOT(OnBtnBackClicked(Item*,int32_t,int32_t,int32_t)));
    AddChild(btn_back);

    CompositeBackground* prev_bg =
        ControlCreator::CreateCompositeBackground(kScrEtmTunerMonitor, 0x401011a4, 0x21b, 1, 0x5a, 0x3d, 1);
    CompositeBackground* next_bg =
        ControlCreator::CreateCompositeBackground(kScrEtmTunerMonitor, 0x401011a5, 0x275, 1, 0x5a, 0x3d, 1);
    IgdtButton* btn_prev =
        new IgdtButton(0x21b, 1, 0x5a, 0x3d, 0x1003f3, 0, 0x1003f3, 0x100061e,
                       prev_bg, static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_prev, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
            SLOT(OnBtnPreviousClicked(Item*,int32_t,int32_t,int32_t)));
    AddChild(btn_prev);

    IgdtButton* btn_next =
        new IgdtButton(0x275, 1, 0x5a, 0x3d, 0x1000be, 0, 0x1000be, 0x100061f,
                       next_bg, static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_next, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
            SLOT(OnBtnNextClicked(Item*,int32_t,int32_t,int32_t)));
    AddChild(btn_next);

    if (CompositeItem* bg =
            ControlCreator::CreateComposite(this, kScrEtmTunerMonitor, 0x4010119d, 2, 0x3f, 0x31e, 0x19f, 3)) {
        bg->SetSize(0x31e, 0x19f);
    }

    m_txt_freq = new IgdtTextItem(0x3c1);
    hmi_wrapper_igdt_set_fg_color(0x451003db, 0xff1a1a1a);
    m_txt_freq->SetText("FM:", 1);
    AddChild(m_txt_freq);

    static const unsigned kLabelIds[13] = {
        0x3c3, 0x3c5, 0x3c7, 0x3c9, 0x3cb, 0x3cd, 0x3cf,
        0x3d1, 0x3d3, 0x3d5, 0x3d7, 0x3d9, 0x3db,
    };
    static const char* const kLabels[13] = {
        "FS:", "NK:", "IB:", "HC:", "AGC:", "ANT:", "Q:",
        "CO:", "DEV:", "MP:", "CS:", "PS:", "RDQ:",
    };
    for (int i = 0; i < 14; ++i) {
        if (i > 0) {
            IgdtTextItem* lbl = new IgdtTextItem(kLabelIds[i - 1]);
            lbl->SetColor(0xff1a1a1a);
            lbl->SetText(kLabels[i - 1], 1);
            AddChild(lbl);
        }
        m_val[i] = new IgdtTextItem(0x3c2u + static_cast<unsigned>(i * 2));
        m_val[i]->SetColor(0xff1a1a1a);
        // Stock 0x2177dc passes tabular=0 for MP (idx 10) and CS (idx 11), 1 for the rest.
        m_val[i]->SetText("", (i == 10 || i == 11) ? 0 : 1);
        AddChild(m_val[i]);
    }

    IgdtButton* btn_setup =
        ControlCreator::CreateButton(kScrEtmTunerMonitor, 0x401011a0, 0x3d, 0x17c, 0xbc, 0x47, 1);
    if (btn_setup) {
        btn_setup->SetText(0, "Setup");
        btn_setup->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btn_setup->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(btn_setup, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnBtnSetupClicked(Item*,int32_t,int32_t,int32_t)));
        AddChild(btn_setup);
    }
}

VETMTunerMonitorPage::~VETMTunerMonitorPage() {}

// 0x00214bb0 VETMTunerMonitorPage::refreshScreen
void VETMTunerMonitorPage::RefreshScreen() {
    const int mon_type = VETMData::Instance()->GetRadioMonitorType();
    const bool is_am = (mon_type == 0);
    const uint16_t freq = Le16(m_monitor);
    uint8_t dev = m_monitor[17];
    if (dev > 99) dev = 99;

    QString vals[14];
    if (is_am) {
        if (m_headline) m_headline->SetText("AM Monitor", 1);
        if (m_txt_freq) m_txt_freq->SetText("AM:", 1);
        m_freq_text = QString::number(freq) + QString::fromAscii(" ") + QString(QChar(0xf849));
        vals[2] = QString::number(m_monitor[13]); // NK
        vals[3] = QString::fromAscii(EtmRadioMonitorIb(true, m_monitor[20])) +
                  QString::fromAscii(" ") + QString(QChar(0xf849));
        vals[4] = QString::fromAscii("NA"); // HC
        vals[9] = QString().sprintf("%02d ", static_cast<int>(dev)) + QString(QChar(0xf849));
        hmi_wrapper_igdt_set_branch(0x100061a, 1);
    } else {
        if (m_headline) m_headline->SetText("FM Monitor", 1);
        if (m_txt_freq) m_txt_freq->SetText("FM:", 1);
        m_freq_text = QString::number(freq / 100u) + QString::fromAscii(".") +
                      QString::number((freq % 100u) / 10u) + QString::fromAscii(" ") + QString(QChar(0xf848));
        if (m_monitor[14] < 100) {
            vals[13] = QString::fromAscii("%1").arg(static_cast<unsigned>(m_monitor[14]), 4, 10, QChar(' '));
        } else {
            vals[13] = QString::fromAscii("  NA");
        }
        vals[10] = QString::number(m_monitor[12]); // MP
        vals[4] = QString::fromAscii("NA");        // HC
        vals[2] = QString::number(m_monitor[13]);  // NK
        vals[3] = QString::fromAscii(EtmRadioMonitorIb(false, m_monitor[20])) +
                  QString::fromAscii(" ") + QString(QChar(0xf849));
        char ps_buf[9];
        memcpy(ps_buf, m_monitor + 2, 8);
        ps_buf[8] = '\0';
        QString ps = QString::fromAscii(ps_buf);
        if (ps.length() > 8) ps.truncate(8);
        vals[12] = ps.isEmpty() ? QString::fromAscii("NA") : ps;
        vals[9] = QString().sprintf("%02d ", static_cast<int>(dev)) + QString(QChar(0xf849));
        hmi_wrapper_igdt_set_branch(0x100061a, 0);
    }

    vals[0] = m_freq_text;
    vals[1] = QString::number(m_monitor[16]) + QString::fromUtf8(" dB\xc2\xb5V"); // FS
    vals[7] = QString::number(Le16(m_monitor + 10));                              // Q
    vals[8] = QString::number(EtmRadioMonitorCo(m_monitor[21], m_monitor[22]));   // CO
    vals[5] = QString::fromAscii("%1").arg(static_cast<unsigned>(m_monitor[23]), 3, 10, QChar(' ')); // AGC
    vals[6] = QString::fromAscii(EtmRadioMonitorAnt(m_monitor[15]));              // ANT
    vals[11] = QString::fromAscii("NA");                                          // CS

    for (int i = 0; i < 14; ++i) {
        if (!m_val[i]) continue;
        m_val[i]->SetColor(0xff1a1a1a);
        m_val[i]->SetText(vals[i], 1);
    }
}

// 0x00217254 VETMTunerMonitorPage::Start
void VETMTunerMonitorPage::Start() {
    RefreshScreen();
    VBasePage::Start();
}

// 0x00214b48 VETMTunerMonitorPage::Resume
void VETMTunerMonitorPage::Resume() {
    VBasePage::Resume();
    m_measure = VDisplayProxy::Instance()->GetMeasurementMode() ? 1 : 0;
}

// 0x0021726c VETMTunerMonitorPage::ReceiveMsg
void VETMTunerMonitorPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgVmf || msg.grp != 0x6f || msg.sub != 0 || msg.len < 3) return;
    const uint8_t item = msg.data[0];
    size_t copy_len = msg.len - 3u;
    if (copy_len > sizeof(m_monitor)) copy_len = sizeof(m_monitor);
    if (item == 0x3b) {
        memset(m_monitor, 0, sizeof(m_monitor));
        memcpy(m_monitor, msg.data + 1, copy_len);
        const uint16_t freq = Le16(m_monitor);
        const int mon_type = VETMData::Instance()->GetRadioMonitorType();
        if (freq < 0x21fc) {
            if (mon_type != 0) {
                VAMFMProxy::Instance()->OnBandOpera(1);
                return;
            }
        } else if (mon_type != 1) {
            VAMFMProxy::Instance()->OnBandOpera(2);
            return;
        }
    } else if (item == 0x3d) {
        memcpy(m_monitor, msg.data + 1, copy_len);
    } else {
        return;
    }
    RefreshScreen();
}

// 0x00214b68 VETMTunerMonitorPage::TimeOut (invoked from VPageManager::UpdateHeadline every 20 ms)
void VETMTunerMonitorPage::UpdateHeadlineDisplay() {
    VBasePage::UpdateHeadlineDisplay();
    TimeOut();
}

void VETMTunerMonitorPage::TimeOut() {
    if (!m_measure || !IsActive()) return;
    --m_ticks;
    if (m_ticks < 1) {
        m_ticks = 50;
        VAMFMProxy::Instance()->OnBandOpera(0);
    }
}

// 0x0021735c VETMTunerMonitorPage::OnBtnBackClicked
void VETMTunerMonitorPage::OnBtnBackClicked(Item*, int32_t, int32_t, int32_t) {
    CancelActiveTunerOps();
    VDisplayProxy::Instance()->RemovePage(kScrEtmTunerMonitor);
}

// 0x002173d4 VETMTunerMonitorPage::OnBtnPreviousClicked
void VETMTunerMonitorPage::OnBtnPreviousClicked(Item*, int32_t, int32_t, int32_t) {
    StopScanIfActive();
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t st = amfm->GetTunerState();
    if (st == 3 || st == 2) amfm->OnSeekStopOpera();
    else amfm->OnSeekDnOpera();
}

// 0x00217448 VETMTunerMonitorPage::OnBtnNextClicked
void VETMTunerMonitorPage::OnBtnNextClicked(Item*, int32_t, int32_t, int32_t) {
    StopScanIfActive();
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t st = amfm->GetTunerState();
    if (st == 3 || st == 2) amfm->OnSeekStopOpera();
    else amfm->OnSeekUpOpera();
}

// 0x002174bc VETMTunerMonitorPage::OnBtnSetupClicked
void VETMTunerMonitorPage::OnBtnSetupClicked(Item*, int32_t, int32_t, int32_t) {
    CancelActiveTunerOps();
    VETMData::Instance()->SetRadioMonitorFreq(m_freq_text);
    VDisplayProxy::Instance()->PushPage(0x49);
}

// 0x002175bc VETMTunerMonitorPage::RREUpHandler
void VETMTunerMonitorPage::RREUpHandler() {
    if (!IsActive() && !CheckActiveOrInStack()) return;
    StopScanIfActive();
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t st = amfm->GetTunerState();
    if (st == 3 || st == 2) amfm->OnSeekStopOpera();
    else amfm->OnManualSeekUpOpera();
}

// 0x00217668 VETMTunerMonitorPage::RREDnHandler
void VETMTunerMonitorPage::RREDnHandler() {
    if (!IsActive() && !CheckActiveOrInStack()) return;
    StopScanIfActive();
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t st = amfm->GetTunerState();
    if (st == 3 || st == 2) amfm->OnSeekStopOpera();
    else amfm->OnManualSeekDnOpera();
}

// VETMTunerMonitorPage::RREPushHandler (stock 0x00217714, not exported by Ghidra)
void VETMTunerMonitorPage::RREPushHandler(int state) {
    if (!IsActive() && !CheckActiveOrInStack()) return;
    if (state != 4 && state != 6 && state != 8 && state != 10) return;
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t st = amfm->GetTunerState();
    if (st == 3 || st == 2) {
        amfm->OnSeekStopOpera();
    } else if (st == 8 || st == 6 || st == 7) {
        amfm->OnScanStopOpera();
    } else {
        amfm->OnScanOpera();
    }
}

// 0x00214860 VETMTunerMonitorPage::IgdtKeyHandler
unsigned VETMTunerMonitorPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    if (key == 7 || key == 8 || key == 6) {
        if (VBasePage* page = VPageManager::Instance()->FindPage(kScrEtmTunerMonitor)) {
            if (key == 7) page->RREUpHandler();
            else if (key == 8) page->RREDnHandler();
            else page->RREPushHandler(state);
        }
        return hmi_wrapper_igdt_release_key(key) ? 1 : 0;
    }
    if (key == 2 && (state == 4 || state == 6 || state == 8 || state == 10)) {
        // TODO(phase3i): check VCarPlay/media active helper (0x00201694/0x002018e4) if needed.
        VPageManager::Instance()->ForceShowPage(0x52);
        return 0;
    }
    const bool hard_cancel =
        key == 1 || key == 2 || key == 4 || key == 5 ||
        (key == 3 && VPowerProxy::Instance()->GetPlatformType() == 2);
    if (hard_cancel && (state == 4 || state == 6 || state == 8 || state == 10)) {
        if (!VPageManager::Instance()->FindPage(0xf9)) {
            CancelActiveTunerOps();
        }
    }
    return 0;
}
