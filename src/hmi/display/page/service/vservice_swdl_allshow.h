// Stock source: display/page/service/vservice_swdl_allshow.cpp
//
// Screen 0xe2: shared SWDL status/error/confirmation dialog (meta info wait,
// read errors, update confirmation, completion/abort messages, no-data alerts).
#ifndef RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_SWDL_ALLSHOW_H
#define RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_SWDL_ALLSHOW_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VService_SWDLAllShowPage : public VBasePage {
    Q_OBJECT
public:
    VService_SWDLAllShowPage();
    virtual ~VService_SWDLAllShowPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    void RefreshOnReuse();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBackClicked();
    void On1BtnClicked();
    void On2BtnLeftClicked();
    void On2BtnRightClicked();

private:
    void DisplayTitle(uint32_t type);
    void DisplayBackButton(uint32_t type);
    void DisplayContents(uint32_t type);
    void GetReadingMetainfoResult(uint32_t result);

    uint8_t m_type;              // +0x68
    uint8_t m_input_title_type;  // +0x69
    bool m_waiting_active;       // +0x6b
    STDPlusLogicalControlLibrary::CompositeItem* m_headline_divider;  // +0x70
    STDPlusLogicalControlLibrary::CompositeItem* m_content_bg;        // +0x74
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;             // +0x78
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_headline;      // +0x7c
    STDPlusLogicalControlLibrary::IgdtButton* m_1btn;                 // +0x80
    STDPlusLogicalControlLibrary::IgdtButton* m_2btn_left;            // +0x84
    STDPlusLogicalControlLibrary::IgdtButton* m_2btn_right;           // +0x88
    VLoadingCtrl* m_waiting;                                          // +0x8c
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_content[9];    // +0x90..+0xb0
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_loading;       // +0xb4
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_loading2;      // +0xb8
};

#endif // RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_SWDL_ALLSHOW_H
