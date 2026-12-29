// Stock source: display/page/popup/vinfoservconnlostpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOSERVCONNLOSTPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOSERVCONNLOSTPOP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VInfoServConnLostPop : public VBasePage {
    Q_OBJECT
public:
    VInfoServConnLostPop();
    virtual ~VInfoServConnLostPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xc3; }
    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int raw_type);

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOSERVCONNLOSTPOP_H
