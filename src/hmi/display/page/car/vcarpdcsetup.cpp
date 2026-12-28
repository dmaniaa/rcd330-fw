// Stock source: display/page/car/vcarpdcsetup.cpp
#include "display/page/car/vcarpdcsetup.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/complexcontrol.h"
#include "display/controls/controlbase/listelem.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/slider.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarPdc = 0x10;

// 0x002e29fc GetPdcScrollbarItem
Scrollbar* CreatePdcScrollbar() {
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x10000f8, 0, 0x10000f8, 0x10000f8, 0, 0, 0, 0);
    IgdtButton* down = new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x10000f9, 0, 0x10000f9, 0x10000f9, 0, 0, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x4100001d, 0, 0x4100001d, 0x10000fa, 0, 0, 0, 0x4100001d);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x421005e3, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x421005e4, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x421005e5, 0));
    CompositeBackground* bg_comp = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, ICF_UML, parts, 0);
    bg_comp->SetSize(55, 402);
    IgdtButton* bg = new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x40100344, 0, bg_comp, 0, 0, 0);
    Slider* sl = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x40100343, 0x40100343, up, down, sl, bg, 0, 100, 6);
}

void ApplyPdcThemeColor() {
    uint32_t col = 0xffe6be00u;
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    if (region == 2) {
        col = (VPowerProxy::Instance()->GetPlatformType() == 1) ? 0xffd88000u : 0xff1e5affu;
    } else {
        hmi_wrapper_igdt_set_color(0x42100fb3, col);
    }
    static const uint32_t kIds[] = {
        0x4210104b, 0x42101070, 0x42101095, 0x421010ba, 0x421010df,
        0x42101102, 0x42101103, 0x42101104, 0x42101105, 0x42101106,
        0x42101107, 0x42101108, 0x42101109, 0x4210110a,
        0x42101114, 0x42101115, 0x42101116
    };
    for (unsigned i = 0; i < sizeof(kIds) / sizeof(kIds[0]); ++i) {
        hmi_wrapper_igdt_set_color(kIds[i], col);
    }
    for (uint32_t id = 0x42101060; id <= 0x42101068; ++id) hmi_wrapper_igdt_set_color(id, col);
    for (uint32_t id = 0x42101085; id <= 0x4210108d; ++id) hmi_wrapper_igdt_set_color(id, col);
    for (uint32_t id = 0x421010aa; id <= 0x421010b2; ++id) hmi_wrapper_igdt_set_color(id, col);
    for (uint32_t id = 0x421010cf; id <= 0x421010d7; ++id) hmi_wrapper_igdt_set_color(id, col);
    for (uint32_t id = 0x421010ef; id <= 0x421010f2; ++id) hmi_wrapper_igdt_set_color(id, col);
}

} // namespace

// 0x00374834 VCarPdcSetupPage::IgdtKeyHandler
unsigned VCarPdcSetupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    if (key != 6 && key != 7 && key != 8) return 0;
    VBasePage* page = VPageManager::Instance()->FindPage(kScrCarPdc);
    if (page) {
        if (key == 7) page->RREUpHandler();
        else if (key == 8) page->RREDnHandler();
        else page->RREPushHandler(ev->code & 0x0f);
    }
    return hmi_wrapper_igdt_release_key(key);
}

