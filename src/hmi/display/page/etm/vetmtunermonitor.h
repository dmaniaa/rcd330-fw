// Stock source: display/page/etm/vetmtunermonitor.cpp
//
// Screen 0x47: ETM live AM/FM Tuner Monitor page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERMONITOR_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERMONITOR_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VETMTunerMonitorPage : public VBasePage {
    Q_OBJECT
public:
    VETMTunerMonitorPage();
    virtual ~VETMTunerMonitorPage();

    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void UpdateHeadlineDisplay();
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked(Item*, int32_t, int32_t, int32_t);
    void OnBtnPreviousClicked(Item*, int32_t, int32_t, int32_t);
    void OnBtnNextClicked(Item*, int32_t, int32_t, int32_t);
    void OnBtnSetupClicked(Item*, int32_t, int32_t, int32_t);

private:
    void RefreshScreen();
    void TimeOut();

    uint8_t m_measure;                                      // +0x68
    int32_t m_ticks;                                        // +0x6c
    STDPlusLogicalControlLibrary::IgdtTextItem* m_headline; // +0x70
    STDPlusLogicalControlLibrary::IgdtTextItem* m_txt_freq; // +0x74
    STDPlusLogicalControlLibrary::IgdtTextItem* m_val[14];  // +0x78..+0xac
    QString m_freq_text;                                    // +0xb0
    uint8_t m_monitor[0x18];                                // +0xb4..+0xcb
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERMONITOR_H
