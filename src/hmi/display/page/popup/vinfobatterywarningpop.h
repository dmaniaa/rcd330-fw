// Stock source: display/page/popup/vinfobatterywarningpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOBATTERYWARNINGPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOBATTERYWARNINGPOP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VInfoBatteryWarnPop : public VBasePage {
    Q_OBJECT
public:
    VInfoBatteryWarnPop();
    virtual ~VInfoBatteryWarnPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xc0; }
    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void TouchScreenHandler(int32_t x, int32_t y, int raw_type);

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOBATTERYWARNINGPOP_H
