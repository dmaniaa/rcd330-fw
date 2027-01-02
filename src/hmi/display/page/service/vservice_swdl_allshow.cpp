// Stock source: display/page/service/vservice_swdl_allshow.cpp
#include "display/page/service/vservice_swdl_allshow.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"

#include <string.h>

#include <QtCore/QString>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/service/vserviceproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/service/vservice_data.h"
#include "display/page/sound/vsoundsetupdata.h"
#include "display/vdisplaytask.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrSwdlAllShow = 0xe2;

QString ReadBoundedRelease(uint8_t slot) {
    uint8_t buf[101];
    memset(buf, 0, sizeof(buf));
    const uint8_t n = VServiceData::Instance()->GetReleasePkg(slot, buf);
    const uint8_t safe_n = n > 100 ? 100 : n;
    buf[safe_n] = '\0';
    return QString::fromUtf8(reinterpret_cast<const char*>(buf), safe_n);
}

QString ReadBoundedDetail() {
    uint8_t buf[100];
    memset(buf, 0, sizeof(buf));
    const uint8_t n = VServiceData::Instance()->GetSwdlDetail(buf);
    const uint8_t safe_n = n > 99 ? 99 : n;
    buf[safe_n] = '\0';
    return QString::fromUtf8(reinterpret_cast<const char*>(buf), safe_n);
}

IgdtButton* CreateActionButton(VService_SWDLAllShowPage* self, uint32_t tag, int32_t x, int32_t w) {
    IgdtButton* btn = ControlCreator::CreateButton(self, kScrSwdlAllShow, tag, x, 0x193, w, 0x47, 1);
    if (btn) {
        btn->SetText(0, "");
        btn->SetVisibility(false);
        btn->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btn->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
    }
    return btn;
}

void SetLine(IgdtTextItem* item, uint32_t str_id, int32_t y) {
    if (!item) return;
    item->SetText(str_id);
    item->SetY(y);
}

} // namespace

// 0x001e97e8 VService_SWDLAllShowPage::VService_SWDLAllShowPage
VService_SWDLAllShowPage::VService_SWDLAllShowPage()
    : m_type(0),
      m_input_title_type(0),
      m_waiting_active(false),
      m_headline_divider(0),
      m_content_bg(0),
      m_btn_back(0),
      m_text_headline(0),
      m_1btn(0),
      m_2btn_left(0),
      m_2btn_right(0),
      m_waiting(0),
      m_text_loading(0),
      m_text_loading2(0) {
    SetScreenId(kScrSwdlAllShow);
    for (int i = 0; i < 9; ++i) m_text_content[i] = 0;

    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42105737, 3, tint);
    TintSoundItems(0x42103e35, 12, tint);

    m_type = VServiceData::Instance()->GetDownloadTextType();

    m_headline_divider =
        ControlCreator::CreateComposite(this, kScrSwdlAllShow, 0x401025fa, 0, 0x3d, 800, 0x0c, 1);
    if (m_headline_divider) m_headline_divider->SetSize(800, 0x0c);

    m_text_headline = new IgdtTextItem(0xa6d);
    m_text_headline->SetText("", 0);
    AddChild(m_text_headline);

    m_btn_back = ControlCreator::CreateButton(this, kScrSwdlAllShow, 0x401025f4, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_btn_back) {
        connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBackClicked()));
    }

    m_waiting = new VLoadingCtrl(0x0c, 1000, 0x40102609, 0x3000ed5);
    m_waiting->SetActive(false);
    AddChild(m_waiting);
    if (m_type < 2) {
        m_waiting_active = true;
        m_waiting->SetActive(true);
    }

    m_content_bg = ControlCreator::CreateComposite(this, kScrSwdlAllShow, 0x401025fb, 2, 0x83, 0x31e, 0x15b, 3);
    if (m_content_bg) m_content_bg->SetSize(0x31e, 0x19f);

    m_1btn = CreateActionButton(this, 0x4010260a, 0x16, 0x2f6);
    if (m_1btn) {
        connect(m_1btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(On1BtnClicked()));
    }
    m_2btn_left = CreateActionButton(this, 0x4010260f, 0x16, 0x17b);
    if (m_2btn_left) {
        connect(m_2btn_left, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(On2BtnLeftClicked()));
    }
    m_2btn_right = CreateActionButton(this, 0x40102614, 0x191, 0x17b);
    if (m_2btn_right) {
        connect(m_2btn_right, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(On2BtnRightClicked()));
    }

    for (int i = 0; i < 9; ++i) {
        m_text_content[i] = ControlCreator::CreateText(this, kScrSwdlAllShow, 0x401025fd + i);
        if (m_text_content[i]) {
            m_text_content[i]->SetText("", 0);
            m_text_content[i]->SetColor(0xff1a1a1a);
        }
    }
    m_text_loading = ControlCreator::CreateText(this, kScrSwdlAllShow, 0x40102606);
    if (m_text_loading) {
        m_text_loading->SetText("", 0);
        m_text_loading->SetColor(0xff1a1a1a);
    }
    m_text_loading2 = ControlCreator::CreateText(this, kScrSwdlAllShow, 0x40102607);
    if (m_text_loading2) {
        m_text_loading2->SetText("", 0);
        m_text_loading2->SetColor(0xff1a1a1a);
    }
}

VService_SWDLAllShowPage::~VService_SWDLAllShowPage() {}

// 0x001eab7c VService_SWDLAllShowPage::DisplayTitle
void VService_SWDLAllShowPage::DisplayTitle(uint32_t type) {
    if (!m_text_headline) return;
    switch (type) {
    case 0:
    case 2:
    case 0x0b:
        if (m_content_bg) m_content_bg->SetSize(0x31e, 0x19f);
        m_text_headline->SetTextArg(0x17dbc, ReadBoundedRelease(0));
        break;
    case 1:
    case 3:
    case 0x0c:
        m_text_headline->SetTextArg(0x17dbc, ReadBoundedRelease(1));
        break;
    case 4:
        m_text_headline->SetText(0x171fa);
        break;
    case 5:
        m_text_headline->SetText(0x16d88);
        break;
    case 6:
    case 7:
    case 9:
    case 10:
        m_text_headline->SetText(0x1720e);
        break;
    case 8:
        m_text_headline->SetText(0x181d8);
        break;
    case 0x0d:
        m_text_headline->SetText(0x1ace9);
        break;
    default:
        break;
    }
}

// 0x001eadac VService_SWDLAllShowPage::DisplayBackButton
void VService_SWDLAllShowPage::DisplayBackButton(uint32_t type) {
    if (!m_btn_back) return;
    if (type <= 7) m_btn_back->SetVisibility(true);
    else if (type <= 0x0d) m_btn_back->SetVisibility(false);
}

// 0x001ec1fc VService_SWDLAllShowPage::DisplayContents
void VService_SWDLAllShowPage::DisplayContents(uint32_t type) {
    DisplayTitle(type);
    DisplayBackButton(type);
    if (m_1btn) m_1btn->SetVisibility(false);
    if (m_2btn_left) m_2btn_left->SetVisibility(false);
    if (m_2btn_right) m_2btn_right->SetVisibility(false);
    if (m_waiting) m_waiting->SetActive(false);
    for (int i = 0; i < 9; ++i) {
        if (m_text_content[i]) m_text_content[i]->SetText("", 0);
    }
    if (m_text_loading) m_text_loading->SetText("", 0);
    if (m_text_loading2) m_text_loading2->SetText("", 0);

    const int lang = VDisplayProxy::Instance()->GetLanguage();
    switch (type) {
    case 0:
    case 1:
        if (m_waiting) m_waiting->SetActive(true);
        if (m_content_bg) m_content_bg->SetSize(0x31e, 0x19f);
        SetLine(m_text_loading, 0x17d77, 0xdf);
        break;
    case 2:
    case 3:
        if (m_content_bg) m_content_bg->SetSize(0x31e, 0x19f);
        if (m_input_title_type == 0) {
            if (lang == 0 || lang == 1 || lang == 2 || lang == 3) {
                SetLine(m_text_content[0], 0x175f5, 0xdb);
                SetLine(m_text_content[1], 0x17694, 0x103);
            } else {
                SetLine(m_text_content[0], 0x175f5, 199);
                SetLine(m_text_content[1], 0x17694, 0xef);
                SetLine(m_text_content[2], 0x17752, 0x117);
            }
        } else if (m_input_title_type == 1) {
            if (lang == 0 || lang == 1 || lang == 3) {
                SetLine(m_text_content[0], 0x17761, 0xdb);
                SetLine(m_text_content[1], 0x177f3, 0x103);
            } else {
                SetLine(m_text_content[0], 0x17761, 199);
                SetLine(m_text_content[1], 0x177f3, 0xef);
                SetLine(m_text_content[2], 0x17838, 0x117);
            }
        } else if (m_input_title_type == 2) {
            if (lang == 0 || lang == 1 || lang == 3) {
                SetLine(m_text_content[0], 0x17864, 199);
                SetLine(m_text_content[1], 0x17904, 0xef);
                SetLine(m_text_content[2], 0x1797a, 0x117);
            } else if (lang == 2) {
                SetLine(m_text_content[0], 0x17864, 0x9f);
                SetLine(m_text_content[1], 0x17904, 199);
                SetLine(m_text_content[2], 0x1797a, 0xef);
                SetLine(m_text_content[3], 0x179c2, 0x117);
                SetLine(m_text_content[4], 0x179dc, 0x13f);
            } else {
                SetLine(m_text_content[0], 0x17864, 0xb3);
                SetLine(m_text_content[1], 0x17904, 0xdb);
                SetLine(m_text_content[2], 0x1797a, 0x103);
                SetLine(m_text_content[3], 0x179c2, 299);
            }
        } else if (m_input_title_type == 3) {
            if (lang == 0 || lang == 1 || lang == 2 || lang == 3 || lang == 4) {
                SetLine(m_text_content[0], 0x179ef, 0xdb);
                SetLine(m_text_content[1], 0x17a89, 0x103);
            }
        } else if (m_input_title_type == 4) {
            if (lang == 0 || lang == 2 || lang == 4) {
                SetLine(m_text_content[0], 0x17ae5, 0xdb);
                SetLine(m_text_content[1], 0x17b71, 0x103);
            } else if (lang == 1) {
                SetLine(m_text_content[0], 0x17ae5, 0xef);
            } else {
                SetLine(m_text_content[0], 0x17ae5, 199);
                SetLine(m_text_content[1], 0x17b71, 0xef);
                SetLine(m_text_content[2], 0x17bbe, 0x117);
            }
        } else if (m_input_title_type == 5) {
            SetLine(m_text_content[0], 0x17bcf, 0xef);
        }
        break;
    case 4:
        if (m_content_bg) m_content_bg->SetSize(0x31e, 0x19f);
        SetLine(m_text_content[0], 0x17095, 0xdb);
        SetLine(m_text_content[1], 0x1711d, 0x103);
        if (lang == 3 || lang == 4) {
            SetLine(m_text_content[0], 0x17095, 199);
            SetLine(m_text_content[1], 0x1711d, 0xef);
            SetLine(m_text_content[2], 0x171c5, 0x117);
        }
        break;
    case 5:
        if (m_content_bg) m_content_bg->SetSize(0x31e, 0x15b);
        if (m_1btn) {
            m_1btn->SetVisibility(true);
            m_1btn->SetText(0, 0x16cb7);
        }
        if (m_text_content[0]) {
            m_text_content[0]->SetTextArg(0x16d11, ReadBoundedDetail());
            m_text_content[0]->SetY(199);
        }
        break;
    case 6:
        if (m_content_bg) m_content_bg->SetSize(0x31e, 0x15b);
        if (m_1btn) {
            m_1btn->SetVisibility(true);
            m_1btn->SetText(0, 0x16de7);
        }
        if (lang == 1) {
            SetLine(m_text_content[0], 0x16df6, 199);
        } else if (lang == 0) {
            SetLine(m_text_content[0], 0x16df6, 0xb3);
            SetLine(m_text_content[1], 0x16e93, 0xdb);
        } else if (lang == 2) {
            SetLine(m_text_content[0], 0x16f36, 0xb3);
            SetLine(m_text_content[1], 0x16f7e, 0xdb);
        } else if (lang == 3 || lang == 4) {
            SetLine(m_text_content[0], 0x16f36, 0x9f);
            SetLine(m_text_content[1], 0x16f7e, 199);
            SetLine(m_text_content[2], 0x16fe6, 0xef);
        }
        break;
    case 7:
    case 9:
        if (m_content_bg) m_content_bg->SetSize(0x31e, 0x15b);
        if (m_1btn) {
            m_1btn->SetVisibility(true);
            m_1btn->SetText(0, 0x16de7);
        }
        SetLine(m_text_content[0], 0x16fff, 199);
        break;
    case 8:
        if (m_1btn) m_1btn->SetText(0, 0x16de7);
        if (VServiceData::Instance()->GetAllShowInputTitleType() == 0) {
            if (m_btn_back) m_btn_back->SetVisibility(true);
            if (m_1btn) m_1btn->SetVisibility(false);
            if (m_content_bg) m_content_bg->SetSize(0x31e, 0x19f);
            if (lang == 0 || lang == 1 || lang == 2) {
                SetLine(m_text_content[0], 0x17095, 0xdb);
                SetLine(m_text_content[1], 0x1711d, 0x103);
            } else {
                SetLine(m_text_content[0], 0x17095, 199);
                SetLine(m_text_content[1], 0x1711d, 0xef);
                SetLine(m_text_content[2], 0x171c5, 0x117);
            }
        } else {
            if (m_content_bg) m_content_bg->SetSize(0x31e, 0x15b);
            if (m_btn_back) m_btn_back->SetVisibility(false);
            if (m_1btn) m_1btn->SetVisibility(true);
            if (lang == 0) {
                SetLine(m_text_content[0], 0x17fcb, 0x77);
                SetLine(m_text_content[1], 0x1805d, 0x9f);
                SetLine(m_text_content[2], 0x180fa, 199);
                SetLine(m_text_content[3], 0x18180, 0xef);
                SetLine(m_text_content[4], 0x181bf, 0x117);
            } else if (lang == 1) {
                SetLine(m_text_content[0], 0x17fcb, 0x9f);
                SetLine(m_text_content[1], 0x1805d, 199);
                SetLine(m_text_content[2], 0x180fa, 0xef);
            } else {
                SetLine(m_text_content[0], 0x17fcb, 0x8b);
                SetLine(m_text_content[1], 0x1805d, 0xb3);
                SetLine(m_text_content[2], 0x180fa, 0xdb);
                SetLine(m_text_content[3], 0x18180, 0x103);
            }
        }
        break;
    case 10:
        if (m_content_bg) m_content_bg->SetSize(0x31e, 0x15b);
        if (m_1btn) {
            m_1btn->SetVisibility(true);
            m_1btn->SetText(0, 0x16de7);
        }
        if (lang == 1) {
            SetLine(m_text_content[0], 0x16df6, 199);
        } else if (lang == 0) {
            SetLine(m_text_content[0], 0x16df6, 0xb3);
            SetLine(m_text_content[1], 0x16e93, 0xdb);
        } else if (lang == 2 || lang == 3) {
            SetLine(m_text_content[0], 0x16df6, 0x9f);
            SetLine(m_text_content[1], 0x16e93, 199);
            SetLine(m_text_content[2], 0x16eef, 0xef);
        } else {
            SetLine(m_text_content[0], 0x16df6, 0x8b);
            SetLine(m_text_content[1], 0x16e93, 0xb3);
            SetLine(m_text_content[2], 0x16eef, 0xdb);
            SetLine(m_text_content[3], 0x16f23, 0x103);
        }
        break;
    case 0x0b:
    case 0x0c:
        if (m_content_bg) m_content_bg->SetSize(0x31e, 0x15b);
        if (m_2btn_left) {
            m_2btn_left->SetVisibility(true);
            m_2btn_left->SetText(0, 0x17d51);
        }
        if (m_2btn_right) {
            m_2btn_right->SetVisibility(true);
            m_2btn_right->SetText(0, 0x17c55);
        }
        if (lang == 0 || lang == 2 || lang == 4) {
            SetLine(m_text_content[0], 0x17c64, 0xb3);
            SetLine(m_text_content[1], 0x17d09, 0xdb);
        } else if (lang == 1 || lang == 3) {
            SetLine(m_text_content[0], 0x17c64, 199);
            if (m_text_content[1]) m_text_content[1]->SetText(0x17d09);
        }
        break;
    case 0x0d:
        if (m_content_bg) m_content_bg->SetSize(0x31e, 0x15b);
        if (m_2btn_left) {
            m_2btn_left->SetVisibility(true);
            m_2btn_left->SetText(0, 0x17297);
        }
        if (m_2btn_right) {
            m_2btn_right->SetVisibility(true);
            m_2btn_right->SetText(0, 0x18265);
        }
        if (lang == 1) {
            SetLine(m_text_content[0], 0x172a6, 0x9f);
            SetLine(m_text_content[1], 0x1735d, 199);
            SetLine(m_text_content[2], 0x173ff, 0xef);
        } else {
            SetLine(m_text_content[0], 0x172a6, 0x8b);
            SetLine(m_text_content[1], 0x1735d, 0xb3);
            SetLine(m_text_content[2], 0x173ff, 0xdb);
            SetLine(m_text_content[3], 0x1749b, 0x103);
        }
        break;
    default:
        break;
    }
}

