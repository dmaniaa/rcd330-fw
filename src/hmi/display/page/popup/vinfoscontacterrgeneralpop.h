// Stock source: display/page/popup/vinfoscontacterrgeneralpop.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOSCONTACTERRGENERALPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOSCONTACTERRGENERALPOP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VInfoScontactErrGeneralPop : public VBasePage {
    Q_OBJECT
public:
    VInfoScontactErrGeneralPop();
    virtual ~VInfoScontactErrGeneralPop();

    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void UpdateHeadlineDisplay();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    void InitDataToDynamicWare();

    uint16_t m_auto_ticks;
    uint16_t m_hold_ticks;
    bool m_timer_active;
    bool m_hold_active;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif
