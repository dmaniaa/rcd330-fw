// Stock source: display/page/car/vcar_entry_main.cpp
#include "display/page/car/vcar_entry_main.h"

#include <QtCore/QMutex>
#include <stdio.h>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/page/tuner/tuner_format.h"
#include "display/page/tuner/vtunerdata.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/controls/controlparts/vlpushupctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/igdt/igdt_textbuf.h"
#include "display/page/base/pagemanager.h"
#include "service/osal/osal_api.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarEntry = 0x0a;

const uint32_t kHighlightTags[15] = {
    0x4210098c, 0x421009a8, 0x421009c4, 0x421009c5, 0x421009c6,
    0x42100b3b, 0x42100b3c, 0x42100b3d, 0x42100b3e, 0x42100b3f,
    0x42100b40, 0x42100b41, 0x42100b42, 0x42100b43, 0x4210096f,
};

QMutex g_carStateLock;
int g_publishedPushUpFlag = 0;
int g_publishedPushUpType = 0;

void SetPublishedState(int flag, int type) {
    QMutexLocker lock(&g_carStateLock);
    g_publishedPushUpFlag = flag;
    g_publishedPushUpType = type;
}

void ApplyGlow(IgdtButton* btn, int idx, uint32_t l, uint32_t c, uint32_t r) {
    if (!btn) return;
    if (IgdtTextItem* txt = btn->GetTextItem(idx)) txt->SetGlowIds(l, c, r);
}

bool IsTunerAudioMode(uint8_t mode) {
    return mode == 1 || mode == 2;
}

bool HasAnyCarSetupCoding() {
    VDiagProxy* diag = VDiagProxy::Instance();
    // Adaptation byte indices checked by 0x0025ebb8 (updatekmesetup).
    static const unsigned kPrimaryIdx[] = {
        0x26, 0x0b, 0x02, 0x01, 0x21, 0x0c, 0x07, 0x0f, 0x0a, 0x14, 0x17, 0x0d,
    };
    for (unsigned i = 0; i < sizeof(kPrimaryIdx) / sizeof(kPrimaryIdx[0]); ++i) {
        if (diag->AdaptationBit(kPrimaryIdx[i], 0)) return true;
    }
    if (VBAPProxy::Instance()->GetCarStatus().climatronicMode == 0 && diag->AdaptationBit(0x08, 0)) {
        return true;
    }
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    if (region == 1 || region == 2) {
        static const unsigned kExtraIdx[] = {
            0x06, 0x07, 0x0f, 0x00, 0x03, 0x1c, 0x04, 0x23, 0x2f, 0x05, 0x0e,
        };
        for (unsigned i = 0; i < sizeof(kExtraIdx) / sizeof(kExtraIdx[0]); ++i) {
            if (diag->AdaptationBit(kExtraIdx[i], 0)) return true;
        }
    }
    return false;
}

} // namespace

// 0x0025cb18 VCarEntryMain::getPushUpFlag
int VCarEntryMain::PublishedPushUpFlag() {
    QMutexLocker lock(&g_carStateLock);
    return g_publishedPushUpFlag;
}

// 0x00262fb4 VCarEntryMain::getPushUptype
int VCarEntryMain::PublishedPushUpType() {
    QMutexLocker lock(&g_carStateLock);
    return g_publishedPushUpType;
}

