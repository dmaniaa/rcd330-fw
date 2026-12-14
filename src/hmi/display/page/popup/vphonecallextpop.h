// Stock source: display/page/popup/vphonecallextpop.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONECALLEXTPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONECALLEXTPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class vPhoneCallExt : public VBasePage {
    Q_OBJECT
public:
    vPhoneCallExt();
    virtual ~vPhoneCallExt();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[4];
    STDPlusLogicalControlLibrary::CompositeItem* m_pop_bg;
};

#endif
