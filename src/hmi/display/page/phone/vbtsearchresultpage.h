// Stock source: display/page/phone/vbtsearchresultpage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_VBTSEARCHRESULTPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_VBTSEARCHRESULTPAGE_H

#include <stdint.h>

#include <vector>

#include <QtCore/QTimer>

#include "control_logic/subsystem/bt/bt_state.h"
#include "display/controls/controlparts/listdatasource.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class DynamicList;
class IgdtButton;
class VDynamicItem;
} // namespace STDPlusLogicalControlLibrary

class VBtSearchResultPage : public VBasePage, public STDPlusLogicalControlLibrary::ListDataSource {
    Q_OBJECT
public:
    VBtSearchResultPage();
    virtual ~VBtSearchResultPage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    virtual int32_t GetItemCount();
    virtual void BindDataToItem(int32_t index, STDPlusLogicalControlLibrary::Item* item);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnItemClicked(Item* item, int32_t index, int32_t press_type);
    void OnBackButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnSearchButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnLoadingTimeOut();
    void OnProCeedButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnProCeedFailButton(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void StartSearching();
    void SearchingFinished();
    void UpdateListData();

    bool m_searching;
    int m_state_mode;
    std::vector<BtDevice> m_devices;
    VLoadingCtrl* m_loading;
    STDPlusLogicalControlLibrary::VDynamicItem* m_headline_dyn;
    STDPlusLogicalControlLibrary::VDynamicItem* m_state_dyn;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_search;
    STDPlusLogicalControlLibrary::DynamicList* m_list;
    QTimer m_timer;
};

#endif
