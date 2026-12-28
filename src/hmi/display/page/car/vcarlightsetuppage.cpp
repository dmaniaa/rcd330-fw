// Stock source: display/page/car/vcarlightsetuppage.cpp
#include "display/page/car/vcarlightsetuppage.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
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
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/car/vcarsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarLight = 0x58;

const uint8_t kLightFsgIds[16] = {
    0x69, 0x6a, 0x6b, 0x6c, 0x71, 0x6d, 0x6e, 0x6f, 0x70,
    0x44, 0x43, 0x42, 0x41, 0x4f,
    0x72, 0x73
};

// 0x0024e8b4 VCarLightSetup::GetLightScrollbarItem
Scrollbar* CreateLightScrollbar() {
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x10008c3, 0, 0x10008c3, 0x10008c3, 0, 0, 0, 0);
    IgdtButton* down = new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x10008c4, 0, 0x10008c4, 0x10008c4, 0, 0, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x4100005d, 0, 0x4100005d, 0x10008c5, 0, 0, 0, 0x4100005d);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x42103946, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x42103947, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x42103948, 0));
    CompositeBackground* bg_comp = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, ICF_UML, parts, 0);
    bg_comp->SetSize(55, 402);
    IgdtButton* bg = new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x4010189b, 0, bg_comp, 0, 0, 0);
    Slider* sl = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x4010189a, 0x4010189a, up, down, sl, bg, 0, 100, 6);
}

void ApplyLightThemeColor() {
    uint32_t col = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        col = (VPowerProxy::Instance()->GetPlatformType() == 1) ? 0xffd88000u : 0xff1e5affu;
    }
    static const uint32_t kIds[] = {
        0x4210380c, 0x42103849, 0x42103872, 0x4210389b, 0x421038c4, 0x421037b6,
        0x421038ed, 0x4210390e, 0x42103931, 0x42103932, 0x42103933, 0x42103934,
        0x42103935, 0x42103936, 0x42103937, 0x42103938, 0x42103939, 0x42103943,
        0x42103944, 0x42103945, 0x421039ae, 0x421039af, 0x421039b0, 0x421039b1,
        0x421039b2, 0x421039b3, 0x421039b4, 0x421039b5, 0x421039b6,
        0x4210397c, 0x4210397d, 0x4210397e, 0x4210397f, 0x42103980, 0x42103981,
        0x42103982, 0x42103983, 0x42103984
    };
    for (unsigned i = 0; i < sizeof(kIds) / sizeof(kIds[0]); ++i) {
        hmi_wrapper_igdt_set_color(kIds[i], col);
    }
    for (uint32_t id = 0x4210382d; id <= 0x42103841; ++id) hmi_wrapper_igdt_set_color(id, col);
    for (uint32_t id = 0x42103860; id <= 0x4210386a; ++id) hmi_wrapper_igdt_set_color(id, col);
    for (uint32_t id = 0x42103889; id <= 0x42103893; ++id) hmi_wrapper_igdt_set_color(id, col);
    for (uint32_t id = 0x421038b2; id <= 0x421038bc; ++id) hmi_wrapper_igdt_set_color(id, col);
    for (uint32_t id = 0x421038db; id <= 0x421038e5; ++id) hmi_wrapper_igdt_set_color(id, col);
    for (uint32_t id = 0x421037c9; id <= 0x421037cf; ++id) hmi_wrapper_igdt_set_color(id, col);
    for (uint32_t id = 0x42103900; id <= 0x42103906; ++id) hmi_wrapper_igdt_set_color(id, col);
    for (uint32_t id = 0x42103921; id <= 0x42103927; ++id) hmi_wrapper_igdt_set_color(id, col);
}

VSelectButtonCtrl* MakeLightSelect(uint32_t tag, int y, uint32_t str_id) {
    VSelectButtonCtrl* b = ControlCreator::CreateSelectButton(kScrCarLight, tag, 0x16, y, 0x2ad, 0x47, 1);
    if (b) {
        b->SetTextColor(0xff1a1a1a, 0x66666666);
        b->SetText(0, str_id);
    }
    return b;
}

VSelectButtonCtrl* MakeDdOption(int y, uint32_t tag, uint32_t str_id, ItemBase* div) {
    VSelectButtonCtrl* b = ControlCreator::CreateSelectButton(kScrCarLight, tag, 0x16c, y, 0x154, 0x47, 0);
    if (b) {
        if (div) b->SetDivider(div);
        b->SetText(0, str_id);
        b->SetTextColor(0xff1a1a1a, 0x66666666);
    }
    return b;
}

} // namespace

// 0x0024ecc0 VCarLightSetup::VCarLightSetup
VCarLightSetupPage::VCarLightSetupPage()
    : m_list(0),
      m_scrollbar(0),
      m_btn_dyn_assist(0),
      m_btn_light_assist(0),
      m_btn_afs(0),
      m_btn_response(0),
      m_dd_response(0),
      m_btn_rain(0),
      m_btn_daytime(0),
      m_btn_motorway(0),
      m_btn_travel(0),
      m_dd_travel(0),
      m_expanded_row(-1) {
    for (int i = 0; i < 16; ++i) {
        m_fsg_state[i] = 0;
        m_fsg_reason[i] = 0;
    }
    ApplyLightThemeColor();
    ControlCreator::CreateCompositeBackground(this, kScrCarLight, 0x40100761, 0, 0, 800, 0x1e0, 3);
    ControlCreator::CreateCompositeBackground(this, kScrCarLight, 0x40101891, 0, 0x3f, 800, 0x19b, 3);
    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(this, kScrCarLight, 0x40101892, 0x16, 0x83, 0x2ad, 0x44, 3);
    if (cursor) cursor->SetVisibility(false);
    IgdtButton* back = ControlCreator::CreateButton(this, kScrCarLight, 0x40101893, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (back) connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    ControlCreator::CreateCompositeBackground(this, kScrCarLight, 0x40101899, 0, 0x3d, 800, 0xc, 1);
    hmi_wrapper_igdt_set_text_id(0x506, 0xa5dc);

    // Expandable slider slot metadata (0..4 Interior, 5 Headlight, 6..7 Coming/Leaving).
    struct SlotInit {
        int list_row; uint8_t tx_sel; uint8_t fsg_id;
        int min_v; int max_v; int step; int min_m; int max_m; bool pct; uint32_t unit;
    };
    static const SlotInit kInit[8] = {
        { 11, 0x0b, 0x44, 0, 100,  5, 1, 1, true,  0 },
        { 12, 0x0c, 0x43, 0, 100, 10, 2, 0, true,  0 },
        { 13, 0x0d, 0x42, 0, 100, 10, 2, 0, true,  0 },
        { 14, 0x0e, 0x41, 0, 100, 10, 2, 0, true,  0 },
        { 15, 0x7b, 0x4f, 0, 100, 10, 2, 0, true,  0 },
        {  5, 0x9d, 0x71, 0,   6,  1, 2, 0, false, 0 },
        { 17, 0x9e, 0x72, 0,  30,  5, 2, 0, false, 0x45ed },
        { 18, 0x9f, 0x73, 0,  30,  5, 2, 0, false, 0x45ed },
    };
    for (int i = 0; i < 8; ++i) {
        m_exp[i].list_row = kInit[i].list_row;
        m_exp[i].tx_sel = kInit[i].tx_sel;
        m_exp[i].fsg_id = kInit[i].fsg_id;
        m_exp[i].min_val = kInit[i].min_v;
        m_exp[i].max_val = kInit[i].max_v;
        m_exp[i].step = kInit[i].step;
        m_exp[i].min_mode = kInit[i].min_m;
        m_exp[i].max_mode = kInit[i].max_m;
        m_exp[i].percent = kInit[i].pct;
        m_exp[i].unit_str = kInit[i].unit;
        m_exp[i].row_item = 0;
        m_exp[i].header_btn = 0;
        m_exp[i].minus_btn = 0;
        m_exp[i].plus_btn = 0;
        m_exp[i].value_text = 0;
        m_exp[i].slider = 0;
        m_exp[i].value = 0;
    }

    IgdtTextItem* hdr_assist = new IgdtTextItem(0x16, 0x3f, 0x2ad, 0x47, 0x4e9, 0, 0, 0, 0, 0x45100501, 0x401017d8, 0);
    hdr_assist->SetText(0x488a);
    AddChild(hdr_assist);
    IgdtTextItem* hdr_interior = new IgdtTextItem(0x16, 0x2e7, 0x2ad, 0x47, 0x4f6, 0, 0, 0, 0, 0x4510050e, 0x40101818, 0);
    hdr_interior->SetText(0x1d11e);
    AddChild(hdr_interior);
    IgdtTextItem* hdr_cl = new IgdtTextItem(0x16, 0x47f, 0x2ad, 0x47, 0x501, 0, 0, 0, 0, 0x45100519, 0x4010186e, 0);
    hdr_cl->SetText(0x48e7);
    AddChild(hdr_cl);

    BuildExpandRow(0, 0x40101823, 0x497f, 0x32b, 0x4010181f, 0x40101821, 0x4010181e, 0x1000876,
                   0x4010181b, 0x4010181c, 0x1000875, 0x4f8, 0x45100510, 0x40101828,
                   0x100087e, 0x100087d, 0x3000d71, 0x3000d72, 0x40101819);
    BuildExpandRow(1, 0x40101834, 0x44f6, 0x36f, 0x40101830, 0x40101832, 0x4010182f, 0x1000881,
                   0x4010182c, 0x4010182d, 0x1000880, 0x4fa, 0x45100512, 0x40101839,
                   0x1000889, 0x1000888, 0x3000d76, 0x3000d77, 0x4010182a);
    BuildExpandRow(2, 0x40101845, 0x4762, 0x3b3, 0x40101841, 0x40101843, 0x40101840, 0x100088c,
                   0x4010183d, 0x4010183e, 0x100088b, 0x4fc, 0x45100514, 0x4010184a,
                   0x1000894, 0x1000893, 0x3000d7b, 0x3000d7c, 0x4010183b);
    BuildExpandRow(3, 0x40101856, 0x47d1, 0x3f7, 0x40101852, 0x40101854, 0x40101851, 0x1000897,
                   0x4010184e, 0x4010184f, 0x1000896, 0x4fe, 0x45100516, 0x4010185b,
                   0x100089f, 0x100089e, 0x3000d80, 0x3000d81, 0x4010184c);
    BuildExpandRow(4, 0x40101867, 0x1cbca, 0x43b, 0x40101863, 0x40101865, 0x40101862, 0x10008a2,
                   0x4010185f, 0x40101860, 0x10008a1, 0x500, 0x45100518, 0x4010186c,
                   0x10008aa, 0x10008a9, 0x3000d85, 0x3000d86, 0x4010185d);
    BuildExpandRow(5, 0x401017fa, 0x1d18c, 0x193, 0x401017f6, 0x401017f8, 0x401017f5, 0x1000863,
                   0x401017f2, 0x401017f3, 0x1000862, 0x4f0, 0x45100508, 0x401017ff,
                   0x100086b, 0x100086a, 0x3000d5a, 0x3000d5b, 0x401017f0);
    BuildExpandRow(6, 0x40101879, 0x4626, 0x4c3, 0x40101875, 0x40101877, 0x40101874, 0x10008ad,
                   0x40101871, 0x40101872, 0x10008ac, 0x503, 0x4510051b, 0x4010187e,
                   0x10008b5, 0x10008b4, 0x3000d8a, 0x3000d8b, 0x4010186f);
    BuildExpandRow(7, 0x4010188a, 0x4691, 0x507, 0x40101886, 0x40101888, 0x40101885, 0x10008b8,
                   0x40101882, 0x40101883, 0x10008b7, 0x505, 0x4510051d, 0x4010188f,
                   0x10008c0, 0x10008bf, 0x3000d8f, 0x3000d90, 0x40101880);

    m_btn_dyn_assist = MakeLightSelect(0x401017d9, 0x83, 0x4837);
    m_btn_light_assist = MakeLightSelect(0x401017de, 0xc7, 0x488a);
    m_btn_afs = MakeLightSelect(0x401017e3, 0x10b, 0x427f);
    m_btn_response = ControlCreator::CreateButton(kScrCarLight, 0x401017e8, 0x16, 0x14f, 0x2ad, 0x47, 1);
    if (m_btn_response) {
        m_btn_response->SetTextColor(0xff1a1a1a, 0x66666666);
        m_btn_response->SetText(0, 0x437f);
        m_btn_response->SetText(1, 0x43f6);
    }
    m_btn_rain = MakeLightSelect(0x40101801, 0x1d7, 0x443c);
    m_btn_daytime = MakeLightSelect(0x40101806, 0x21b, 0x4700);
    m_btn_motorway = MakeLightSelect(0x4010180b, 0x25f, 0x456a);
    m_btn_travel = ControlCreator::CreateButton(kScrCarLight, 0x40101810, 0x16, 0x2a3, 0x2ad, 0x47, 1);
    if (m_btn_travel) {
        m_btn_travel->SetTextColor(0xff1a1a1a, 0x66666666);
        m_btn_travel->SetText(0, 0x49fe);
        m_btn_travel->SetText(1, 0x4a4c);
    }

    ItemContainer rows;
    rows.push_back(new ListElem(hdr_assist, 10));
    rows.push_back(m_btn_dyn_assist);
    rows.push_back(m_btn_light_assist);
    rows.push_back(m_btn_afs);
    rows.push_back(m_btn_response);
    rows.push_back(new ListElem(m_exp[5].row_item, 3));
    rows.push_back(m_btn_rain);
    rows.push_back(m_btn_daytime);
    rows.push_back(m_btn_motorway);
    rows.push_back(m_btn_travel);
    rows.push_back(new ListElem(hdr_interior, 10));
    rows.push_back(new ListElem(m_exp[0].row_item, 3));
    rows.push_back(new ListElem(m_exp[1].row_item, 3));
    rows.push_back(new ListElem(m_exp[2].row_item, 3));
    rows.push_back(new ListElem(m_exp[3].row_item, 3));
    rows.push_back(new ListElem(m_exp[4].row_item, 3));
    rows.push_back(new ListElem(hdr_cl, 10));
    rows.push_back(new ListElem(m_exp[6].row_item, 3));
    rows.push_back(new ListElem(m_exp[7].row_item, 3));

    m_scrollbar = CreateLightScrollbar();
    AddChild(m_scrollbar);
    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x198, rows, m_scrollbar, 0x401017d7, 0x40101891, 0x44, -3);
    AddChild(m_list);

    // Switch-on time dropdown (3 options: Early/Medium/Late).
    {
        ControlCreator::CreateCompositeBackground(this, kScrCarLight, 0x401018b4, 0x16c, 0x3f, 0x154, 0x67, 3);
        ItemBase* div1 = ControlCreator::CreateCompositeBackground(this, kScrCarLight, 0x401018ad, 0x177, 0x84, 0x13e, 2, 1);
        ItemBase* div2 = ControlCreator::CreateCompositeBackground(this, kScrCarLight, 0x401018b3, 0x177, 0xc8, 0x13e, 2, 1);
        ItemContainer dd_items;
        VSelectButtonCtrl* o0 = MakeDdOption(0x3f, 0x401018a5, 0x43d8, 0);
        VSelectButtonCtrl* o1 = MakeDdOption(0x83, 0x401018a9, 0x43f6, div1);
        VSelectButtonCtrl* o2 = MakeDdOption(0xc7, 0x401018ae, 0x4417, div2);
        if (o0) { connect(o0, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDropdownResponseItem1Clicked())); dd_items.push_back(o0); }
        if (o1) { connect(o1, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDropdownResponseItem2Clicked())); dd_items.push_back(o1); }
        if (o2) { connect(o2, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDropdownResponseItem3Clicked())); dd_items.push_back(o2); }
        IgdtButton* in_dd = ControlCreator::CreateButton(this, kScrCarLight, 0x4010189d, 0x16, 0x2e7, 0x2ad, 0x47, 1);
        if (in_dd) {
            in_dd->SetTextColor(0xff1a1a1a, 0x66666666);
            in_dd->SetText(0, 0x437f);
            connect(in_dd, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnResponseClicked()));
        }
        StaticList* dd_list = new StaticList(0x16c, 0x3f, 0x154, 0x19b, dd_items, 0, 0x401018a3, 0, 0x44, -3);
        CompositeItem* dd_bg = ControlCreator::CreateComposite(kScrCarLight, 0x401018a4, 0x154, 0x28, 0x184, 0xfe, 3);
        m_dd_response = new VDropdownCtrl(3, dd_list, 0x10008c6, 0x10008c7, dd_bg, in_dd);
        m_dd_response->ShowDropDown(false, 0, true);
        AddChild(m_dd_response);
    }

    // Travel mode dropdown (2 options: Right/Left).
    {
        ControlCreator::CreateCompositeBackground(this, kScrCarLight, 0x401018c7, 0x16c, 0x3f, 0x154, 0x47, 3);
        ItemBase* div1 = ControlCreator::CreateCompositeBackground(this, kScrCarLight, 0x401018c6, 0x177, 0x84, 0x13e, 2, 1);
        ItemContainer dd_items;
        VSelectButtonCtrl* o0 = MakeDdOption(0x3f, 0x401018be, 0x4a4c, 0);
        VSelectButtonCtrl* o1 = MakeDdOption(0x83, 0x401018c2, 0x4aac, div1);
        if (o0) { connect(o0, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDropdownTravelItem1Clicked())); dd_items.push_back(o0); }
        if (o1) { connect(o1, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDropdownTravelItem2Clicked())); dd_items.push_back(o1); }
        IgdtButton* in_dd = ControlCreator::CreateButton(this, kScrCarLight, 0x401018b6, 0x16, 0x43b, 0x2ad, 0x47, 1);
        if (in_dd) {
            in_dd->SetTextColor(0xff1a1a1a, 0x66666666);
            in_dd->SetText(0, 0x49fe);
            connect(in_dd, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnExpandTravelClicked()));
        }
        StaticList* dd_list = new StaticList(0x16c, 0x3f, 0x154, 0x19b, dd_items, 0, 0x401018bc, 0, 0x44, -3);
        CompositeItem* dd_bg = ControlCreator::CreateComposite(kScrCarLight, 0x401018bd, 0x154, 0x28, 0x184, 0xba, 3);
        m_dd_travel = new VDropdownCtrl(2, dd_list, 0x10008d0, 0x10008d1, dd_bg, in_dd);
        m_dd_travel->ShowDropDown(false, 0, true);
        AddChild(m_dd_travel);
    }

    if (m_btn_dyn_assist) connect(m_btn_dyn_assist, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnExpandDynamicAssistClicked()));
    if (m_btn_light_assist) connect(m_btn_light_assist, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnLightAssistClicked()));
    if (m_btn_afs) connect(m_btn_afs, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnExpandAFSClicked()));
    if (m_btn_response) connect(m_btn_response, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnResponseClicked()));
    if (m_btn_rain) connect(m_btn_rain, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnExpandRainClicked()));
    if (m_btn_daytime) connect(m_btn_daytime, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnExpandDaytimeRunningClicked()));
    if (m_btn_motorway) connect(m_btn_motorway, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnExpandMotorwayBlinkingClicked()));
    if (m_btn_travel) connect(m_btn_travel, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnExpandTravelClicked()));

    ShowExpand(-1);
}

