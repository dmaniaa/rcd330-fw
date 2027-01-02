// Stock source: display/page/etm/vetmbterrorlogpage.cpp
//
// Screen 0x2f: ETM Bluetooth error log list page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMBTERRORLOGPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMBTERRORLOGPAGE_H

#include <stdint.h>

#include "display/controls/controlparts/listdatasource.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class DynamicList;
class Scrollbar;
} // namespace STDPlusLogicalControlLibrary

class VETMBtErrorLogPage : public VBasePage, public STDPlusLogicalControlLibrary::ListDataSource {
    Q_OBJECT
public:
    VETMBtErrorLogPage();
    virtual ~VETMBtErrorLogPage();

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
    STDPlusLogicalControlLibrary::DynamicList* m_list; // +0x6c
    uint32_t m_count;                                  // +0x7c
    uint8_t m_entries[10 * 0x12];                      // +0xd8
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMBTERRORLOGPAGE_H
