// Stock source: display/page/popup/vbtenablea2dppop.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VBTENABLEA2DPPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VBTENABLEA2DPPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VBTEnableA2dpPop : public VBasePage {
    Q_OBJECT
public:
    VBTEnableA2dpPop();
    virtual ~VBTEnableA2dpPop();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    bool OnCancelClicked();
    bool OnSwitchOnClicked();

private:
    void InitDataToDynamicWare();

    bool m_sent_enable;
    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_switch_on;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_cancel;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif
