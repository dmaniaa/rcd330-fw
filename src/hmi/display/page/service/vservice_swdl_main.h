// Stock source: display/page/service/vservice_swdl_main.cpp
//
// Screen 0xe4: Software update / version overview (part number, software
// version, Bluetooth version, and "Update software" button).
#ifndef RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_SWDL_MAIN_H
#define RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_SWDL_MAIN_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VService_SWDLMainPage : public VBasePage {
    Q_OBJECT
public:
    VService_SWDLMainPage();
    virtual ~VService_SWDLMainPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    void RefreshOnReuse();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBackClicked();
    void OnUpdateClicked();

private:
    void InitData();
    void UpdateContents();

    uint8_t m_release_number;    // +0x68
    bool m_update_clicked;       // +0x98
    STDPlusLogicalControlLibrary::CompositeItem* m_headline_divider;  // +0x6c
    STDPlusLogicalControlLibrary::CompositeItem* m_content_bg;        // +0x70
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;             // +0x74
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_update;           // +0x78
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_headline;      // +0x7c
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_content[6];    // +0x80..+0x94
};

#endif // RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_SWDL_MAIN_H
