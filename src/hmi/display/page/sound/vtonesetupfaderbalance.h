#pragma once
#include <QtCore/QTime>
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class Slider;
}

class VToneSetupFaderBalance : public VBasePage {
    Q_OBJECT
public:
    VToneSetupFaderBalance();
    virtual int GetScreenId() const { return 0xf6; }
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual bool DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev);
    // Stock 0x001bffd0 (no decompile export)
    static unsigned IgdtKeyHandler(const IgdtKeyEvent*) { return 0; }

private slots:
    void OnBtnBackClicked();
    void OnDirection(Item* item);

private:
    void SetPosition(int x, int y, bool both = false);
    STDPlusLogicalControlLibrary::IgdtButton* m_buttons[5];
    STDPlusLogicalControlLibrary::Slider* m_crosshair;
    bool m_balanceOnly;
    int m_x, m_y;
    QTime m_pause;
};
