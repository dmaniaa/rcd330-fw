// Stock source: display/page/etm/vetmhardwaremain.cpp
//
// Screen 0x34: ETM Hardware Function menu (microphones, RAM, time, resets).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMHARDWAREMAIN_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMHARDWAREMAIN_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMHardwareMainPage : public VBasePage {
    Q_OBJECT
public:
    VETMHardwareMainPage();
    virtual ~VETMHardwareMainPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void UpdateHeadlineDisplay();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnMicrophonesClicked();

private:
    void RefreshScreen();
    void UpdateDisplayInfo();

    uint8_t m_dirty;                                       // +0x70
    QString m_mem_str;                                     // +0x74
    QString m_time_str;                                    // +0x78
    uint16_t m_auto_resets;                                // +0x7c
    uint16_t m_manual_resets;                              // +0x7e
    int32_t m_ticks;                                       // +0x80
    STDPlusLogicalControlLibrary::StaticList* m_list;      // +0x88
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;   // +0x8c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;  // +0x90
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMHARDWAREMAIN_H