// 0x00262fbc VCarEntryMain::VCarEntryMain
VCarEntryMain::VCarEntryMain()
    : m_car_main_pre(0),
      m_car_main_next(0),
      m_conbar_vehicle(0),
      m_conbar_source(0),
      m_conbar_pheater(0),
      m_conbar_wheater(0),
      m_conbar_sheater(0),
      m_conbar_setup(0),
      m_pArrow(0),
      m_entry_main_type(0),
      m_pu_bg(0),
      m_pu_dd(0),
      m_pu_vs(0),
      m_view_pushup(0),
      m_vs_warn(0),
      m_vs_ss(0),
      m_vs_ss_t(0),
      m_vs_user(0),
      m_dropdown_vsuser_btn(0),
      m_dropdown_vsuser(0),
      m_tuner_pre(0),
      m_tuner_next(0),
      m_media_pre(0),
      m_media_next(0),
      m_media_plpa(0),
      m_media_loading(0),
      m_trip_count(0),
      m_trip(0),
      m_entry_type(0),
      m_pushup_flag(false),
      m_pushup_type(0),
      m_keep_branch_on_hide(false),
      m_audio_mode(0),
      m_media_paused(false) {
    for (int i = 0; i < 10; ++i) m_mini_bgs[i] = 0;
    for (int i = 0; i < 6; ++i) m_btn_show[i] = true;
    for (int i = 0; i < 3; ++i) m_trip_avail[i] = false;

    m_trip = VBAPProxy::Instance()->GetSavedTrip();
    if (m_trip < 0 || m_trip > 2) m_trip = 0;

    // Platform/region accent color for heater / vehicle status highlights.
    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    for (unsigned i = 0; i < sizeof(kHighlightTags) / sizeof(kHighlightTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kHighlightTags[i], accent);
    }

    ControlCreator::CreateComposite(this, kScrCarEntry, 0x401004a3, 0, 0, 800, 480, 3);
    m_car_main_pre = ControlCreator::CreateButton(this, kScrCarEntry, 0x401004a4, 13, 42, 77, 77, 3);
    if (m_car_main_pre) {
        connect(m_car_main_pre, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnCarMainPreClicked()));
    }
    m_car_main_next = ControlCreator::CreateButton(this, kScrCarEntry, 0x401004b1, 710, 42, 77, 77, 3);
    if (m_car_main_next) {
        connect(m_car_main_next, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnCarMainNextClicked()));
    }

    ControlCreator::CreateCompositeBackground(this, kScrCarEntry, 0x401004d2, 0, 386, 800, 94, 1);
    ControlCreator::CreateComposite(this, kScrCarEntry, 0x401004be, 0, 386, 800, 94, 3);

    m_conbar_vehicle = ControlCreator::CreateSelectButton(this, kScrCarEntry, 0x401004bf, 0, 396, 132, 84, 3);
    if (m_conbar_vehicle) {
        m_conbar_vehicle->SetText(0, 0x4fb4);
        ApplyGlow(m_conbar_vehicle, 0, 0x4210022f, 0x42100230, 0x42100231);
        connect(m_conbar_vehicle, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnConVehicleClicked()));
    }
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    m_btn_show[0] = (region == 1 || region == 2) && ifShowConbarVehicle();

    m_conbar_source = ControlCreator::CreateSelectButton(this, kScrCarEntry, 0x401004c3, 0, 396, 132, 84, 3);
    if (m_conbar_source) {
        m_conbar_source->SetText(0, 0x4f3a);
        ApplyGlow(m_conbar_source, 0, 0x4210022f, 0x42100230, 0x42100231);
        connect(m_conbar_source, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnConSourceClicked()));
    }

    m_conbar_pheater = ControlCreator::CreateSelectButton(this, kScrCarEntry, 0x401004c7, 132, 396, 121, 84, 3);
    m_conbar_wheater = ControlCreator::CreateSelectButton(this, kScrCarEntry, 0x401004c9, 253, 396, 121, 84, 3);
    m_conbar_sheater = ControlCreator::CreateSelectButton(this, kScrCarEntry, 0x401004cc, 374, 396, 121, 84, 3);

    m_conbar_setup = ControlCreator::CreateButton(this, kScrCarEntry, 0x401004cf, 616, 396, 184, 84, 3);
    if (m_conbar_setup) {
        m_conbar_setup->SetText(0, 0x4f58);
        ApplyGlow(m_conbar_setup, 0, 0x4210022f, 0x42100230, 0x42100231);
        connect(m_conbar_setup, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnConSetupClicked()));
    }

    // Miniplayer composite backgrounds.
    m_mini_bgs[0] = ControlCreator::CreateComposite(this, kScrCarEntry, 0x401004d4, 24, 244, 318, 163, 3);
    m_mini_bgs[1] = ControlCreator::CreateComposite(this, kScrCarEntry, 0x401004d5, 24, 227, 318, 180, 3);
    m_mini_bgs[2] = ControlCreator::CreateComposite(this, kScrCarEntry, 0x401004e7, 24, 188, 318, 219, 3);
    m_mini_bgs[3] = ControlCreator::CreateComposite(this, kScrCarEntry, 0x401004f1, 24, 260, 318, 147, 3);
    m_mini_bgs[4] = ControlCreator::CreateComposite(this, kScrCarEntry, 0x401004f2, 24, 260, 318, 147, 3);
    m_mini_bgs[5] = ControlCreator::CreateComposite(this, kScrCarEntry, 0x401004f3, 24, 297, 318, 110, 3);
    m_mini_bgs[6] = ControlCreator::CreateComposite(this, kScrCarEntry, 0x401004f7, 24, 297, 318, 180, 3);
    m_mini_bgs[7] = ControlCreator::CreateComposite(this, kScrCarEntry, 0x401004f4, 24, 297, 318, 110, 3);
    m_mini_bgs[8] = ControlCreator::CreateComposite(this, kScrCarEntry, 0x401004f5, 24, 297, 318, 110, 3);
    m_mini_bgs[9] = ControlCreator::CreateComposite(this, kScrCarEntry, 0x401004f6, 24, 297, 318, 110, 3);

    // View change push-up menu (Driving data / Vehicle status).
    m_pu_bg = ControlCreator::CreateCompositeBackground(this, kScrCarEntry, 0x401004fb, 5, 264, 301, 143, 3);
    ControlCreator::CreateCompositeBackground(this, kScrCarEntry, 0x401004ff, 21, 333, 269, 3, 1);
    m_pu_dd = ControlCreator::CreateButton(this, kScrCarEntry, 0x401004fd, 16, 275, 279, 61, 0);
    if (m_pu_dd) {
        ApplyGlow(m_pu_dd, 0, 0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_pu_dd, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnPuDdClicked()));
    }
    m_pu_vs = ControlCreator::CreateSelectButton(this, kScrCarEntry, 0x40100500, 16, 336, 279, 61, 0);
    if (m_pu_vs) {
        ApplyGlow(m_pu_vs, 0, 0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_pu_vs, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnPuVsClicked()));
    }
    ItemContainer pu_items;
    if (m_pu_dd) pu_items.push_back(m_pu_dd);
    if (m_pu_vs) pu_items.push_back(m_pu_vs);
    StaticList* pu_list = new StaticList(16, 275, 279, 244, pu_items, 0, 0x401004fc, 0, 61, 0);
    m_view_pushup = new VlpushupCtrl(0x100018c, 0x401004fa, m_pu_bg, pu_list);
    AddChild(m_view_pushup);

    m_pArrow = ControlCreator::CreateImage(this, kScrCarEntry, 0x421009d0);

    // Vehicle status view buttons.
    m_vs_warn = ControlCreator::CreateButton(this, kScrCarEntry, 0x40100502, 13, 113, 380, 61, 3);
    if (m_vs_warn) {
        ApplyGlow(m_vs_warn, 0, 0x42100a9d, 0x42100a9e, 0x42100a9f);
        ApplyGlow(m_vs_warn, 1, 0x421002c0, 0x421002c1, 0x421002c2);
        m_vs_warn->SetVisibility(false);
    }
    m_vs_ss = ControlCreator::CreateButton(this, kScrCarEntry, 0x40100506, 13, 318, 258, 61, 3);
    if (m_vs_ss) {
        ApplyGlow(m_vs_ss, 0, 0x421002c0, 0x421002c1, 0x421002c2);
        m_vs_ss->SetText(0, 0x500f);
        m_vs_ss->SetVisibility(false);
    }
    m_vs_ss_t = ControlCreator::CreateButton(this, kScrCarEntry, 0x4010050a, 13, 318, 258, 61, 3);
    if (m_vs_ss_t) {
        ApplyGlow(m_vs_ss_t, 0, 0x421002c0, 0x421002c1, 0x421002c2);
        m_vs_ss_t->SetText(0, 0x500f);
        connect(m_vs_ss_t, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnVsSSTClicked()));
    }
    m_vs_user = ControlCreator::CreateButton(this, kScrCarEntry, 0x4010050e, 572, 318, 215, 61, 3);
    if (m_vs_user) {
        ApplyGlow(m_vs_user, 0, 0x421002c0, 0x421002c1, 0x421002c2);
        m_vs_user->SetTextMaxWidthOffset(0, -4);
        m_vs_user->SetVisibility(false);
    }

    // Personalization user dropdown (hidden by default as in stock).
    CompositeBackground* dd_bg_hdr = ControlCreator::CreateCompositeBackground(this, kScrCarEntry, 0x4010052c, 349, 197, 354, 61, 3);
    (void)dd_bg_hdr;
    CompositeBackground* sep1 = ControlCreator::CreateCompositeBackground(this, kScrCarEntry, 0x4010051d, 354, 255, 344, 3, 1);
    CompositeBackground* sep2 = ControlCreator::CreateCompositeBackground(this, kScrCarEntry, 0x40100522, 354, 316, 344, 3, 1);
    CompositeBackground* sep3 = ControlCreator::CreateCompositeBackground(this, kScrCarEntry, 0x40100527, 354, 377, 344, 3, 1);
    ItemContainer dd_items;
    const uint32_t dd_tags[4] = {0x40100519, 0x4010051e, 0x40100523, 0x40100528};
    CompositeBackground* seps[4] = {sep1, sep2, sep3, 0};
    for (int i = 0; i < 4; ++i) {
        VSelectButtonCtrl* row = ControlCreator::CreateSelectButton(kScrCarEntry, dd_tags[i], 349, 197 + i * 61, 354, 61, 0);
        if (row) {
            if (seps[i]) row->SetDivider(seps[i]);
            ApplyGlow(row, 0, 0x421002c0, 0x421002c1, 0x421002c2);
            row->SetTextColor(0xffffffffu, 0x66666666u);
            dd_items.push_back(row);
        }
    }
    StaticList* dd_list = new StaticList(349, 197, 354, 244, dd_items, 0, 0x40100517, 0, 61, 0);
    CompositeBackground* dd_bg = ControlCreator::CreateCompositeBackground(this, kScrCarEntry, 0x40100518, 338, 186, 376, 264, 3);
    m_dropdown_vsuser_btn = ControlCreator::CreateButton(this, kScrCarEntry, 0x40100513, 572, 318, 215, 61, 3);
    if (m_dropdown_vsuser_btn) {
        m_dropdown_vsuser_btn->SetTextMaxWidthOffset(0, -4);
        m_dropdown_vsuser_btn->SetTextColor(0xffffffffu, 0x66666666u);
        ApplyGlow(m_dropdown_vsuser_btn, 0, 0x421002c0, 0x421002c1, 0x421002c2);
        ApplyGlow(m_dropdown_vsuser_btn, 1, 0x42100670, 0x42100671, 0x42100672);
    }
    m_dropdown_vsuser = new VDropdownCtrl(4, dd_list, 0x10001aa, 0x10001ab, dd_bg, m_dropdown_vsuser_btn);
    m_dropdown_vsuser->ShowDropDown(false, 0, true);
    AddChild(m_dropdown_vsuser);

    // Miniplayer controls (tuner & media).
    m_tuner_pre = ControlCreator::CreateButton(this, kScrCarEntry, 0x401004d6, 35, 337, 148, 59, 1);
    if (m_tuner_pre) {
        connect(m_tuner_pre, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnTunerPreClicked()));
    }
    m_tuner_next = ControlCreator::CreateButton(this, kScrCarEntry, 0x401004de, 183, 337, 148, 59, 1);
    if (m_tuner_next) {
        connect(m_tuner_next, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnTunerNextClicked()));
    }
    m_media_pre = ControlCreator::CreateButton(this, kScrCarEntry, 0x401004ea, 35, 337, 98, 59, 1);
    if (m_media_pre) {
        connect(m_media_pre, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnMediaPreClicked()));
    }
    m_media_next = ControlCreator::CreateButton(this, kScrCarEntry, 0x401004ef, 233, 337, 98, 59, 1);
    if (m_media_next) {
        connect(m_media_next, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnMediaNextClicked()));
    }
    m_media_plpa = ControlCreator::CreateSelectButton(this, kScrCarEntry, 0x401004ec, 133, 337, 100, 59, 1);
    if (m_media_plpa) {
        connect(m_media_plpa, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnMediaPlpaClicked()));
    }

    m_media_loading = new VLoadingCtrl(12, 1000, 0x401004e8, 0x30002e2);
    AddChild(m_media_loading);

    hmi_wrapper_igdt_set_branch(0x100019c, 1);
    m_entry_main_type = ControlCreator::CreateDynamicItem(this, kScrCarEntry, 0x100017b);

    m_btn_show[2] = false;
    m_btn_show[3] = false;
    m_btn_show[4] = false;
    SetBtnShow();
    SetBtnTouchArea();
    updateVsButtons();

    connect(&m_refresh_timer, SIGNAL(timeout()), this, SLOT(OnRefreshScreen()));
    m_refresh_timer.start(100);
}

VCarEntryMain::~VCarEntryMain() {
    m_refresh_timer.stop();
    SetPublishedState(0, 0);
}

void VCarEntryMain::publishPushUpState() {
    SetPublishedState(m_pushup_flag ? 1 : 0, m_pushup_type);
}

void VCarEntryMain::setEntryMainType(int idx) {
    m_entry_type = idx;
    if (m_entry_main_type) m_entry_main_type->SetDynIndex(idx);
    else hmi_wrapper_igdt_set_branch(0x100017b, static_cast<uint16_t>(idx));
}

// 0x002578c0 VCarEntryMain::ifShowConbarVehicle
bool VCarEntryMain::ifShowConbarVehicle() const {
    VDiagProxy* diag = VDiagProxy::Instance();
    if (!diag->AdaptationBit(0x0a, 0)) return false;
    if (diag->AdaptationBit(0x0f, 0) && VBAPProxy::Instance()->GetCarStatus().persActive) return true;
    return diag->AdaptationBit(0x27, 0);
}

// 0x00257918 VCarEntryMain::setVehicleType
void VCarEntryMain::setVehicleType() {
    const uint8_t model = VPowerProxy::Instance()->GetVehicleModel();
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    int idx = (region == 0 && model > 10) ? 16 : static_cast<int>(model) - 1;
    if (idx < 0) idx = 16;
    hmi_wrapper_igdt_set_state(0x30002d8, static_cast<uint16_t>(idx));
    hmi_wrapper_igdt_set_state(0x30002f3, static_cast<uint16_t>(idx));
}

void VCarEntryMain::updateSourceButton() {
    if (!m_conbar_source) return;
    VAudioProxy* audio = VAudioProxy::Instance();
    const uint8_t mode = audio->GetAudioMode();
    m_audio_mode = mode;
    bool is_radio = false;
    if (mode == 9 || mode == 0x0e || mode == 0x11) {
        const uint8_t cur = audio->GetActualAudioChannel();
        is_radio = IsTunerAudioMode(cur);
    } else {
        is_radio = IsTunerAudioMode(mode);
    }
    m_conbar_source->SetText(0, is_radio ? 0x4f3a : 0x4ee0);
    m_conbar_source->SetState(0);
    m_conbar_source->SetSelectIndex(is_radio ? 0 : 1);
}

// 0x0025e8e0 VCarEntryMain::SetBtnShow
void VCarEntryMain::SetBtnShow() {
    IgdtButtonBase* btns[6] = {
        m_conbar_vehicle, m_conbar_source, m_conbar_pheater,
        m_conbar_wheater, m_conbar_sheater, m_conbar_setup,
    };
    for (int i = 0; i < 6; ++i) {
        if (btns[i]) btns[i]->SetVisibility(m_btn_show[i]);
    }
}

// 0x0025ea00 VCarEntryMain::SetBtnTouchArea
void VCarEntryMain::SetBtnTouchArea() {
    int x = 0x84;
    int w = 0x29c;
    if (m_conbar_pheater && m_conbar_pheater->IsVisible()) { x += 0x79; w -= 0x79; }
    if (m_conbar_wheater && m_conbar_wheater->IsVisible()) { x += 0x79; w -= 0x79; }
    if (m_conbar_sheater && m_conbar_sheater->IsVisible()) { x += 0x79; w -= 0x79; }
    if (m_conbar_vehicle && m_conbar_vehicle->IsVisible()) { x += 0x79; w -= 0x79; }
    if (m_conbar_setup) m_conbar_setup->SetTouchArea(x, 0x18c, w, 0x54);
}