VCarLightSetupPage::~VCarLightSetupPage() {}

void VCarLightSetupPage::BuildExpandRow(
    int idx, uint32_t btn_tag, uint32_t btn_str, int y,
    uint32_t minus_tag, uint32_t plus_tag, uint32_t ind_tag, uint32_t ind_br,
    uint32_t bg_tag, uint32_t track_tag, uint32_t slider_br,
    uint32_t val_text_id, uint32_t val_color, uint32_t val_move,
    uint32_t bar_br1, uint32_t bar_br2, uint32_t bar_sw1, uint32_t bar_sw2,
    uint32_t row_move) {
    ExpandSlot& s = m_exp[idx];
    s.row_move = row_move;
    s.bar_br1 = bar_br1;
    s.bar_br2 = bar_br2;
    s.bar_sw1 = bar_sw1;
    s.bar_sw2 = bar_sw2;
    s.slider_br = slider_br;

    s.header_btn = ControlCreator::CreateButton(kScrCarLight, btn_tag, 0x16, y, 0x2ad, 0x47, 1);
    if (s.header_btn) {
        s.header_btn->SetText(0, btn_str);
        s.header_btn->SetTextColor(0xff1a1a1a, 0x66666666);
        connect(s.header_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnExpandSliderRowClicked(Item*)));
    }
    s.minus_btn = ControlCreator::CreateButton(kScrCarLight, minus_tag, 0x16, y + 0x3d, 0x50, 0x4b, 0);
    s.plus_btn = ControlCreator::CreateButton(kScrCarLight, plus_tag, 700, y + 0x3d, 0x50, 0x4b, 0);
    if (s.minus_btn) connect(s.minus_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                             this, SLOT(OnSliderMinusClicked(Item*)));
    if (s.plus_btn) connect(s.plus_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                            this, SLOT(OnSliderPlusClicked(Item*)));

    IgdtButton* ind = new IgdtButton(0xa5, y + 0x3d, 0x56, 0x4b, ind_tag, 0, ind_tag, ind_br, 0, 0, 0, ind_tag);
    s.slider = new Slider(ind, ind_tag, 0x91, y + 0x3d, 0x200, 0);
    ControlCreator::CreateCompositeBackground(kScrCarLight, bg_tag, 0x16, y + 0x3d, 0x2ad, 0x4b, 1);
    ControlCreator::CreateCompositeBackground(kScrCarLight, track_tag, 0x66, y + 0x3d, 0x256, 0x4b, 1);

    s.value_text = new IgdtTextItem(0x268, y + 7, 0x8c, 0x30, val_text_id, 0,
                                    0x42100670, 0x42100671, 0x42100672, val_color, val_move, 0);
    s.value_text->SetColor(0xff1a1a1a);

    ItemContainer parts;
    if (s.header_btn) parts.push_back(s.header_btn);
    if (s.minus_btn) parts.push_back(s.minus_btn);
    if (s.plus_btn) parts.push_back(s.plus_btn);
    if (s.slider) parts.push_back(s.slider);
    parts.push_back(s.value_text);
    s.row_item = new ComplexControl(0x16, y, 0x2ad, 0x47, parts, row_move, row_move);
    AddChild(s.row_item);
}

// 0x0024bbc0 VCarLightSetup::UpdateViewOption
void VCarLightSetupPage::UpdateViewOption() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    for (int i = 0; i < 16; ++i) {
        const unsigned id = kLightFsgIds[i];
        m_fsg_state[i] = car.fsg[id].status;
        m_fsg_reason[i] = car.fsg[id].detail;
    }
}

// 0x0024bd0c VCarLightSetup::UpdateListDisplay
void VCarLightSetupPage::UpdateListDisplay() {
    if (!m_list) return;
    VDiagProxy* diag = VDiagProxy::Instance();
    const bool has_interior = diag->AdaptationBit(0x01, 0);
    const bool has_exterior = diag->AdaptationBit(0x06, 0);
    const int region = VAppConnectProxy::Instance()->GetRegionMode();

    // Interior lighting rows 11..15 (m_fsg_state[9..13]), header 10.
    bool any_int = false;
    for (int i = 0; i < 5; ++i) {
        const int row = 11 + i;
        const bool vis = has_interior && (m_fsg_state[9 + i] != 0);
        if (vis) {
            m_list->RestoreItem(row, false);
            any_int = true;
        } else {
            if (m_expanded_row == row) ShowExpand(-1);
            m_list->RemoveItem(row, false);
        }
    }
    if (any_int && region != 0) m_list->RestoreItem(10, false);
    else m_list->RemoveItem(10, false);

    // Exterior lighting rows 1..9 (m_fsg_state[0..8]), header 0.
    bool any_ext = false;
    for (int i = 0; i < 9; ++i) {
        const int row = 1 + i;
        const bool vis = has_exterior && (region != 0) && (m_fsg_state[i] != 0);
        if (vis) {
            m_list->RestoreItem(row, false);
            any_ext = true;
        } else {
            if (m_expanded_row == row) ShowExpand(-1);
            m_list->RemoveItem(row, false);
        }
    }
    if (any_ext) m_list->RestoreItem(0, false);
    else m_list->RemoveItem(0, false);

    // Coming/Leaving rows 17..18 (m_fsg_state[14..15]), header 16.
    bool any_cl = false;
    for (int i = 0; i < 2; ++i) {
        const int row = 17 + i;
        const bool vis = has_exterior && (region != 0) && (m_fsg_state[14 + i] != 0);
        if (vis) {
            m_list->RestoreItem(row, false);
            any_cl = true;
        } else {
            if (m_expanded_row == row) ShowExpand(-1);
            m_list->RemoveItem(row, false);
        }
    }
    if (any_cl) m_list->RestoreItem(16, false);
    else m_list->RemoveItem(16, false);

    m_list->UpdateList();
    const bool sb_shown = m_list->GetDisplayedItemCount() > 6;
    const int32_t val_x = sb_shown ? 0x21f : 0x268;
    const int32_t row_w = sb_shown ? 0x2ad : 0x2f6;
    const int32_t bar_dx = sb_shown ? -0x49 : 0;
    static const uint32_t kBarMoves[8] = {
        0x40101829, 0x4010183a, 0x4010184b, 0x4010185c,
        0x4010186d, 0x40101800, 0x4010187f, 0x40101890
    };
    for (int i = 0; i < 8; ++i) {
        if (m_exp[i].header_btn) m_exp[i].header_btn->SetSize(row_w, 0x47);
        if (m_exp[i].value_text) m_exp[i].value_text->SetRelX(val_x);
        hmi_wrapper_igdt_set_x(kBarMoves[i], bar_dx);
    }
    if (m_list->GetDisplayedItemCount() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarLight);
    }
}

void VCarLightSetupPage::UpdateExpandValue(int idx, int val) {
    if (idx < 0 || idx >= 8) return;
    ExpandSlot& s = m_exp[idx];
    if (val < s.min_val) val = s.min_val;
    if (val > s.max_val) val = s.max_val;
    s.value = val;
    const int pos = s.step > 0 ? (val - s.min_val) / s.step : 0;
    hmi_wrapper_igdt_set_state(s.bar_sw1, pos);
    hmi_wrapper_igdt_set_state(s.bar_sw2, pos);
    const bool expanded = (m_expanded_row == s.list_row);
    const bool hide_bar = expanded || (val == s.min_val && (s.min_mode == 1 || s.min_mode == 2)) ||
                          (val == s.max_val && s.max_mode == 1);
    hmi_wrapper_igdt_set_branch(s.bar_br1, !hide_bar);
    hmi_wrapper_igdt_set_branch(s.bar_br2, !hide_bar);
    if (s.slider && s.max_val > s.min_val) {
        const int px = ((val - s.min_val) * 0x200) / (s.max_val - s.min_val);
        s.slider->SetAxisValue(0, px);
    }
    if (s.value_text) {
        if (val == s.min_val && s.min_mode == 1) {
            s.value_text->SetText(0x4b22);
        } else if (val == s.min_val && s.min_mode == 2) {
            s.value_text->SetText(0x4601);
        } else if (s.percent) {
            s.value_text->SetText(QString::number(val) + QString::fromAscii(" %"), 0);
        } else if (s.unit_str != 0) {
            s.value_text->SetText(QString::number(val) + QString::fromAscii(" s"), 0);
        } else {
            s.value_text->SetText(QString::number(val), 0);
        }
    }
}

