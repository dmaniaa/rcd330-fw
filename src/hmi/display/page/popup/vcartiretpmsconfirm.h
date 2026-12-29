// Stock source: display/page/popup/vcartiretpmsconfirm.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCARTIRETPMSCONFIRM_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCARTIRETPMSCONFIRM_H

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VCarTireTpmsConfirmPage : public VBasePage {
    Q_OBJECT
public:
    VCarTireTpmsConfirmPage();
    virtual ~VCarTireTpmsConfirmPage();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xa2; }
    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int raw_type);

private slots:
    void OnCancelClicked();
    void OnConfirmClicked();
    void OnCHelpClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnCancel;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnConfirm;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnHelp;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCARTIRETPMSCONFIRM_H
