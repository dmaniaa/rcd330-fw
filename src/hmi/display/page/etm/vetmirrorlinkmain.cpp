// Stock source: display/page/etm/vetmirrorlinkmain.cpp
#include "display/page/etm/vetmirrorlinkmain.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmMirrorLink = 0x3c;

ButtonBackground* AsBackground(CompositeBackground* bg) {
    return static_cast<ButtonBackground*>(bg);
}

void ApplyRowGlow(IgdtButton* btn) {
    if (!btn) return;
    if (IgdtTextItem* t0 = btn->GetTextItem(0)) {
        t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

void ApplyValueGlow(IgdtButton* btn) {
    if (!btn) return;
    if (IgdtTextItem* t1 = btn->GetTextItem(1)) {
        t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
    }
}

} // namespace

// 0x0036ed20 VETMMirrorLink_Main::VETMMirrorLink_Main
VETMMirrorLink_Main::VETMMirrorLink_Main()
    : m_list(0),
      m_headline(0),
      m_btn_back(0),
      m_dropdown(0),
      m_cert(0),
      m_device_lock(0),
      m_screen_saver(0) {
    SetScreenId(kScrEtmMirrorLink);
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    const uint32_t tint = EtmProjectionThemeColor(region, VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x421020c6, 3, tint);
    TintSoundItems(0x421020f4, 9, tint);
    TintSoundItems(0x42102135, 9, tint);

    // TODO(phase3i): read VMirrorLinkProxy device_lock (0x000dd590), screen_saver (0x000dd598),
    // and cert (0x000dd708) once ported.

    // Manual LCR divider (0x4010266c in 0x36ed20 is unscaled without the explicit 3-part CompositeItem).
    ItemContainer div_parts;
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 12, 0x421020c6, 0));
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 14, 12, 0x421020c7, 0));
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 12, 0x421020c8, 0));
    AddChild(new CompositeItem(0, 0x3d, 800, 12, 0x40100fc5, 0, 1, div_parts, 0));

    m_headline = new IgdtTextItem(0x359);
    m_headline->SetText("MirrorLink", 0);
    AddChild(m_headline);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000583,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmMirrorLink, 0x40100fd6, 0x16, 0x3f, 0x2f6, 0x47, 3);

    VSelectButtonCtrl* btn_lock =
        ControlCreator::CreateSelectButton(kScrEtmMirrorLink, 0x40100fcd, 0x16, 0x83, 0x2f6, 0x47, 1);
    if (btn_lock) {
        btn_lock->SetText(0, "Device lock");
        btn_lock->SetCursor(cursor);
        btn_lock->SetTextColor(0xff1a1a1a, 0x66666666);
        ApplyRowGlow(btn_lock);
        btn_lock->SetSelectIndex(m_device_lock ? 1 : 0);
        connect(btn_lock, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnBtnDeviceLoceClicked(Item*,int32_t,int32_t)));
    }

    VSelectButtonCtrl* btn_saver =
        ControlCreator::CreateSelectButton(kScrEtmMirrorLink, 0x40100fd1, 0x16, 199, 0x2f6, 0x47, 1);
    if (btn_saver) {
        btn_saver->SetText(0, "Screen saver");
        btn_saver->SetCursor(cursor);
        btn_saver->SetTextColor(0xff1a1a1a, 0x66666666);
        ApplyRowGlow(btn_saver);
        btn_saver->SetSelectIndex(m_screen_saver ? 1 : 0);
        connect(btn_saver, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
                SLOT(OnBtnScreenSaverClicked(Item*,int32_t,int32_t)));
    }

    ControlCreator::CreateComposite(this, kScrEtmMirrorLink, 0x40100fd5, 0, 0x3f, 800, 0x19b, 3);

    IgdtButton* btn_cert =
        ControlCreator::CreateButton(kScrEtmMirrorLink, 0x40100fc7, 0x16, 0x3f, 0x2f6, 0x47, 1);
    if (btn_cert) {
        btn_cert->SetCursor(cursor);
    }

    ItemContainer items;
    if (btn_cert) items.push_back(btn_cert);
    if (btn_lock) items.push_back(btn_lock);
    if (btn_saver) items.push_back(btn_saver);

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100fc6, 0x40100fd5, 0x44, -3);
    AddChild(m_list);

    if (btn_cert) {
        btn_cert->AddTextItem(new IgdtTextItem(0x35b));
        btn_cert->SetText(0, "Device Certificate");
        btn_cert->SetTextColor(0xff1a1a1a, 0x66666666);
        ApplyRowGlow(btn_cert);
        ApplyValueGlow(btn_cert);
        connect(btn_cert, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDistanceClicked()));
    }

    CompositeItem* dd_cursor =
        ControlCreator::CreateComposite(this, kScrEtmMirrorLink, 0x40100ff5, 0x191, 0x3f, 0x178, 0x47, 3);
    CompositeBackground* bg0 =
        ControlCreator::CreateCompositeBackground(kScrEtmMirrorLink, 0x40100fe2, 0x191, 0x3f, 0x178, 0x47, 0);
    CompositeBackground* bg1 =
        ControlCreator::CreateCompositeBackground(kScrEtmMirrorLink, 0x40100fe7, 0x191, 0x83, 0x178, 0x47, 0);
    CompositeBackground* bg2 =
        ControlCreator::CreateCompositeBackground(kScrEtmMirrorLink, 0x40100fed, 0x191, 199, 0x178, 0x47, 0);
    CompositeBackground* bg3 =
        ControlCreator::CreateCompositeBackground(kScrEtmMirrorLink, 0x40100ff2, 0x191, 0x10b, 0x178, 0x47, 0);
    CompositeItem* div1 =
        ControlCreator::CreateComposite(this, kScrEtmMirrorLink, 0x40100fea, 0x19c, 0x84, 0x162, 2, 1);
    CompositeItem* div2 =
        ControlCreator::CreateComposite(this, kScrEtmMirrorLink, 0x40100fef, 0x19c, 200, 0x162, 2, 1);
    CompositeItem* div3 =
        ControlCreator::CreateComposite(this, kScrEtmMirrorLink, 0x40100ff4, 0x19c, 0x10c, 0x162, 2, 1);

    static const uint32_t kStatus0[VSelectButtonCtrl::kStatusCount] = {0x3000861, 0x3000862, 0, 0};
    static const uint32_t kStatus1[VSelectButtonCtrl::kStatusCount] = {0x3000864, 0x3000865, 0, 0};
    static const uint32_t kStatus2[VSelectButtonCtrl::kStatusCount] = {0x3000867, 0x3000868, 0, 0};
    static const uint32_t kStatus3[VSelectButtonCtrl::kStatusCount] = {0x300086a, 0x300086b, 0, 0};

    IgdtTextItem* txt0 = new IgdtTextItem(0x1d8, 0x46, 0, 0, 0x360, 0, 0, 0, 0, 0, 0);
    IgdtTextItem* txt1 = new IgdtTextItem(0x1d8, 0x8a, 0, 0, 0x361, 0, 0, 0, 0, 0, 0);

    VSelectButtonCtrl* dd0 =
        new VSelectButtonCtrl(0x191, 0x3f, 0x178, 0x47, 0x40100fe0, 0x100058e, 0x40100fe1, 0x100058f,
                              AsBackground(bg0), txt0, dd_cursor, 0, kStatus0, 0);
    VSelectButtonCtrl* dd1 =
        new VSelectButtonCtrl(0x191, 0x83, 0x178, 0x47, 0x40100fe5, 0x1000590, 0x40100fe6, 0x1000591,
                              AsBackground(bg1), txt1, dd_cursor, 0, kStatus1, div1);
    VSelectButtonCtrl* dd2 =
        new VSelectButtonCtrl(0x191, 199, 0x178, 0x47, 0x40100feb, 0x1000592, 0x40100fec, 0x1000593,
                              AsBackground(bg2), static_cast<IgdtTextItem*>(0), dd_cursor, 0, kStatus2, div2);
    VSelectButtonCtrl* dd3 =
        new VSelectButtonCtrl(0x191, 0x10b, 0x178, 0x47, 0x40100ff0, 0x1000594, 0x40100ff1, 0x1000595,
                              AsBackground(bg3), static_cast<IgdtTextItem*>(0), dd_cursor, 0, kStatus3, div3);

    dd0->SetTextColor(0xff1a1a1a, 0x66666666);
    ApplyRowGlow(dd0);
    connect(dd0, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
            SLOT(OnBtnDropdownDistanceItem1Clicked()));

    dd1->SetTextColor(0xff1a1a1a, 0x66666666);
    ApplyRowGlow(dd1);
    connect(dd1, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this,
            SLOT(OnBtnDropdownDistanceItem2Clicked()));

    ItemContainer dd_items;
    dd_items.push_back(dd0);
    dd_items.push_back(dd1);
    dd_items.push_back(dd2);
    dd_items.push_back(dd3);

    IgdtButton* btn_cert_dd =
        ControlCreator::CreateButton(this, kScrEtmMirrorLink, 0x40100fd8, 0x16, 0x3f, 0x2f6, 0x47, 1);
    if (btn_cert_dd) {
        btn_cert_dd->SetText(0, "Device Certificate");
        btn_cert_dd->SetTextColor(0xff1a1a1a, 0x66666666);
        ApplyRowGlow(btn_cert_dd);
        ApplyValueGlow(btn_cert_dd);
        connect(btn_cert_dd, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDistanceClicked()));
    }

    StaticList* dd_list = new StaticList(0x191, 0x3f, 0x178, 0x19b, dd_items, 0, 0x40100fde, 0, 0x44, -3);
    CompositeItem* dd_bg =
        ControlCreator::CreateComposite(kScrEtmMirrorLink, 0x40100fdf, 0x179, 0x28, 0x1a8, 0x142, 3);
    m_dropdown = new VDropdownCtrl(4, dd_list, 0x100058a, 0x100058b, dd_bg, btn_cert_dd);
    m_dropdown->SetDropDownType(1);
    m_dropdown->ShowItem(2, false);
    m_dropdown->ShowItem(3, false);
    m_dropdown->ShowDropDown(false, 0, true);
    AddChild(m_dropdown);

    if (EtmMirrorLinkShowOptions(region)) {
        m_list->RestoreItem(1, false);
        m_list->RestoreItem(2, false);
    } else {
        m_list->RemoveItem(1, false);
        m_list->RemoveItem(2, false);
    }
}