// 0x001ec2c8 VService_SWDLAllShowPage::Start
void VService_SWDLAllShowPage::Start() {
    DisplayContents(m_type);
    VBasePage::Start();
}

// DEVIATION: refresh m_type and redraw when VPageManager::ShowPage(0xe2) reuses
// an open instance (stock 0x0002c34c returns early without calling Start).
void VService_SWDLAllShowPage::RefreshOnReuse() {
    m_type = VServiceData::Instance()->GetDownloadTextType();
    if (m_type < 2) m_input_title_type = 0;
    m_waiting_active = (m_type < 2);
    DisplayContents(m_type);
}

// 0x001ec2f0 VService_SWDLAllShowPage::Stop
void VService_SWDLAllShowPage::Stop() {
    if (m_waiting) m_waiting->SetActive(false);
    VBasePage::Stop();
}

// 0x001ec228 VService_SWDLAllShowPage::GetReadingMetainfoResult
void VService_SWDLAllShowPage::GetReadingMetainfoResult(uint32_t result) {
    m_waiting_active = false;
    if (m_waiting) m_waiting->SetActive(false);
    if (result == 0) {
        if (m_type == 0) m_type = 0x0b;
        else if (m_type == 1) m_type = 0x0c;
    } else if (result == 1) {
        if (m_type == 0) m_type = 2;
        else if (m_type == 1) m_type = 3;
    } else {
        return;
    }
    DisplayContents(m_type);
}

// Vtable slot 0x100 at 0x001ec3a4 (outside Ghidra export): VService_SWDLAllShowPage::OnReceiveMsg
void VService_SWDLAllShowPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgService || msg.len < 3 || msg.grp != 0xbe || msg.sub != 0x02) return;
    const uint8_t code = msg.data[0];
    if (code == 0) {
        GetReadingMetainfoResult(0);
    } else if (code >= 1 && code <= 6) {
        m_input_title_type = static_cast<uint8_t>(code - 1u);
        GetReadingMetainfoResult(1);
    }
}

// 0x001ec478 VService_SWDLAllShowPage::OnBackClicked
void VService_SWDLAllShowPage::OnBackClicked() {
    if (m_type < 4) {
        m_waiting_active = false;
        if (m_waiting) m_waiting->SetActive(false);
        VServiceData* sd = VServiceData::Instance();
        sd->SetDownloadType(1);
        sd->SetShowPageMode(2);
    } else if (m_type < 8) {
        VServiceProxy::Instance()->SendUpdateExit();
    }
    VDisplayProxy::Instance()->RemovePage(kScrSwdlAllShow);
}

// 0x001ec4ec VService_SWDLAllShowPage::On1BtnClicked
void VService_SWDLAllShowPage::On1BtnClicked() {
    VServiceData* sd = VServiceData::Instance();
    VDisplayProxy* disp = VDisplayProxy::Instance();
    const uint8_t rre = sd->GetFMAMInputRre();
    switch (m_type) {
    case 5:
        disp->PushPage(0xe3);
        disp->RemovePage(kScrSwdlAllShow);
        sd->SetFMAMInputRre(0);
        if (VDisplayTask* task = VDisplayTask::Instance()) {
            task->NotifySwdlSetProgressFlag();
        }
        VServiceProxy::Instance()->SendUpdateStart();
        return;
    case 6:
        m_type = 5;
        DisplayContents(m_type);
        return;
    case 7:
        disp->PushPage(0xf0);
        disp->RemovePage(0xf0);
        return;
    case 8:
        if (rre != 0) disp->PushPage(0xe4);
        disp->RemovePage(kScrSwdlAllShow);
        return;
    case 9:
    case 10:
        disp->RemovePage(kScrSwdlAllShow);
        return;
    default:
        return;
    }
}

