// Stock source: display/page/system_setup/vsystempopup_confirm_system_battery_low_shutdown.h
#ifndef RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMPOPUP_CONFIRM_SYSTEM_BATTERY_LOW_SHUTDOWN_H
#define RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMPOPUP_CONFIRM_SYSTEM_BATTERY_LOW_SHUTDOWN_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VSystemPopupConfirmSystemBatteryLowShutdownPopupPage : public VBasePage {
    Q_OBJECT
public:
    VSystemPopupConfirmSystemBatteryLowShutdownPopupPage();
    virtual ~VSystemPopupConfirmSystemBatteryLowShutdownPopupPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnOKClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;  // +0x68
    STDPlusLogicalControlLibrary::CompositeItem* m_background;      // +0x6c
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;              // +0x70
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];         // +0x74..+0x88
};

#endif
