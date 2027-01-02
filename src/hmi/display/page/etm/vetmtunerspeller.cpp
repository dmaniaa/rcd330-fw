// Stock source: display/page/etm/vetmtunerspeller.cpp
#include "display/page/etm/vetmtunerspeller.h"
#include "control_logic/subsystem/power/vpowerproxy.h"

#include <string.h>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmTunerSpeller = 0x48;

uint16_t Le16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | static_cast<uint16_t>(static_cast<uint16_t>(p[1]) << 8);
}

void ApplyGlow(IgdtButton* btn) {
    if (!btn) return;
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

} // namespace

// 0x0022534c VETMTunerSpellerPage::VETMTunerSpellerPage
VETMTunerSpellerPage::VETMTunerSpellerPage()
    : m_headline(0),
      m_btn_back(0),
      m_btn_fm(0),
      m_btn_am(0),
      m_btn_auto(0),
      m_btn_enter(0),
      m_btn_bksp(0),
      m_edit_text(0),
      m_refresh_pending(0),
      m_is_am(0),
      m_auto_flag(0),
      m_ticks(50),
      m_current_freq(0),
      m_parsed_freq(0),
      m_freq_str(),
      m_valid(false) {
    SetScreenId(kScrEtmTunerSpeller);
    memset(m_btn_digits, 0, sizeof(m_btn_digits));
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x4210245e, 3, tint);

    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011a6, 0, 0x3d, 800, 0x0c, 1);

    m_headline = new IgdtTextItem(0x3df);
    AddChild(m_headline);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000620,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011a7, 0, 0x3f, 800, 0x19b, 3);

    m_btn_fm = ControlCreator::CreateButton(this, kScrEtmTunerSpeller, 0x401011dc, 0x1e, 0x82, 0x8a, 0x47, 1);
    m_btn_am = ControlCreator::CreateButton(this, kScrEtmTunerSpeller, 0x401011e2, 0x1e, 0xe6, 0x8a, 0x47, 1);
    m_btn_auto = ControlCreator::CreateButton(this, kScrEtmTunerSpeller, 0x401011e8, 0x282, 0xf0, 0x8a, 0x47, 1);
    m_btn_enter = ControlCreator::CreateButton(this, kScrEtmTunerSpeller, 0x401011ee, 0x282, 0x140, 0x8a, 0x47, 1);

    IgdtButton* side_btns[4] = {m_btn_fm, m_btn_am, m_btn_auto, m_btn_enter};
    const char* side_lbls[4] = {"FM", "AM", "Auto", "Enter"};
    const char* side_slots[4] = {
        SLOT(OnBtnFMClicked()),
        SLOT(OnBtnAMClicked()),
        SLOT(OnBtnAutoClicked()),
        SLOT(OnBtnEnterClicked()),
    };
    for (int i = 0; i < 4; ++i) {
        if (!side_btns[i]) continue;
        side_btns[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        side_btns[i]->SetText(0, side_lbls[i]);
        ApplyGlow(side_btns[i]);
        connect(side_btns[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, side_slots[i]);
    }

    static const uint32_t kDigitTags[11] = {
        0x401011ad, 0x401011b0, 0x401011b3, 0x401011b6, 0x401011b9, 0x401011bc,
        0x401011bf, 0x401011c2, 0x401011c5, 0x401011c8, 0x401011cb,
    };
    static const int32_t kDigitX[11] = {
        199, 0x14d, 0x1d3, 199, 0x14d, 0x1d3, 199, 0x14d, 0x1d3, 0x14d, 0x1d3,
    };
    static const int32_t kDigitY[11] = {
        0x8b, 0x8b, 0x8b, 0xe0, 0xe0, 0xe0, 0x135, 0x135, 0x135, 0x18a, 0x18a,
    };
    static const char* const kDigitLabels[11] = {
        "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", ".",
    };
    static const char* const kDigitSlots[11] = {
        SLOT(OnBtnDialNo1Clicked()), SLOT(OnBtnDialNo2Clicked()), SLOT(OnBtnDialNo3Clicked()),
        SLOT(OnBtnDialNo4Clicked()), SLOT(OnBtnDialNo5Clicked()), SLOT(OnBtnDialNo6Clicked()),
        SLOT(OnBtnDialNo7Clicked()), SLOT(OnBtnDialNo8Clicked()), SLOT(OnBtnDialNo9Clicked()),
        SLOT(OnBtnDialNo0Clicked()), SLOT(OnBtnDialDotClicked()),
    };
    for (int i = 0; i < 11; ++i) {
        m_btn_digits[i] = ControlCreator::CreateButton(this, kScrEtmTunerSpeller, kDigitTags[i],
                                                       kDigitX[i], kDigitY[i], 0x89, 0x58, 0);
        if (!m_btn_digits[i]) continue;
        m_btn_digits[i]->SetText(0, kDigitLabels[i]);
        ApplyGlow(m_btn_digits[i]);
        connect(m_btn_digits[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kDigitSlots[i]);
    }

    m_btn_bksp = ControlCreator::CreateButton(this, kScrEtmTunerSpeller, 0x401011a9, 0x204, 0x46, 0x5b, 0x46, 3);
    if (m_btn_bksp) {
        connect(m_btn_bksp, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackspaceClicked()));
    }

    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011a8, 0xc6, 0x46, 0x13e, 0x46, 3);
    m_edit_text = ControlCreator::CreateTextItem(this, kScrEtmTunerSpeller, 0x451003fa);

    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011ce, 0x14c, 0x8d, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011cf, 0x1d2, 0x8d, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011d0, 0x14c, 0xe2, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011d1, 0x1d2, 0xe2, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011d2, 0x14c, 0x137, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011d3, 0x1d2, 0x137, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011d4, 0x14c, 0x18c, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011d5, 0x1d2, 0x18c, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011d6, 0xc6, 0x8d, 3, 0x15c, 2);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011d7, 0x25a, 0x8d, 3, 0x15c, 2);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011d8, 0xcc, 0xdf, 0x18b, 3, 1);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011d9, 0xcc, 0x134, 0x18b, 3, 1);
    ControlCreator::CreateComposite(this, kScrEtmTunerSpeller, 0x401011da, 0xcc, 0x189, 0x18b, 3, 1);

    IgdtTextItem* unit_mhz = new IgdtTextItem(0x3e1);
    unit_mhz->SetText(QString(QChar(0xf848)), 0);
    AddChild(unit_mhz);

    IgdtTextItem* unit_khz = new IgdtTextItem(0x3e2);
    unit_khz->SetText(QString(QChar(0xf849)), 0);
    AddChild(unit_khz);

    if (m_btn_fm) m_btn_fm->SetState(0);
    if (m_btn_am) m_btn_am->SetState(0);
}

// 0x00226728 VETMTunerSpellerPage::~VETMTunerSpellerPage
VETMTunerSpellerPage::~VETMTunerSpellerPage() {}

// VETMTunerSpellerPage::Start (stock 0x0022817c, not exported by Ghidra)
void VETMTunerSpellerPage::Start() {
    RefreshScreen();
    VBasePage::Start();
}

// 0x00226d94 VETMTunerSpellerPage::refresh_screen
void VETMTunerSpellerPage::RefreshScreen() {
    if (!m_refresh_pending) return;
    if (m_is_am == 0) {
        const QString freq_str = QString::number(m_current_freq / 100u) + QString::fromAscii(".") +
                                 QString::number((m_current_freq % 100u) / 10u) + QString::fromAscii(" ") +
                                 QString(QChar(0xf848));
        if (m_headline) m_headline->SetText(QString::fromAscii("FM:") + freq_str, 0);
        VETMData::Instance()->SetRadioMonitorFreq(freq_str);
        hmi_wrapper_igdt_set_branch(0x1000621, 0);
        if (m_btn_fm) m_btn_fm->SetState(2);
        if (m_btn_am) m_btn_am->SetState(0);
    } else {
        const QString freq_str = QString::number(m_current_freq) + QString::fromAscii(" ") + QString(QChar(0xf849));
        if (m_headline) m_headline->SetText(QString::fromAscii("AM:") + freq_str, 0);
        VETMData::Instance()->SetRadioMonitorFreq(freq_str);
        hmi_wrapper_igdt_set_branch(0x1000621, 1);
        if (m_btn_fm) m_btn_fm->SetState(0);
        if (m_btn_am) m_btn_am->SetState(2);
    }
    if (m_btn_fm) m_btn_fm->SetText(0, "FM");
    if (m_btn_am) m_btn_am->SetText(0, "AM");
    if (m_btn_auto) m_btn_auto->SetText(0, "Auto");
    if (m_btn_enter) m_btn_enter->SetText(0, "Enter");
    UpdateSpeller();
    m_refresh_pending = 0;
}

// 0x00226b2c VETMTunerSpellerPage::updateSpeller
void VETMTunerSpellerPage::UpdateSpeller() {
    if (m_btn_bksp) m_btn_bksp->SetState(m_freq_str.length() < 1 ? 2 : 0);
    if (m_edit_text) m_edit_text->SetText(m_freq_str, 0);

    uint8_t limits[kAmfmBandLimitsLen];
    memset(limits, 0, sizeof(limits));
    VAMFMProxy::Instance()->GetBandLimits(limits);
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    const bool is_am = (m_is_am != 0);
    const QByteArray ascii = m_freq_str.toAscii();
    uint16_t parsed = 0;
    m_valid = EtmValidateSpellerFreq(ascii.constData(), is_am, region, limits, &parsed);
    m_parsed_freq = parsed;

    if (m_btn_enter) m_btn_enter->SetState(m_valid ? 0 : 2);
    if (m_btn_auto) m_btn_auto->SetState(is_am ? 2 : 0);
}

// 0x00227cd0 VETMTunerSpellerPage::ReceiveMsg
void VETMTunerSpellerPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgVmf || msg.grp != 0x6f || msg.sub != 0 || msg.len < 5) return;
    if (msg.data[0] != 0x3b) return;
    m_current_freq = Le16(msg.data + 1);
    const int mon_type = VETMData::Instance()->GetRadioMonitorType();
    if (m_current_freq < 0x21fc) {
        if (mon_type != 0) {
            VAMFMProxy::Instance()->OnBandOpera(1);
            return;
        }
        m_is_am = 1;
        m_refresh_pending = 1;
        m_freq_str = QString::number(m_current_freq);
    } else {
        if (mon_type != 1) {
            VAMFMProxy::Instance()->OnBandOpera(2);
            return;
        }
        m_is_am = 0;
        m_refresh_pending = 1;
        m_freq_str = QString::number(m_current_freq / 100u) + QString::fromAscii(".") +
                     QString::number((m_current_freq % 100u) / 10u);
    }
    RefreshScreen();
    m_auto_flag = 0;
}

// 0x00228924 VETMTunerSpellerPage::TimeOut (20 ms tick from VPageManager::UpdateHeadline)
void VETMTunerSpellerPage::UpdateHeadlineDisplay() {
    VBasePage::UpdateHeadlineDisplay();
    TimeOut();
}

void VETMTunerSpellerPage::TimeOut() {
    if (!m_auto_flag || !IsActive()) return;
    --m_ticks;
    if (m_ticks < 1) {
        m_ticks = 50;
        VAMFMProxy::Instance()->OnBandOpera(0);
    }
}

void VETMTunerSpellerPage::SwitchBand(int etm_type, int list_type, uint8_t audio_mode, uint8_t band_cmd) {
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    amfm->OnStationListTypeOpera(list_type);
    VAudioProxy* audio = VAudioProxy::Instance();
    audio->SetTargetPrimaryAudioChannel(audio_mode);
    audio->InsertAudioMode(audio_mode);
    amfm->OnBandOpera(band_cmd);
    VETMData::Instance()->SetRadioMonitorType(etm_type);
    m_freq_str.clear();
    m_valid = false;
    m_parsed_freq = 0;
    if (m_btn_enter) m_btn_enter->SetState(2);
    if (m_btn_bksp) m_btn_bksp->SetState(2);
    VDisplayProxy* display = VDisplayProxy::Instance();
    display->SetMainPage(audio->GetAudioMode(), 0);
    // TODO(phase3i): clear VCarPlayProxy/MirrorLink flags (0x001af954 / 0x001af964) when ported.
    display->RemovePage(0x55);
    display->RemovePage(0x56);
    display->RemovePage(0x54);
    display->RemovePage(0x57);
    display->RemovePage(0x52);
}

