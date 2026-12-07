// Stock source: display/page/tuner/vtunerstorepreset.cpp
#include "display/page/tuner/vtunerstorepreset.h"

#include <string.h>

#include <QtCore/QString>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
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

const char kFile[] = "display/page/tuner/vtunerstorepreset.cpp";
const uint8_t kScreen = 0xfd;
const uint8_t kScrStationList = 0xfb;
const uint8_t kGrpAmfm = 0x6f;
const uint8_t kItemStatus = 0x3d;

const uint32_t kTintRegion2Platform1 = 0xffc00010u;
const uint32_t kTintRegion2 = 0xff1e5affu;
const uint32_t kTintDefault = 0xffe6be00u;

const uint32_t kStrStoreTitle = 0x1a1b0;  // 'Store: "%1"'
const uint32_t kStrEmpty = 0x1aa5c;       // 'Empty'

const uint32_t kTintTags[] = {
    0x42106ae3, 0x42106ae5, 0x42106ae9, 0x42106aed, 0x42106af1, 0x42106aff, 0x42106b03,
    0x42106b07, 0x42106b0b, 0x42106b0f, 0x42106b1d, 0x42106b21, 0x42106b25, 0x42106b29,
    0x42106b2d, 0x42106b31, 0x42106b32, 0x42106b33, 0x42106b3d, 0x42106b3e, 0x42106b3f,
};

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

uint8_t BankFromBand(uint8_t band) {
    switch (band) {
    case 0:
    case 3:
        return 0;
    case 1:
    case 4:
        return 1;
    case 2:
    case 5:
        return 2;
    default:
        return 0;
    }
}

}  // namespace

// Stock 0x00178404 (IGDT screen 0xfd key handler; no decompile export).
unsigned VTunerStorePresetPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    if (key != 1) return 0;
    if (state == 4 || state == 6 || state == 8) {
        VDisplayProxy::Instance()->RemovePage(kScrStationList);
        VDisplayProxy::Instance()->RemovePage(kScreen);
    } else if (state == 9) {
        VTunerData::Instance()->SetSubPageFlag(0);
    }
    return 0;
}

// 0x0017847c VTunerStorePresetPage::VTunerStorePresetPage
VTunerStorePresetPage::VTunerStorePresetPage()
    : m_pPresets(0),
      m_flag_c4(0),
      m_back_btn(0),
      m_head_freq(0),
      m_auto_select_bank(0),
      m_need_update_text(0),
      m_bank(0) {
    memset(m_status, 0, sizeof(m_status));
    memset(m_presets, 0, sizeof(m_presets));

    uint32_t tint = kTintDefault;
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    if (region == 2) {
        tint = VPowerProxy::Instance()->GetPlatformType() == 1 ? kTintRegion2Platform1 : kTintRegion2;
    }
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kTintTags[i], tint);
    }

    VTunerData::StoreStationInfo store_info;
    VTunerData::Instance()->GetStoreStation(&store_info);

    ControlCreator::CreateComposite(this, kScreen, 0x40102fdb, 0, 0, 800, 0x1e0, 3);
    m_back_btn = ControlCreator::CreateButton(this, kScreen, 0x40103000, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_back_btn) {
        connect(m_back_btn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnBackClicked()));
    }
    ControlCreator::CreateComposite(this, kScreen, 0x40103006, 0, 0x3d, 800, 0xc, 1);

    m_head_freq = new IgdtTextItem(0xe20);
    if (!m_head_freq) {
        LogNull("m_head_freq", "VTunerStorePresetPage", 0xea);
    } else {
        AddChild(m_head_freq);
    }

    QString label;
    if (region == 2 && !store_info.ps.empty()) {
        label = QString::fromUtf8(store_info.ps.c_str());
    } else {
        label = QString::fromUtf8(store_info.freq.c_str());
    }

    m_pPresets = ControlCreator::CreateTunerPresetsBar(this, kScreen, 0x40102fdc, 0x40102ffe);
    if (!m_pPresets) {
        LogNull("m_pPresets", "VTunerStorePresetPage", 0x10b);
    } else {
        connect(m_pPresets, SIGNAL(SigBankIndexChanged(int32_t)), this, SLOT(OnBankIndexChanged(int32_t)));
        connect(m_pPresets, SIGNAL(SigPresetClicked(int32_t, int32_t, int32_t, int32_t)), this,
                SLOT(OnPresetClicked(int32_t, int32_t, int32_t, int32_t)));
        connect(m_pPresets, SIGNAL(SigPresetLongPress(int32_t)), this, SLOT(OnPresetLongPress(int32_t)));
        for (int i = 0; i < kTunerPresetSlots; ++i) {
            if (VCompositeTextCtrl* txt = m_pPresets->GetPresetText(2, i)) {
                txt->SetGlowIds(0x4210492c, 0x4210492d, 0x4210492e);
            }
            if (IgdtTextItem* num = m_pPresets->GetPresetNumber(2, i)) {
                num->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            }
        }
    }

    VTunerData::Instance()->GetStationInfo(m_status);
    VTunerData::Instance()->GetPresets(m_presets);
    m_need_update_text = 1;
    if (m_head_freq) {
        m_head_freq->SetTextArg(kStrStoreTitle, label);
    }
    m_auto_select_bank = 1;
}

// 0x00178e24 VTunerStorePresetPage::~VTunerStorePresetPage
VTunerStorePresetPage::~VTunerStorePresetPage() {}

// 0x001797e0 VTunerStorePresetPage::Start
void VTunerStorePresetPage::Start() {
    VBasePage::Start();
    if (m_status[kAmfmStatusBand] < 6) {
        m_bank = BankFromBand(m_status[kAmfmStatusBand]);
    }
    UpdatePresetData();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    m_need_update_text = 0;
    if (!m_pPresets) {
        LogNull("m_pPresets", "Start", 0x182);
    } else {
        for (int i = 0; i < kTunerPresetSlots; ++i) {
            VCompositeTextCtrl* txt = m_pPresets->GetPresetText(2, i);
            if (!txt) {
                LogNull("pTextCtrl", "Start", 0x189);
            } else {
                txt->ShowGlow(false);
            }
            IgdtTextItem* num = m_pPresets->GetPresetNumber(2, i);
            if (!num) {
                LogNull("pTextItem", "Start", 399);
            } else {
                num->ShowGlow(false);
            }
        }
    }
    VTunerData::Instance()->SetSubPageFlag(1);
}

// 0x00178ea8 VTunerStorePresetPage::Stop
void VTunerStorePresetPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0017978c VTunerStorePresetPage::OnReceiveMsg
void VTunerStorePresetPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    VBasePage::OnReceiveMsg(msg);
    if (msg.type != kDisplayMsgVmf || msg.grp != kGrpAmfm || msg.sub != 0 || msg.len < 3) {
        return;
    }
    if (msg.data[0] == kItemStatus) {
        UpdatePresetData();
    }
}

// 0x00179444 VTunerStorePresetPage::UpdatePresetData
void VTunerStorePresetPage::UpdatePresetData() {
    if (!m_pPresets) {
        LogNull("m_pPresets", "UpdatePresetData", 0x260);
        return;
    }
    const uint8_t band = m_status[kAmfmStatusBand];
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    int first_empty_bank = 3;
    for (int i = 0; i < kTunerPresetSlots; ++i) {
        const uint16_t freq = TunerPresetFreq(m_presets, band, i);
        char text[16];
        if (!FormatTunerPresetText(band, freq, lang, text)) {
            if (m_need_update_text != 0) {
                m_pPresets->SetText(i, kStrEmpty);
            }
            if (m_auto_select_bank != 0 && first_empty_bank == 3) {
                first_empty_bank = i / 5;
            }
        } else {
            if (m_need_update_text != 0) {
                m_pPresets->SetText(i, text, 0);
            }
        }
    }
    if (m_auto_select_bank == 0) {
        m_pPresets->SetTunerIndex(static_cast<int32_t>(m_bank % 3));
    } else {
        m_pPresets->SetTunerIndex(first_empty_bank == 3 ? 0 : first_empty_bank);
    }
}

// 0x00179a04 VTunerStorePresetPage::OnBankIndexChanged
void VTunerStorePresetPage::OnBankIndexChanged(int32_t bank) {
    m_auto_select_bank = 0;
    m_bank = static_cast<uint8_t>(bank);
    UpdatePresetData();
}

// 0x00179a14 VTunerStorePresetPage::OnPresetClicked
void VTunerStorePresetPage::OnPresetClicked(int32_t index, int32_t, int32_t, int32_t type) {
    if (index < 0 || type != 0) {
        return;
    }
    VAudioProxy::Instance()->onSetBeepCmd();
    VAMFMProxy::Instance()->OnPrestSetOpera(static_cast<char>(index));
    VAMFMProxy::Instance()->OnBandModeOpera(index / 5 + 1);
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x00179a74 VTunerStorePresetPage::OnPresetLongPress
void VTunerStorePresetPage::OnPresetLongPress(int32_t index) {
    if (index < 0) {
        return;
    }
    VAudioProxy::Instance()->onSetBeepCmd();
    VAMFMProxy::Instance()->OnPrestSetOpera(static_cast<char>(index));
    VAMFMProxy::Instance()->OnBandModeOpera(index / 5 + 1);
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x00179ac8 VTunerStorePresetPage::OnBtnBackClicked
void VTunerStorePresetPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// Stock 0x00179adc (vtable slot 0x118; no decompile export).
void VTunerStorePresetPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) {
        OnBtnBackClicked();
    }
}
