// Stock source: display/page/etm/vetmradiomonitor.cpp
#include "display/page/etm/vetmradiomonitor.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmRadioMonitor = 0x3d;

void SwitchToMonitorBand(int etm_type, int list_type, uint8_t audio_mode, uint8_t band_cmd) {
    VETMData::Instance()->SetRadioMonitorType(etm_type);
    VDisplayProxy* display = VDisplayProxy::Instance();
    display->PushPage(0x47);
    VAudioProxy* audio = VAudioProxy::Instance();
    if (audio->GetAudioMode() != audio_mode) {
        VAMFMProxy::Instance()->OnStationListTypeOpera(list_type);
        audio->SetTargetPrimaryAudioChannel(audio_mode);
        audio->InsertAudioMode(audio_mode);
        display->SetMainPage(audio->GetAudioMode(), 0);
        // TODO(phase3i): clear VCarPlayProxy/MirrorLink flags (0x001af954 / 0x001af964) when ported.
        display->RemovePage(0x55);
        display->RemovePage(0x56);
        display->RemovePage(0x54);
        display->RemovePage(0x57);
    }
    VAMFMProxy::Instance()->OnBandOpera(band_cmd);
}

} // namespace

// 0x002072b4 VETMRadioMonitorPage::VETMRadioMonitorPage
VETMRadioMonitorPage::VETMRadioMonitorPage()
    : m_list(0),
      m_title(0),
      m_btn_back(0) {
    SetScreenId(kScrEtmRadioMonitor);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42102162, 3, tint);
    TintSoundItems(0x42102159, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmRadioMonitor, 0x40101005, 0, 0x3d, 800, 0x0c, 1);

    m_title = new IgdtTextItem(0x366);
    m_title->SetText("Radio Monitors", 0);
    AddChild(m_title);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x100059a,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateComposite(this, kScrEtmRadioMonitor, 0x40101003, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(kScrEtmRadioMonitor, 0x40101004, 0x16, 0x3f, 0x2f6, 0x47, 3);
    if (cursor) AddChild(cursor);

    ItemContainer items;
    IgdtButton* btn_am =
        ControlCreator::CreateButton(kScrEtmRadioMonitor, 0x40100ff7, 0x16, 0x3f, 0x2f6, 0x47, 1);
    IgdtButton* btn_fm =
        ControlCreator::CreateButton(kScrEtmRadioMonitor, 0x40100ffd, 0x16, 0x83, 0x2f6, 0x47, 1);
    if (btn_am) {
        btn_am->SetCursor(cursor);
        items.push_back(btn_am);
    }
    if (btn_fm) {
        btn_fm->SetCursor(cursor);
        items.push_back(btn_fm);
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100ff6, 0x40101003, 0x44, -3);
    AddChild(m_list);

    if (btn_am) {
        btn_am->SetText(0, "AM Monitor");
        btn_am->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btn_am->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(btn_am, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnAMMonitorClicked()));
    }
    if (btn_fm) {
        btn_fm->SetText(0, "FM Monitor");
        btn_fm->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btn_fm->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(btn_fm, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnFMMonitorClicked()));
    }
}

// 0x0020701c VETMRadioMonitorPage::~VETMRadioMonitorPage
VETMRadioMonitorPage::~VETMRadioMonitorPage() {}

// 0x0020724c VETMRadioMonitorPage::Start
void VETMRadioMonitorPage::Start() {
    SetActive(true);
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// 0x00207280 VETMRadioMonitorPage::Resume
void VETMRadioMonitorPage::Resume() {
    VBasePage::Resume();
    if (m_list) m_list->TakeCursor();
}

// 0x002070a8 VETMRadioMonitorPage::OnBtnBackClicked
void VETMRadioMonitorPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmRadioMonitor);
}

// 0x002070bc VETMRadioMonitorPage::OnBtnAMMonitorClicked
void VETMRadioMonitorPage::OnBtnAMMonitorClicked() {
    SwitchToMonitorBand(0, 1, 2, 2);
}

// 0x00207184 VETMRadioMonitorPage::OnBtnFMMonitorClicked
void VETMRadioMonitorPage::OnBtnFMMonitorClicked() {
    SwitchToMonitorBand(1, 0, 1, 1);
}

// 0x00206f58 VETMRadioMonitorPage::IgdtKeyHandler
unsigned VETMRadioMonitorPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmRadioMonitor, ev->code);
}
