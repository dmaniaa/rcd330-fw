// Stock source: display/page/etm/vetmdrivelevelspeller.cpp
#include "display/page/etm/vetmdrivelevelspeller.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"

#include <string.h>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmDriveLevelSpeller = 0x42;

void ApplyGlow(IgdtButton* btn) {
    if (!btn) return;
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

} // namespace

// 0x003a1780 VETMDriveLevelSpellerPage::VETMDriveLevelSpellerPage
VETMDriveLevelSpellerPage::VETMDriveLevelSpellerPage()
    : m_headline(0),
      m_btn_back(0),
      m_btn_enter(0),
      m_btn_bksp(0),
      m_edit_text(0),
      m_input(),
      m_drive_level(0),
      m_valid(false) {
    SetScreenId(kScrEtmDriveLevelSpeller);
    memset(m_btn_digits, 0, sizeof(m_btn_digits));
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x421022e5, 3, tint);

    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x401010d2, 0, 0x3d, 800, 0x0c, 1);

    m_headline = new IgdtTextItem(0x391);
    m_headline->SetText("Drive Level", 0);
    AddChild(m_headline);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10005d0,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x401010d3, 0, 0x3f, 800, 0x19b, 3);

    m_btn_enter = ControlCreator::CreateButton(this, kScrEtmDriveLevelSpeller, 0x40101104,
                                               0x282, 0x140, 0x8a, 0x47, 1);
    if (m_btn_enter) {
        m_btn_enter->SetTextColor(0xff1a1a1a, 0x66666666);
        m_btn_enter->SetText(0, "Enter");
        ApplyGlow(m_btn_enter);
        connect(m_btn_enter, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnEnterClicked()));
    }

    static const uint32_t kDigitTags[10] = {
        0x401010d9, 0x401010dc, 0x401010df, 0x401010e2, 0x401010e5,
        0x401010e8, 0x401010eb, 0x401010ee, 0x401010f1, 0x401010f4,
    };
    static const int32_t kDigitX[10] = {199, 0x14d, 0x1d3, 199, 0x14d, 0x1d3, 199, 0x14d, 0x1d3, 0x14d};
    static const int32_t kDigitY[10] = {0x8b, 0x8b, 0x8b, 0xe0, 0xe0, 0xe0, 0x135, 0x135, 0x135, 0x18a};
    static const char* const kDigitLabels[10] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"};
    static const char* const kDigitSlots[10] = {
        SLOT(OnBtnDialNo1Clicked()), SLOT(OnBtnDialNo2Clicked()), SLOT(OnBtnDialNo3Clicked()),
        SLOT(OnBtnDialNo4Clicked()), SLOT(OnBtnDialNo5Clicked()), SLOT(OnBtnDialNo6Clicked()),
        SLOT(OnBtnDialNo7Clicked()), SLOT(OnBtnDialNo8Clicked()), SLOT(OnBtnDialNo9Clicked()),
        SLOT(OnBtnDialNo0Clicked()),
    };
    for (int i = 0; i < 10; ++i) {
        m_btn_digits[i] = ControlCreator::CreateButton(this, kScrEtmDriveLevelSpeller, kDigitTags[i],
                                                       kDigitX[i], kDigitY[i], 0x89, 0x58, 0);
        if (!m_btn_digits[i]) continue;
        m_btn_digits[i]->SetText(0, kDigitLabels[i]);
        ApplyGlow(m_btn_digits[i]);
        connect(m_btn_digits[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kDigitSlots[i]);
    }

    m_btn_bksp = ControlCreator::CreateButton(this, kScrEtmDriveLevelSpeller, 0x401010d5,
                                              0x204, 0x46, 0x5b, 0x46, 3);
    if (m_btn_bksp) {
        connect(m_btn_bksp, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackspaceClicked()));
    }

    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x401010d4, 0xc6, 0x46, 0x13e, 0x46, 3);
    m_edit_text = ControlCreator::CreateTextItem(this, kScrEtmDriveLevelSpeller, 0x451003b3);

    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x401010f7, 0x14c, 0x8d, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x401010f8, 0x1d2, 0x8d, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x401010f9, 0x14c, 0xe2, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x401010fa, 0x1d2, 0xe2, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x401010fb, 0x14c, 0x137, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x401010fc, 0x1d2, 0x137, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x401010fd, 0x14c, 0x18c, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x401010fe, 0x1d2, 0x18c, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x401010ff, 0xc6, 0x8d, 3, 0x15c, 2);
    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x40101100, 0x25a, 0x8d, 3, 0x15c, 2);
    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x40101101, 0xcc, 0xdf, 0x18b, 3, 1);
    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x40101102, 0xcc, 0x134, 0x18b, 3, 1);
    ControlCreator::CreateComposite(this, kScrEtmDriveLevelSpeller, 0x40101103, 0xcc, 0x189, 0x18b, 3, 1);
}

// 0x003a261c VETMDriveLevelSpellerPage::~VETMDriveLevelSpellerPage
VETMDriveLevelSpellerPage::~VETMDriveLevelSpellerPage() {}

// 0x003a2e68 VETMDriveLevelSpellerPage::init_screen
void VETMDriveLevelSpellerPage::InitScreen() {
    if (m_btn_enter) m_btn_enter->SetText(0, "Enter");
    static const char* const kLabels[10] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"};
    for (int i = 0; i < 10; ++i) {
        if (m_btn_digits[i]) m_btn_digits[i]->SetText(0, kLabels[i]);
    }
    UpdateSpeller();
}

