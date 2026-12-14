// Stock source: display/page/popup/vconfirmprofileunableconnectpop.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMPROFILEUNABLECONNECTPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMPROFILEUNABLECONNECTPOP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VConfirmProfileUnableConnectPop : public VBasePage {
    Q_OBJECT
public:
    VConfirmProfileUnableConnectPop();
    virtual ~VConfirmProfileUnableConnectPop();

    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    bool OnOKClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_ok;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif
