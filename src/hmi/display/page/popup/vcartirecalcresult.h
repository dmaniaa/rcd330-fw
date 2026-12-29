// Stock source: display/page/popup/vcartirecalcresult.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCARTIRECALCRESULT_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCARTIRECALCRESULT_H

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VCarTireCalcResultPage : public VBasePage {
    Q_OBJECT
public:
    VCarTireCalcResultPage();
    virtual ~VCarTireCalcResultPage();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xa0; }
    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int raw_type);

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_textLine1;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_textLine2;
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCARTIRECALCRESULT_H
