// Stock source: display/page/popup/vphoneactivecallhandoverpop.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEACTIVECALLHANDOVERPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEACTIVECALLHANDOVERPOP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VPhoneActiveCallHandoverPop : public VBasePage {
    Q_OBJECT
public:
    VPhoneActiveCallHandoverPop();
    virtual ~VPhoneActiveCallHandoverPop();

    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void UpdateHeadlineDisplay();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    bool OnOKClicked();

private:
    void SetHandOverTime();
    void InitDataToDynamicWare();

    uint32_t m_ticks;
    bool m_timer_active;
    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_ok;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif
