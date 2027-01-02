// Stock source: display/page/etm/vetmtunertimerinfo.cpp
//
// Screen 0x4c: ETM AM/FM Timer parameter list.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERTIMERINFO_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERTIMERINFO_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMTunerTimerInfoPage : public VBasePage {
    Q_OBJECT
public:
    VETMTunerTimerInfoPage();
    virtual ~VETMTunerTimerInfoPage();

    virtual void Start();
    virtual void Resume();
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBackButton(Item*, int32_t, int32_t, int32_t);
    void OnListButton(Item* item, int32_t, int32_t, int32_t);

private:
    void InitScreen();
    void RefreshScreen();
    void UpdateValue(int index);

    int32_t m_selected;                                   // +0x6c
    uint8_t m_dirty;                                      // +0x70
    uint16_t m_non_rds_sec;                               // +0x72
    uint16_t m_timer_speed_msec;                          // +0x74
    uint8_t m_n_speed_trigger;                            // +0x76
    uint8_t m_n_speed_mult_fm;                            // +0x77
    uint8_t m_n_speed_mult_am;                            // +0x78
    STDPlusLogicalControlLibrary::CompositeItem* m_cursor;// +0x80
    STDPlusLogicalControlLibrary::StaticList* m_list;     // +0x84
    STDPlusLogicalControlLibrary::IgdtButton* m_rows[5];  // +0x88..+0x98
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERTIMERINFO_H
