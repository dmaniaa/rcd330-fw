// Stock source: display/page/popup/vcarfpasettingsreset.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCARFPASETTINGSRESET_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCARFPASETTINGSRESET_H

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VConfirmFpaSettingsResetPop : public VBasePage {
    Q_OBJECT
public:
    VConfirmFpaSettingsResetPop();
    virtual ~VConfirmFpaSettingsResetPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xb4; }
    virtual void Start();
    virtual void Stop();

private slots:
    void OnCancelClicked();
    void OnConfirmClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnConfirm;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnCancel;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCARFPASETTINGSRESET_H
