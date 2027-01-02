// Stock source: display/page/etm/vetmswcarmainpage.cpp
//
// Screen 0x41: ETM Software Car main page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMSWCARMAINPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMSWCARMAINPAGE_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMSwCarMainPage : public VBasePage {
    Q_OBJECT
public:
    VETMSwCarMainPage();
    virtual ~VETMSwCarMainPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

signals:
    void SigUpdateDisplayInfo();

public slots:
    void OnBtnBackClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnUpdateDisplayInfo();

private:
    void InitScreen();
    void UpdateDisplayInfo();
    void RefreshScreen();

    QString m_speed_str;                              // +0x68
    QString m_cls_str;                                // +0x6c
    QString m_cl15_str;                               // +0x70
    QString m_cl58_str;                               // +0x74
    QString m_cl58d_str;                              // +0x78
    QString m_cl58s_str;                              // +0x7c
    QString m_light_sensor_str;                       // +0x80
    QString m_battery_str;                            // +0x84
    QString m_time_str;                               // +0x88
    QString m_date_str;                               // +0x8c
    int32_t m_batt_ticks;                             // +0x90
    STDPlusLogicalControlLibrary::StaticList* m_list; // +0x94
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMSWCARMAINPAGE_H
