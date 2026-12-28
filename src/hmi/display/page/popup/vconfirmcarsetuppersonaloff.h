// Stock source: display/page/popup/vconfirmcarsetuppersonaloff.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMCARSETUPPERSONALOFF_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMCARSETUPPERSONALOFF_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeBackground;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VConfirmCarSetupPersonalOff : public VBasePage {
    Q_OBJECT
public:
    VConfirmCarSetupPersonalOff();
    virtual ~VConfirmCarSetupPersonalOff();

    virtual int GetScreenId() const { return 0xb3; }
    virtual void Start();

private slots:
    void OnCancelClicked();
    void OnConfirmClicked();

private:
    STDPlusLogicalControlLibrary::CompositeBackground* m_bg;
    STDPlusLogicalControlLibrary::CompositeBackground* m_line;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_cancel;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_confirm;
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMCARSETUPPERSONALOFF_H
