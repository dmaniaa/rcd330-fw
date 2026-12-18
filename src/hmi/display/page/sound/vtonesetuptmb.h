#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

class VIgdtExpandSliderCtrl;

class VToneSetupTMB : public VBasePage {
    Q_OBJECT
public:
    VToneSetupTMB();
    virtual int GetScreenId() const { return 0xf7; }
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    // Stock 0x001be808 (no decompile export)
    static unsigned IgdtKeyHandler(const IgdtKeyEvent*) { return 0; }

private slots:
    void OnBackBtnClicked();
    void OnRestBtnClicked();
    void OnValueChanged(int row, int32_t value);

private:
    VIgdtExpandSliderCtrl* m_slider[3];
};
