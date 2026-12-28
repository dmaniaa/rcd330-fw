// Stock source: display/page/climate/vclimate_pureair.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_PUREAIR_H
#define RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_PUREAIR_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class VDynamicItem;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VClimatePureairPage : public VBasePage {
    Q_OBJECT
public:
    VClimatePureairPage();
    virtual ~VClimatePureairPage();

    virtual int GetScreenId() const { return 0x1e; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnBtnAirCleanClicked();

private:
    void UpdatePureInfo();

    STDPlusLogicalControlLibrary::IgdtTextItem* m_txtHeadline;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_txtAirClean;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnBack;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btnAirClean;
    STDPlusLogicalControlLibrary::VDynamicItem* m_vehicles[26];
    int m_carModel;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_PUREAIR_H
