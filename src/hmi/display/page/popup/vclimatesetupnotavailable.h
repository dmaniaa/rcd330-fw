// Stock source: display/page/popup/vclimatesetupnotavailable.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCLIMATESETUPNOTAVAILABLE_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCLIMATESETUPNOTAVAILABLE_H

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class vClimateSetUpNotAvailable : public VBasePage {
    Q_OBJECT
public:
    vClimateSetUpNotAvailable();
    virtual ~vClimateSetUpNotAvailable();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xa6; }
    virtual void Start();
    virtual void Stop();

private slots:
    void OnOKClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCLIMATESETUPNOTAVAILABLE_H
