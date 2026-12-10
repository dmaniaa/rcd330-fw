// Stock source: display/page/popup/vconfirmmediarcperrornofiles.cpp (file
// name from the brief; the printlog names say VConfirmMediaErrorNoFiles).
//
// VConfirmMediaErrorNoFiles (screen 0x77, 0xf0 bytes in stock), popup 0x18:
// "Error: %1" for the device of an odd media error code (1 CD, 3 USB, 5 SD,
// 7 iPod) with an OK button. OK, a hard key, or a touch below the bar
// closes it.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMMEDIARCPERRORNOFILES_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMMEDIARCPERRORNOFILES_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VConfirmMediaErrorNoFiles : public VBasePage {
    Q_OBJECT
public:
    VConfirmMediaErrorNoFiles();
    virtual ~VConfirmMediaErrorNoFiles();

    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    // IGDT key handler of screen 0x77 (registered by VPageManager).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    bool OnOKClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;  // +0xcc
    STDPlusLogicalControlLibrary::CompositeItem* m_background;      // +0xd0
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;              // +0xd4
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];         // +0xd8..+0xec
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMMEDIARCPERRORNOFILES_H
