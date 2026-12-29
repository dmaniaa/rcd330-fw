// Stock source: display/page/popup/vvoicedialerror.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VVOICEDIALERROR_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VVOICEDIALERROR_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VVoicedialerror : public VBasePage {
    Q_OBJECT
public:
    VVoicedialerror();
    virtual ~VVoicedialerror();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xc6; }
    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int raw_type);

private slots:
    void OnOkClick();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VVOICEDIALERROR_H
