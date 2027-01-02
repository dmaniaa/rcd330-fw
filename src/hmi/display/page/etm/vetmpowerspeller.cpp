// Stock source: display/page/etm/vetmpowerspeller.cpp
#include "display/page/etm/vetmpowerspeller.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"

#include <string.h>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmPowerSpeller = 0x44;

void ApplyGlow(IgdtButton* btn) {
    if (!btn) return;
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

} // namespace

// 0x002438a0 VETMPowerSpellerPage::VETMPowerSpellerPage
VETMPowerSpellerPage::VETMPowerSpellerPage()
    : m_headline(0),
      m_btn_back(0),
      m_btn_enter(0),
      m_btn_bksp(0),
      m_edit_text(0),
      m_started_clear(0),
      m_input(),
      m_val8(0),
      m_type(0),
      m_val16(0),
      m_valid(false) {
    SetScreenId(kScrEtmPowerSpeller);
    memset(m_btn_digits, 0, sizeof(m_btn_digits));
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42102384, 3, tint);

    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x40101131, 0, 0x3d, 800, 0x0c, 1);

    m_headline = new IgdtTextItem(0x3a9);
    AddChild(m_headline);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10005f6,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x40101132, 0, 0x3f, 800, 0x19b, 3);

    m_btn_enter = ControlCreator::CreateButton(this, kScrEtmPowerSpeller, 0x40101166,
                                               0x282, 0x140, 0x8a, 0x47, 1);
    if (m_btn_enter) {
        m_btn_enter->SetTextColor(0xff1a1a1a, 0x66666666);
        m_btn_enter->SetText(0, "Enter");
        ApplyGlow(m_btn_enter);
        connect(m_btn_enter, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnEnterClicked()));
    }

    static const uint32_t kDigitTags[11] = {
        0x40101138, 0x4010113b, 0x4010113e, 0x40101141, 0x40101144, 0x40101147,
        0x4010114a, 0x4010114d, 0x40101150, 0x40101153, 0x40101156,
    };
    static const int32_t kDigitX[11] = {199, 0x14d, 0x1d3, 199, 0x14d, 0x1d3, 199, 0x14d, 0x1d3, 0x14d, 0x1d3};
    static const int32_t kDigitY[11] = {0x8b, 0x8b, 0x8b, 0xe0, 0xe0, 0xe0, 0x135, 0x135, 0x135, 0x18a, 0x18a};
    static const char* const kDigitLabels[11] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "."};
    static const char* const kDigitSlots[11] = {
        SLOT(OnBtnDialNo1Clicked()), SLOT(OnBtnDialNo2Clicked()), SLOT(OnBtnDialNo3Clicked()),
        SLOT(OnBtnDialNo4Clicked()), SLOT(OnBtnDialNo5Clicked()), SLOT(OnBtnDialNo6Clicked()),
        SLOT(OnBtnDialNo7Clicked()), SLOT(OnBtnDialNo8Clicked()), SLOT(OnBtnDialNo9Clicked()),
        SLOT(OnBtnDialNo0Clicked()), SLOT(OnBtnDialDotClicked()),
    };
    for (int i = 0; i < 11; ++i) {
        m_btn_digits[i] = ControlCreator::CreateButton(this, kScrEtmPowerSpeller, kDigitTags[i],
                                                       kDigitX[i], kDigitY[i], 0x89, 0x58, 0);
        if (!m_btn_digits[i]) continue;
        m_btn_digits[i]->SetText(0, kDigitLabels[i]);
        ApplyGlow(m_btn_digits[i]);
        connect(m_btn_digits[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kDigitSlots[i]);
    }

    m_btn_bksp = ControlCreator::CreateButton(this, kScrEtmPowerSpeller, 0x40101134,
                                              0x204, 0x46, 0x5b, 0x46, 3);
    if (m_btn_bksp) {
        connect(m_btn_bksp, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackspaceClicked()));
    }

    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x40101133, 0xc6, 0x46, 0x13e, 0x46, 3);
    m_edit_text = ControlCreator::CreateTextItem(this, kScrEtmPowerSpeller, 0x451003c6);

    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x40101159, 0x14c, 0x8d, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x4010115a, 0x1d2, 0x8d, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x4010115b, 0x14c, 0xe2, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x4010115c, 0x1d2, 0xe2, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x4010115d, 0x14c, 0x137, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x4010115e, 0x1d2, 0x137, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x4010115f, 0x14c, 0x18c, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x40101160, 0x1d2, 0x18c, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x40101161, 0xc6, 0x8d, 3, 0x15c, 2);
    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x40101162, 0x25a, 0x8d, 3, 0x15c, 2);
    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x40101163, 0xcc, 0xdf, 0x18b, 3, 1);
    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x40101164, 0xcc, 0x134, 0x18b, 3, 1);
    ControlCreator::CreateComposite(this, kScrEtmPowerSpeller, 0x40101165, 0xcc, 0x189, 0x18b, 3, 1);

    m_type = VETMData::Instance()->GetEtmPowerSpellerType();
}

// 0x002447e0 VETMPowerSpellerPage::~VETMPowerSpellerPage
VETMPowerSpellerPage::~VETMPowerSpellerPage() {}

// 0x0024510c VETMPowerSpellerPage::init_screen
void VETMPowerSpellerPage::InitScreen() {
    switch (m_type) {
    case 1:
        if (m_headline) m_headline->SetText("Standby Timer(1/3600 sec)", 0);
        hmi_wrapper_igdt_set_branch(0x10005f7, 1);
        break;
    case 2:
        if (m_headline) m_headline->SetText("Hour Mode Timer(1/30 min)", 0);
        hmi_wrapper_igdt_set_branch(0x10005f7, 0);
        break;
    case 3:
        if (m_headline) m_headline->SetText("T tel-Timer(1/120 min)", 0);
        hmi_wrapper_igdt_set_branch(0x10005f7, 0);
        break;
    case 4:
        if (m_headline) m_headline->SetText("WakeUp Timer(1/120 sec)", 0);
        hmi_wrapper_igdt_set_branch(0x10005f7, 1);
        break;
    default:
        break;
    }
    if (m_btn_enter) {
        m_btn_enter->SetText(0, "Enter");
        m_btn_enter->SetState(2);
    }
    static const char* const kLabels[11] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "."};
    for (int i = 0; i < 11; ++i) {
        if (m_btn_digits[i]) m_btn_digits[i]->SetText(0, kLabels[i]);
    }
    if (m_btn_digits[10]) m_btn_digits[10]->SetState(2);
    if (m_edit_text) m_edit_text->SetText("", 0);
    if (m_btn_bksp) m_btn_bksp->SetState(m_input.length() < 1 ? 2 : 0);
}

// 0x00244998 VETMPowerSpellerPage::updateSpeller
void VETMPowerSpellerPage::UpdateSpeller() {
    if (m_btn_bksp) m_btn_bksp->SetState(m_input.length() < 1 ? 2 : 0);
    if (m_edit_text) m_edit_text->SetText(m_input, 0);
    const QByteArray ascii = m_input.toAscii();
    uint16_t parsed = 0;
    m_valid = EtmValidatePowerSpellerValue(m_type, ascii.constData(), &parsed);
    if (m_valid) {
        m_val16 = parsed;
        m_val8 = static_cast<uint8_t>(parsed);
    }
    if (m_btn_enter) m_btn_enter->SetState(m_valid ? 0 : 2);
}

// 0x00244b74 VETMPowerSpellerPage::inputString
void VETMPowerSpellerPage::InputString(const QString& ch) {
    const int limit = (m_type == 1) ? 4 : 3;
    if (m_input.length() >= limit) return;
    m_input.append(ch);
    UpdateSpeller();
}

// 0x00244a78 VETMPowerSpellerPage::Start
void VETMPowerSpellerPage::Start() {
    SetActive(true);
    m_type = VETMData::Instance()->GetEtmPowerSpellerType();
    if (m_started_clear) {
        m_input.clear();
        UpdateSpeller();
        m_started_clear = 0;
    }
    InitScreen();
    VBasePage::Start();
}

void VETMPowerSpellerPage::Stop() {
    m_started_clear = 1;
    VBasePage::Stop();
}

// 0x002448c4 VETMPowerSpellerPage::OnBtnBackClicked
void VETMPowerSpellerPage::OnBtnBackClicked() {
    // Cancel: do not send any VMF power-timer write or modify VIP state.
    VDisplayProxy::Instance()->RemovePage(kScrEtmPowerSpeller);
}

// 0x002448d8 VETMPowerSpellerPage::OnBtnEnterClicked
void VETMPowerSpellerPage::OnBtnEnterClicked() {
    if (!m_valid) return;
    if (m_btn_enter) m_btn_enter->SetState(0);
    VDisplayProxy::Instance()->RemovePage(kScrEtmPowerSpeller);
    VPowerProxy* power = VPowerProxy::Instance();
    switch (m_type) {
    case 1:
        power->onSendSetStandbyTimerValue(m_val16);
        power->onSendGetStandbyTimerValue();
        break;
    case 2:
        power->onSendSetHourModeTimerValue(m_val8);
        power->onSendGetHourModeTimerValue();
        break;
    case 3:
        power->onSendSetPhoneTimerValue(m_val8);
        power->onSendGetPhoneTimerValue();
        break;
    case 4:
        power->onSendSetPowerSaveTimerValue(m_val8);
        power->onSendGetPowerSaveTimerValue();
        break;
    default:
        break;
    }
}

// 0x00244b30 VETMPowerSpellerPage::OnBtnBackspaceClicked
void VETMPowerSpellerPage::OnBtnBackspaceClicked() {
    if (m_input.isEmpty()) return;
    if (m_btn_bksp) m_btn_bksp->SetState(0);
    m_input.chop(1);
    UpdateSpeller();
}

// 0x00244bb8 VETMPowerSpellerPage::OnBtnDialDotClicked
void VETMPowerSpellerPage::OnBtnDialDotClicked() { InputString(QString::fromAscii(".")); }
// 0x00244c34 VETMPowerSpellerPage::OnBtnDialNo0Clicked
void VETMPowerSpellerPage::OnBtnDialNo0Clicked() { InputString(QString::fromAscii("0")); }
// 0x00244cb0 VETMPowerSpellerPage::OnBtnDialNo1Clicked
void VETMPowerSpellerPage::OnBtnDialNo1Clicked() { InputString(QString::fromAscii("1")); }
// 0x00244d2c VETMPowerSpellerPage::OnBtnDialNo2Clicked
void VETMPowerSpellerPage::OnBtnDialNo2Clicked() { InputString(QString::fromAscii("2")); }
// 0x00244da8 VETMPowerSpellerPage::OnBtnDialNo3Clicked
void VETMPowerSpellerPage::OnBtnDialNo3Clicked() { InputString(QString::fromAscii("3")); }
// 0x00244e24 VETMPowerSpellerPage::OnBtnDialNo4Clicked
void VETMPowerSpellerPage::OnBtnDialNo4Clicked() { InputString(QString::fromAscii("4")); }
// 0x00244ea0 VETMPowerSpellerPage::OnBtnDialNo5Clicked
void VETMPowerSpellerPage::OnBtnDialNo5Clicked() { InputString(QString::fromAscii("5")); }
// 0x00244f1c VETMPowerSpellerPage::OnBtnDialNo6Clicked
void VETMPowerSpellerPage::OnBtnDialNo6Clicked() { InputString(QString::fromAscii("6")); }
// 0x00244f98 VETMPowerSpellerPage::OnBtnDialNo7Clicked
void VETMPowerSpellerPage::OnBtnDialNo7Clicked() { InputString(QString::fromAscii("7")); }
// 0x00245014 VETMPowerSpellerPage::OnBtnDialNo8Clicked
void VETMPowerSpellerPage::OnBtnDialNo8Clicked() { InputString(QString::fromAscii("8")); }
// 0x00245090 VETMPowerSpellerPage::OnBtnDialNo9Clicked
void VETMPowerSpellerPage::OnBtnDialNo9Clicked() { InputString(QString::fromAscii("9")); }

// VETMPowerSpellerPage::IgdtKeyHandler (stock 0x00243898, outside Ghidra export)
unsigned VETMPowerSpellerPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}
