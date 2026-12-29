// Stock source: display/page/system_setup/vsystempopup_confirm_system_temperature_warning_cd.h
#ifndef RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMPOPUP_CONFIRM_SYSTEM_TEMPERATURE_WARNING_CD_H
#define RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMPOPUP_CONFIRM_SYSTEM_TEMPERATURE_WARNING_CD_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VSystemPopupConfirmSystemTemperatureWarningCDPage : public VBasePage {
    Q_OBJECT
public:
    VSystemPopupConfirmSystemTemperatureWarningCDPage();
    virtual ~VSystemPopupConfirmSystemTemperatureWarningCDPage();

    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);
};

#endif
