// Stock source: display/page/system_setup/vsystempopup_alert_system_battery_low_shutdownpage.h
#ifndef RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMPOPUP_ALERT_SYSTEM_BATTERY_LOW_SHUTDOWNPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMPOPUP_ALERT_SYSTEM_BATTERY_LOW_SHUTDOWNPAGE_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VSystemPopupAlertSystemBatteryLowShutdownPage : public VBasePage {
    Q_OBJECT
public:
    VSystemPopupAlertSystemBatteryLowShutdownPage();
    virtual ~VSystemPopupAlertSystemBatteryLowShutdownPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;  // +0x68
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];     // +0x6c..+0x80
};

#endif