// 0x0025ebb8 VCarEntryMain::updatekmesetup
void VCarEntryMain::updatekmesetup() {
    m_btn_show[5] = HasAnyCarSetupCoding();
    SetBtnShow();
    SetBtnTouchArea();
    if (m_pArrow && m_conbar_source) {
        m_pArrow->SetX(m_conbar_source->GetAbsX() + m_conbar_source->GetWidth() / 2 + 24);
    }
}

// 0x0025f9c4 VCarEntryMain::updatekmeorclimatronic
void VCarEntryMain::updatekmeorclimatronic() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    VDiagProxy* diag = VDiagProxy::Instance();

    int source_x = 0;
    if (region == 1 || region == 2) {
        if (ifShowConbarVehicle()) {
            m_btn_show[0] = true;
            source_x = 0x79;
        } else {
            m_btn_show[0] = false;
            if (diag->AdaptationBit(0x0a, 0)) {
                m_trip_avail[0] = car.tripEnabled[0];
                m_trip_avail[1] = car.tripEnabled[1];
                m_trip_avail[2] = car.tripEnabled[2];
                m_trip_count = (m_trip_avail[0] ? 1 : 0) + (m_trip_avail[1] ? 1 : 0) + (m_trip_avail[2] ? 1 : 0);
                if (m_trip_count > 0) {
                    setEntryMainType(0);
                    updateCarComputerDrivingData();
                } else {
                    setEntryMainType(2);
                }
            } else if ((diag->AdaptationBit(0x0f, 0) && car.persActive) || diag->AdaptationBit(0x27, 0)) {
                setEntryMainType(3);
            } else {
                setEntryMainType(2);
            }
        }
    } else {
        m_btn_show[0] = false;
    }

    if (m_conbar_source) m_conbar_source->SetX(source_x);
    if (m_conbar_pheater) m_conbar_pheater->SetX(source_x + 0x84);

    // Park heater, window heater, steering wheel heater control bar buttons.
    const bool kl15 = VPowerProxy::Instance()->GetIgnitionStatus() != 0;
    int hidden_before = 0;
    if (car.climatronicMode == 0 && diag->AdaptationBit(0x09, 0)) {
        bool any_fsg = false;
        bool any_op = false;
        for (unsigned idx = 2; idx <= 10; ++idx) {
            if (car.fsg[idx].status != 0) any_fsg = true;
            if (car.fsg[idx].status == 2) any_op = true;
        }
        m_btn_show[2] = any_fsg;
        if (!any_fsg) {
            ++hidden_before;
        } else if (m_conbar_pheater) {
            const bool allowed = any_op && (kl15 || diag->AdaptationBit(0x09, 1));
            m_conbar_pheater->SetState(allowed ? 0 : 2);
            m_conbar_pheater->SetSelectIndex(car.heaterPark != 0 ? 1 : 0);
        }
    } else {
        m_btn_show[2] = false;
        ++hidden_before;
    }

    if (car.climatronicMode == 0 && diag->AdaptationBit(0x08, 0) && car.fsg[0x3c].status != 0) {
        m_btn_show[3] = true;
        if (m_conbar_wheater) {
            const bool allowed = car.fsg[0x3c].status == 2 && (kl15 || diag->AdaptationBit(0x08, 1));
            m_conbar_wheater->SetState(allowed ? 0 : 2);
            if (allowed) m_conbar_wheater->SetSelectIndex(car.heaterWindow != 0 ? 1 : 0);
            m_conbar_wheater->SetX(hidden_before == 1 ? source_x + 0x84 : source_x + 0xfd);
        }
    } else {
        m_btn_show[3] = false;
        ++hidden_before;
    }

    if (car.climatronicMode == 0 && diag->AdaptationBit(0x08, 0) && car.fsg[0x3a].status != 0) {
        m_btn_show[4] = true;
        if (m_conbar_sheater) {
            const bool allowed = car.fsg[0x3a].status == 2 && (kl15 || diag->AdaptationBit(0x08, 1));
            m_conbar_sheater->SetState(allowed ? 0 : 2);
            if (allowed) m_conbar_sheater->SetSelectIndex(car.heaterSteer != 0 ? 1 : 0);
            const int x = hidden_before == 2 ? source_x + 0x84 : (hidden_before == 1 ? source_x + 0xfd : source_x + 0x176);
            m_conbar_sheater->SetX(x);
        }
    } else {
        m_btn_show[4] = false;
    }

    SetBtnShow();
    SetBtnTouchArea();
    if (m_pArrow && m_conbar_source) {
        m_pArrow->SetX(m_conbar_source->GetAbsX() + m_conbar_source->GetWidth() / 2 + 24);
    }
}

// 0x0025b3d0 VCarEntryMain::updatekmestate
void VCarEntryMain::updatekmestate() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_conbar_sheater && m_btn_show[4]) m_conbar_sheater->SetSelectIndex(car.heaterSteer != 0 ? 1 : 0);
    if (m_conbar_wheater && m_btn_show[3]) m_conbar_wheater->SetSelectIndex(car.heaterWindow != 0 ? 1 : 0);
    if (m_conbar_pheater && m_btn_show[2]) m_conbar_pheater->SetSelectIndex(car.heaterPark != 0 ? 1 : 0);
}

void VCarEntryMain::updateVsButtons() {
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_vs_ss_t) {
        if (!diag->AdaptationBit(0x27, 0)) {
            m_vs_ss_t->SetVisibility(false);
        } else {
            m_vs_ss_t->SetVisibility(true);
            const bool avail = car.fsg[0x78].status != 0 || car.fsg[0x7d].status != 0 ||
                               car.fsg[0x7e].status != 0 || car.fsg[0x7f].status != 0;
            m_vs_ss_t->SetState(avail ? 0 : 2);
        }
    }
    if (m_vs_user) {
        m_vs_user->SetVisibility(false);
    }
}

// 0x0025f2a4 VCarEntryMain::init_screen
void VCarEntryMain::init_screen() {
    hmi_wrapper_igdt_set_text_id(0xfd, 0x5039);
    UpdateHeadlineDisplay();
    updateSourceButton();
    updatekmesetup();
    if (m_pushup_type == 0) {
        hmi_wrapper_igdt_set_branch(0x100018c, 0);
    }

    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const int region = VAppConnectProxy::Instance()->GetRegionMode();

    if (!diag->AdaptationBit(0x0a, 0)) {
        hmi_wrapper_igdt_set_text_id(0xdf, 0x4ba2);
        hmi_wrapper_igdt_set_text_id(0xe0, car.rangeUnit == 1 ? 0x78 : 0x4bb5);
        updateCarIconPos(500, 0);
        hmi_wrapper_igdt_set_state(0x30002d9, 0);
        const bool vs_coded = diag->AdaptationBit(0x27, 0) || (diag->AdaptationBit(0x0f, 0) && car.persActive);
        setEntryMainType((vs_coded && (region == 1 || region == 2)) ? 3 : 2);
    } else {
        m_trip_avail[0] = car.tripEnabled[0];
        m_trip_avail[1] = car.tripEnabled[1];
        m_trip_avail[2] = car.tripEnabled[2];
        m_trip_count = (m_trip_avail[0] ? 1 : 0) + (m_trip_avail[1] ? 1 : 0) + (m_trip_avail[2] ? 1 : 0);
        const bool vs_coded = diag->AdaptationBit(0x27, 0) || (diag->AdaptationBit(0x0f, 0) && car.persActive);
        if (vs_coded && VDisplayProxy::Instance()->GetCarViewType() != 0) {
            setEntryMainType(3);
        } else if (m_trip_count != 0) {
            setEntryMainType(0);
            updateCarComputerDrivingData();
        } else {
            setEntryMainType(2);
        }
        updateCarComputerRange();
    }
    setVehicleType();
    updateVsButtons();
}

// 0x00260c0c VCarEntryMain::Start
void VCarEntryMain::Start() {
    init_screen();
    updatekmeorclimatronic();
    updatekmestate();
    VBasePage::Start();
}

// 0x002579e0 VCarEntryMain::Pause
void VCarEntryMain::Pause() {
    VBasePage::Pause();
    hideMiniPlayer();
    VBAPProxy::Instance()->SetSavedTrip(m_trip);
    if (m_dropdown_vsuser && m_dropdown_vsuser->IsVisible()) {
        m_dropdown_vsuser->ShowDropDown(false, 0, true);
    }
}

void VCarEntryMain::Stop() {
    m_refresh_timer.stop();
    hideMiniPlayer();
    VBAPProxy::Instance()->SetSavedTrip(m_trip);
    VBasePage::Stop();
}

// 0x00261b90 VCarEntryMain::Resume
void VCarEntryMain::Resume() {
    VBasePage::Resume();
    hmi_wrapper_igdt_set_y(0x421008fd, VDisplayProxy::Instance()->GetCarViewType() == 0 ? 0xcd : 0x2d);
    updateVsButtons();
    updatekmeorclimatronic();
    init_screen();
}

// 0x0025b1d4 VCarEntryMain::updateCarComputerDrivingData
void VCarEntryMain::updateCarComputerDrivingData() {
    switch (m_trip_count) {
    case 0:
        if (m_car_main_pre) m_car_main_pre->SetVisibility(false);
        if (m_car_main_next) m_car_main_next->SetVisibility(false);
        return;
    case 1:
        if (m_car_main_pre) m_car_main_pre->SetVisibility(false);
        if (m_car_main_next) m_car_main_next->SetVisibility(false);
        if (m_trip_avail[0]) { updateCarComputerValue(0); return; }
        if (m_trip_avail[1]) { updateCarComputerValue(1); return; }
        if (m_trip_avail[2]) { updateCarComputerValue(2); return; }
        return;
    case 2:
        if (m_car_main_pre) m_car_main_pre->SetVisibility(false);
        if (m_car_main_next) m_car_main_next->SetVisibility(true);
        if (m_trip == 0 && !m_trip_avail[0]) { updateCarComputerValue(1); return; }
        if (m_trip == 1 && !m_trip_avail[1]) { updateCarComputerValue(0); return; }
        if (m_trip == 2 && !m_trip_avail[2]) { updateCarComputerValue(0); return; }
        updateCarComputerValue(m_trip);
        return;
    case 3:
        if (m_car_main_pre) m_car_main_pre->SetVisibility(true);
        if (m_car_main_next) m_car_main_next->SetVisibility(true);
        updateCarComputerValue(m_trip);
        return;
    default:
        return;
    }
}

// 0x0025a1a4 VCarEntryMain::updateCarIconPos
void VCarEntryMain::updateCarIconPos(unsigned range, uint8_t unit) {
    int16_t x = 0x154;
    if (unit == 1) {
        if (range > 200) x = 0;
        else if (range != 0) x = static_cast<int16_t>((200u - range) * 340u / 200u);
    } else {
        if (range > 300) x = 0;
        else if (range != 0) x = static_cast<int16_t>((300u - range) * 340u / 300u);
    }
    hmi_wrapper_igdt_set_x(0x43000128, x);
}

// 0x0025a244 VCarEntryMain::updateCarComputerRange
void VCarEntryMain::updateCarComputerRange() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    hmi_wrapper_igdt_set_text_id(0xe0, car.rangeUnit == 1 ? 0x78 : 0x4bb5);
    const bool ign = VPowerProxy::Instance()->GetIgnitionStatus() != 0;
    const bool valid = car.range < 0xfffeu && ign && car.fsg[0x1a].status != 1 &&
                       VDiagProxy::Instance()->AdaptationBit(0x0a, 0);
    if (!valid) {
        hmi_wrapper_igdt_set_text_id(0xdf, 0x4ba2);
        updateCarIconPos(500, 0);
        return;
    }
    char buf[16];
    snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(car.range));
    hmi_wrapper_igdt_set_text_tabular_ascii(0xdf, buf);
    updateCarIconPos(car.range, car.rangeUnit);
}

