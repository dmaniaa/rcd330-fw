// Stock source: display/page/popup/vphonefavoritedelpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEFAVORITEDELPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEFAVORITEDELPOP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VPhoneFavoriteDelPop : public VBasePage {
    Q_OBJECT
public:
    VPhoneFavoriteDelPop();
    virtual ~VPhoneFavoriteDelPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xb7; }
    virtual void Start();
    virtual void Stop();

private slots:
    bool OnCancelClicked();
    bool OnDeleteClicked();

private:
    void InitDataToDynamicWare();

    uint8_t m_fav_slot;
    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnDelete;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnCancel;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEFAVORITEDELPOP_H