// 0x0024af0c VCarLightSetup::ShowExpand
void VCarLightSetupPage::ShowExpand(int list_row) {
    m_expanded_row = list_row;
    for (int i = 0; i < 8; ++i) {
        ExpandSlot& s = m_exp[i];
        const bool on = (s.list_row == list_row);
        hmi_wrapper_igdt_set_branch(s.slider_br, on);
        if (s.row_item) s.row_item->SetSize(0x2ad, on ? 0x8b : 0x47);
        UpdateExpandValue(i, s.value);
    }
    if (m_list) m_list->UpdateList();
}

// 0x0024d474 VCarLightSetup::UpdateAutolight
void VCarLightSetupPage::UpdateAutolight() {
    const uint8_t v = VBAPProxy::Instance()->GetCarStatus().lightSwitchTime;
    if (m_dd_response) m_dd_response->SetActive(v);
    if (m_btn_response) {
        uint32_t sid = 0x43f6;
        if (v == 0) sid = 0x43d8;
        else if (v == 2) sid = 0x4417;
        m_btn_response->SetText(1, sid);
    }
}

// 0x0024d5f4 VCarLightSetup::UpdateTravelmode
void VCarLightSetupPage::UpdateTravelmode() {
    const uint8_t v = VBAPProxy::Instance()->GetCarStatus().lightTravelMode;
    if (m_dd_travel) m_dd_travel->SetActive(v);
    if (m_btn_travel) {
        m_btn_travel->SetText(1, v == 1 ? 0x4aac : 0x4a4c);
    }
}

bool VCarLightSetupPage::CheckBtnTouchable(uint8_t fsg_id) {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.fsg[fsg_id].status < 2) {
        const uint8_t reason = car.fsg[fsg_id].detail ? car.fsg[fsg_id].detail : 0x14;
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(reason);
        return false;
    }
    return true;
}

// 0x0024c330 VCarLightSetup::Start
void VCarLightSetupPage::Start() {
    VBasePage::Start();
    UpdateViewOption();
    const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
    if (m_btn_dyn_assist) m_btn_dyn_assist->SetSelectIndex(st.lightDynAssist ? 1 : 0);
    if (m_btn_light_assist) m_btn_light_assist->SetSelectIndex(st.lightAssist ? 1 : 0);
    if (m_btn_afs) m_btn_afs->SetSelectIndex(st.lightAfs ? 1 : 0);
    if (m_btn_rain) m_btn_rain->SetSelectIndex(st.lightRain ? 1 : 0);
    if (m_btn_daytime) m_btn_daytime->SetSelectIndex(st.lightDaytime ? 1 : 0);
    if (m_btn_motorway) m_btn_motorway->SetSelectIndex(st.lightMotorway ? 1 : 0);
    UpdateAutolight();
    UpdateTravelmode();
    UpdateExpandValue(0, st.lightPanel);
    UpdateExpandValue(1, st.lightCockpit);
    UpdateExpandValue(2, st.lightDoor);
    UpdateExpandValue(3, st.lightFoot);
    UpdateExpandValue(4, st.lightRoof);
    UpdateExpandValue(5, st.lightHeadlight);
    UpdateExpandValue(6, st.lightComing);
    UpdateExpandValue(7, st.lightLeaving);
    UpdateListDisplay();
    if (m_list) m_list->ClearCursor();
}

void VCarLightSetupPage::Resume() {
    VBasePage::Resume();
    UpdateViewOption();
    UpdateListDisplay();
    if (m_list) m_list->ClearCursor();
}

// 0x0024de1c VCarLightSetup::ReceiveMsg
void VCarLightSetupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == 3 && msg.grp == 0x04 && msg.sub == 0x0c) {
        if (VPowerProxy::Instance()->GetPlatformType() == 0) {
            VDisplayProxy::Instance()->RemovePage(kScrCarLight);
        }
        return;
    }
    if (msg.type != 10 || msg.grp != 0x70 || msg.sub != 1) return;
    const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
    switch (msg.data[0]) {
    case 0x0a:
        UpdateViewOption();
        UpdateListDisplay();
        break;
    case 0x11: UpdateExpandValue(0, st.lightPanel); break;
    case 0x12: UpdateExpandValue(1, st.lightCockpit); break;
    case 0x13: UpdateExpandValue(2, st.lightDoor); break;
    case 0x14: UpdateExpandValue(3, st.lightFoot); break;
    case 0x74: UpdateExpandValue(4, st.lightRoof); break;
    case 0x8e: if (m_btn_dyn_assist) m_btn_dyn_assist->SetSelectIndex(st.lightDynAssist ? 1 : 0); break;
    case 0x8f: if (m_btn_light_assist) m_btn_light_assist->SetSelectIndex(st.lightAssist ? 1 : 0); break;
    case 0x90: if (m_btn_afs) m_btn_afs->SetSelectIndex(st.lightAfs ? 1 : 0); break;
    case 0x91: UpdateAutolight(); break;
    case 0x92: if (m_btn_rain) m_btn_rain->SetSelectIndex(st.lightRain ? 1 : 0); break;
    case 0x93: if (m_btn_daytime) m_btn_daytime->SetSelectIndex(st.lightDaytime ? 1 : 0); break;
    case 0x94: if (m_btn_motorway) m_btn_motorway->SetSelectIndex(st.lightMotorway ? 1 : 0); break;
    case 0x95: UpdateTravelmode(); break;
    case 0x96: UpdateExpandValue(5, st.lightHeadlight); break;
    case 0x97: UpdateExpandValue(6, st.lightComing); break;
    case 0x98: UpdateExpandValue(7, st.lightLeaving); break;
    default: break;
    }
}

void VCarLightSetupPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarLight);
}

void VCarLightSetupPage::OnExpandDynamicAssistClicked() {
    if (!CheckBtnTouchable(0x69)) return;
    VBAPProxy::Instance()->OnSetBAPScalarSetting(0x95, VBAPProxy::Instance()->GetCarStatus().lightDynAssist ? 0 : 1);
}

void VCarLightSetupPage::OnLightAssistClicked() {
    if (!CheckBtnTouchable(0x6a)) return;
    VBAPProxy::Instance()->OnSetBAPScalarSetting(0x96, VBAPProxy::Instance()->GetCarStatus().lightAssist ? 0 : 1);
}

