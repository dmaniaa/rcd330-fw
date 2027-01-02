// Stock source: display/page/etm/vetmversionhmi.cpp
//
// Screen 0x4d: ETM HMI Version details list (8 key/value rows).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMVERSIONHMI_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMVERSIONHMI_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class Scrollbar;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMVersionHMIPage : public VBasePage {
    Q_OBJECT
public:
    VETMVersionHMIPage();
    virtual ~VETMVersionHMIPage();

    virtual void Start();
    virtual void Stop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();

private:
    void UpdateList();

    STDPlusLogicalControlLibrary::StaticList* m_list;     // +0x74
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;  // +0x78
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back; // +0x7c
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar; // +0x80
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMVERSIONHMI_H
