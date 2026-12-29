// Stock source: display/page/phone_setup/vpaireddevicespage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VPAIREDDEVICESPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VPAIREDDEVICESPAGE_H

#include <stdint.h>

#include <vector>

#include "control_logic/subsystem/bt/bt_state.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
class VDynamicItem;
class VPairedDeviceButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VPairedDevicesPage : public VBasePage {
    Q_OBJECT
public:
    VPairedDevicesPage();
    virtual ~VPairedDevicesPage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);
    int GetDeleteDeviceIndex() const { return m_delete_index; }
    uint8_t GetSelectedDeviceId() const { return m_selected_device_id; }

private slots:
    void OnDelButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnSearchButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBackButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem1DelButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem2DelButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem3DelButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem4DelButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem5DelButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem1ProButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem2ProButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem3ProButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem4ProButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem5ProButton(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void InitDataToDynamicWare();
    void UpdateListData();
    void OnDeleteRow(int idx);
    void OnProfileRow(int idx);

    STDPlusLogicalControlLibrary::IgdtButton* m_btn_del_all;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_search;
    STDPlusLogicalControlLibrary::VDynamicItem* m_state_dyn;
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::VPairedDeviceButtonCtrl* m_rows[5];
    std::vector<BtDevice> m_devices;
    int m_delete_index;
    uint8_t m_selected_device_id;
};

#endif
