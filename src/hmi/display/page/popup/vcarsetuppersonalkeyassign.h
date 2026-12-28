// Stock source: display/page/popup/vcarsetuppersonalkeyassign.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCARSETUPPERSONALKEYASSIGN_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCARSETUPPERSONALKEYASSIGN_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeBackground;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VConfirmPersonalAssignKeyPop : public VBasePage {
    Q_OBJECT
public:
    VConfirmPersonalAssignKeyPop();
    virtual ~VConfirmPersonalAssignKeyPop();

    virtual int GetScreenId() const { return 0xb2; }
    virtual void Start();

private slots:
    void OnCancelClicked();
    void OnConfirmClicked();

private:
    STDPlusLogicalControlLibrary::CompositeBackground* m_bg;
    STDPlusLogicalControlLibrary::CompositeBackground* m_line;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_cancel;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_confirm;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[4];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCARSETUPPERSONALKEYASSIGN_H