// 0x0025a430 VCarEntryMain::updateCarComputerValue
void VCarEntryMain::updateCarComputerValue(int trip_index) {
    if (trip_index < 0 || trip_index > 2) return;
    m_trip = trip_index;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const CarStatus::Trip& trip = car.trip[trip_index];
    const uint32_t title[3] = {0x4e94, 0x4e4b, 0x4de9};
    const unsigned fsg_idx[3] = {0x19, 0x18, 0x17};
    hmi_wrapper_igdt_set_text_id(0xd3, title[trip_index]);
    hmi_wrapper_igdt_set_text_id(0xd8, trip.distanceUnit == 1 ? 0x78 : 0x4bb5);
    hmi_wrapper_igdt_set_text_id(0xda, 0x4c57);
    hmi_wrapper_igdt_set_text_id(0xdc, trip.speedUnit == 1 ? 0x87 : 0x4c61);

    switch (trip.unit) {
    case 0: hmi_wrapper_igdt_set_text_id(0xde, 0x4c76); break;
    case 1: hmi_wrapper_igdt_set_text_id(0xde, 0x4c91); break;
    case 2: hmi_wrapper_igdt_set_text_id(0xde, 0x4ca6); break;
    case 3: hmi_wrapper_igdt_set_text_id(0xde, 0x8b); break;
    case 4: hmi_wrapper_igdt_set_text_id(0xde, 0x8f); break;
    case 5: hmi_wrapper_igdt_set_text_utf8(0xde, "gal/h"); break;
    case 6: hmi_wrapper_igdt_set_text_id(0xde, 0x4bee); break;
    case 7: hmi_wrapper_igdt_set_text_id(0xde, 0x4c28); break;
    case 8: hmi_wrapper_igdt_set_text_id(0xde, 0x4bc4); break;
    case 9: hmi_wrapper_igdt_set_text_id(0xde, 0x4c0b); break;
    case 10: hmi_wrapper_igdt_set_text_id(0xde, 0x4c3f); break;
    case 0x12: hmi_wrapper_igdt_set_text_utf8(0xde, "kWh/100km"); break;
    case 0x13: hmi_wrapper_igdt_set_text_utf8(0xde, "km/kWh"); break;
    default: break;
    }

    const bool ign = VPowerProxy::Instance()->GetIgnitionStatus() != 0;
    const bool unavailable = !ign || car.fsg[fsg_idx[trip_index]].status == 1 || !trip.received;
    if (unavailable) {
        hmi_wrapper_igdt_set_text_id(0xd7, 0x4ba2);
        hmi_wrapper_igdt_set_text_id(0xd9, 0x66);
        hmi_wrapper_igdt_set_text_id(0xdb, 0x4ba2);
        hmi_wrapper_igdt_set_text_id(0xdd, 0x4b8c);
        return;
    }
    char value[24];
    snprintf(value, sizeof(value), "%u", static_cast<unsigned>(trip.distance / 10));
    hmi_wrapper_igdt_set_text_tabular_ascii(0xd7, value);
    snprintf(value, sizeof(value), "%u:%02u", static_cast<unsigned>(trip.minutes / 60),
             static_cast<unsigned>(trip.minutes % 60));
    hmi_wrapper_igdt_set_text_tabular_ascii(0xd9, value);

    IgdtWchar speed_w[8] = {};
    snprintf(value, sizeof(value), "%u", static_cast<unsigned>(trip.speed / 10));
    for (int i = 0; value[i] && i < 7; ++i) {
        speed_w[i] = (value[i] >= '0' && value[i] <= '9') ? static_cast<IgdtWchar>(value[i] + 0xf800)
                                                          : static_cast<IgdtWchar>(value[i]);
    }
    hmi_wrapper_igdt_set_text_arg(0xdb, 0x4b6b, speed_w);

    IgdtWchar whole[8] = {};
    IgdtWchar tenth[2] = {0, 0};
    if (trip.consumption == 0xffff) {
        whole[0] = '-'; whole[1] = '-';
        tenth[0] = '-';
    } else {
        snprintf(value, sizeof(value), "%u", static_cast<unsigned>(trip.consumption / 10));
        for (int i = 0; value[i] && i < 7; ++i) {
            whole[i] = (value[i] >= '0' && value[i] <= '9') ? static_cast<IgdtWchar>(value[i] + 0xf800)
                                                            : static_cast<IgdtWchar>(value[i]);
        }
        tenth[0] = static_cast<IgdtWchar>(0xf830 + (trip.consumption % 10));
    }
    hmi_wrapper_igdt_set_text_arg(0xdd, 0x4b47, whole, tenth);
}

// 0x0025d878 VCarEntryMain::initilizePushUp
void VCarEntryMain::initilizePushUp() {
    if (m_pu_dd) {
        m_pu_dd->SetText(0, 0x90e2);
        m_pu_dd->SetState(0);
    }
    if (m_pu_vs) {
        m_pu_vs->SetText(0, 0x9128);
        m_pu_vs->SetState(0);
    }
}

// 0x00257970 VCarEntryMain::hideMiniPlayer
void VCarEntryMain::hideMiniPlayer() {
    if (!m_pushup_flag) return;
    m_pushup_flag = false;
    if (!m_keep_branch_on_hide) {
        hmi_wrapper_igdt_set_branch(0x100018c, 0);
    }
    m_keep_branch_on_hide = false;
    m_pushup_type = 0;
    publishPushUpState();
}

// 0x002598fc VCarEntryMain::showTuneMiniPlayer
void VCarEntryMain::showTuneMiniPlayer() {
    if (!m_pushup_flag) return;
    updateTunerMiniplayer();
    m_pushup_type = 1;
    publishPushUpState();
}

// 0x0025cad0 VCarEntryMain::showMediaMiniPlayer
void VCarEntryMain::showMediaMiniPlayer() {
    if (!m_pushup_flag) return;
    updateMediaMiniplayer();
    m_pushup_type = 2;
    publishPushUpState();
}

// 0x00258280 VCarEntryMain::updateTunerMiniplayer
void VCarEntryMain::updateTunerMiniplayer() {
    uint8_t info[kAmfmStatusLen];
    memset(info, 0, sizeof(info));
    VTunerData::Instance()->GetStationInfo(info);
    const uint16_t freq = static_cast<uint16_t>(info[0] | (info[1] << 8));
    const uint8_t band = info[10];
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    char freq_str[16];
    FormatTunerFreqForLanguage(band, freq, lang, freq_str);
    IgdtWchar wfreq[32];
    IgdtUtf8ToUtf32(freq_str, wfreq, sizeof(wfreq) / sizeof(wfreq[0]));
    hmi_wrapper_igdt_set_text_tabular(0xe2, wfreq);
    hmi_wrapper_igdt_set_text_tabular(0xe1, wfreq);
    if (band < 3) {
        char ps[9];
        memcpy(ps, info + 2, 8);
        ps[8] = '\0';
        if (ps[0] == '\0') {
            hmi_wrapper_igdt_set_branch(0x100018e, 0);
        } else {
            hmi_wrapper_igdt_set_branch(0x100018e, 1);
            hmi_wrapper_igdt_set_text_utf8(0xe3, ps);
        }
    } else {
        hmi_wrapper_igdt_set_branch(0x100018e, 0);
    }
    hmi_wrapper_igdt_set_branch(0x1000192, 0);
    hmi_wrapper_igdt_set_branch(0x100018c, 1);
}