// 0x003769d0 VCarPdcSetupPage::VCarPdcSetupPage
VCarPdcSetupPage::VCarPdcSetupPage()
    : m_list(0),
      m_scrollbar(0),
      m_btn_auto_activate(0),
      m_btn_system_active(0),
      m_expanded(0),
      m_audio_lowering_active(false) {
    for (int i = 0; i < 4; ++i) {
        m_fsg_state[i] = 0;
        m_fsg_reason[i] = 0;
    }
    ApplyPdcThemeColor();
    m_scrollbar = CreatePdcScrollbar();
    AddChild(m_scrollbar);

    ControlCreator::CreateCompositeBackground(this, kScrCarPdc, 0x40100761, 0, 0, 800, 0x1e0, 3);
    ControlCreator::CreateCompositeBackground(this, kScrCarPdc, 0x40100884, 0, 0x3f, 800, 0x19b, 3);
    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(this, kScrCarPdc, 0x40100885, 0x16, 0x3f, 0x2f6, 0x44, 3);
    if (cursor) cursor->SetVisibility(false);

    IgdtButton* back = ControlCreator::CreateButton(this, kScrCarPdc, 0x40100886, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (back) connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    ControlCreator::CreateCompositeBackground(this, kScrCarPdc, 0x4010088c, 0, 0x3d, 800, 0xc, 1);
    hmi_wrapper_igdt_set_text_id(0x1e7, 0x2db2);

    // Row 0: Activate automatically
    m_btn_auto_activate = ControlCreator::CreateSelectButton(kScrCarPdc, 0x40100822, 0x16, 0x3f, 0x2f6, 0x47, 1);
    if (m_btn_auto_activate) {
        m_btn_auto_activate->SetText(0, 0x2f15);
        m_btn_auto_activate->SetTextColor(0xff1a1a1a, 0x66666666);
        if (cursor) m_btn_auto_activate->SetCursor(cursor);
        connect(m_btn_auto_activate, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnBtnDisplayOffClicked()));
        AddChild(m_btn_auto_activate);
    }

    // Expandable slider slots (rows 1..5)
    for (int i = 0; i < 5; ++i) {
        m_exp[i].slot_id = i + 1;
        m_exp[i].list_row = i + 1;
        m_exp[i].min_val = (i == 4) ? 0 : 1;
        m_exp[i].max_val = (i == 4) ? 3 : 9;
        m_exp[i].step = 1;
        m_exp[i].is_audio_lowering = (i == 4);
        m_exp[i].row_item = 0;
        m_exp[i].bg_comp = 0;
        m_exp[i].track_comp = 0;
        m_exp[i].header_btn = 0;
        m_exp[i].minus_btn = 0;
        m_exp[i].plus_btn = 0;
        m_exp[i].value_text = 0;
        m_exp[i].slider = 0;
        m_exp[i].value = m_exp[i].min_val;
    }

    BuildExpandRow(0, 0x4010082e, 0x2c5e, 0x83, 0x4010082a, 0x4010082c, 0x40100829, 0x10002c3,
                   0x40100826, 0x40100827, 0x10002c2, 0x1dc, 0x45100216, 0x40100834,
                   0x10002cb, 0x10002ca, 0x3000473, 0x3000474, 0x40100835, 0x40100824);
    BuildExpandRow(1, 0x40100840, 0x2cb3, 0xc7, 0x4010083c, 0x4010083e, 0x4010083b, 0x10002ce,
                   0x40100838, 0x40100839, 0x10002cd, 0x1de, 0x45100218, 0x40100845,
                   0x10002d6, 0x10002d5, 0x3000478, 0x3000479, 0x40100846, 0x40100836);
    BuildExpandRow(2, 0x40100851, 0x2d10, 0x10b, 0x4010084d, 0x4010084f, 0x4010084c, 0x10002d9,
                   0x40100849, 0x4010084a, 0x10002d8, 0x1e0, 0x4510021a, 0x40100856,
                   0x10002e1, 0x10002e0, 0x300047d, 0x300047e, 0x40100857, 0x40100847);
    BuildExpandRow(3, 0x40100862, 0x2d5d, 0x14f, 0x4010085e, 0x40100860, 0x4010085d, 0x10002e4,
                   0x4010085a, 0x4010085b, 0x10002e3, 0x1e2, 0x4510021c, 0x40100867,
                   0x10002ec, 0x10002eb, 0x3000482, 0x3000483, 0x40100868, 0x40100858);
    BuildExpandRow(4, 0x40100873, 0x2bee, 0x193, 0x4010086f, 0x40100871, 0x4010086e, 0x10002ef,
                   0x4010086b, 0x4010086c, 0x10002ee, 0x1e4, 0x4510021e, 0x40100878,
                   0x10002f7, 0x10002f6, 0x3000487, 0x3000488, 0x40100879, 0x40100869);

    // Row 6: Maneuvering braking section header
    IgdtTextItem* hdr_maneuver = new IgdtTextItem(0x16, 0x1d7, 0x2ad, 0x47, 0x1e5, 0, 0, 0, 0, 0x4510021f, 0x4010087a, 0);
    hdr_maneuver->SetText(0x1cc5f);
    AddChild(hdr_maneuver);

    // Row 7: System active (Maneuvering braking toggle)
    m_btn_system_active = ControlCreator::CreateSelectButton(kScrCarPdc, 0x4010087b, 0x16, 0x21b, 0x2f6, 0x47, 1);
    if (m_btn_system_active) {
        m_btn_system_active->SetText(0, 0x1cc50);
        m_btn_system_active->SetTextColor(0xff1a1a1a, 0x66666666);
        if (cursor) m_btn_system_active->SetCursor(cursor);
        connect(m_btn_system_active, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnBtnSystemActiveClicked()));
        AddChild(m_btn_system_active);
    }

    ItemContainer rows;
    rows.push_back(m_btn_auto_activate);
    for (int i = 0; i < 5; ++i) rows.push_back(new ListElem(m_exp[i].row_item, 3));
    rows.push_back(new ListElem(hdr_maneuver, 10));
    rows.push_back(m_btn_system_active);

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x198, rows, m_scrollbar, 0x40100821, 0x40100884, 0x44, -3);
    AddChild(m_list);

    const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
    UpdateExpandValue(0, st.pdcFrontVol);
    UpdateExpandValue(1, st.pdcFrontFreq);
    UpdateExpandValue(2, st.pdcRearVol);
    UpdateExpandValue(3, st.pdcRearFreq);
    UpdateExpandValue(4, VAudioProxy::Instance()->GetSetting(3));

    if (VAppConnectProxy::Instance()->GetRegionMode() == 0) {
        m_list->RemoveItem(0, false);
    } else if (m_btn_auto_activate) {
        m_btn_auto_activate->SetSelectIndex(st.pdcAutoActivate ? 1 : 0);
    }

    ShowExpand(0);
    UpdateViewOption();
    UpdateListDisplay();
}

// 0x003749c8 VCarPdcSetupPage::~VCarPdcSetupPage
VCarPdcSetupPage::~VCarPdcSetupPage() {}

void VCarPdcSetupPage::BuildExpandRow(
    int idx, uint32_t btn_tag, uint32_t btn_str, int y,
    uint32_t minus_tag, uint32_t plus_tag, uint32_t ind_tag, uint32_t ind_br,
    uint32_t bg_tag, uint32_t track_tag, uint32_t slider_br,
    uint32_t val_text_id, uint32_t val_color, uint32_t val_move,
    uint32_t bar_br1, uint32_t bar_br2, uint32_t bar_sw1, uint32_t bar_sw2,
    uint32_t bar_move, uint32_t row_move) {
    ExpandSlot& s = m_exp[idx];
    s.row_move = row_move;
    s.bar_br1 = bar_br1;
    s.bar_br2 = bar_br2;
    s.bar_sw1 = bar_sw1;
    s.bar_sw2 = bar_sw2;
    s.bar_move = bar_move;
    s.slider_br = slider_br;

    s.header_btn = ControlCreator::CreateButton(kScrCarPdc, btn_tag, 0x16, y, 0x2f6, 0x47, 1);
    if (s.header_btn) {
        s.header_btn->SetText(0, btn_str);
        s.header_btn->SetTextColor(0xff1a1a1a, 0x66666666);
        connect(s.header_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnExpandSliderRowClicked(Item*)));
    }
    s.minus_btn = ControlCreator::CreateButton(kScrCarPdc, minus_tag, 0x16, y + 0x3d, 0x50, 0x4b, 0);
    s.plus_btn = ControlCreator::CreateButton(kScrCarPdc, plus_tag, 700, y + 0x3d, 0x50, 0x4b, 0);
    if (s.minus_btn) connect(s.minus_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                             this, SLOT(OnSliderMinusClicked(Item*)));
    if (s.plus_btn) connect(s.plus_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                            this, SLOT(OnSliderPlusClicked(Item*)));

    IgdtButton* ind = new IgdtButton(0xa5, y + 0x3d, 0x56, 0x4b, ind_tag, 0, ind_tag, ind_br, 0, 0, 0, ind_tag);
    s.slider = new Slider(ind, ind_tag, 0x91, y + 0x3d, 0x200, 0);
    s.slider->SetOffset(0x2b, 0);
    connect(s.slider, SIGNAL(SigSliding(Item*,int32_t,int32_t)),
            this, SLOT(OnSliderDragged(Item*,int32_t,int32_t)));
    connect(s.slider, SIGNAL(SigEndSliding(Item*,int32_t,int32_t)),
            this, SLOT(OnSliderEndDrag(Item*,int32_t,int32_t)));

    s.bg_comp = ControlCreator::CreateCompositeBackground(kScrCarPdc, bg_tag, 0x16, y + 0x3d, 0x2f6, 0x4b, 1);
    s.track_comp = ControlCreator::CreateCompositeBackground(kScrCarPdc, track_tag, 0x66, y + 0x3d, 0x256, 0x4b, 1);

    s.value_text = new IgdtTextItem(0x268, y + 7, 0x8c, 0x30, val_text_id, 0,
                                    0x42100670, 0x42100671, 0x42100672, val_color, val_move, 0);
    s.value_text->SetColor(0xff1a1a1a);

    ItemContainer parts;
    if (s.bg_comp) parts.push_back(s.bg_comp);
    if (s.track_comp) parts.push_back(s.track_comp);
    if (s.header_btn) parts.push_back(s.header_btn);
    if (s.minus_btn) parts.push_back(s.minus_btn);
    if (s.plus_btn) parts.push_back(s.plus_btn);
    if (s.slider) parts.push_back(s.slider);
    parts.push_back(s.value_text);
    s.row_item = new ComplexControl(0x16, y, 0x2f6, 0x47, parts, row_move, row_move);
    AddChild(s.row_item);
}

// 0x00374a5c VCarPdcSetupPage::Start
void VCarPdcSetupPage::Start() {
    VBasePage::Start();
    if (m_list) {
        m_list->UpdateList();
        m_list->ClearCursor();
    }
    if (m_btn_system_active) {
        const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
        m_btn_system_active->SetSelectIndex(st.pdcSetupManeuver ? 1 : 0);
    }
    hmi_wrapper_igdt_insert_page(kScrCarPdc, 0, this);
}

// 0x00374b88 VCarPdcSetupPage::End
void VCarPdcSetupPage::Stop() {
    VBasePage::Stop();
    if (m_audio_lowering_active) {
        VAudioProxy::Instance()->onSetAudioLoweringValueCmd(0, 0);
        m_audio_lowering_active = false;
    }
    hmi_wrapper_igdt_remove_page(kScrCarPdc, 0);
}

// 0x00374bd8 VCarPdcSetupPage::Pause
void VCarPdcSetupPage::Pause() {
    VBasePage::Pause();
    if (m_list) m_list->UpdateList();
}

// 0x00375e3c VCarPdcSetupPage::UpdateViewOption
void VCarPdcSetupPage::UpdateViewOption() {
    const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
    m_fsg_state[0] = st.fsg[0x2e].status;
    m_fsg_reason[0] = st.fsg[0x2e].detail;
    m_fsg_state[1] = st.fsg[0x2d].status;
    m_fsg_reason[1] = st.fsg[0x2d].detail;
    if (VAppConnectProxy::Instance()->GetRegionMode() != 0) {
        m_fsg_state[2] = st.fsg[0x7b].status;
        m_fsg_reason[2] = st.fsg[0x7b].detail;
    }
    m_fsg_state[3] = st.fsg[0x81].status;
    m_fsg_reason[3] = st.fsg[0x81].detail;
}

// 0x00375ea8 VCarPdcSetupPage::UpdateListDisplay
void VCarPdcSetupPage::UpdateListDisplay() {
    if (!m_list) return;
    const int layout = VBAPProxy::Instance()->GetOpsSensorLayout();
    if (layout == 0) {
        m_fsg_state[0] = 0;
        m_list->RemoveItem(1, false);
        m_list->RemoveItem(2, false);
    } else if (m_fsg_state[0] == 0) {
        m_list->RemoveItem(1, false);
        m_list->RemoveItem(2, false);
    } else {
        m_list->RestoreItem(1, false);
        m_list->RestoreItem(2, false);
    }

    if (m_fsg_state[1] == 0) {
        m_list->RemoveItem(3, false);
        m_list->RemoveItem(4, false);
    } else {
        m_list->RestoreItem(3, false);
        m_list->RestoreItem(4, false);
    }

    if (m_fsg_state[2] == 0) m_list->RemoveItem(0, false);
    else m_list->RestoreItem(0, false);

    if (VDiagProxy::Instance()->HasParkingAid()) m_list->RestoreItem(5, false);
    else m_list->RemoveItem(5, false);

    if (VAppConnectProxy::Instance()->GetRegionMode() != 0 && m_fsg_state[3] != 0) {
        m_list->RestoreItem(6, false);
        m_list->RestoreItem(7, false);
    } else {
        m_list->RemoveItem(6, false);
        m_list->RemoveItem(7, false);
    }

    m_list->UpdateList();
    const int count = m_list->GetDisplayedItemCount();
    const bool sb_shown = (count > 6) || (count == 6 && m_expanded != 0);
    const int32_t row_w = sb_shown ? 0x2ad : 0x2f6;
    const int32_t track_w = sb_shown ? 0x20d : 0x256;
    const int32_t slider_w = sb_shown ? 0x1b7 : 0x200;
    const int32_t plus_x = sb_shown ? 0x273 : 700;
    const int32_t val_x = sb_shown ? 0x21f : 0x268;
    const int32_t bar_dx = sb_shown ? -0x49 : 0;
    if (m_btn_auto_activate) m_btn_auto_activate->SetSize(row_w, 0x47);
    if (m_btn_system_active) m_btn_system_active->SetSize(row_w, 0x47);
    for (int i = 0; i < 5; ++i) {
        if (m_exp[i].header_btn) m_exp[i].header_btn->SetSize(row_w, 0x47);
        if (m_exp[i].bg_comp) m_exp[i].bg_comp->SetSize(row_w, 0x4b);
        if (m_exp[i].track_comp) m_exp[i].track_comp->SetSize(track_w, 0x4b);
        if (m_exp[i].plus_btn) m_exp[i].plus_btn->SetRelX(plus_x);
        if (m_exp[i].slider) {
            int32_t sx = 0, sy = 0, sw = 0, sh = 0;
            m_exp[i].slider->GetRange(&sx, &sy, &sw, &sh);
            m_exp[i].slider->SetRange(0x91, sy, slider_w, 0);
        }
        if (m_exp[i].value_text) m_exp[i].value_text->SetRelX(val_x);
        hmi_wrapper_igdt_set_x(m_exp[i].bar_move, bar_dx);
    }
    if (count == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarPdc);
    }
}

void VCarPdcSetupPage::UpdateExpandValue(int idx, int val) {
    if (idx < 0 || idx >= 5) return;
    ExpandSlot& s = m_exp[idx];
    if (val < s.min_val) val = s.min_val;
    if (val > s.max_val) val = s.max_val;
    s.value = val;
    const int pos = (val - s.min_val) / s.step;
    hmi_wrapper_igdt_set_state(s.bar_sw1, pos);
    hmi_wrapper_igdt_set_state(s.bar_sw2, pos);
    const bool expanded = (m_expanded == s.slot_id);
    const bool hide_bar = expanded || (s.is_audio_lowering && val == s.min_val);
    hmi_wrapper_igdt_set_branch(s.bar_br1, !hide_bar);
    hmi_wrapper_igdt_set_branch(s.bar_br2, !hide_bar);
    if (s.slider && s.max_val > s.min_val) {
        const int32_t span_px = s.slider->GetAxisRange(0);
        const int px = ((val - s.min_val) * (span_px > 0 ? span_px : 0x200)) / (s.max_val - s.min_val);
        s.slider->SetAxisValue(0, px);
    }
    if (s.value_text) {
        if (s.is_audio_lowering && val == s.min_val) {
            s.value_text->SetText(0x1acfd);
        } else if (s.is_audio_lowering && val == s.max_val) {
            s.value_text->SetText(0x20f81);
        } else {
            s.value_text->SetText(QString::number(val), 0);
        }
    }
}