// 0x0022680c VETMTunerSpellerPage::OnBtnBackClicked
void VETMTunerSpellerPage::OnBtnBackClicked() {
    // Cancel: do not mutate VETMData/VAMFMProxy or send any VMF write.
    VDisplayProxy::Instance()->RemovePage(kScrEtmTunerSpeller);
}

// 0x00226820 VETMTunerSpellerPage::OnBtnFMClicked
void VETMTunerSpellerPage::OnBtnFMClicked() {
    SwitchBand(1, 0, 1, 1);
}

// 0x00226968 VETMTunerSpellerPage::OnBtnAMClicked
void VETMTunerSpellerPage::OnBtnAMClicked() {
    SwitchBand(0, 1, 2, 2);
}

// 0x00226ab0 VETMTunerSpellerPage::OnBtnAutoClicked
void VETMTunerSpellerPage::OnBtnAutoClicked() {
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    amfm->SetSettingFreq(m_parsed_freq);
    amfm->SetSettingFreq(0);
    amfm->OnSetFrequencyOpera();
    m_auto_flag = 1;
}

// 0x00226aec VETMTunerSpellerPage::OnBtnEnterClicked
void VETMTunerSpellerPage::OnBtnEnterClicked() {
    if (!m_valid) return;
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    amfm->SetSettingFreq(m_parsed_freq);
    amfm->OnSetFrequencyOpera();
    VDisplayProxy::Instance()->RemovePage(kScrEtmTunerSpeller);
}

// 0x00228194 VETMTunerSpellerPage::OnBtnBackspaceClicked
void VETMTunerSpellerPage::OnBtnBackspaceClicked() {
    if (m_freq_str.isEmpty()) return;
    if (m_btn_bksp) m_btn_bksp->SetState(0);
    m_freq_str.chop(1);
    UpdateSpeller();
}

// 0x002281d8 VETMTunerSpellerPage::inputString
void VETMTunerSpellerPage::InputString(const QString& ch) {
    const QByteArray cur = m_freq_str.toAscii();
    const QByteArray add = ch.toAscii();
    if (!EtmSpellerInputAllowed(cur.constData(), add.constData())) return;
    m_freq_str.append(ch);
    UpdateSpeller();
}

void VETMTunerSpellerPage::OnBtnDialNo0Clicked() { InputString(QString::fromAscii("0")); }
void VETMTunerSpellerPage::OnBtnDialNo1Clicked() { InputString(QString::fromAscii("1")); }
void VETMTunerSpellerPage::OnBtnDialNo2Clicked() { InputString(QString::fromAscii("2")); }
void VETMTunerSpellerPage::OnBtnDialNo3Clicked() { InputString(QString::fromAscii("3")); }
void VETMTunerSpellerPage::OnBtnDialNo4Clicked() { InputString(QString::fromAscii("4")); }
void VETMTunerSpellerPage::OnBtnDialNo5Clicked() { InputString(QString::fromAscii("5")); }
void VETMTunerSpellerPage::OnBtnDialNo6Clicked() { InputString(QString::fromAscii("6")); }
void VETMTunerSpellerPage::OnBtnDialNo7Clicked() { InputString(QString::fromAscii("7")); }
void VETMTunerSpellerPage::OnBtnDialNo8Clicked() { InputString(QString::fromAscii("8")); }
void VETMTunerSpellerPage::OnBtnDialNo9Clicked() { InputString(QString::fromAscii("9")); }

// 0x002283d0 VETMTunerSpellerPage::OnBtnDialDotClicked
void VETMTunerSpellerPage::OnBtnDialDotClicked() { InputString(QString::fromAscii(".")); }

// VETMTunerSpellerPage::IgdtKeyHandler (stock 0x00225344, not exported by Ghidra)
unsigned VETMTunerSpellerPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}
