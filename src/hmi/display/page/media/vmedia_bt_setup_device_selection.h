// Stock source: display/page/media/vmedia_bt_setup_device_selection.cpp
//
// vmedia_bt_setup_device_selection (moc class name; IGDT screen 0x50, vtable
// 0x008e5980, ctor 0x00078a80): the Bluetooth audio device picker the media
// main page's push-up BT row opens when no A2DP device is connected. A
// six-row StaticList: "Search for devices" (pushes the BT search page) and
// up to five paired audio devices, each of which connects that device.
//
// Members: +0x68 the list, +0x6c the paired audio device count, +0x70 the
// device index waiting for BT to become ready (-1 none), +0x74 force flag
// (UpdateList refreshes even when the names did not change).
//
// IGDT key handler of screen 0x50 (IgdtKeyHandler, stock 0x000770fc):
// TUNE_UP / TUNE_DOWN / TUNE_OK drive VBasePage's VCursorLogic handlers.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIA_BT_SETUP_DEVICE_SELECTION_H
#define RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIA_BT_SETUP_DEVICE_SELECTION_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VMediaBtSetupDeviceSelection : public VBasePage {
    Q_OBJECT
public:
    VMediaBtSetupDeviceSelection();
    virtual ~VMediaBtSetupDeviceSelection();

    // Stock 0x00077244 (vtable slot 0xf0, no decompile export): 0x50.
    virtual int GetScreenId() const;
    // Stock 0x00077e8c (no decompile export).
    virtual void Start();
    // Stock PopFront (0x0007724c, vtable slot 0xfc).
    virtual void Resume();
    // Stock 0x00077ea4 (no decompile export).
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    // Stock 0x0007741c (vtable slot 0x118, no decompile export).
    virtual void KeyEvent(uint8_t key, uint8_t state);

    // Stock 0x000770fc: IGDT key handler for screen 0x50.
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    // moc matches slot signatures by text: the connects say Item*.
    typedef STDPlusLogicalControlLibrary::Item Item;

public slots:
    void OnBtnBackClicked(Item*, int32_t, int32_t, int32_t);
    void OnItem1(Item*, int32_t, int32_t, int32_t);
    void OnItem2(Item*, int32_t, int32_t, int32_t);
    void OnItem3(Item*, int32_t, int32_t, int32_t);
    void OnItem4(Item*, int32_t, int32_t, int32_t);
    void OnItem5(Item*, int32_t, int32_t, int32_t);
    void OnItem6(Item*, int32_t, int32_t, int32_t);

private:
    void initialize();
    bool IsNeedUpdataList();
    void UpdateList();
    bool IsConnected(int index) const;
    // Name ours: stock 0x00077ef0, the device-row guard OnItem2..6 share.
    bool IsDeviceRowBlocked(int index) const;
    void OnDeviceItem(int index);
    void ConnectPendingDevice();

    STDPlusLogicalControlLibrary::StaticList* m_pList;  // +0x68
    int m_device_count;                                 // +0x6c
    int m_pending_index;                                // +0x70
    uint8_t m_requested_device;
    uint8_t m_force_update;                             // +0x74
};

#endif // RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIA_BT_SETUP_DEVICE_SELECTION_H
