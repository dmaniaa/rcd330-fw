// Stock source: display/page/service/vservice_swdl_download_progress.cpp
//
// Screen 0xe3: SWDL download progress bar and percentage text.
#ifndef RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_SWDL_DOWNLOAD_PROGRESS_H
#define RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_SWDL_DOWNLOAD_PROGRESS_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VService_SWDLDownloadProgressPage : public VBasePage {
    Q_OBJECT
public:
    VService_SWDLDownloadProgressPage();
    virtual ~VService_SWDLDownloadProgressPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    void UpdateProgress(uint8_t progress);
    void GetDownloadProgressResult(uint32_t result);

    uint8_t m_type;          // +0x69
    uint16_t m_bar_x;        // +0x6a
    uint16_t m_bar_y;        // +0x6c
    uint16_t m_bar_w;        // +0x6e
    uint16_t m_bar_h;        // +0x70
    STDPlusLogicalControlLibrary::CompositeItem* m_headline_divider;  // +0x74
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_headline;      // +0x78
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;             // +0x7c
    STDPlusLogicalControlLibrary::CompositeItem* m_content_bg;        // +0x80
    STDPlusLogicalControlLibrary::CompositeItem* m_bar_bg;            // +0x84
    STDPlusLogicalControlLibrary::CompositeItem* m_bar_fg;            // +0x88
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_process;       // +0x8c
};

#endif // RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_SWDL_DOWNLOAD_PROGRESS_H
