// Stock source: display/page/car/vcarstartstop.cpp
#include "display/page/car/vcarstartstop.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarStartStop = 0x19;

void SetRowTwoLines(VSelectButtonCtrl* row, uint32_t line1, uint32_t line2, int icon_idx) {
    if (!row) return;
    if (IgdtTextItem* t0 = row->GetTextItem(0)) {
        t0->SetY(line2 != 0 ? 0 : 0x10);
    }
    row->SetText(0, line1);
    if (line2 != 0) row->SetText(1, line2);
    else row->SetText(1, "");
    row->SetSelectIndex(icon_idx);
}

} // namespace

// 0x00374184 VCarStartStop::VCarStartStop
VCarStartStop::VCarStartStop()
    : m_static_list(0),
      m_btn_back(0),
      m_footer_line(0),
      m_opt_78(1),
      m_opt_7d(1),
      m_opt_7e(1),
      m_opt_7f(1) {
    for (int i = 0; i < 3; ++i) m_rows[i] = 0;

    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    hmi_wrapper_igdt_set_color(0x421015d4, accent);
    hmi_wrapper_igdt_set_color(0x421015d5, accent);
    hmi_wrapper_igdt_set_color(0x421015d6, accent);

    ControlCreator::CreateCompositeBackground(this, kScrCarStartStop, 0x40100ad5, 0, 0, 800, 0x1e0, 3);
    ControlCreator::CreateCompositeBackground(this, kScrCarStartStop, 0x40100ae4, 0, 0x3f, 800, 0x14a, 3);
    ControlCreator::CreateCompositeBackground(this, kScrCarStartStop, 0x40100aeb, 0, 0x3d, 800, 0x0c, 1);
    hmi_wrapper_igdt_set_text_id(0x264, 0x5d71);

    m_btn_back = ControlCreator::CreateButton(this, kScrCarStartStop, 0x40100ae5, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_btn_back) {
        connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    }

    m_rows[0] = ControlCreator::CreateSelectButton(kScrCarStartStop, 0x40100ad7, 0x16, 0x41, 0x2f4, 0x55, 0);
    m_rows[1] = ControlCreator::CreateSelectButton(kScrCarStartStop, 0x40100adb, 0x16, 0x93, 0x2f4, 0x55, 0);
    m_rows[2] = ControlCreator::CreateSelectButton(kScrCarStartStop, 0x40100adf, 0x16, 0xe5, 0x2f4, 0x55, 0);

    m_footer_line = ControlCreator::CreateCompositeBackground(this, kScrCarStartStop, 0x40100aec, 0, 0x17f, 800, 0x0c, 1);
    if (m_footer_line) m_footer_line->SetVisibility(false);

    ItemContainer items;
    for (int i = 0; i < 3; ++i) {
        if (m_rows[i]) items.push_back(m_rows[i]);
    }
    m_static_list = new StaticList(0x16, 0x41, 0x2f4, 0x14a, items, 0, 0x40100ad6, 0x40100ae4, 0x55, -3);
    AddChild(m_static_list);
    for (int i = 0; i < 3; ++i) m_static_list->RemoveItem(i, false);

    VBAPProxy::Instance()->RequestStartStopStopReasons();
    VBAPProxy::Instance()->RequestStartStopRestartReasons();
    UpdateFsgOptions();
    UpdateRestartReason();
    UpdateStartStopState();
}

VCarStartStop::~VCarStartStop() {}

void VCarStartStop::Start() {
    UpdateFsgOptions();
    UpdateRestartReason();
    UpdateStartStopState();
    VBasePage::Start();
}

void VCarStartStop::Resume() {
    VBasePage::Resume();
    UpdateFsgOptions();
    UpdateRestartReason();
    UpdateStartStopState();
}

// 0x00370ccc VCarStartStop::UpdateFsgOptions
void VCarStartStop::UpdateFsgOptions() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_opt_78 = car.fsg[0x78].status;
    m_opt_7d = car.fsg[0x7d].status;
    m_opt_7e = car.fsg[0x7e].status;
    m_opt_7f = car.fsg[0x7f].status;
}

// 0x00370d3c VCarStartStop::SetRestartReason
void VCarStartStop::ApplyRestartReasonText(uint8_t reason) {
    hmi_wrapper_igdt_set_text_utf8(0x263, "");
    hmi_wrapper_igdt_set_y(0x45100296, 0x19a);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    uint32_t l1 = 0, l2 = 0;
    switch (reason) {
    case 0x2a: l1 = 0x7962; break;
    case 0x2b: l1 = 0x81d8; if (lang != 1 && lang != 3) l2 = 0x8282; break;
    case 0x2c: l1 = 0x82cc; if (lang != 1 && lang != 4) l2 = 0x8342; break;
    case 0x2d: l1 = 0x838c; break;
    case 0x2e: l1 = 0x8461; if (lang != 1 && lang != 3) l2 = 0x8515; break;
    case 0x2f: l1 = 0x854c; if (lang != 1) l2 = 0x85d2; break;
    case 0x30: l1 = 0x8638; if (lang != 1) l2 = 0x86e3; break;
    case 0x31: l1 = 0x8734; if (lang != 0) l2 = 0x87d0; break;
    case 0x32: l1 = 0x884d; if (lang == 2 || lang == 3) l2 = 0x88b4; break;
    case 0x33: l1 = 0x7a3b; if (lang != 1) l2 = 0x7ab4; break;
    case 0x34: l1 = 0x7b1a; if (lang == 2 || lang == 3 || lang == 4) l2 = 0x7b79; break;
    case 0x35: l1 = 0x7bbb; if (lang == 2 || lang == 4) l2 = 0x7c4a; break;
    case 0x36: l1 = 0x7c96; if (lang != 1) l2 = 0x7cda; break;
    case 0x37: l1 = 0x7d6d; if (lang == 0 || lang == 2 || lang == 4) l2 = 0x7dd5; break;
    default: break;
    }
    if (l1 != 0) hmi_wrapper_igdt_set_text_id(0x262, l1);
    if (l2 != 0) {
        hmi_wrapper_igdt_set_y(0x45100296, 0x18a);
        hmi_wrapper_igdt_set_y(0x45100297, 0x1ab);
        hmi_wrapper_igdt_set_text_id(0x263, l2);
    }
}

// 0x00371624 VCarStartStop::UpdateRestartReason
void VCarStartStop::UpdateRestartReason() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_opt_7e == 0 || car.ssRestartCount == 0) {
        if (m_footer_line) m_footer_line->SetVisibility(false);
        hmi_wrapper_igdt_set_text_utf8(0x262, "");
        hmi_wrapper_igdt_set_text_utf8(0x263, "");
        hmi_wrapper_igdt_set_y(0x45100296, 0x18a);
        hmi_wrapper_igdt_set_y(0x45100297, 0x1ab);
    } else {
        if (m_footer_line) m_footer_line->SetVisibility(true);
        ApplyRestartReasonText(car.ssRestartReason);
    }
}

// 0x00372d24 VCarStartStop::GetStartStopState
void VCarStartStop::ApplyStartStopStatus(uint8_t state) {
    if (!m_rows[0]) return;
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    switch (state) {
    case 0: SetRowTwoLines(m_rows[0], 0x88ef, 0, 0); break;
    case 1: SetRowTwoLines(m_rows[0], 0x8989, 0, 0); break;
    case 2: SetRowTwoLines(m_rows[0], 0x8a25, 0, 0); break;
    case 3: SetRowTwoLines(m_rows[0], 0x8ab0, lang == 1 ? 0 : 0x8b8f, 3); break;
    case 4: SetRowTwoLines(m_rows[0], 0x8c0b, lang == 2 ? 0x8ca5 : 0, 3); break;
    case 5: SetRowTwoLines(m_rows[0], 0x8cc3, lang == 2 ? 0x8d52 : 0, 3); break;
    case 6: SetRowTwoLines(m_rows[0], 0x8d6a, 0, 3); break;
    case 7: SetRowTwoLines(m_rows[0], 0x8d79, 0, 1); break;
    case 8: SetRowTwoLines(m_rows[0], 0x8e01, 0, 1); break;
    case 9: SetRowTwoLines(m_rows[0], 0x1fd55, 0, 0); break;
    default: SetRowTwoLines(m_rows[0], 0x88ef, 0, 0); break;
    }
}

// 0x0037185c VCarStartStop::GetStopProhibitReasons
// 0x003738c4 VCarStartStop::GetRestartVetoReasons
void VCarStartStop::ApplyReasonRow(int row, uint8_t reason, bool veto) {
    if (row < 0 || row >= 3 || !m_rows[row]) return;
    if (veto) {
        switch (reason) {
        case 0x22: SetRowTwoLines(m_rows[row], 0x5dfc, 0, 1); return;
        case 0x23: SetRowTwoLines(m_rows[row], 0x648e, 0, 0); return;
        case 0x24: SetRowTwoLines(m_rows[row], 0x6c67, 0, 3); return;
        case 0x25: SetRowTwoLines(m_rows[row], 0x7420, 0, 3); return;
        case 0x26: SetRowTwoLines(m_rows[row], 0x76cd, 0, 3); return;
        case 0x27: SetRowTwoLines(m_rows[row], 0x76dc, 0, 1); return;
        case 0x28: SetRowTwoLines(m_rows[row], 0x777d, 0, 1); return;
        default: break;
        }
    }
    switch (reason) {
    case 0x10: SetRowTwoLines(m_rows[row], 0x6a12, 0, 3); break;
    case 0x11: SetRowTwoLines(m_rows[row], 0x6ab3, 0, 3); break;
    case 0x12: SetRowTwoLines(m_rows[row], 0x6b9c, 0, 3); break;
    case 0x13: SetRowTwoLines(m_rows[row], 0x6bab, 0, 3); break;
    case 0x14: SetRowTwoLines(m_rows[row], 0x6cf8, 0, 3); break;
    case 0x15: SetRowTwoLines(m_rows[row], 0x6db6, 0, 3); break;
    case 0x16: SetRowTwoLines(m_rows[row], 0x6eb9, 0, 3); break;
    case 0x17: SetRowTwoLines(m_rows[row], 0x6ecf, 0, 3); break;
    case 0x18: SetRowTwoLines(m_rows[row], 0x6fa6, 0, 3); break;
    default: SetRowTwoLines(m_rows[row], 0x88ef, 0, 0); break;
    }
}

void VCarStartStop::UpdateStopProhibitReasons() {
    if (!m_static_list) return;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_opt_7d == 0 || car.ssReasonCount == 0) {
        UpdateStartStopState();
        return;
    }
    const int n = car.ssReasonCount > 3 ? 3 : static_cast<int>(car.ssReasonCount);
    for (int i = 0; i < 3; ++i) {
        if (i < n) {
            m_static_list->RestoreItem(i, false);
            ApplyReasonRow(i, car.ssReasons[i], false);
        } else {
            m_static_list->RemoveItem(i, false);
        }
    }
    m_static_list->UpdateList();
}

// 0x00373e5c VCarStartStop::UpdateRestartVetoReasons
void VCarStartStop::UpdateRestartVetoReasons() {
    if (!m_static_list) return;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_opt_7f == 0) {
        for (int i = 0; i < 3; ++i) m_static_list->RemoveItem(i, false);
        m_static_list->UpdateList();
        return;
    }
    if (car.ssProhibitCount == 0) {
        for (int i = 0; i < 3; ++i) m_static_list->RemoveItem(i, false);
        UpdateStartStopState();
        return;
    }
    const int n = car.ssProhibitCount > 3 ? 3 : static_cast<int>(car.ssProhibitCount);
    for (int i = 0; i < 3; ++i) {
        if (i < n) {
            m_static_list->RestoreItem(i, false);
            ApplyReasonRow(i, car.ssProhibitReasons[i], true);
        } else {
            m_static_list->RemoveItem(i, false);
        }
    }
    m_static_list->UpdateList();
}

// 0x00373494 VCarStartStop::UpdateStartStopState
void VCarStartStop::UpdateStartStopState() {
    if (!m_static_list) return;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_opt_78 == 0) {
        for (int i = 0; i < 3; ++i) m_static_list->RestoreItem(i, false);
        m_static_list->UpdateList();
        return;
    }
    if (car.ssReasonCount == 0 && car.ssProhibitCount == 0) {
        m_static_list->RestoreItem(0, false);
        m_static_list->RemoveItem(1, false);
        m_static_list->RemoveItem(2, false);
        ApplyStartStopStatus(car.ssState);
    } else if (car.ssReasonCount != 0) {
        UpdateStopProhibitReasons();
        return;
    } else {
        UpdateRestartVetoReasons();
        return;
    }
    m_static_list->UpdateList();
}

void VCarStartStop::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarStartStop);
}

void VCarStartStop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 3) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x0a) {
            UpdateFsgOptions();
            UpdateRestartReason();
            UpdateStartStopState();
        } else if (sel == 0x9d) {
            UpdateStartStopState();
        } else if (sel == 0xa2) {
            UpdateStopProhibitReasons();
        } else if (sel == 0xa3) {
            UpdateRestartReason();
        } else if (sel == 0xa4) {
            UpdateRestartVetoReasons();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}

unsigned VCarStartStop::IgdtKeyHandler(const IgdtKeyEvent*) {
    return 0;
}
