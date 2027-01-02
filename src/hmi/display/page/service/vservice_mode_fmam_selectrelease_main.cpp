// Stock source: display/page/service/vservice_mode_fmam_selectrelease_main.cpp
#include "display/page/service/vservice_mode_fmam_selectrelease_main.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"

#include <string.h>

#include <QtCore/QString>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/service/vserviceproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/service/vservice_data.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrServiceSelect = 0xe1;

QString ReadReleaseText(uint8_t slot) {
    uint8_t buf[101];
    memset(buf, 0, sizeof(buf));
    const uint8_t n = VServiceData::Instance()->GetReleasePkg(slot, buf);
    const uint8_t safe_n = n > 100 ? 100 : n;
    buf[safe_n] = '\0';
    return QString::fromUtf8(reinterpret_cast<const char*>(buf), safe_n);
}

void StyleServiceRow(IgdtButton* btn, CompositeItem* cursor) {
    if (!btn) return;
    btn->SetText(0, "");
    btn->SetTextColor(0xff1a1a1a, 0x66666666);
    btn->SetCursor(cursor);
    if (IgdtTextItem* text = btn->GetTextItem(0)) {
        text->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

void CloseMediaOverlaysForMonitor() {
    VDisplayProxy* disp = VDisplayProxy::Instance();
    disp->RemovePage(0x55);
    disp->RemovePage(0x56);
    disp->RemovePage(0x54);
    disp->RemovePage(0x57);
    disp->RemovePage(0x52);
}

} // namespace

// 0x001e8d18 VService_ModeFMAMSelectreleaseMainPage::VService_ModeFMAMSelectreleaseMainPage
VService_ModeFMAMSelectreleaseMainPage::VService_ModeFMAMSelectreleaseMainPage()
    : m_show_page_mode(0),
      m_release_number(0),
      m_audio_channel(0),
      m_first_enter(1),
      m_cursor_pos(0),
      m_headline_divider(0),
      m_cursor(0),
      m_btn_back(0),
      m_btn_list1(0),
      m_btn_list2(0),
      m_text_headline(0),
      m_static_list(0) {
    SetScreenId(kScrServiceSelect);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42105710, 3, tint);
    TintSoundItems(0x42105725, 9, tint);

    VServiceData* sd = VServiceData::Instance();
    m_show_page_mode = sd->GetShowPageMode();
    m_release_number = sd->GetReleaseNumber();
    m_audio_channel = VAudioProxy::Instance()->GetAudioMode();

    m_headline_divider =
        ControlCreator::CreateComposite(this, kScrServiceSelect, 0x401025e5, 0, 0x3d, 800, 0x0c, 1);
    if (m_headline_divider) m_headline_divider->SetSize(800, 0x0c);

    m_text_headline = new IgdtTextItem(0xa6a);
    m_text_headline->SetText("", 0);
    AddChild(m_text_headline);

    m_btn_back = ControlCreator::CreateButton(this, kScrServiceSelect, 0x401025df, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_btn_back) {
        connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBackClicked()));
    }

    m_cursor = ControlCreator::CreateComposite(this, kScrServiceSelect, 0x401025f1, 0x16, 0x3f, 0x2f6, 0x47, 3);
    if (m_cursor) m_cursor->SetSize(0x2f6, 0x47);

    m_btn_list1 = ControlCreator::CreateButton(this, kScrServiceSelect, 0x401025e7, 0x16, 0x3f, 0x2f6, 0x47, 1);
    if (m_btn_list1) {
        StyleServiceRow(m_btn_list1, m_cursor);
        connect(m_btn_list1, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnList1Clicked(Item*,int32_t,int32_t,int32_t)));
    }

    m_btn_list2 = ControlCreator::CreateButton(this, kScrServiceSelect, 0x401025ec, 0x16, 0x83, 0x2f6, 0x47, 1);
    if (m_btn_list2) {
        StyleServiceRow(m_btn_list2, m_cursor);
        connect(m_btn_list2, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnList2Clicked(Item*,int32_t,int32_t,int32_t)));
    }

    ItemContainer items;
    if (m_btn_list1) items.push_back(m_btn_list1);
    if (m_btn_list2) items.push_back(m_btn_list2);
    m_static_list = new StaticList(0x16, 0x3f, 0x2f6, 0xcf, items, 0, 0x401025e6, 0, 0x44, -3);
    AddChild(m_static_list);
}

VService_ModeFMAMSelectreleaseMainPage::~VService_ModeFMAMSelectreleaseMainPage() {}

// 0x001e89cc VService_ModeFMAMSelectreleaseMainPage::GetTitleType
uint8_t VService_ModeFMAMSelectreleaseMainPage::GetTitleType() const {
    return m_show_page_mode;
}

// 0x001e7eb8 VService_ModeFMAMSelectreleaseMainPage::InitData
void VService_ModeFMAMSelectreleaseMainPage::InitData() {
    if (m_btn_back) m_btn_back->SetVisibility(true);
    DisplayTitle(m_show_page_mode);
    DisplayContents(m_show_page_mode);
}

// 0x001e7b90 VService_ModeFMAMSelectreleaseMainPage::DisplayTitle
void VService_ModeFMAMSelectreleaseMainPage::DisplayTitle(uint32_t type) {
    if (!m_text_headline) return;
    if (type == 0) {
        m_text_headline->SetText(0x1692f);
    } else if (type == 1) {
        m_text_headline->SetText(0x16c32);
    } else if (type == 2) {
        m_text_headline->SetText(0x17f6c);
    }
}

// 0x001e7bfc VService_ModeFMAMSelectreleaseMainPage::DisplayContents
void VService_ModeFMAMSelectreleaseMainPage::DisplayContents(uint32_t type) {
    if (type == 0) {
        if (m_btn_list1) {
            m_btn_list1->SetText(0, 0x168a3);
            m_btn_list1->SetState(0);
        }
        if (m_btn_list2) {
            m_btn_list2->SetText(0, 0x1684d);
            // TODO(phase3i): also disable during CarPlay call (VCarPlayProxy 0x0032d4f0 state 3/5).
            const uint8_t mode = VAudioProxy::Instance()->GetAudioMode();
            m_btn_list2->SetState(mode == 9 ? 2 : 0);
        }
    } else if (type == 1) {
        if (m_btn_list1) {
            m_btn_list1->SetText(0, 0x16c1e);
            m_btn_list1->SetState(0);
        }
        if (m_btn_list2) {
            m_btn_list2->SetText(0, 0x16c0a);
            m_btn_list2->SetState(0);
        }
    } else if (type == 2) {
        if (m_release_number == 2) {
            if (m_static_list) m_static_list->RestoreItem(1, false);
            if (m_btn_list2) {
                const QByteArray rel1 = ReadReleaseText(1).toUtf8();
                m_btn_list2->SetText(0, rel1.constData());
            }
        } else if (m_release_number == 1) {
            if (m_static_list) m_static_list->RemoveItem(1, false);
        }
        if (m_btn_list1) {
            const QByteArray rel0 = ReadReleaseText(0).toUtf8();
            m_btn_list1->SetText(0, rel0.constData());
        }
    }
}

// 0x001e7ef0 VService_ModeFMAMSelectreleaseMainPage::Start
void VService_ModeFMAMSelectreleaseMainPage::Start() {
    SetActive(true);
    InitData();
    VServiceData* sd = VServiceData::Instance();
    if (m_show_page_mode == 2) {
        sd->SetModeInputTitleType(0);
        VCursorLogic::Instance()->ClearCursor(true);
    }
    if (m_static_list) {
        m_static_list->TakeCursor();
        if (sd->GetModeInputTitleType() != 0) {
            m_static_list->SetItemSelected(sd->GetFMAMInputMode() == 1 ? 1 : 0);
        }
    }
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x001e8080 (outside Ghidra export): VService_ModeFMAMSelectreleaseMainPage::End
void VService_ModeFMAMSelectreleaseMainPage::Stop() {
    VBasePage::Stop();
}

// 0x001e809c VService_ModeFMAMSelectreleaseMainPage::Resume
void VService_ModeFMAMSelectreleaseMainPage::Resume() {
    VBasePage::Resume();
    if (m_static_list) m_static_list->TakeCursor();
}

// 0x001e80d0 VService_ModeFMAMSelectreleaseMainPage::RREUpHandler
void VService_ModeFMAMSelectreleaseMainPage::RREUpHandler() {
    if (!IsActive()) return;
    VCursorLogic::Instance()->RREUpHandler();
}

// 0x001e8138 VService_ModeFMAMSelectreleaseMainPage::RREDnHandler
void VService_ModeFMAMSelectreleaseMainPage::RREDnHandler() {
    if (!IsActive()) return;
    VCursorLogic::Instance()->RREDnHandler();
}

// Vtable slot 0x114 at 0x001e81a0 (outside Ghidra export): VService_ModeFMAMSelectreleaseMainPage::RREPushHandler
void VService_ModeFMAMSelectreleaseMainPage::RREPushHandler(int state) {
    if (!IsActive()) return;
    VCursorLogic::Instance()->RREPushHandler(state);
}

// 0x001e8210 VService_ModeFMAMSelectreleaseMainPage::UpdateCursor
void VService_ModeFMAMSelectreleaseMainPage::UpdateCursor() {
    VServiceData* sd = VServiceData::Instance();
    sd->SetCursorFlag(m_cursor_pos != 0);
    const uint8_t mode = sd->GetShowPageMode();
    if (mode == 1) sd->SetSelectReleaseCursorPos(m_cursor_pos);
    else if (mode == 0) sd->SetServiceModeCursorPos(m_cursor_pos);
    else if (mode == 2) sd->SetRadioMonitorCursorPos(m_cursor_pos);
    if (m_cursor_pos != 0 && m_cursor) {
        m_cursor->SetY(static_cast<int32_t>(m_cursor_pos - 1) * 0x44 + 0x3f);
    }
}

// 0x001e89d4 VService_ModeFMAMSelectreleaseMainPage::UpdateButtonState
void VService_ModeFMAMSelectreleaseMainPage::UpdateButtonState() {
    if (!m_btn_list2) return;
    // TODO(phase3i): also disable during CarPlay call (VCarPlayProxy 0x0032d4f0 state 3/5).
    const bool disabled = VBTProxy::Instance()->GetCallNum() != 0;
    m_btn_list2->SetState(disabled ? 2 : 0);
}

void VService_ModeFMAMSelectreleaseMainPage::SwitchToRadioMonitor(uint8_t channel, uint8_t monitor_type) {
    VAudioProxy* audio = VAudioProxy::Instance();
    if (audio->GetAudioMode() != channel) {
        VAMFMProxy::Instance()->OnStationListTypeOpera(channel == 1 ? 0 : 1);
        audio->SetTargetPrimaryAudioChannel(channel);
        audio->InsertAudioMode(channel);
        VServiceData::Instance()->SetAudioChannelBackup(channel);
        m_audio_channel = channel;
        VDisplayProxy::Instance()->SetMainPage(audio->GetAudioMode(), 0);
        CloseMediaOverlaysForMonitor();
    }
    m_first_enter = monitor_type;
    VServiceProxy::Instance()->SendRadioMonitorType(monitor_type);
}

// 0x001e82c0 VService_ModeFMAMSelectreleaseMainPage::RadioMonitorAccordingToCoding
void VService_ModeFMAMSelectreleaseMainPage::RadioMonitorAccordingToCoding() {
    if (VPowerProxy::Instance()->GetPlatformType() == 2 &&
        VPowerProxy::Instance()->GetCodingFlag88() == 1) {
        VAMFMProxy::Instance()->OnStationListTypeOpera(0);
        VAudioProxy::Instance()->SetTargetPrimaryAudioChannel(1);
        VAudioProxy::Instance()->InsertAudioMode(1);
        VServiceProxy::Instance()->SendRadioMonitorType(1);
        VDisplayProxy::Instance()->SetMainPage(VAudioProxy::Instance()->GetAudioMode(), 0);
        CloseMediaOverlaysForMonitor();
        return;
    }
    m_show_page_mode = 1;
    VServiceData* sd = VServiceData::Instance();
    sd->SetShowPageMode(1);
    DisplayTitle(m_show_page_mode);
    DisplayContents(m_show_page_mode);
    if (m_static_list) {
        if (sd->GetModeInputTitleType() != 0 && sd->GetFMAMInputMode() == 1) {
            m_static_list->SetItemSelected(0);
        } else {
            m_static_list->ClearCursor();
        }
    }
    m_cursor_pos = 0;
    UpdateCursor();
}

// 0x001e8494 VService_ModeFMAMSelectreleaseMainPage::OnBackClicked
void VService_ModeFMAMSelectreleaseMainPage::OnBackClicked() {
    VServiceData* sd = VServiceData::Instance();
    VDisplayProxy* disp = VDisplayProxy::Instance();
    if (sd->GetFMAMInputRre() == 0) {
        disp->RemovePage(kScrServiceSelect);
        VServiceProxy::Instance()->SendUpdateExit();
        return;
    }
    if (m_show_page_mode == 0) {
        // Stock 0x00054ab0 returns to the main page and closes setup (0xee).
        disp->InsertPage(disp->GetMainPage());
        if (VPageManager::Instance()->HasScreenEntry(0xee)) {
            disp->RemovePage(0xee);
        }
        disp->RemovePage(kScrServiceSelect);
        sd->SetModeInputTitleType(0);
        VCursorLogic::Instance()->ClearCursor(true);
    } else if (m_show_page_mode == 1) {
        sd->SetShowPageMode(0);
        m_show_page_mode = 0;
        DisplayTitle(0);
        DisplayContents(m_show_page_mode);
        if (m_cursor_pos != 0) {
            m_cursor_pos = 2;
            UpdateCursor();
        }
        if (m_static_list) {
            if (sd->GetModeInputTitleType() == 0) {
                m_static_list->ClearCursor();
            } else {
                m_static_list->SetItemSelected(1);
            }
        }
    } else if (m_show_page_mode == 2) {
        disp->RemovePage(kScrServiceSelect);
        disp->PushPage(0xe4);
    }
}

// 0x001e8684 VService_ModeFMAMSelectreleaseMainPage::OnList1Clicked
void VService_ModeFMAMSelectreleaseMainPage::OnList1Clicked(Item*, int32_t x, int32_t y, int32_t) {
    VServiceData* sd = VServiceData::Instance();
    sd->SetModeInputTitleType(static_cast<uint8_t>(((static_cast<uint32_t>(x) & static_cast<uint32_t>(y)) >> 31)));
    sd->SetFMAMInputMode(2);
    const uint8_t mode = sd->GetShowPageMode();
    if (mode == 1) {
        m_cursor_pos = 0;
        UpdateCursor();
        SwitchToRadioMonitor(1, 1);
    } else if (mode == 0) {
        if (!IsActive()) return;
        m_cursor_pos = 0;
        UpdateCursor();
        VServiceProxy::Instance()->SendSWDownloadMode(1);
    } else if (mode == 2) {
        m_cursor_pos = 0;
        UpdateCursor();
        sd->SetDownloadTextType(0);
        sd->SetAllShowInputTitleType(1);
        VDisplayProxy::Instance()->PushPage(0xe2);
        VServiceProxy::Instance()->SendReleasePackage(0);
    }
}

// 0x001e881c VService_ModeFMAMSelectreleaseMainPage::OnList2Clicked
void VService_ModeFMAMSelectreleaseMainPage::OnList2Clicked(Item*, int32_t x, int32_t y, int32_t) {
    VServiceData* sd = VServiceData::Instance();
    sd->SetModeInputTitleType(static_cast<uint8_t>(((static_cast<uint32_t>(x) & static_cast<uint32_t>(y)) >> 31)));
    if (sd->GetFMAMInputMode() != 2) {
        sd->SetFMAMInputMode(1);
    }
    const uint8_t mode = sd->GetShowPageMode();
    if (mode == 1) {
        m_cursor_pos = 0;
        UpdateCursor();
        SwitchToRadioMonitor(2, 2);
    } else if (mode == 0) {
        if (VAudioProxy::Instance()->GetAudioMode() == 9) return;
        m_cursor_pos = 0;
        UpdateCursor();
        RadioMonitorAccordingToCoding();
    } else if (mode == 2) {
        m_cursor_pos = 0;
        UpdateCursor();
        sd->SetDownloadTextType(1);
        VDisplayProxy::Instance()->PushPage(0xe2);
        VServiceProxy::Instance()->SendReleasePackage(1);
    }
}

// 0x001e8a50 VService_ModeFMAMSelectreleaseMainPage::OnReceiveMsg
void VService_ModeFMAMSelectreleaseMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    VServiceData* sd = VServiceData::Instance();
    if (msg.type == kDisplayMsgBt) {
        if ((msg.grp == 0x1f || msg.grp == 0x20) && msg.sub == 0x09 && sd->GetShowPageMode() == 0) {
            if (m_btn_list2) {
                m_btn_list2->SetState(VBTProxy::Instance()->GetCallNum() == 0 ? 0 : 2);
                m_btn_list2->SetText(0, 0x1684d);
            }
        }
        return;
    }
    if (msg.type == 0x10) {
        if (msg.grp == 0xc3 && msg.sub >= 9 && msg.sub <= 12) {
            UpdateButtonState();
        }
        return;
    }
    if (msg.type != kDisplayMsgService || msg.len < 3 || msg.grp != 0x6f || msg.sub != 0x00 ||
        msg.data[0] != 0x3b) {
        return;
    }
    bool is_full = false;
    if (!sd->ApplyRadioMonitorMsg(msg.grp, msg.sub, msg.data, static_cast<uint16_t>(msg.len - 2u),
                                  true, &is_full) || !is_full) {
        return;
    }
    if (m_audio_channel == 1) {
        sd->SetFMAMShowType(0);
        sd->SetAudioChannelBackup(1);
    } else if (m_audio_channel == 2) {
        sd->SetFMAMShowType(1);
        sd->SetAudioChannelBackup(2);
    } else if (m_audio_channel == 0) {
        if (m_first_enter == 1) {
            sd->SetFMAMShowType(0);
            sd->SetAudioChannelBackup(0);
        } else if (m_first_enter == 2) {
            sd->SetFMAMShowType(1);
            sd->SetAudioChannelBackup(2);
        }
    }
    if (sd->GetTunerEngineerInfoType() != 0) {
        VDisplayProxy* disp = VDisplayProxy::Instance();
        disp->PushPage(0xe0);
        disp->RemovePage(kScrServiceSelect);
    }
}

// 0x001e7a20 VService_ModeFMAMSelectreleaseMainPage::IgdtKeyHandler
unsigned VService_ModeFMAMSelectreleaseMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    VServiceData::Instance()->SetModeInputTitleType(0);
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    if (key != 6 && key != 7 && key != 8) return 0;
    if (key == 7 || key == 8) {
        VServiceData::Instance()->SetModeInputTitleType(1);
    }
    if (VBasePage* page = VPageManager::Instance()->FindPage(kScrServiceSelect)) {
        if (key == 7) page->RREUpHandler();
        else if (key == 8) page->RREDnHandler();
        else page->RREPushHandler(state);
    }
    return hmi_wrapper_igdt_release_key(key) ? 1 : 0;
}
