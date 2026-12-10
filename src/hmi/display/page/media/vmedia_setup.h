// Stock source: display/page/media/vmedia_setup.cpp (printlog file names).
//
// vmedia_setup (moc class name; IGDT screen 0x53, vtable 0x008e8fb0, ctor
// 0x000a7c00): the media settings page opened from the media main page's
// Setup button. A four-row StaticList (Sound, "Mix/Repeat including
// subfolders" check box, Bluetooth, "Remove safely:"), a two-row
// VDropdownCtrl (SD card / USB) whose rows unmount a device, and a back
// button.
//
// Members: +0x68 back button, +0x6c the "Remove safely:" button shown over
// the drop-down, +0x70 the list, +0x74 the drop-down, +0x78 popup-above
// flag (Pause).
//
// IGDT key handler of screen 0x53 (IgdtKeyHandler, stock 0x000a65ac):
// TUNE_UP / TUNE_DOWN / TUNE_OK drive VBasePage's VCursorLogic handlers.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIA_SETUP_H
#define RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIA_SETUP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
class VDropdownCtrl;
} // namespace STDPlusLogicalControlLibrary

class VMediaSetup : public VBasePage {
    Q_OBJECT
public:
    VMediaSetup();
    virtual ~VMediaSetup();

    // Stock 0x000a66f4 (vtable slot 0xf0, no decompile export): 0x53.
    virtual int GetScreenId() const;
    virtual void Start();
    virtual void Pause();
    // Stock PopFront (0x000a6728, vtable slot 0xfc).
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    // Stock 0x000a71d4 (vtable slot 0x118, no decompile export).
    virtual void KeyEvent(uint8_t key, uint8_t state);

    // Stock 0x000a65ac: IGDT key handler for screen 0x53.
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    // moc matches slot signatures by text: the connects say Item*.
    typedef STDPlusLogicalControlLibrary::Item Item;

public slots:
    // Stock 0x000a70f8 (vtable slot 0xb8, no decompile export).
    virtual void OnVisibilityChanged(Item* item);

    void OnBtnBackClicked(Item*, int32_t, int32_t, int32_t);
    void OnBtnSoundClicked(Item*, int32_t, int32_t, int32_t);
    void OnBtnSubfoldersClicked(Item*, int32_t, int32_t, int32_t);
    void OnBtnBluetoothClicked(Item*, int32_t, int32_t, int32_t);
    void OnBtnDropdownClicked(Item*, int32_t, int32_t, int32_t);
    void OnBtnUnmountClicked(Item*, int32_t, int32_t, int32_t);
    void OnBtnDropdownSdClicked(Item*, int32_t, int32_t, int32_t);
    void OnBtnDropdownUsbClicked(Item*, int32_t, int32_t, int32_t);
    void OnNaviUpdateSoundState(bool active);

private:
    void DropdownUpdate();
    void UpdateSoundAndBTState();

    STDPlusLogicalControlLibrary::IgdtButton* m_pBtnBack;           // +0x68
    STDPlusLogicalControlLibrary::IgdtButton* m_pBtnKeypadInDD;     // +0x6c
    STDPlusLogicalControlLibrary::StaticList* m_pListMediaSetup;    // +0x70
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_pDropdownSetup;  // +0x74
    uint8_t m_popup_above;                                          // +0x78
};

#endif
