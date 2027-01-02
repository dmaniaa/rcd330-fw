// Stock source: display/page/service/vservice_fmam_monitors_main.cpp
//
// Screen 0xe0: FM/AM radio engineering monitor (frequency, PS, signal quality,
// multipath, NK, antenna, and field-strength bar).
#ifndef RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_FMAM_MONITORS_MAIN_H
#define RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_FMAM_MONITORS_MAIN_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VService_FMAMMonitorsMainPage : public VBasePage {
    Q_OBJECT
public:
    VService_FMAMMonitorsMainPage();
    virtual ~VService_FMAMMonitorsMainPage();

    virtual void Start();
    virtual int GetScreenId() const;
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void UpdateHeadlineDisplay();
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);
    void TimeOut(int interval_ms);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked(Item* item, int32_t x, int32_t y, int32_t pressType);
    void OnBtnPreviousClicked(Item* item, int32_t x, int32_t y, int32_t pressType);
    void OnBtnNextClicked(Item* item, int32_t x, int32_t y, int32_t pressType);

private:
    void DisplayTitle(uint8_t type);
    void InitContents(uint8_t type);
    void UpdateContents(uint8_t type);
    void UpdateFiledstrength(uint8_t type);

    uint8_t m_timeout_enabled;  // +0x68
    uint8_t m_timeout_ticks;    // +0x69
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pHeadline;            // +0x6c
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pFrequency;           // +0x70
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pPs;                  // +0x74
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pQuality;             // +0x78
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pMultipath;           // +0x7c
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pNk;                  // +0x80
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pAntenna;             // +0x84
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pFieldstrengthLabel;  // +0x88
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pFieldstrengthValue;  // +0x8c
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pMaxDb;               // +0x90
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pMinDb;               // +0x94
    STDPlusLogicalControlLibrary::CompositeItem* m_pProgressbar;        // +0x98
    uint16_t m_bar_x;           // +0x9c
    uint16_t m_bar_y;           // +0x9e
    uint16_t m_bar_w;           // +0xa0
    uint16_t m_bar_h;           // +0xa2
};

#endif // RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_FMAM_MONITORS_MAIN_H