void VCarLightSetupPage::OnExpandAFSClicked() {
    if (!CheckBtnTouchable(0x6b)) return;
    VBAPProxy::Instance()->OnSetBAPScalarSetting(0x97, VBAPProxy::Instance()->GetCarStatus().lightAfs ? 0 : 1);
}

void VCarLightSetupPage::OnBtnResponseClicked() {
    if (!CheckBtnTouchable(0x6c) || !m_dd_response) return;
    const bool open = !m_dd_response->IsVisible();
    const int idx = m_list ? m_list->GetDisplayedIndex(m_btn_response) : 0;
    m_dd_response->ShowDropDown(open, idx < 0 ? 0 : idx, true);
}

void VCarLightSetupPage::OnBtnDropdownResponseItem1Clicked() {
    if (m_dd_response) m_dd_response->ShowDropDown(false, 0, true);
    VBAPProxy::Instance()->OnSetBAPScalarSetting(0x98, 0);
}

void VCarLightSetupPage::OnBtnDropdownResponseItem2Clicked() {
    if (m_dd_response) m_dd_response->ShowDropDown(false, 0, true);
    VBAPProxy::Instance()->OnSetBAPScalarSetting(0x98, 1);
}

void VCarLightSetupPage::OnBtnDropdownResponseItem3Clicked() {
    if (m_dd_response) m_dd_response->ShowDropDown(false, 0, true);
    VBAPProxy::Instance()->OnSetBAPScalarSetting(0x98, 2);
}

void VCarLightSetupPage::OnExpandRainClicked() {
    if (!CheckBtnTouchable(0x6d)) return;
    VBAPProxy::Instance()->OnSetBAPScalarSetting(0x99, VBAPProxy::Instance()->GetCarStatus().lightRain ? 0 : 1);
}

void VCarLightSetupPage::OnExpandDaytimeRunningClicked() {
    if (!CheckBtnTouchable(0x6e)) return;
    VBAPProxy::Instance()->OnSetBAPScalarSetting(0x9a, VBAPProxy::Instance()->GetCarStatus().lightDaytime ? 0 : 1);
}

void VCarLightSetupPage::OnExpandMotorwayBlinkingClicked() {
    if (!CheckBtnTouchable(0x6f)) return;
    VBAPProxy::Instance()->OnSetBAPScalarSetting(0x9b, VBAPProxy::Instance()->GetCarStatus().lightMotorway ? 0 : 1);
}

void VCarLightSetupPage::OnExpandTravelClicked() {
    if (!CheckBtnTouchable(0x70) || !m_dd_travel) return;
    const bool open = !m_dd_travel->IsVisible();
    const int idx = m_list ? m_list->GetDisplayedIndex(m_btn_travel) : 0;
    m_dd_travel->ShowDropDown(open, idx < 0 ? 0 : idx, true);
}

void VCarLightSetupPage::OnBtnDropdownTravelItem1Clicked() {
    if (m_dd_travel) m_dd_travel->ShowDropDown(false, 0, true);
    VBAPProxy::Instance()->OnSetBAPScalarSetting(0x9c, 0);
}

void VCarLightSetupPage::OnBtnDropdownTravelItem2Clicked() {
    if (m_dd_travel) m_dd_travel->ShowDropDown(false, 0, true);
    VBAPProxy::Instance()->OnSetBAPScalarSetting(0x9c, 1);
}

void VCarLightSetupPage::OnExpandSliderRowClicked(Item* item) {
    for (int i = 0; i < 8; ++i) {
        if (m_exp[i].header_btn == item) {
            if (!CheckBtnTouchable(m_exp[i].fsg_id)) return;
            ShowExpand(m_expanded_row == m_exp[i].list_row ? -1 : m_exp[i].list_row);
            return;
        }
    }
}

void VCarLightSetupPage::OnSliderMinusClicked(Item* item) {
    for (int i = 0; i < 8; ++i) {
        if (m_exp[i].minus_btn == item) {
            int nv = m_exp[i].value - m_exp[i].step;
            if (nv < m_exp[i].min_val) nv = m_exp[i].min_val;
            UpdateExpandValue(i, nv);
            VBAPProxy::Instance()->OnSetBAPScalarSetting(m_exp[i].tx_sel, (uint8_t)nv);
            return;
        }
    }
}

void VCarLightSetupPage::OnSliderPlusClicked(Item* item) {
    for (int i = 0; i < 8; ++i) {
        if (m_exp[i].plus_btn == item) {
            int nv = m_exp[i].value + m_exp[i].step;
            if (nv > m_exp[i].max_val) nv = m_exp[i].max_val;
            UpdateExpandValue(i, nv);
            VBAPProxy::Instance()->OnSetBAPScalarSetting(m_exp[i].tx_sel, (uint8_t)nv);
            return;
        }
    }
}
