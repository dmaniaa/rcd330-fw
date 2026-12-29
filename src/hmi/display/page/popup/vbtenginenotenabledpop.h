// Stock source: display/page/popup/vbtenginenotenabledpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VBTENGINENOTENABLEDPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VBTENGINENOTENABLEDPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VBTEngineNotEnabledPop : public VBasePage {
    Q_OBJECT
public:
    VBTEngineNotEnabledPop();
    virtual ~VBTEngineNotEnabledPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0x9c; }
    virtual void Start();
    virtual void Stop();

private slots:
    bool OnOKClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VBTENGINENOTENABLEDPOP_H
