// Stock source: display/page/popup/vphonefavoritedelallpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEFAVORITEDELALLPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEFAVORITEDELALLPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VPhoneFavoriteDelAllPop : public VBasePage {
    Q_OBJECT
public:
    VPhoneFavoriteDelAllPop();
    virtual ~VPhoneFavoriteDelAllPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xb8; }
    virtual void Start();
    virtual void Stop();

private slots:
    bool OnCancelClicked();
    bool OnDeleteClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnDelete;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnCancel;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEFAVORITEDELALLPOP_H
