// Stock source: display/page/popup/vphoneprofiledelpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEPROFILEDELPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEPROFILEDELPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VPhoneProfileDelPop : public VBasePage {
    Q_OBJECT
public:
    VPhoneProfileDelPop();
    virtual ~VPhoneProfileDelPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xba; }
    virtual void Start();
    virtual void Stop();

private slots:
    bool OnCancelClicked();
    bool OnDeleteClicked();

private:
    void InitDataToDynamicWare();

    int m_profile_index;
    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnDelete;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnCancel;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEPROFILEDELPOP_H
