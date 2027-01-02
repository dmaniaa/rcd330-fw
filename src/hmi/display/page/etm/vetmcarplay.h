// Stock source: display/page/etm/vetmcarplay.cpp
//
// Screen 0x32: ETM CarPlay diagnostics page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMCARPLAY_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMCARPLAY_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class StaticList;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VETMCarPlay : public VBasePage {
    Q_OBJECT
public:
    VETMCarPlay();
    virtual ~VETMCarPlay();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnDDsClicked();

private:
    uint8_t m_dds;                                             // +0x68
    STDPlusLogicalControlLibrary::IgdtTextItem* m_headline;    // +0x6c
    STDPlusLogicalControlLibrary::IgdtTextItem* m_txtversion;  // +0x70
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;      // +0x74
    STDPlusLogicalControlLibrary::StaticList* m_list;          // +0x78
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_dds;// +0x7c
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMCARPLAY_H