// 0x0036e9b0 VETMMirrorLink_Main::~VETMMirrorLink_Main
VETMMirrorLink_Main::~VETMMirrorLink_Main() {}

// VETMMirrorLink_Main::Start (stock 0x0036ea34, outside Ghidra export)
void VETMMirrorLink_Main::Start() {
    SetActive(true);
    if (m_dropdown && m_dropdown->GetList()) {
        if (IgdtButton* d0 = dynamic_cast<IgdtButton*>(m_dropdown->GetList()->GetItem(0))) {
            d0->SetText(0, "CCC_DAP");
        }
        if (IgdtButton* d1 = dynamic_cast<IgdtButton*>(m_dropdown->GetList()->GetItem(1))) {
            d1->SetText(0, "CTS_DAB");
        }
    }
    if (m_list) {
        if (IgdtButton* btn_cert = dynamic_cast<IgdtButton*>(m_list->GetItem(0))) {
            btn_cert->SetText(1, EtmMirrorLinkCertName(m_cert));
        }
    }
    if (m_dropdown) {
        m_dropdown->SetActive(m_cert);
    }
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    VBasePage::Start();
}

// VETMMirrorLink_Main::Stop (stock 0x0036ed10, outside Ghidra export)
void VETMMirrorLink_Main::Stop() {
    VBasePage::Stop();
}

// VETMMirrorLink_Main::ReceiveMsg (stock 0x0036ed1c, outside Ghidra export)
void VETMMirrorLink_Main::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x0036e1e8 VETMMirrorLink_Main::OnVisibilityChanged
void VETMMirrorLink_Main::OnVisibilityChanged(Item* item) {
    if (!item || !m_list) return;
    VDropdownCtrl* dd = dynamic_cast<VDropdownCtrl*>(item);
    if (dd && dd == m_dropdown && dd->IsVisible()) {
        if (dd->GetList()) dd->GetList()->TakeCursor();
        m_list->ClearCursor();
        return;
    }
    if (m_headline) m_headline->SetText("MirrorLink", 0);
    if (IgdtButton* btn_cert = dynamic_cast<IgdtButton*>(m_list->GetItem(0))) {
        btn_cert->SetText(0, "Device Certificate");
    }
    m_list->TakeCursor();
}

// 0x0036e644 VETMMirrorLink_Main::OnBtnBackClicked
void VETMMirrorLink_Main::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmMirrorLink);
}

// 0x0036e658 VETMMirrorLink_Main::OnBtnDistanceClicked
void VETMMirrorLink_Main::OnBtnDistanceClicked() {
    if (!m_dropdown || !m_list) return;
    if (!m_dropdown->IsVisible()) {
        m_dropdown->ShowDropDown(true, m_list->GetClickedIndex(), true);
        m_list->ClearCursor();
        if (m_dropdown->GetList()) m_dropdown->GetList()->TakeCursor();
    } else {
        m_dropdown->ShowDropDown(false, 0, true);
        VCursorLogic::Instance()->ClearCursor(true);
    }
}

// 0x0036e410 VETMMirrorLink_Main::OnBtnDropdownDistanceItem1Clicked
void VETMMirrorLink_Main::OnBtnDropdownDistanceItem1Clicked() {
    m_cert = 0;
    // TODO(phase3i): persist cert selection via VMirrorLinkProxy::SetCertificate (0x000dd700) once ported.
    if (m_list) {
        if (IgdtButton* btn_cert = dynamic_cast<IgdtButton*>(m_list->GetItem(0))) {
            btn_cert->SetText(1, EtmMirrorLinkCertName(0));
        }
    }
    if (m_dropdown) {
        m_dropdown->SetActive(0);
        m_dropdown->ShowDropDown(false, 0, true);
    }
}

// 0x0036e52c VETMMirrorLink_Main::OnBtnDropdownDistanceItem2Clicked
void VETMMirrorLink_Main::OnBtnDropdownDistanceItem2Clicked() {
    m_cert = 1;
    // TODO(phase3i): persist cert selection via VMirrorLinkProxy::SetCertificate (0x000dd700) once ported.
    if (m_list) {
        if (IgdtButton* btn_cert = dynamic_cast<IgdtButton*>(m_list->GetItem(0))) {
            btn_cert->SetText(1, EtmMirrorLinkCertName(1));
        }
    }
    if (m_dropdown) {
        m_dropdown->SetActive(1);
        m_dropdown->ShowDropDown(false, 0, true);
    }
}

// 0x0036e760 VETMMirrorLink_Main::OnBtnDeviceLoceClicked
void VETMMirrorLink_Main::OnBtnDeviceLoceClicked(Item* item, int32_t x, int32_t y) {
    (void)item; (void)x; (void)y;
    if (!m_list) return;
    VSelectButtonCtrl* btn = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(1));
    if (!btn) return;
    // TODO(phase3i): forward to VMirrorLinkProxy::SetDeviceLock (0x000dd580) once ported.
    m_device_lock = m_device_lock ? 0 : 1;
    btn->SetSelectIndex(m_device_lock ? 1 : 0);
}

// 0x0036e880 VETMMirrorLink_Main::OnBtnScreenSaverClicked
void VETMMirrorLink_Main::OnBtnScreenSaverClicked(Item* item, int32_t x, int32_t y) {
    (void)item; (void)x; (void)y;
    if (!m_list) return;
    VSelectButtonCtrl* btn = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(2));
    if (!btn) return;
    // TODO(phase3i): forward to VMirrorLinkProxy::SetScreenSaver (0x000dd570) once ported.
    m_screen_saver = m_screen_saver ? 0 : 1;
    btn->SetSelectIndex(m_screen_saver ? 1 : 0);
}

// 0x0036e118 VETMMirrorLink_Main::IgdtKeyHandler
unsigned VETMMirrorLink_Main::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmMirrorLink, ev->code);
}