// 0x0025ba40 VCarEntryMain::updateMediaMiniplayer
// 0x00259928 VCarEntryMain::updateMediaText
void VCarEntryMain::updateMediaMiniplayer() {
    uint8_t mode = VAudioProxy::Instance()->GetAudioMode();
    if (mode == 9 || mode == 0x0e || mode == 0x11) {
        mode = VAudioProxy::Instance()->GetSecondaryAudioChannel();
    }
    if (mode == 1 || mode == 2) {
        showTuneMiniPlayer();
        return;
    }
    if (mode == 4) {
        hmi_wrapper_igdt_set_text_id(0xf3, 0x8eb1);
        hmi_wrapper_igdt_set_branch(0x1000194, 2);
        hmi_wrapper_igdt_set_branch(0x100018c, 2);
        return;
    }
    if (mode == 5 || mode == 6 || mode == 7 || mode == 8) {
        if (mode == 7) hmi_wrapper_igdt_set_state(0x30002e0, 0);
        else if (mode == 5) hmi_wrapper_igdt_set_state(0x30002e0, 1);
        else if (mode == 6) hmi_wrapper_igdt_set_state(0x30002e0, 2);
        else hmi_wrapper_igdt_set_state(0x30002e0, 3);

        const char* title = "";
        const char* artist = "";
        const char* album = "";
        const char* fallback = "";
        bool ready = false;
        if (mode == 8) {
            const BtState bt = VBTProxy::Instance()->GetState();
            ready = bt.player_ready;
            title = bt.title.c_str();
            artist = bt.artist.c_str();
            album = bt.album.c_str();
            if (m_media_plpa) m_media_plpa->SetSelectIndex(bt.IsPlaying() ? 1 : 0);
        } else {
            const MediaProxyState& ms = VMediaProxy::Instance()->GetState();
            ready = ms.play_started != 0;
            title = reinterpret_cast<const char*>(ms.tags.title);
            artist = reinterpret_cast<const char*>(ms.tags.artist);
            album = reinterpret_cast<const char*>(ms.tags.album);
            fallback = reinterpret_cast<const char*>(ms.names.file);
            if (m_media_plpa) m_media_plpa->SetSelectIndex(ms.playing != 0 ? 1 : 0);
        }
        if (!ready) {
            hmi_wrapper_igdt_set_text_utf8(0xe4, "");
            hmi_wrapper_igdt_set_text_utf8(0xe5, "");
            hmi_wrapper_igdt_set_text_utf8(0xe6, "");
            hmi_wrapper_igdt_set_branch(0x1000194, 0);
            hmi_wrapper_igdt_set_branch(0x1000195, 4);
            hmi_wrapper_igdt_set_branch(0x100018c, 2);
            return;
        }
        if (m_media_pre) m_media_pre->SetState(0);
        if (m_media_next) m_media_next->SetState(0);
        if (m_media_plpa) m_media_plpa->SetState(0);
        const char* disp_title = title[0] ? title : fallback;
        const bool has_artist = artist[0] != '\0';
        const bool has_album = album[0] != '\0';
        if (has_artist && has_album) {
            hmi_wrapper_igdt_set_text_utf8(0xe4, artist);
            hmi_wrapper_igdt_set_text_utf8(0xe5, album);
            hmi_wrapper_igdt_set_text_utf8(0xe6, disp_title);
            hmi_wrapper_igdt_set_branch(0x1000195, 0);
        } else if (has_artist || has_album) {
            hmi_wrapper_igdt_set_text_utf8(0xe7, has_artist ? artist : album);
            hmi_wrapper_igdt_set_text_utf8(0xe8, disp_title);
            hmi_wrapper_igdt_set_branch(0x1000195, 1);
        } else {
            hmi_wrapper_igdt_set_state(0x30002e3, mode == 7 ? 0 : (mode == 5 ? 1 : (mode == 6 ? 2 : 3)));
            hmi_wrapper_igdt_set_text_utf8(0xe9, disp_title);
            hmi_wrapper_igdt_set_branch(0x1000195, 2);
        }
        hmi_wrapper_igdt_set_branch(0x1000194, 0);
        hmi_wrapper_igdt_set_branch(0x100018c, 2);
        return;
    }
    // No media source available
    hmi_wrapper_igdt_set_text_utf8(0xf2, "");
    hmi_wrapper_igdt_set_text_id(0xf0, 0x900f);
    hmi_wrapper_igdt_set_text_id(0xf1, 0x9036);
    hmi_wrapper_igdt_set_branch(0x1000194, 1);
    hmi_wrapper_igdt_set_state(0x30002f0, 0);
    hmi_wrapper_igdt_set_branch(0x100018c, 2);
}

// 0x0025da20 VCarEntryMain::OnConVehicleClicked
void VCarEntryMain::OnConVehicleClicked() {
    if (m_pushup_type != 0) {
        hideMiniPlayer();
        return;
    }
    m_pushup_flag = true;
    initilizePushUp();
    hmi_wrapper_igdt_set_branch(0x100018c, 3);
    m_pushup_type = 3;
    publishPushUpState();
}

// 0x0025cd8c VCarEntryMain::OnConSourceClicked
void VCarEntryMain::OnConSourceClicked() {
    if (m_pushup_type != 0) {
        hideMiniPlayer();
        return;
    }
    m_pushup_flag = true;
    if (m_conbar_source && m_conbar_source->GetSelectIndex() == 0) {
        showTuneMiniPlayer();
    } else {
        showMediaMiniPlayer();
    }
}

// 0x0025da44 VCarEntryMain::OnPuDdClicked
void VCarEntryMain::OnPuDdClicked() {
    VDisplayProxy::Instance()->SetCarViewType(0);
    hmi_wrapper_igdt_set_branch(0x100018c, 0);
    hmi_wrapper_igdt_set_y(0x421008fd, 0xcd);
    if (m_trip_count == 0) {
        setEntryMainType(2);
    } else {
        setEntryMainType(0);
        updateCarComputerDrivingData();
    }
    if (m_pushup_type != 0) hideMiniPlayer();
}

// 0x0025db08 VCarEntryMain::OnPuVsClicked
void VCarEntryMain::OnPuVsClicked() {
    VDisplayProxy::Instance()->SetCarViewType(1);
    setVehicleType();
    hmi_wrapper_igdt_set_branch(0x100018c, 0);
    hmi_wrapper_igdt_set_y(0x421008fd, 0x2d);
    setEntryMainType(3);
    if (m_pushup_type != 0) hideMiniPlayer();
}

// 0x0025db94 VCarEntryMain::OnVsSSTClicked
void VCarEntryMain::OnVsSSTClicked() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.fsg[0x78].status == 2 || car.fsg[0x7d].status == 2 ||
        car.fsg[0x7e].status == 2 || car.fsg[0x7f].status == 2) {
        VDisplayProxy::Instance()->PushPage(0x19);
    } else {
        VDisplayProxy::Instance()->PushPage(0x0c);
    }
}

// 0x0025cee8 VCarEntryMain::OnConSetupClicked
void VCarEntryMain::OnConSetupClicked() {
    VDisplayProxy::Instance()->PushPage(0x17);
}

// 0x0025cb28 VCarEntryMain::OnCarMainPreClicked
void VCarEntryMain::OnCarMainPreClicked() {
    if (m_trip_count < 2) return;
    for (int step = 1; step <= 3; ++step) {
        const int cand = (m_trip + 3 - step) % 3;
        if (m_trip_avail[cand]) {
            updateCarComputerValue(cand);
            return;
        }
    }
}

// 0x0025cc58 VCarEntryMain::OnCarMainNextClicked
void VCarEntryMain::OnCarMainNextClicked() {
    if (m_trip_count < 2) return;
    for (int step = 1; step <= 3; ++step) {
        const int cand = (m_trip + step) % 3;
        if (m_trip_avail[cand]) {
            updateCarComputerValue(cand);
            return;
        }
    }
}

void VCarEntryMain::OnTunerPreClicked() {
    VAMFMProxy::Instance()->OnStationOrPresetPreviousOpera();
}

void VCarEntryMain::OnTunerNextClicked() {
    VAMFMProxy::Instance()->OnStationOrPresetNextOpera();
}

void VCarEntryMain::OnMediaPreClicked() {
    VMediaProxy::Instance()->OnPreviousOpera();
}

void VCarEntryMain::OnMediaNextClicked() {
    VMediaProxy::Instance()->OnNextOpera();
}

void VCarEntryMain::OnMediaPlpaClicked() {
    m_media_paused = !m_media_paused;
    if (m_media_paused) VMediaProxy::Instance()->OnPauseOpera();
    else VMediaProxy::Instance()->OnPlayOpera(1);
}

void VCarEntryMain::OnRefreshScreen() {
    if (!IsActive()) return;
    const uint8_t cur = VAudioProxy::Instance()->GetAudioMode();
    if (cur != m_audio_mode) {
        updateSourceButton();
    }
}

// 0x00262070 VCarEntryMain::OnReceiveMsg
void VCarEntryMain::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.len >= 3) {
        const uint8_t grp = msg.grp;
        const uint8_t sub = msg.sub;
        const uint8_t sel = msg.data[0];
        if (grp == 0x70 && sub == 1) {
            switch (sel) {
            case 0x0a: {
                const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
                m_trip_avail[0] = car.tripEnabled[0];
                m_trip_avail[1] = car.tripEnabled[1];
                m_trip_avail[2] = car.tripEnabled[2];
                m_trip_count = (m_trip_avail[0] ? 1 : 0) + (m_trip_avail[1] ? 1 : 0) + (m_trip_avail[2] ? 1 : 0);
                updateVsButtons();
                if (VDiagProxy::Instance()->AdaptationBit(0x0a, 0)) {
                    const bool vs_coded = VDiagProxy::Instance()->AdaptationBit(0x27, 0) ||
                                          (VDiagProxy::Instance()->AdaptationBit(0x0f, 0) && car.persActive);
                    if (vs_coded && VDisplayProxy::Instance()->GetCarViewType() != 0) {
                        setEntryMainType(3);
                    } else if (m_trip_count != 0) {
                        setEntryMainType(0);
                        updateCarComputerDrivingData();
                    } else {
                        setEntryMainType(2);
                    }
                }
                updateCarComputerRange();
                updatekmeorclimatronic();
                updatekmesetup();
                break;
            }
            case 0x53:
                updateCarComputerRange();
                break;
            case 0x56:
            case 0x57:
            case 0x58: {
                const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
                m_trip_avail[0] = car.tripEnabled[0];
                m_trip_avail[1] = car.tripEnabled[1];
                m_trip_avail[2] = car.tripEnabled[2];
                m_trip_count = (m_trip_avail[0] ? 1 : 0) + (m_trip_avail[1] ? 1 : 0) + (m_trip_avail[2] ? 1 : 0);
                if (m_entry_type == 0) updateCarComputerDrivingData();
                break;
            }
            case 0x0c:
            case 0x25:
            case 0x5f:
            case 0x6e:
            case 0x61:
                updatekmesetup();
                updatekmeorclimatronic();
                break;
            case 0x30:
            case 0x3f:
            case 0x40:
            case 0x5e:
                updatekmeorclimatronic();
                updatekmestate();
                break;
            case 0x5b:
                updateVsButtons();
                updatekmeorclimatronic();
                break;
            default:
                break;
            }
        } else if (grp == 0xa2 && sub == 9 && sel == 5) {
            updateVsButtons();
            updatekmeorclimatronic();
        }
    } else if (msg.type == kDisplayMsgAudio && msg.len >= 3 && msg.grp == 0x3d && msg.data[0] == 0xc1) {
        updateSourceButton();
        if (m_pushup_flag && (m_pushup_type == 1 || m_pushup_type == 2)) {
            if (m_conbar_source && m_conbar_source->GetSelectIndex() == 0) showTuneMiniPlayer();
            else showMediaMiniPlayer();
        }
    } else if (msg.type == kDisplayMsgVmf && msg.grp == 0x6f && m_pushup_flag && m_pushup_type == 1) {
        updateTunerMiniplayer();
    } else if ((msg.type == kDisplayMsgMedia || msg.type == kDisplayMsgBt) &&
               m_pushup_flag && m_pushup_type == 2) {
        updateMediaMiniplayer();
    } else if (msg.type == 14 && msg.grp == 1) {
        updateCarComputerDrivingData();
        updateCarComputerRange();
        if (m_pushup_flag && m_pushup_type == 1) updateTunerMiniplayer();
        else if (m_pushup_flag && m_pushup_type == 2) updateMediaMiniplayer();
    }
    VBasePage::OnReceiveMsg(msg);
}

// 0x00257a84 VCarEntryMain::DispatchIgdtTouch
bool VCarEntryMain::DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev) {
    if (m_pushup_flag) {
        const bool outside_tag = (m_pushup_type == 1 && tag == 0x401004d3) ||
                                 (m_pushup_type == 2 && tag == 0x401004e6) ||
                                 (m_pushup_type == 3 && tag == 0x401004fa);
        if (outside_tag) {
            if (ev.type == 3) hideMiniPlayer();
            return true;
        }
    }
    return VBasePage::DispatchIgdtTouch(tag, ev);
}

// 0x00257fa4 hmi_car_entry_main_event_handler
unsigned VCarEntryMain::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    VCarEntryMain* page = static_cast<VCarEntryMain*>(VPageManager::Instance()->FindPage(kScrCarEntry));
    if (key == 3 && (state == 4 || state == 6 || state == 8 || state == 10) && page) {
        if (page->m_dropdown_vsuser && page->m_dropdown_vsuser->IsVisible()) {
            page->m_dropdown_vsuser->ShowDropDown(false, 0, true);
        }
        if (VPageManager::Instance()->GetCurrentScreen() == kScrCarEntry) {
            if (page->m_pushup_flag) {
                page->hideMiniPlayer();
            } else if (page->ifShowConbarVehicle()) {
                if (page->m_entry_type == 3) {
                    page->setEntryMainType(page->m_trip_count == 0 ? 2 : 0);
                    VDisplayProxy::Instance()->SetCarViewType(0);
                    if (page->m_trip_count != 0) page->updateCarComputerDrivingData();
                } else {
                    page->setEntryMainType(3);
                    VDisplayProxy::Instance()->SetCarViewType(1);
                }
            }
        }
    }
    hmi_wrapper_igdt_set_y(0x421008fd, VDisplayProxy::Instance()->GetCarViewType() == 0 ? 0xcd : 0x2d);
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    if (region == 1 || region == 2) {
        if (key == 7 && page) {
            page->RREUpHandler();
            return hmi_wrapper_igdt_release_key(7) ? 1u : 0u;
        }
        if (key == 8 && page) {
            page->RREDnHandler();
            return hmi_wrapper_igdt_release_key(8) ? 1u : 0u;
        }
        if (key == 6 && page) {
            page->RREPushHandler(state);
            return hmi_wrapper_igdt_release_key(6) ? 1u : 0u;
        }
    }
    return 0;
}