// 0x001ec5d4 VService_SWDLAllShowPage::On2BtnLeftClicked
void VService_SWDLAllShowPage::On2BtnLeftClicked() {
    if (m_type < 0x0b) return;
    if (m_type <= 0x0c) {
        m_type = 0x0d;
        DisplayContents(m_type);
    } else if (m_type == 0x0d) {
        VServiceData::Instance()->SetShowPageMode(2);
        VDisplayProxy* disp = VDisplayProxy::Instance();
        disp->RemovePage(kScrSwdlAllShow);
        disp->PushPage(0xe1);
    }
}

// 0x001ec64c VService_SWDLAllShowPage::On2BtnRightClicked
void VService_SWDLAllShowPage::On2BtnRightClicked() {
    if (m_type < 0x0b) return;
    if (m_type <= 0x0c) {
        VServiceData::Instance()->SetShowPageMode(2);
        VDisplayProxy* disp = VDisplayProxy::Instance();
        disp->RemovePage(kScrSwdlAllShow);
        disp->PushPage(0xe1);
    } else if (m_type == 0x0d) {
        VServiceProxy::Instance()->SendUpdateStart();
    }
}

// 0x001e9734 VService_SWDLAllShowPage::IgdtKeyHandler
unsigned VService_SWDLAllShowPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    if (key != 6 && key != 7 && key != 8) return 0;
    if (VBasePage* page = VPageManager::Instance()->FindPage(kScrSwdlAllShow)) {
        if (key == 7) page->RREUpHandler();
        else if (key == 8) page->RREDnHandler();
        else page->RREPushHandler(state);
    }
    return hmi_wrapper_igdt_release_key(key) ? 1 : 0;
}
