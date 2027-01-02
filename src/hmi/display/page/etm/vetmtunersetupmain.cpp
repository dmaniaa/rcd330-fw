// Stock source: display/page/etm/vetmtunersetupmain.cpp
#include "display/page/etm/vetmtunersetupmain.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"

#include <QtCore/QString>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmTunerSetupMain = 0x49;

uint16_t Le16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | static_cast<uint16_t>(static_cast<uint16_t>(p[1]) << 8);
}

} // namespace

// 0x002198e8 VETMTunerSetupMainPage::VETMTunerSetupMainPage
VETMTunerSetupMainPage::VETMTunerSetupMainPage()
    : m_frequency(0),
      m_special(0) {
    SetScreenId(kScrEtmTunerSetupMain);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x421024dd, 3, tint);

    if (IgdtButton* back =
            ControlCreator::CreateButton(this, kScrEtmTunerSetupMain, 0x401011f5, 0x2cf, 1, 0x3d, 0x3d, 1)) {
        connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnBackButton(Item*,int32_t,int32_t,int32_t)));
    }
    ControlCreator::CreateComposite(this, kScrEtmTunerSetupMain, 0x401011fa, 0, 0x3d, 800, 0x0c, 1);

    m_frequency =
        ControlCreator::CreateButton(this, kScrEtmTunerSetupMain, 0x401011fb, 0x28, 0xb4, 0x188, 0x47, 1);
    if (m_frequency) {
        m_frequency->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t0 = m_frequency->GetTextItem(0)) {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        if (IgdtTextItem* t1 = m_frequency->GetTextItem(1)) {
            t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        }
        connect(m_frequency, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnFrequencyButton(Item*,int32_t,int32_t,int32_t)));
    }

    m_special =
        ControlCreator::CreateButton(this, kScrEtmTunerSetupMain, 0x40101201, 0x28, 0x15e, 0x14c, 0x47, 1);
    if (m_special) {
        m_special->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t0 = m_special->GetTextItem(0)) {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_special, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnSpecialButton(Item*,int32_t,int32_t,int32_t)));
    }
}

// 0x00219db4 VETMTunerSetupMainPage::~VETMTunerSetupMainPage
VETMTunerSetupMainPage::~VETMTunerSetupMainPage() {}

// 0x0021a690 VETMTunerSetupMainPage::init_screen
void VETMTunerSetupMainPage::InitScreen() {
    hmi_wrapper_igdt_set_text_qstring(0x3f2, QString::fromAscii("AM/FM Setup"));
    hmi_wrapper_igdt_set_text_qstring(0x3f3, QString::fromAscii("Frequency Adjustment"));
    if (m_frequency) {
        m_frequency->SetText(0, "Tuner");
        const QString freq = VETMData::Instance()->GetRadioMonitorFreq();
        if (IgdtTextItem* t1 = m_frequency->GetTextItem(1)) t1->SetText(freq, 0);
    }
    if (m_special) {
        m_special->SetText(0, "Special Setup");
    }
}

// VETMTunerSetupMainPage::Start (stock 0x0021ac0c, not exported by Ghidra)
void VETMTunerSetupMainPage::Start() {
    InitScreen();
    VBasePage::Start();
}

// 0x00219e44 VETMTunerSetupMainPage::ReceiveMsg
void VETMTunerSetupMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgVmf || msg.grp != 0x6f || msg.sub != 0 || msg.len < 5) return;
    if (msg.data[0] != 0x3d) return;
    const uint16_t freq = Le16(msg.data + 1);
    QString text;
    if (VETMData::Instance()->GetRadioMonitorType() == 0) {
        text = QString::number(freq) + QString::fromAscii(" ") + QString(QChar(0xf849));
    } else {
        text = QString::number(freq / 100u) + QString::fromAscii(".") +
               QString::number((freq % 100u) / 10u) + QString::fromAscii(" ") + QString(QChar(0xf848));
    }
    if (m_frequency) {
        if (IgdtTextItem* t1 = m_frequency->GetTextItem(1)) t1->SetText(text, 0);
    }
}

// 0x0021ac24 VETMTunerSetupMainPage::OnBackButton
void VETMTunerSetupMainPage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScrEtmTunerSetupMain);
}

// 0x0021ac38 VETMTunerSetupMainPage::OnFrequencyButton
void VETMTunerSetupMainPage::OnFrequencyButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->PushPage(0x48);
    VAMFMProxy::Instance()->OnBandOpera(0);
}

// 0x0021ac58 VETMTunerSetupMainPage::OnSpecialButton
void VETMTunerSetupMainPage::OnSpecialButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->PushPage(0x4a);
    VAMFMProxy::Instance()->OnBandQuery31Opera();
}

// VETMTunerSetupMainPage::IgdtKeyHandler (stock 0x002198d8, not exported by Ghidra)
unsigned VETMTunerSetupMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    (void)ev;
    return 0;
}