// 0x00374f38 VCarPdcSetupPage::ShowExpand
void VCarPdcSetupPage::ShowExpand(int which) {
    m_expanded = which;
    const int count = m_list ? m_list->GetDisplayedItemCount() : 0;
    const bool sb_shown = (count > 6) || (count == 6 && which != 0);
    const int32_t row_w = sb_shown ? 0x2ad : 0x2f6;
    const int32_t track_w = sb_shown ? 0x20d : 0x256;
    const int32_t slider_w = sb_shown ? 0x1b7 : 0x200;
    const int32_t plus_x = sb_shown ? 0x273 : 700;
    const int32_t val_x = sb_shown ? 0x21f : 0x268;
    const int32_t bar_dx = sb_shown ? -0x49 : 0;

    if (m_btn_auto_activate) m_btn_auto_activate->SetSize(row_w, 0x47);
    if (m_btn_system_active) m_btn_system_active->SetSize(row_w, 0x47);
    for (int i = 0; i < 5; ++i) {
        ExpandSlot& s = m_exp[i];
        const bool on = (s.slot_id == which);
        hmi_wrapper_igdt_set_branch(s.slider_br, on);
        if (s.header_btn) s.header_btn->SetSize(row_w, 0x47);
        if (s.bg_comp) s.bg_comp->SetSize(row_w, 0x4b);
        if (s.track_comp) s.track_comp->SetSize(track_w, 0x4b);
        if (s.plus_btn) s.plus_btn->SetRelX(plus_x);
        if (s.slider) {
            int32_t sx = 0, sy = 0, sw = 0, sh = 0;
            s.slider->GetRange(&sx, &sy, &sw, &sh);
            s.slider->SetRange(0x91, sy, slider_w, 0);
        }
        if (s.value_text) s.value_text->SetRelX(val_x);
        hmi_wrapper_igdt_set_x(s.bar_move, bar_dx);
        if (s.row_item) s.row_item->SetSize(row_w, on ? 0x8b : 0x47);
        UpdateExpandValue(i, s.value);
    }

    if (which == 0) {
        if (m_audio_lowering_active) {
            VAudioProxy::Instance()->onSetAudioLoweringValueCmd(0, 0);
            m_audio_lowering_active = false;
        }
    } else if (which >= 1 && which <= 5) {
        if (!m_audio_lowering_active) {
            VAudioProxy::Instance()->onSetAudioLoweringValueCmd(1, 0);
            m_audio_lowering_active = true;
        }
    }
    if (m_list) m_list->UpdateList();
}

// 0x00374e98 VCarPdcSetupPage::CheckBtnTouchable
bool VCarPdcSetupPage::CheckBtnTouchable(int fsg_slot) {
    const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
    VDiagProxy* diag = VDiagProxy::Instance();
    if (st.vehicleSpeed != 0 && diag->AdaptationBit(2, 3)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(10);
        return false;
    }
    if (!diag->AdaptationBit(2, 2) && st.speedDrivingLock) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return false;
    }
    if (fsg_slot >= 0 && fsg_slot < 4 && m_fsg_state[fsg_slot] == 1) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(m_fsg_reason[fsg_slot]);
        return false;
    }
    return true;
}

