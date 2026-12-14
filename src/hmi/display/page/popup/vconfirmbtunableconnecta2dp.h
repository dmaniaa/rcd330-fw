// Stock source: display/page/popup/vconfirmbtunableconnecta2dp.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMBTUNABLECONNECTA2DP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMBTUNABLECONNECTA2DP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VConfirmBTUnableConnectA2dp : public VBasePage {
    Q_OBJECT
public:
    VConfirmBTUnableConnectA2dp();
    virtual ~VConfirmBTUnableConnectA2dp();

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