// 0x003a2810 VETMDriveLevelSpellerPage::updateSpeller
void VETMDriveLevelSpellerPage::UpdateSpeller() {
    if (m_edit_text) m_edit_text->SetText(m_input, 0);
    if (m_btn_bksp) m_btn_bksp->SetState(m_input.length() < 1 ? 2 : 0);
    const QByteArray ascii = m_input.toAscii();
    m_valid = EtmValidateDriveLevel(ascii.constData(), &m_drive_level);
    if (m_btn_enter) m_btn_enter->SetState(m_valid ? 0 : 2);
}

// 0x003a2964 VETMDriveLevelSpellerPage::inputString
void VETMDriveLevelSpellerPage::InputString(const QString& ch) {
    if (m_input.length() >= 2) return;
    m_input.append(ch);
    UpdateSpeller();
}

// 0x003a2fb0 VETMDriveLevelSpellerPage::Start
void VETMDriveLevelSpellerPage::Start() {
    SetActive(true);
    InitScreen();
    VBasePage::Start();
}

// 0x003a2894 VETMDriveLevelSpellerPage::Stop
void VETMDriveLevelSpellerPage::Stop() {
    m_input.clear();
    UpdateSpeller();
    VBasePage::Stop();
}

// 0x003a2700 VETMDriveLevelSpellerPage::OnBtnBackClicked
void VETMDriveLevelSpellerPage::OnBtnBackClicked() {
    // Cancel: do not modify AA drive level or write PSS block 0x61.
    VDisplayProxy::Instance()->RemovePage(kScrEtmDriveLevelSpeller);
}

// 0x003a2714 VETMDriveLevelSpellerPage::OnBtnEnterClicked
// DEVIATION: rejects values outside {0, 1, 2, 4, 8, 16} instead of rewriting PSS block 0x61 unchanged.
void VETMDriveLevelSpellerPage::OnBtnEnterClicked() {
    if (!m_valid) return;
    VDisplayProxy::Instance()->RemovePage(kScrEtmDriveLevelSpeller);
    // Preserve cached PSS block 0x61 opt1/opt2 (defaulting to 1, 0 until received).
    // TODO(phase3i): wire VAndroidAutoProxy getters (0x00384fd8/0x00384fc8) once ported.
    VPSSProxy* pss = VPSSProxy::Instance();
    uint8_t opt1 = 1;
    uint8_t opt2 = 0;
    pss->GetEtmAaOptions(&opt1, &opt2, 0);
    pss->OnSendPSSWriteETMAAOption(opt1, opt2, m_drive_level);
}

// 0x003a2934 VETMDriveLevelSpellerPage::OnBtnBackspaceClicked
void VETMDriveLevelSpellerPage::OnBtnBackspaceClicked() {
    if (m_input.isEmpty()) return;
    m_input.chop(1);
    UpdateSpeller();
}

// 0x003a2990 VETMDriveLevelSpellerPage::OnBtnDialNo0Clicked
void VETMDriveLevelSpellerPage::OnBtnDialNo0Clicked() { InputString(QString::fromAscii("0")); }
// 0x003a2dec VETMDriveLevelSpellerPage::OnBtnDialNo1Clicked
void VETMDriveLevelSpellerPage::OnBtnDialNo1Clicked() { InputString(QString::fromAscii("1")); }
// 0x003a2d70 VETMDriveLevelSpellerPage::OnBtnDialNo2Clicked
void VETMDriveLevelSpellerPage::OnBtnDialNo2Clicked() { InputString(QString::fromAscii("2")); }
// 0x003a2cf4 VETMDriveLevelSpellerPage::OnBtnDialNo3Clicked
void VETMDriveLevelSpellerPage::OnBtnDialNo3Clicked() { InputString(QString::fromAscii("3")); }
// 0x003a2c78 VETMDriveLevelSpellerPage::OnBtnDialNo4Clicked
void VETMDriveLevelSpellerPage::OnBtnDialNo4Clicked() { InputString(QString::fromAscii("4")); }
// 0x003a2bfc VETMDriveLevelSpellerPage::OnBtnDialNo5Clicked
void VETMDriveLevelSpellerPage::OnBtnDialNo5Clicked() { InputString(QString::fromAscii("5")); }
// 0x003a2b80 VETMDriveLevelSpellerPage::OnBtnDialNo6Clicked
void VETMDriveLevelSpellerPage::OnBtnDialNo6Clicked() { InputString(QString::fromAscii("6")); }
// 0x003a2b04 VETMDriveLevelSpellerPage::OnBtnDialNo7Clicked
void VETMDriveLevelSpellerPage::OnBtnDialNo7Clicked() { InputString(QString::fromAscii("7")); }
// VETMDriveLevelSpellerPage::OnBtnDialNo8Clicked (stock 0x003a2a88)
void VETMDriveLevelSpellerPage::OnBtnDialNo8Clicked() { InputString(QString::fromAscii("8")); }
// VETMDriveLevelSpellerPage::OnBtnDialNo9Clicked (stock 0x003a2a0c)
void VETMDriveLevelSpellerPage::OnBtnDialNo9Clicked() { InputString(QString::fromAscii("9")); }

// VETMDriveLevelSpellerPage::IgdtKeyHandler (stock 0x003a1778, outside Ghidra export)
unsigned VETMDriveLevelSpellerPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}
