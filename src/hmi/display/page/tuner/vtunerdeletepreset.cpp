// Stock source: display/page/tuner/vtunerdeletepreset.cpp
#include "display/page/tuner/vtunerdeletepreset.h"

#include <string.h>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vcompositetextctrl.h"
#include "display/controls/controlparts/vtunerpresetsbar.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/tuner/tuner_format.h"
#include "display/page/tuner/vtunerdata.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::VCompositeTextCtrl;

namespace {

const char kFile[] = "display/page/tuner/vtunerdeletepreset.cpp";
const uint8_t kScreen = 0xf8;
const uint8_t kScrTunerSetup = 0xfa;
const uint8_t kGrpAmfm = 0x6f;
const uint8_t kItemStatus = 0x3d;
const uint8_t kItemPresets = 0x3f;

const uint32_t kBranchConfirmPopup = 0x1000ff9;
const unsigned kTextTitle = 0xccf;

const uint32_t kTintRegion2Platform1 = 0xffc00010u;
const uint32_t kTintRegion2 = 0xff1e5affu;
const uint32_t kTintDefault = 0xffe6be00u;

const uint32_t kStrDelAllBtn = 0x1a8c9;       // 'All'
const uint32_t kStrFmTitle = 0x1a867;         // 'FM presets list'
const uint32_t kStrAmTitle = 0x1a805;         // 'AM presets list'
const uint32_t kStrEmpShort = 0x1a673;        // 'Emp.'
const uint32_t kStrConfirmDelete = 0x1a5c8;   // 'Delete'
const uint32_t kStrConfirmCancel = 0x1a5dc;   // 'Cancel'
const uint32_t kStrAskDelAll1 = 0x1a35a;      // 'Do you want to delete all stored presets?'
const uint32_t kStrAskDelAll2 = 0x1a3f3;
const uint32_t kStrAskDelOne1 = 0x1a5eb;      // 'Do you want to delete the stored preset?'
const uint32_t kStrAskDelOne2 = 0x1a644;

const uint32_t kTintTags[] = {
    0x42106677, 0x42106678, 0x42106679, 0x4210666b, 0x4210666c, 0x4210666d,
};

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

int BankFromBand(uint8_t band) {
    int b = TunerBandIsFm(band) ? 3 : 0;
    if (band == 1 || band == 4) {
        b += 1;
    } else if (band == 2 || band == 5) {
        b += 2;
    }
    return b % 3;
}

}  // namespace

// 0x00179b1c VTunerDeletePresetPage::IgdtKeyHandler
// Name is ours.
unsigned VTunerDeletePresetPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    if (key != 1) return 0;
    if (state == 4) {
        VDisplayProxy::Instance()->RemovePage(kScrTunerSetup);
        VDisplayProxy::Instance()->RemovePage(kScreen);
    } else if (state == 6 || state == 8) {
        VDisplayProxy::Instance()->RemovePage(kScreen);
    }
    return 0;
}

// 0x0017a8dc VTunerDeletePresetPage::VTunerDeletePresetPage
VTunerDeletePresetPage::VTunerDeletePresetPage()
    : m_popup_shown(0),
      m_del_mode(2),
      m_pPresets(0),
      m_back_button(0),
      m_del_all_btn(0),
      m_pop_bg(0),
      m_pop_line(0),
      m_btn_cancel(0),
      m_btn_delete(0),
      m_pop_txt1(0),
      m_pop_txt2(0),
      m_del_idx(0) {
    memset(m_presets, 0, sizeof(m_presets));
    memset(m_status, 0, sizeof(m_status));

    ControlCreator::CreateComposite(this, kScreen, 0x40102d5c, 0, 0, 800, 0x1e0, 3);

    m_back_button = ControlCreator::CreateButton(this, kScreen, 0x40102d80, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (!m_back_button) {
        LogNull("m_back_button", "VTunerDeletePresetPage", 0x85);
    } else {
        connect(m_back_button, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnBackClicked()));
    }

    m_del_all_btn = ControlCreator::CreateButton(this, kScreen, 0x40102d87, 0x1d5, 1, 0xfa, 0x3d, 1);
    if (!m_del_all_btn) {
        LogNull("mDelAllBtn", "VTunerDeletePresetPage", 0x8f);
    } else {
        m_del_all_btn->SetText(0, kStrDelAllBtn);
        if (IgdtTextItem* t = m_del_all_btn->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_del_all_btn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnDelAllClicked()));
    }

    uint32_t tint = kTintDefault;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        tint = VPowerProxy::Instance()->GetPlatformType() == 1 ? kTintRegion2Platform1 : kTintRegion2;
    }
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kTintTags[i], tint);
    }

    ControlCreator::CreateComposite(this, kScreen, 0x40102d86, 0, 0x3d, 800, 0xc, 1);

    m_pPresets = ControlCreator::CreateTunerPresetsBar(this, kScreen, 0x40102d5d, 0x40102d7e);
    if (!m_pPresets) {
        LogNull("m_pPresets", "VTunerDeletePresetPage", 0xbe);
    } else {
        for (int i = 0; i < kTunerPresetSlots; ++i) {
            if (IgdtTextItem* num = m_pPresets->GetPresetNumber(2, i)) {
                num->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            }
            if (VCompositeTextCtrl* txt = m_pPresets->GetPresetText(2, i)) {
                txt->SetGlowIds(0x4210492c, 0x4210492d, 0x4210492e);
            }
        }
        connect(m_pPresets, SIGNAL(SigBankIndexChanged(int32_t)), this, SLOT(OnBankIndexChanged(int32_t)));
        connect(m_pPresets, SIGNAL(SigPresetClicked(int32_t, int32_t, int32_t, int32_t)), this,
                SLOT(OnPresetClicked(int32_t, int32_t, int32_t, int32_t)));
    }

    m_pop_bg = ControlCreator::CreateComposite(this, kScreen, 0x40102d8d, 0, 0, 800, 0xbc, 3);
    m_pop_line = ControlCreator::CreateComposite(this, kScreen, 0x40102d8e, 0x4e, 0x3c, 0x283, 3, 1);
    m_btn_delete = ControlCreator::CreateButton(this, kScreen, 0x40102d95, 400, 0x39, 0x149, 0x45, 1);
    m_btn_cancel = ControlCreator::CreateButton(this, kScreen, 0x40102d8f, 0x47, 0x39, 0x149, 0x45, 1);

    if (!m_btn_delete) {
        LogNull("mBtnDelete", "VTunerDeletePresetPage", 0xda);
    } else {
        m_btn_delete->SetText(0, kStrConfirmDelete);
        if (IgdtTextItem* t = m_btn_delete->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_btn_delete, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnDelClicked()));
    }

    if (!m_btn_cancel) {
        LogNull("mBtnCancel", "VTunerDeletePresetPage", 0xe5);
    } else {
        m_btn_cancel->SetText(0, kStrConfirmCancel);
        if (IgdtTextItem* t = m_btn_cancel->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_btn_cancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnCancelClicked()));
    }

    m_pop_txt1 = new IgdtTextItem(0xcd1);
    m_pop_txt2 = new IgdtTextItem(0xcd2);
    if (!m_pop_txt1) {
        LogNull("mPopTxtLine1", "VTunerDeletePresetPage", 0xf3);
    } else {
        AddChild(m_pop_txt1);
    }
    if (!m_pop_txt2) {
        LogNull("mPopTxtLine2", "VTunerDeletePresetPage", 0xf8);
    } else {
        AddChild(m_pop_txt2);
    }

    VTunerData::Instance()->GetStationInfo(m_status);
    VTunerData::Instance()->GetPresets(m_presets);
    hmi_wrapper_igdt_set_text_id(kTextTitle,
                                 TunerBandIsFm(m_status[kAmfmStatusBand]) ? kStrFmTitle : kStrAmTitle);
    UpdatePresetData();
    ShowConfirmPopup(false, 2);
}

// 0x00179b98 VTunerDeletePresetPage::~VTunerDeletePresetPage
VTunerDeletePresetPage::~VTunerDeletePresetPage() {}

// 0x00179c1c VTunerDeletePresetPage::Start
void VTunerDeletePresetPage::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// Stock 0x00179c3c (vtable slot 0x9c; no decompile export).
void VTunerDeletePresetPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// Stock 0x0017a584 (no decompile export).
void VTunerDeletePresetPage::UpdateBankIndex() {
    if (m_pPresets) {
        m_pPresets->SetTunerIndex(BankFromBand(m_status[kAmfmStatusBand]));
    }
}

// 0x0017a1d8 VTunerDeletePresetPage::UpdatePresetData
void VTunerDeletePresetPage::UpdatePresetData() {
    UpdateBankIndex();
    bool all_empty = true;
    if (!m_pPresets) {
        LogNull("m_pPresets", "UpdatePresetData", 0x1aa);
    } else {
        const uint8_t band = m_status[kAmfmStatusBand];
        const int lang = VDisplayProxy::Instance()->GetLanguage();
        for (int i = 0; i < kTunerPresetSlots; ++i) {
            const uint16_t freq = TunerPresetFreq(m_presets, band, i);
            char text[16];
            if (!FormatTunerPresetText(band, freq, lang, text)) {
                m_pPresets->SetText(i, kStrEmpShort);
                m_pPresets->SetStatus(i, 2);
            } else {
                m_pPresets->SetText(i, text, 0);
                m_pPresets->SetStatus(i, 0);
                all_empty = false;
            }
        }
    }
    if (!m_del_all_btn) {
        LogNull("mDelAllBtn", "UpdatePresetData", 0x1ca);
    } else {
        m_del_all_btn->SetState(all_empty ? 2 : 0);
    }
}

// Stock 0x0017a5e4 (vtable slot 0x100; no decompile export).
void VTunerDeletePresetPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgVmf || msg.grp != kGrpAmfm || msg.sub != 0 || msg.len < 3) {
        return;
    }
    const uint8_t item = msg.data[0];
    if (item == kItemPresets && msg.len >= 3 + kAmfmPresetsLen) {
        memcpy(m_presets, msg.data + 1, kAmfmPresetsLen);
        UpdatePresetData();
        UpdateBankIndex();
    } else if (item == kItemStatus && msg.len >= 3 + kAmfmStatusLen) {
        memcpy(m_status, msg.data + 1, kAmfmStatusLen);
        UpdateBankIndex();
    }
}

// 0x0017a69c VTunerDeletePresetPage::ShowConfirmPopup
// Name is ours.
void VTunerDeletePresetPage::ShowConfirmPopup(bool show, int mode) {
    m_popup_shown = show ? 1 : 0;
    if (!show) {
        if (m_pPresets) m_pPresets->setTouchDisable(false);
        m_del_mode = 2;
        hmi_wrapper_igdt_set_branch(kBranchConfirmPopup, 0);
        return;
    }
    if (m_pPresets) m_pPresets->setTouchDisable(true);
    m_del_mode = mode;
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    const bool two_line = (lang != 0 && lang != 1);
    const uint32_t s1 = (mode == 0) ? kStrAskDelAll1 : kStrAskDelOne1;
    const uint32_t s2 = (mode == 0) ? kStrAskDelAll2 : kStrAskDelOne2;
    if (m_pop_txt1) m_pop_txt1->SetText(s1);
    if (two_line) {
        if (m_pop_txt2) m_pop_txt2->SetText(s2);
        if (m_pop_bg) m_pop_bg->SetSize(800, 0xe4);
        if (m_pop_line) m_pop_line->SetY(100);
        if (m_btn_delete) m_btn_delete->SetY(0x61);
        if (m_btn_cancel) m_btn_cancel->SetY(0x61);
    } else {
        if (m_pop_bg) m_pop_bg->SetSize(800, 0xbc);
        if (m_pop_line) m_pop_line->SetY(0x3c);
        if (m_btn_delete) m_btn_delete->SetY(0x39);
        if (m_btn_cancel) m_btn_cancel->SetY(0x39);
    }
    hmi_wrapper_igdt_set_branch(kBranchConfirmPopup, 1);
}

// 0x0017a66c VTunerDeletePresetPage::OnBankIndexChanged
void VTunerDeletePresetPage::OnBankIndexChanged(int32_t bank) {
    VAMFMProxy::Instance()->OnBandModeOpera(bank + 1);
}

// 0x0017a688 VTunerDeletePresetPage::OnBtnBackClicked
void VTunerDeletePresetPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x0017a89c VTunerDeletePresetPage::OnBtnDelAllClicked
void VTunerDeletePresetPage::OnBtnDelAllClicked() {
    if (m_del_mode == 1) return;
    ShowConfirmPopup(true, 0);
}

// 0x0017a8b4 VTunerDeletePresetPage::OnPresetClicked
void VTunerDeletePresetPage::OnPresetClicked(int32_t index, int32_t, int32_t, int32_t) {
    if (m_del_mode == 0 || index < 0) return;
    m_del_idx = index;
    ShowConfirmPopup(true, 1);
}

// 0x0017b320 VTunerDeletePresetPage::OnBtnDelClicked
void VTunerDeletePresetPage::OnBtnDelClicked() {
    if (m_del_mode == 0) {
        VAMFMProxy::Instance()->OnDeletePresetAllOpera();
        ShowConfirmPopup(false, 2);
    } else if (m_del_mode == 1) {
        VAMFMProxy::Instance()->OnDeletePresetOpera(static_cast<char>(m_del_idx));
        ShowConfirmPopup(false, 2);
    }
}

// 0x0017b378 VTunerDeletePresetPage::OnBtnCancelClicked
void VTunerDeletePresetPage::OnBtnCancelClicked() {
    ShowConfirmPopup(false, 2);
}

// Stock 0x0017b384 (vtable slot 0x118; no decompile export).
void VTunerDeletePresetPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) {
        OnBtnBackClicked();
    }
}
