// Stock source: display/page/etm/vetmbtdevicespage.cpp
//
// Screen 0x2e: ETM Bluetooth devices-in-range list page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMBTDEVICESPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMBTDEVICESPAGE_H

#include <stdint.h>

#include "display/controls/controlparts/listdatasource.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class DynamicList;
class Scrollbar;
} // namespace STDPlusLogicalControlLibrary

class VETMBtDevicesPage : public VBasePage, public STDPlusLogicalControlLibrary::ListDataSource {
    Q_OBJECT
public:
    VETMBtDevicesPage();
    virtual ~VETMBtDevicesPage();

    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    virtual int32_t GetItemCount();
    virtual void BindDataToItem(int32_t index, STDPlusLogicalControlLibrary::Item* item);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnItemClicked(Item* item, int32_t index, int32_t press_type);

private:
    void RefreshCount();

    STDPlusLogicalControlLibrary::DynamicList* m_list; // +0x6c
    STDPlusLogicalControlLibrary::Scrollbar* m_scroll; // +0xbc
    int32_t m_count;                                   // +0x80
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMBTDEVICESPAGE_H
