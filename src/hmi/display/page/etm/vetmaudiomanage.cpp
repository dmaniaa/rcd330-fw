// Stock source: display/page/etm/vetmaudiomanage.cpp
#include "display/page/etm/vetmaudiomanage.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"

#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmAudioManage = 0x2b;

} // namespace

// 0x0020c368 VETMAudioManagePage::VETMAudioManagePage
VETMAudioManagePage::VETMAudioManagePage()
    : m_loudness(0),
      m_list(0),
      m_title(0),
      m_btn_back(0) {
    SetScreenId(kScrEtmAudioManage);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42101c71, 3, tint);
    TintSoundItems(0x42101c68, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmAudioManage, 0x40100d68, 0, 0x3d, 800, 0x0c, 1);

    m_title = new IgdtTextItem(0, 0, 0, 0, 0x44100001u, 0, 0, 0, 0, 0, 0);
    AddChild(m_title);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10004bf,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmAudioManage, 0x40100d67, 0x16, 0x3f, 0x2f6, 0x47, 3);

    ItemContainer items;
    IgdtButton* btn_vol = ControlCreator::CreateButton(kScrEtmAudioManage, 0x40100d51, 0x16, 0x3f, 0x2f6, 0x47, 1);
    IgdtButton* btn_snd = ControlCreator::CreateButton(kScrEtmAudioManage, 0x40100d57, 0x16, 0x83, 0x2f6, 0x47, 1);
    VSelectButtonCtrl* btn_loud =
        ControlCreator::CreateSelectButton(kScrEtmAudioManage, 0x40100d5c, 0x16, 199, 0x2f6, 0x47, 1);
    IgdtButton* btn_fw = ControlCreator::CreateButton(kScrEtmAudioManage, 0x40100d61, 0x16, 0x10b, 0x2f6, 0x47, 1);
    if (btn_vol) {
        btn_vol->SetCursor(cursor);
        items.push_back(btn_vol);
    }
    if (btn_snd) {
        btn_snd->SetCursor(cursor);
        items.push_back(btn_snd);
    }
    if (btn_loud) {
        btn_loud->SetCursor(cursor);
        items.push_back(btn_loud);
    }
    if (btn_fw) {
        btn_fw->SetCursor(cursor);
        items.push_back(btn_fw);
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100d50, 0x40100d66, 0x44, -3);
    AddChild(m_list);

    if (btn_vol) {
        btn_vol->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btn_vol->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(btn_vol, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnVolumeClicked()));
    }
    if (btn_snd) {
        btn_snd->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btn_snd->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(btn_snd, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnSoundClicked()));
    }
    if (btn_loud) {
        btn_loud->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btn_loud->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(btn_loud, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnLoudnessClicked()));
    }
    if (btn_fw) {
        btn_fw->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btn_fw->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(btn_fw, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnAudioClicked()));
    }
}

VETMAudioManagePage::~VETMAudioManagePage() {}

// 0x0020bd50 VETMAudioManagePage::init_screen
void VETMAudioManagePage::InitScreen() {
    if (!m_list) return;
    static const char* const kLabels[4] = {
        "Volume Level",
        "Sound settings",
        "Loudness",
        "Audio Framework Service",
    };
    for (int i = 0; i < 4; ++i) {
        if (IgdtButton* btn = dynamic_cast<IgdtButton*>(m_list->GetItem(i))) {
            if (IgdtTextItem* t = btn->GetTextItem(0)) t->SetText(kLabels[i], 0);
        }
    }
    m_loudness = VAudioProxy::Instance()->GetLoudness();
    if (VSelectButtonCtrl* loud = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(2))) {
        loud->SetSelectIndex(m_loudness == 1 ? 1 : 0);
    }
}

// 0x0020c2bc VETMAudioManagePage::Start
void VETMAudioManagePage::Start() {
    InitScreen();
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x0020bd24 (outside Ghidra export): VETMAudioManagePage::Stop
void VETMAudioManagePage::Stop() {
    VBasePage::Stop();
}

// 0x0020bab0 VETMAudioManagePage::OnBtnBackClicked
void VETMAudioManagePage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmAudioManage);
}

// 0x0020bac4 VETMAudioManagePage::OnBtnVolumeClicked
void VETMAudioManagePage::OnBtnVolumeClicked() {
    VDisplayProxy::Instance()->PushPage(0x2c);
}

// 0x0020bad8 VETMAudioManagePage::OnBtnSoundClicked
void VETMAudioManagePage::OnBtnSoundClicked() {
    VDisplayProxy::Instance()->PushPage(0x3f);
}

// 0x0020baec VETMAudioManagePage::OnBtnLoudnessClicked
void VETMAudioManagePage::OnBtnLoudnessClicked() {
    m_loudness = (m_loudness == 1) ? 0 : 1;
    if (m_list) {
        if (VSelectButtonCtrl* loud = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(2))) {
            loud->SetSelectIndex(m_loudness);
        }
    }
    VAudioProxy::Instance()->onSetLoudnessCmd(m_loudness);
}

// 0x0020bc7c VETMAudioManagePage::OnBtnAudioClicked
void VETMAudioManagePage::OnBtnAudioClicked() {
    VDisplayProxy::Instance()->PushPage(0x2a);
}

// 0x0020b9f4 VETMAudioManagePage::IgdtKeyHandler
unsigned VETMAudioManagePage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmAudioManage, ev->code);
}
