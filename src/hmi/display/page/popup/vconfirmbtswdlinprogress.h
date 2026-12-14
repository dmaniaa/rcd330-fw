// Stock source: display/page/popup/vconfirmbtswdlinprogress.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMBTSWDLINPROGRESS_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMBTSWDLINPROGRESS_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class vconfirmbtswdlinprogress : public VBasePage {
    Q_OBJECT
public:
    vconfirmbtswdlinprogress();
    virtual ~vconfirmbtswdlinprogress();

    virtual void Start();
    virtual void Stop();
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
