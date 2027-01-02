// Stock source: display/page/etm/vetmcardiagmainpage.cpp
//
// Screen 0x30: ETM Car diagnostics page (legacy stub in 5624_vw).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMCARDIAGMAINPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMCARDIAGMAINPAGE_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VETMCarDiagMainPage : public VBasePage {
    Q_OBJECT
public:
    VETMCarDiagMainPage();
    virtual ~VETMCarDiagMainPage();

    virtual void Start();
    virtual void Stop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMCARDIAGMAINPAGE_H
