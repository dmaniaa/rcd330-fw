#pragma once
#include "display/page/system_setup/vsystemsetup_copyrightspage.h"

class VSysteminternalVersionInforPage : public VSetupTextPage {
public:
    VSysteminternalVersionInforPage();
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
private:
    virtual QString Line(int row) const;
    QString m_values[16];
};
