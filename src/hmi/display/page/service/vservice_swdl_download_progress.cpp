// Stock source: display/page/service/vservice_swdl_download_progress.cpp
#include "display/page/service/vservice_swdl_download_progress.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"

#include <QtCore/QString>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/page/service/vservice_data.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrSwdlProgress = 0xe3;

} // namespace

// 0x001eca1c VService_SWDLDownloadProgressPage::VService_SWDLDownloadProgressPage
VService_SWDLDownloadProgressPage::VService_SWDLDownloadProgressPage()
    : m_type(0),
      m_bar_x(0x28),
      m_bar_y(0x111),
      m_bar_w(0),
      m_bar_h(0x1a),
      m_headline_divider(0),
      m_text_headline(0),
      m_btn_back(0),
      m_content_bg(0),
      m_bar_bg(0),
      m_bar_fg(0),
      m_text_process(0) {
    SetScreenId(kScrSwdlProgress);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42105767, 3, tint);
    TintSoundItems(0x42105776, 3, tint);

    VServiceData* sd = VServiceData::Instance();
    m_type = sd->GetFMAMShowType();

    m_headline_divider =
        ControlCreator::CreateComposite(this, kScrSwdlProgress, 0x40102621, 0, 0x3d, 800, 0x0c, 1);
    if (m_headline_divider) m_headline_divider->SetSize(800, 0x0c);

    m_text_headline = new IgdtTextItem(0xa7c);
    m_text_headline->SetText("", 0);
    AddChild(m_text_headline);

    m_btn_back = ControlCreator::CreateButton(this, kScrSwdlProgress, 0x4010261b, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_btn_back) m_btn_back->SetVisibility(false);

    m_content_bg = ControlCreator::CreateComposite(this, kScrSwdlProgress, 0x40102623, 2, 0x83, 0x31e, 0x15b, 3);
    if (m_content_bg) m_content_bg->SetSize(0x31e, 0x19f);

    m_bar_bg = ControlCreator::CreateComposite(this, kScrSwdlProgress, 0x40102625, 0x18, 0x111, 0x1f0, 0x1a, 1);
    if (m_bar_bg) {
        m_bar_bg->SetX(0x36);
        m_bar_bg->SetSize(0x240, 0x1a);
    }
    m_bar_fg = ControlCreator::CreateComposite(this, kScrSwdlProgress, 0x40102626, 0x18, 0x111, 0x1f0, 0x1a, 1);
    if (m_bar_fg) {
        m_bar_fg->SetX(0x36);
        m_bar_fg->SetSize(0x240, 0x1a);
    }

    m_text_process = ControlCreator::CreateText(this, kScrSwdlProgress, 0x40102627);
    if (m_text_process) {
        m_text_process->SetText("", 0);
        m_text_process->SetColor(0xff1a1a1a);
    }

    if (sd->GetSWDLProgressFlag() == 1) {
        UpdateProgress(sd->ReturnSWDLProgress());
    } else {
        m_bar_w = 0;
    }
}

VService_SWDLDownloadProgressPage::~VService_SWDLDownloadProgressPage() {}

// 0x001ec7a4 VService_SWDLDownloadProgressPage::UpdateProgress
void VService_SWDLDownloadProgressPage::UpdateProgress(uint8_t progress) {
    // DEVIATION: clamp > 100 to 100 so oversized progress frames cannot overflow bar width.
    const uint8_t safe_p = progress > 100 ? 100 : progress;
    if (safe_p == 0) {
        m_bar_w = 0;
        if (m_bar_fg) m_bar_fg->SetVisibility(false);
    } else {
        m_bar_w = ServiceSwdlProgressWidth(safe_p);
        if (m_bar_fg) {
            if (m_bar_w < 0x12) {
                m_bar_fg->SetVisibility(false);
            } else {
                m_bar_fg->SetVisibility(true);
                m_bar_fg->SetSize(m_bar_w, m_bar_h);
            }
        }
    }
    if (m_text_process) {
        m_text_process->SetText(QString::number(safe_p) + "%", 0);
    }
}

// Helper at 0x001ed13c (outside Ghidra export): VService_SWDLDownloadProgressPage::GetDownloadProgressResult
void VService_SWDLDownloadProgressPage::GetDownloadProgressResult(uint32_t result) {
    VServiceData* sd = VServiceData::Instance();
    if (result == 0) {
        if (m_type == 0) sd->SetDownloadTextType(7);
        else if (m_type == 1) sd->SetDownloadTextType(9);
    } else if (result == 1) {
        if (m_type == 0) sd->SetDownloadTextType(6);
        else if (m_type == 1) sd->SetDownloadTextType(10);
    }
    sd->ClearSWDLProgressFlag();
    VDisplayProxy* disp = VDisplayProxy::Instance();
    disp->RemovePage(kScrSwdlProgress);
    disp->PushPage(0xe2);
}

// 0x001ed1d4 VService_SWDLDownloadProgressPage::Start
void VService_SWDLDownloadProgressPage::Start() {
    if (m_text_headline) m_text_headline->SetText(0x1720e);
    if (m_bar_fg) m_bar_fg->SetSize(m_bar_w, m_bar_h);
    if (m_text_process) m_text_process->SetText("0%", 0);
    UpdateProgress(0);
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x001ed330 (outside Ghidra export): VService_SWDLDownloadProgressPage::End
void VService_SWDLDownloadProgressPage::Stop() {
    VBasePage::Stop();
}

// Vtable slot 0x100 at 0x001ed350 (outside Ghidra export): VService_SWDLDownloadProgressPage::ReceiveMsg
void VService_SWDLDownloadProgressPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgService || msg.grp != 0xbe) return;
    if (msg.sub == 4) {
        if (msg.len < 3) return;
        UpdateProgress(msg.data[0]);
    } else if (msg.sub == 3) {
        // DEVIATION: treat malformed or truncated 0xbe:0x03 as failure (result 1)
        // so screen 0xe3 always clears swdl_progress_flag and exits to 0xe2.
        const uint32_t result = (msg.len >= 3 && msg.data[0] == 0) ? 0u : 1u;
        GetDownloadProgressResult(result);
    }
}

// Leaf stub at 0x001ec6e8 (outside Ghidra export): VService_SWDLDownloadProgressPage::IgdtKeyHandler
unsigned VService_SWDLDownloadProgressPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}