// 0x003760a8 VCarPdcSetupPage::ReceiveMsg
void VCarPdcSetupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && msg.grp == 0x0c && msg.sub == 0x04) {
        if (VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
            VDisplayProxy::Instance()->RemovePage(kScrCarPdc);
        }
        return;
    }
    if (msg.type != kDisplayMsgBap) return;
    if (msg.grp == 0xa2 && msg.sub == 0x00) {
        if (m_expanded == 0) return;
        const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
        VDiagProxy* diag = VDiagProxy::Instance();
        if ((st.vehicleSpeed != 0 && diag->AdaptationBit(2, 3)) ||
            (!diag->AdaptationBit(2, 2) && st.speedDrivingLock)) {
            ShowExpand(0);
        }
        return;
    }
    if (msg.grp != 0x70 || msg.sub != 1 || msg.len < 1) return;
    VBAPProxy* bap = VBAPProxy::Instance();
    const CarStatus st = bap->GetCarStatus();
    switch (msg.data[0]) {
    case 0x0a:
    case 0x0c:
        UpdateViewOption();
        UpdateListDisplay();
        if ((m_expanded == 1 || m_expanded == 2) && m_fsg_state[0] <= 1) ShowExpand(0);
        else if ((m_expanded == 3 || m_expanded == 4) && m_fsg_state[1] <= 1) ShowExpand(0);
        break;
    case 0x42:
        if (bap->GetPdcPending(0)) {
            bap->ClearPdcPending(0);
            if (m_exp[0].value != st.pdcFrontVol) {
                bap->OnSetBAPPdcFrontVolume(static_cast<uint8_t>(m_exp[0].value));
            }
        } else {
            UpdateExpandValue(0, st.pdcFrontVol);
        }
        if (bap->GetPdcPending(1)) {
            bap->ClearPdcPending(1);
            if (m_exp[1].value != st.pdcFrontFreq) {
                bap->OnSetBAPPdcFrontFreq(static_cast<uint8_t>(m_exp[1].value));
            }
        } else {
            UpdateExpandValue(1, st.pdcFrontFreq);
        }
        break;
    case 0x43:
        if (bap->GetPdcPending(2)) {
            bap->ClearPdcPending(2);
            if (m_exp[2].value != st.pdcRearVol) {
                bap->OnSetBAPPdcRearVolume(static_cast<uint8_t>(m_exp[2].value));
            }
        } else {
            UpdateExpandValue(2, st.pdcRearVol);
        }
        if (bap->GetPdcPending(3)) {
            bap->ClearPdcPending(3);
            if (m_exp[3].value != st.pdcRearFreq) {
                bap->OnSetBAPPdcRearFreq(static_cast<uint8_t>(m_exp[3].value));
            }
        } else {
            UpdateExpandValue(3, st.pdcRearFreq);
        }
        break;
    case 0xa0:
        if (m_btn_auto_activate) m_btn_auto_activate->SetSelectIndex(st.pdcAutoActivate ? 1 : 0);
        break;
    case 0xa6:
        if (m_btn_system_active) m_btn_system_active->SetSelectIndex(st.pdcSetupManeuver ? 1 : 0);
        break;
    default:
        break;
    }
}

// Stock 0x00374c64 (no decompile export): VCarPdcSetupPage::RREUpHandler.
void VCarPdcSetupPage::RREUpHandler() {
    if (m_expanded >= 1 && m_expanded <= 5) {
        const int idx = m_expanded - 1;
        if (m_exp[idx].value < m_exp[idx].max_val) ApplySliderChange(idx, m_exp[idx].value + m_exp[idx].step);
        return;
    }
    VBasePage::RREUpHandler();
}

// Stock 0x00374d9c (no decompile export): VCarPdcSetupPage::RREDnHandler.
void VCarPdcSetupPage::RREDnHandler() {
    if (m_expanded >= 1 && m_expanded <= 5) {
        const int idx = m_expanded - 1;
        if (m_exp[idx].value > m_exp[idx].min_val) ApplySliderChange(idx, m_exp[idx].value - m_exp[idx].step);
        return;
    }
    VBasePage::RREDnHandler();
}

// 0x00375cc0 VCarPdcSetupPage::RREPushHandler
void VCarPdcSetupPage::RREPushHandler(int state) {
    if (m_expanded != 0) {
        if (state == 3) {
            VBasePage::RREPushHandler(3);
            return;
        }
        if (state != 4 && state != 6 && state != 8 && state != 10) return;
        ShowExpand(0);
        return;
    }
    VBasePage::RREPushHandler(state);
}

// Stock 0x00375e28 (no decompile export): VCarPdcSetupPage::OnBtnBackClicked.
void VCarPdcSetupPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarPdc);
}

// 0x00376784 VCarPdcSetupPage::OnBtnDisplayOffClicked
void VCarPdcSetupPage::OnBtnDisplayOffClicked() {
    ShowExpand(0);
    if (!CheckBtnTouchable(2)) return;
    const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
    VBAPProxy::Instance()->OnSetBAPPdcAutoActivate(st.pdcAutoActivate ? 0 : 1);
}

// 0x003767dc VCarPdcSetupPage::OnBtnSystemActiveClicked
void VCarPdcSetupPage::OnBtnSystemActiveClicked() {
    ShowExpand(0);
    if (!CheckBtnTouchable(3)) return;
    const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
    VBAPProxy::Instance()->onSetApsSetupManeuverCmd(st.pdcSetupManeuver ? 0 : 1);
}

// 0x00375b98 VCarPdcSetupPage::OnExpandFronVolClicked
// DEVIATION: shares click dispatch across the five expand rows (0x37557c..0x375b98).
void VCarPdcSetupPage::OnExpandSliderRowClicked(Item* item) {
    for (int i = 0; i < 5; ++i) {
        if (m_exp[i].header_btn != item) continue;
        const int fsg_slot = (i < 2) ? 0 : (i < 4) ? 1 : -1;
        if (!CheckBtnTouchable(fsg_slot)) return;
        ShowExpand(m_expanded == m_exp[i].slot_id ? 0 : m_exp[i].slot_id);
        return;
    }
}

void VCarPdcSetupPage::ApplySliderChange(int idx, int val) {
    if (idx < 0 || idx >= 5) return;
    ExpandSlot& s = m_exp[idx];
    if (val < s.min_val) val = s.min_val;
    if (val > s.max_val) val = s.max_val;
    UpdateExpandValue(idx, val);
    switch (idx) {
    case 0: VBAPProxy::Instance()->OnSetBAPPdcFrontVolume(static_cast<uint8_t>(val)); break;
    case 1: VBAPProxy::Instance()->OnSetBAPPdcFrontFreq(static_cast<uint8_t>(val)); break;
    case 2: VBAPProxy::Instance()->OnSetBAPPdcRearVolume(static_cast<uint8_t>(val)); break;
    case 3: VBAPProxy::Instance()->OnSetBAPPdcRearFreq(static_cast<uint8_t>(val)); break;
    case 4: VAudioProxy::Instance()->onSetAudioLoweringValueCmd(4, static_cast<uint8_t>(val)); break;
    default: break;
    }
}

void VCarPdcSetupPage::OnSliderMinusClicked(Item* item) {
    for (int i = 0; i < 5; ++i) {
        if (m_exp[i].minus_btn == item) {
            ApplySliderChange(i, m_exp[i].value - m_exp[i].step);
            return;
        }
    }
}

void VCarPdcSetupPage::OnSliderPlusClicked(Item* item) {
    for (int i = 0; i < 5; ++i) {
        if (m_exp[i].plus_btn == item) {
            ApplySliderChange(i, m_exp[i].value + m_exp[i].step);
            return;
        }
    }
}

void VCarPdcSetupPage::OnSliderDragged(Item* item, int32_t x, int32_t) {
    for (int i = 0; i < 5; ++i) {
        if (m_exp[i].slider != item) continue;
        const int span = m_exp[i].max_val - m_exp[i].min_val;
        if (span <= 0) return;
        const int32_t span_px = m_exp[i].slider->GetAxisRange(0);
        const int denom = span_px > 0 ? span_px : 0x200;
        const int v = m_exp[i].min_val + (x * span + denom / 2) / denom;
        if (v != m_exp[i].value) ApplySliderChange(i, v);
        return;
    }
}

void VCarPdcSetupPage::OnSliderEndDrag(Item* item, int32_t x, int32_t y) {
    OnSliderDragged(item, x, y);
    for (int i = 0; i < 5; ++i) {
        if (m_exp[i].slider == item) {
            UpdateExpandValue(i, m_exp[i].value);
            return;
        }
    }
}
