// Stock source: display/page/popup/vconfirmpersonalcommonpop.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMPERSONALCOMMONPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMPERSONALCOMMONPOP_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeBackground;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VConfirmPersonalCommonPop : public VBasePage {
    Q_OBJECT
public:
    VConfirmPersonalCommonPop();
    virtual ~VConfirmPersonalCommonPop();

    virtual int GetScreenId() const { return 0xb1; }
    virtual void Start();

private slots:
    void OnCancelClicked();
    void OnConfirmClicked();

private:
    STDPlusLogicalControlLibrary::CompositeBackground* m_bg;
    STDPlusLogicalControlLibrary::CompositeBackground* m_line;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_cancel;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_confirm;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMPERSONALCOMMONPOP_H
