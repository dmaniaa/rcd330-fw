// Stock source: display/page/service/vservice_mode_fmam_selectrelease_main.cpp
//
// Screen 0xe1: shared 2-row list for Service Mode root (mode 0), Radio
// Monitors FM/AM selection (mode 1), and SWDL Select Release (mode 2).
#ifndef RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_MODE_FMAM_SELECTRELEASE_MAIN_H
#define RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_MODE_FMAM_SELECTRELEASE_MAIN_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VService_ModeFMAMSelectreleaseMainPage : public VBasePage {
    Q_OBJECT
public:
    VService_ModeFMAMSelectreleaseMainPage();
    virtual ~VService_ModeFMAMSelectreleaseMainPage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    uint8_t GetTitleType() const;

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBackClicked();
    void OnList1Clicked(Item* item, int32_t x, int32_t y, int32_t pressType);
    void OnList2Clicked(Item* item, int32_t x, int32_t y, int32_t pressType);

private:
    void DisplayTitle(uint32_t type);
    void DisplayContents(uint32_t type);
    void InitData();
    void UpdateCursor();
    void UpdateButtonState();
    void RadioMonitorAccordingToCoding();
    void SwitchToRadioMonitor(uint8_t channel, uint8_t monitor_type);

    uint8_t m_show_page_mode;    // +0x68
    uint8_t m_release_number;    // +0x69
    uint8_t m_audio_channel;     // +0x6a
    uint8_t m_first_enter;       // +0x6b
    uint8_t m_cursor_pos;        // +0x38d
    STDPlusLogicalControlLibrary::CompositeItem* m_headline_divider;  // +0x390
    STDPlusLogicalControlLibrary::CompositeItem* m_cursor;            // +0x394
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;             // +0x398
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_list1;            // +0x39c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_list2;            // +0x3a0
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_headline;      // +0x3a4
    STDPlusLogicalControlLibrary::StaticList* m_static_list;          // +0x3a8
};

#endif // RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_MODE_FMAM_SELECTRELEASE_MAIN_H
