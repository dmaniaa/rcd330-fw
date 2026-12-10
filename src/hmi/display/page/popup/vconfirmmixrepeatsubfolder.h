// Stock source: display/page/popup/vconfirmmixrepeatsubfolder.cpp (printlog
// file names).
//
// VComfirmMixRepeatSubfolder (stock spelling; screen 0xb5, 0x88 bytes in
// stock), popup 0x1f: asks whether Mix / Repeat in the browser should take
// the subfolders in. Activate turns the subfolder scope on and replays the
// browser's Mix / Repeat request; Cancel only closes the popup.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMMIXREPEATSUBFOLDER_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMMIXREPEATSUBFOLDER_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VComfirmMixRepeatSubfolder : public VBasePage {
    Q_OBJECT
public:
    VComfirmMixRepeatSubfolder();
    virtual ~VComfirmMixRepeatSubfolder();

    virtual int GetScreenId() const;
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    // IGDT key handler of screen 0xb5 (registered by VPageManager).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    // moc matches slot signatures by text: the connects say Item*.
    typedef STDPlusLogicalControlLibrary::Item Item;

private slots:
    void OnBtnCancelClicked(Item* item, int32_t x, int32_t y, int32_t type);
    void OnBtnActiveClicked(Item* item, int32_t x, int32_t y, int32_t type);

private:
    STDPlusLogicalControlLibrary::IgdtButton* m_pBtnCancel;    // +0x68
    STDPlusLogicalControlLibrary::IgdtButton* m_pBtnActive;    // +0x6c
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pTextline1;  // +0x70
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pTextline2;  // +0x74
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pTextline3;  // +0x78
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pTextline4;  // +0x7c: the 3-line languages only
    STDPlusLogicalControlLibrary::CompositeItem* m_background;  // +0x80
    STDPlusLogicalControlLibrary::CompositeItem* m_line;        // +0x84
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMMIXREPEATSUBFOLDER_H
