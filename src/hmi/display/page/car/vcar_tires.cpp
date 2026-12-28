// Stock source: display/page/car/vcar_tires.cpp
#include "display/page/car/vcar_tires.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarTires = 0x1b;

const uint32_t kAccentTags[12] = {
    0x421016e9, 0x421016ea, 0x421016eb, 0x421016ec,
    0x421016ed, 0x421016ee, 0x421016ef, 0x421016f0,
    0x421016f1, 0x421016f2, 0x421016f3, 0x421016f4,
};

void StyleGlow(IgdtButton* btn) {
    if (!btn) return;
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

} // namespace

// 0x0028125c VCarTireMainPage::VCarTireMainPage
VCarTireMainPage::VCarTireMainPage()
    : m_list(0),
      m_title(0),
      m_btn_back(0),
      m_btn_set(0),
      m_popup_bg(0),
      m_popup_line(0),
      m_btn_cancel(0),
      m_btn_confirm(0),
      m_btn_help(0),
      m_popup_shown(false) {
    for (int i = 0; i < 3; ++i) m_pop_lines[i] = 0;

    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    hmi_wrapper_igdt_set_branch(0x10003f6, 0);
    ControlCreator::CreateCompositeBackground(this, kScrCarTires, 0x40100578, 0, 0, 800, 0x1e0, 3);
    m_popup_bg = ControlCreator::CreateCompositeBackground(this, kScrCarTires, 0x40100b43, 0, 0, 800, 0xe4, 3);
    m_popup_line = ControlCreator::CreateCompositeBackground(this, kScrCarTires, 0x40100b44, 0x4e, 100, 0x283, 3, 0);
    m_btn_cancel = ControlCreator::CreateButton(this, kScrCarTires, 0x40100b45, 0x47, 0x61, 0xdb, 0x45, 1);
    if (m_btn_cancel && !m_btn_cancel->GetTextItemCount()) m_btn_cancel->AddTextItem(new IgdtTextItem(0x26d));
    m_btn_confirm = ControlCreator::CreateButton(this, kScrCarTires, 0x40100b4b, 0x122, 0x61, 0xdb, 0x45, 1);
    if (m_btn_confirm && !m_btn_confirm->GetTextItemCount()) m_btn_confirm->AddTextItem(new IgdtTextItem(0x26e));
    m_btn_help = ControlCreator::CreateButton(this, kScrCarTires, 0x40100b51, 0x1fd, 0x61, 0xdb, 0x45, 1);
    if (m_btn_help && !m_btn_help->GetTextItemCount()) m_btn_help->AddTextItem(new IgdtTextItem(0x26f));
    StyleGlow(m_btn_cancel);
    StyleGlow(m_btn_confirm);
    StyleGlow(m_btn_help);
    if (m_btn_cancel) connect(m_btn_cancel, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnCancelClicked()));
    if (m_btn_confirm) connect(m_btn_confirm, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnConfirmClicked()));
    if (m_btn_help) connect(m_btn_help, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(onBtnHelpClicked()));

    for (int i = 0; i < 3; ++i) {
        m_pop_lines[i] = new IgdtTextItem(0x26a + static_cast<unsigned>(i));
        m_pop_lines[i]->SetText("", 0);
        AddChild(m_pop_lines[i]);
    }

    ControlCreator::CreateCompositeBackground(this, kScrCarTires, 0x40100b41, 0, 0x3d, 800, 0x0c, 1);
    m_title = new IgdtTextItem(0x268);
    AddChild(m_title);
    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10003f5, 0, static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateCompositeBackground(this, kScrCarTires, 0x40100b3f, 0, 0x3f, 800, 0x19b, 3);
    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(this, kScrCarTires, 0x40100b40, 0x16, 0x3f, 0x2f6, 0x47, 3);
    if (cursor) cursor->SetVisibility(false);

    m_btn_set = ControlCreator::CreateButton(kScrCarTires, 0x40100b39, 0x16, 0x83, 0x2f6, 0x47, 1);
    if (m_btn_set) {
        if (!m_btn_set->GetTextItemCount()) m_btn_set->AddTextItem(new IgdtTextItem(0x267));
        m_btn_set->SetCursor(cursor);
        m_btn_set->SetTextColor(0xff1a1a1a, 0x66666666);
        StyleGlow(m_btn_set);
        connect(m_btn_set, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnSetClicked()));
    }
    ItemContainer items;
    if (m_btn_set) items.push_back(m_btn_set);
    m_list = new StaticList(0x16, 0x83, 0x2f6, 0x157, items, 0, 0x40100b38, 0x40100b3f, 0x44, -3);
    AddChild(m_list);
}

VCarTireMainPage::~VCarTireMainPage() {}

void VCarTireMainPage::Start() {
    VBasePage::Start();
    UpdateAllText();
    UpdateFsgStatus();
}

void VCarTireMainPage::Resume() {
    VBasePage::Resume();
    UpdateAllText();
    UpdateFsgStatus();
}

// 0x002808cc VCarTireMainPage::UpdateAllText
void VCarTireMainPage::UpdateAllText() {
    if (m_title) m_title->SetText(0xaa74u);
    hmi_wrapper_igdt_set_text_id(0x269, 0xb12du);
    if (m_pop_lines[0]) m_pop_lines[0]->SetText(0xafddu);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 4) {
        if (m_pop_lines[1]) m_pop_lines[1]->SetText(0xb077u);
        if (m_pop_lines[2]) m_pop_lines[2]->SetText(0xb0fdu);
        if (m_popup_bg) m_popup_bg->SetSize(800, 0x10c);
        if (m_btn_cancel) m_btn_cancel->SetRelY(0x89);
        if (m_btn_confirm) m_btn_confirm->SetRelY(0x89);
        if (m_btn_help) m_btn_help->SetRelY(0x89);
        if (m_popup_line) m_popup_line->SetRelY(0x8c);
    } else {
        if (m_pop_lines[1]) m_pop_lines[1]->SetText(0xb077u);
        if (m_pop_lines[2]) m_pop_lines[2]->SetText("", 0);
        if (m_popup_bg) m_popup_bg->SetSize(800, 0xe4);
        if (m_btn_cancel) m_btn_cancel->SetRelY(0x61);
        if (m_btn_confirm) m_btn_confirm->SetRelY(0x61);
        if (m_btn_help) m_btn_help->SetRelY(0x61);
        if (m_popup_line) m_popup_line->SetRelY(100);
    }
    if (m_btn_cancel) m_btn_cancel->SetText(0, 0xafa1u);
    if (m_btn_confirm) m_btn_confirm->SetText(0, 0xafb0u);
    if (m_btn_help) m_btn_help->SetText(0, 0xafceu);
    if (m_btn_set) m_btn_set->SetText(0, 0xafu);
}

// 0x00280fec VCarTireMainPage::UpdateFsgStatus
void VCarTireMainPage::UpdateFsgStatus() {
    const uint8_t st = VBAPProxy::Instance()->GetCarStatus().fsg[0x0b].status;
    if (st == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarTires);
    } else if (st == 1) {
        hmi_wrapper_igdt_set_branch(0x10003f6, 0);
        m_popup_shown = false;
    }
}

void VCarTireMainPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarTires);
}

// 0x00281184 VCarTireMainPage::OnBtnSetClicked
void VCarTireMainPage::OnBtnSetClicked() {
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.drivingLock && !diag->AdaptationBit(0x0b, 2)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return;
    }
    if (car.fsg[0x0b].status == 1) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(car.fsg[0x0b].detail ? car.fsg[0x0b].detail : 0x14);
        return;
    }
    if (car.fsg[0x0b].status != 2) return;
    m_popup_shown = true;
    hmi_wrapper_igdt_set_branch(0x10003f6, 1);
}

void VCarTireMainPage::OnBtnCancelClicked() {
    m_popup_shown = false;
    hmi_wrapper_igdt_set_branch(0x10003f6, 0);
}

// 0x00280874 VCarTireMainPage::OnBtnConfirmClicked
void VCarTireMainPage::OnBtnConfirmClicked() {
    m_popup_shown = false;
    VBAPProxy::Instance()->OnSetBAPTiresConfirm();
    hmi_wrapper_igdt_set_branch(0x10003f6, 0);
}

void VCarTireMainPage::onBtnHelpClicked() {
    m_popup_shown = false;
    hmi_wrapper_igdt_set_branch(0x10003f6, 0);
}

void VCarTireMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarTires);
        return;
    }
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2 &&
        msg.data[0] == 0x0a) {
        UpdateFsgStatus();
    } else if (msg.type == 14 && msg.grp == 1) {
        UpdateAllText();
    }
    VBasePage::OnReceiveMsg(msg);
}
