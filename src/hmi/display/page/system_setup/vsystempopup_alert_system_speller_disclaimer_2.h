// Stock source: display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_2.h
#ifndef RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMPOPUP_ALERT_SYSTEM_SPELLER_DISCLAIMER_2_H
#define RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMPOPUP_ALERT_SYSTEM_SPELLER_DISCLAIMER_2_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VSystemPopupAlertSystemSpellerDisclaimer2Page : public VBasePage {
    Q_OBJECT
public:
    VSystemPopupAlertSystemSpellerDisclaimer2Page();
    virtual ~VSystemPopupAlertSystemSpellerDisclaimer2Page();

    virtual void Start();
    virtual void Stop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;  // +0x68
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];     // +0x6c..+0x80
};

#endif
