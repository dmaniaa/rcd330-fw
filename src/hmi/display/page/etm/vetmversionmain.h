// Stock source: display/page/etm/vetmversionmain.cpp
//
// Screen 0x4e: ETM Versions submenu (Version HMI, Start Download).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMVERSIONMAIN_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMVERSIONMAIN_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMVersionMainPage : public VBasePage {
    Q_OBJECT
public:
    VETMVersionMainPage();
    virtual ~VETMVersionMainPage();

    virtual void Start();
    virtual void Stop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnHmiClicked();
    void OnBtnDownloadClicked();

private:
    STDPlusLogicalControlLibrary::StaticList* m_list;     // +0x68
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;  // +0x6c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back; // +0x70
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMVERSIONMAIN_H
